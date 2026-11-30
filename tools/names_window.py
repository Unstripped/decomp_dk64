#!/usr/bin/env python3
"""Apply one continue-unit names window (`.omp/skills/continue-unit/names.md` "Apply") from batch files.

    python3 tools/names_window.py --unit U --message MSG [--fields F.txt]... [--globals SEG:F.tsv]... [--funcs SEG:F.tsv]...
                                  [--enums F.txt]... [--numeric F.txt]... [--dry-run] [--no-carry]

--fields: `rename.py fields` batches (`<path> <Struct> <field> <new>` lines); --globals/--funcs: `<old> <new>` lines
(tab or space separated) for `rename.py global|func <SEG>`; --enums / --numeric: `rename.py enums|numeric` batches
(`<target> <EnumName> <subjects> <scope> <constants> [@file:line:col]...` / `<file>:<line> <reason>`), applied
before the field and symbol renames, numeric first (an enum inserted into a .c would move the lines a numeric batch
names); each apply must print exactly its dry run's edits and refusals, else `NAMES_WINDOW_FAIL: <name>: apply
differs from its dry run`. Steps: dry-run everything (refusals printed and skipped;
`--dry-run` stops here), snapshot every src file a rename touches, apply, `tools/dk make split`, touch src, `tools/dk
make` (must end `build/dk64.us.z64: OK`), `make expected`, `unit_check.py vanished`, one `merge_gate.sh --commit`
staging every changed include/, symbol and data_inc file, then one `quality.py carry --rev <gate>^` over every touched
src file with functions (data-only files skipped; carry works in chunks and appends each finished chunk to the ledger;
its last output line is printed). A failing carry prints its command, exit code and stderr tail, names the files not
yet carried (those of no finished chunk) and the retry command, and ends
`NAMES_WINDOW_FAIL: carry (not yet carried: <files>)`. Prints `NAMES_WINDOW_OK gate=<sha> renamed=<n> refused=<n>` or
`NAMES_WINDOW_FAIL: <step>`; the ledger commit is left to the caller (`drafts/quality`)."""
import argparse
import os
import re
import shlex
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from shadow import dk_argv, script_argv  # noqa: E402

STDERR_TAIL = 20  # lines of a failed carry's stderr printed
CHUNK = re.compile(r"^carry: chunk \d+/\d+: \d+ events(?: \(dry run\))?: (.*)$")  # a finished carry chunk's files

LOC = re.compile(r"^((?:src|include)/[^:\s]+|symbol_addrs[^:\s]*|data_inc\.us\.txt):\d+:\d+ ")


def run(cmd, **kw):
    return subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, **kw)


def fail(step, out=""):
    sys.stderr.write(out[-3000:])
    print(f"NAMES_WINDOW_FAIL: {step}")
    sys.exit(1)


def pairs(spec):
    seg, path = spec.split(":", 1)
    out = []
    for line in open(os.path.join(ROOT, path)):
        f = line.split()
        if len(f) >= 2 and not line.lstrip().startswith("#"):
            out.append((seg, f[0], f[1]))
    return out


def carry_files(files, gate, unit, runner=None):
    """One `quality.py carry --rev GATE^` over FILES (it appends each finished chunk of files to the ledger and
    lists the chunk's files on stderr), printing its last output line. None when every file carried (or there
    were none); else (command, result, files not yet carried: those of no finished chunk, in FILES' order)."""
    if not files:
        return None  # carry without files would take every src file changed since GATE^
    runner = runner or run
    cmd = ["uv", "run", "tools/quality.py", "carry", "--rev", f"{gate}^", "--unit", unit, *files]
    r = runner(cmd)
    out = r.stdout.strip()
    print(f"carry: {out.splitlines()[-1] if out else 'nothing'}", flush=True)
    if r.returncode:
        done = {f for line in (r.stderr or "").splitlines() if (m := CHUNK.match(line)) for f in m.group(1).split()}
        return cmd, r, [f for f in files if f not in done]
    return None


def carry_failed(cmd, r, left, gate, unit, header_carve=False):
    """Report a failed carry command (the command, its exit code, the tail of its stderr, what is not yet
    carried and the command that finishes it) and exit through `fail`. HEADER_CARVE: the `--header-carve`
    carry has not run either (the file carry failed first)."""
    tail = "\n".join((r.stderr or "").rstrip().splitlines()[-STDERR_TAIL:])
    sys.stderr.write(f"carry failed: {shlex.join(cmd)}\nexit code: {r.returncode}\nstderr tail:\n{tail}\n")
    if left:
        retry = ["uv", "run", "tools/quality.py", "carry", "--rev", f"{gate}^", "--unit", unit, *left]
        sys.stderr.write(f"not yet carried ({len(left)}): {' '.join(left)}\nretry: {shlex.join(retry)}\n")
    if header_carve:
        sys.stderr.write("not yet run: carry --header-carve\n")
    fail("carry" + (f" (not yet carried: {' '.join(left)})" if left else " --header-carve" if "--header-carve" in cmd
                    else ""))


# numeric first: an enum inserted into a .c moves the lines a numeric batch names, a NUMERIC tag adds no line
VALUE_BATCHES = ("numeric", "enums")


def value_effects(out):
    """(edit lines, REFUSE lines) of `rename.py enums|numeric` output."""
    lines = out.splitlines()
    return [l for l in lines if LOC.match(l)], [l for l in lines if l.startswith("REFUSE ")]


def run_value_batches(batches, dry_run, runner=None):
    """Run `rename.py numeric` then `enums` over BATCHES {name: batch path} (empty paths skipped). DRY_RUN None:
    `--dry-run`, returning {name: `value_effects`}; else apply and fail unless each apply prints exactly the
    edits and refusals of its dry run DRY_RUN[name] (a batch whose positions moved under it)."""
    runner = runner or run
    effects = {}
    for name in VALUE_BATCHES:
        if not batches.get(name):
            continue
        r = runner(["uv", "run", "tools/rename.py", name, batches[name], *(["--dry-run"] if dry_run is None else [])])
        step = f"{name}{' dry-run' if dry_run is None else ''}"
        if r.returncode not in (0, 2):
            fail(step, r.stdout + r.stderr)
        if not re.search(rf"^{name}: \d+ applied", r.stdout, re.M):  # a run that died mid-batch prints no summary
            fail(f"{step}: no `{name}:` summary line", r.stdout + r.stderr)
        effects[name] = value_effects(r.stdout)
        if dry_run is not None and effects[name] != dry_run[name]:
            fail(f"{name}: apply differs from its dry run", r.stdout + r.stderr)
    return effects


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--unit", required=True)
    p.add_argument("--message", required=True)
    p.add_argument("--fields", action="append", default=[])
    p.add_argument("--enums", action="append", default=[], help="`rename.py enums` batch")
    p.add_argument("--numeric", action="append", default=[], help="`rename.py numeric` batch")
    p.add_argument("--macro-arg", action="append", default=[], metavar="FILE:LINE:COL",
                   help="inspected macro-argument position, passed to `rename.py fields --macro-arg`")
    p.add_argument("--globals", action="append", default=[])
    p.add_argument("--funcs", action="append", default=[])
    p.add_argument("--in-macros", action="append", default=[], metavar="OLD",
                   help="symbol whose #define-body uses were inspected: renamed there too (`rename.py --in-macros`)")
    p.add_argument("--dry-run", action="store_true")
    p.add_argument("--no-carry", action="store_true")
    a = p.parse_args(argv)

    # everything the gate stages must be this window's own change: refuse any pre-existing edit
    if run(["git", "status", "--porcelain", "--", "src", "include", "symbol_addrs*.txt", "undefined_syms.us.txt",
            "data_inc.us.txt"]).stdout.strip():
        fail("src/, include/, symbol files or data_inc.us.txt have uncommitted changes")

    def batch_file(name, files):
        path = os.path.join(ROOT, ".scratch", f"names_window_{name}.txt")
        lines = [l for f in files for l in open(os.path.join(ROOT, f)) if l.strip() and not l.lstrip().startswith("#")]
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "w", newline="\n").write("".join(l if l.endswith("\n") else l + "\n" for l in lines))
        return path, lines

    batch, rows = batch_file("fields", a.fields)
    enums_batch, enum_rows = batch_file("enums", a.enums)
    numeric_batch, numeric_rows = batch_file("numeric", a.numeric)
    syms = [("global", *x) for s in a.globals for x in pairs(s)] + [("func", *x) for s in a.funcs for x in pairs(s)]

    touched, refused, ok_syms = set(), [], []
    values = {"enums": enums_batch if enum_rows else None, "numeric": numeric_batch if numeric_rows else None}
    if rows:
        margs = [x for m in a.macro_arg for x in ("--macro-arg", m)]
        r = run(["uv", "run", "tools/rename.py", "fields", batch, "--dry-run", *margs])
        touched |= {m.group(1) for l in r.stdout.splitlines() if (m := LOC.match(l))}
        refused += [l for l in r.stdout.splitlines() if l.startswith("REFUSE")]  # fields
        if r.returncode not in (0, 2):
            fail("fields dry-run", r.stdout + r.stderr)
    seen = set()
    for kind, seg, old, new in syms:
        if (seg, old) in seen:
            refused.append(f"REFUSE {kind} {seg} {old} {new}: proposed twice")
            continue
        seen.add((seg, old))
        im = ["--in-macros"] if old in a.in_macros else []
        r = run(["uv", "run", "tools/rename.py", kind, "--dry-run", seg, old, new, *im])
        if r.returncode:
            refused.append(f"REFUSE {kind} {seg} {old} {new}: {(r.stdout + r.stderr).strip().splitlines()[-1]}")
            continue
        touched |= {m.group(1) for l in r.stdout.splitlines() if (m := LOC.match(l))}
        ok_syms.append((kind, seg, old, new))
    dry_values = run_value_batches(values, None)
    touched |= {LOC.match(l).group(1) for locs, _ in dry_values.values() for l in locs}
    refused_enums, refused_numeric = (dry_values.get(n, ([], []))[1] for n in ("enums", "numeric"))
    for l in refused + refused_enums + refused_numeric:
        print(l)
    n_fields = len(rows) - sum(1 for l in refused if not l.startswith(("REFUSE global", "REFUSE func")))
    n_enums, n_numeric = len(enum_rows) - len(refused_enums), len(numeric_rows) - len(refused_numeric)
    n_refused = len(refused) + len(refused_enums) + len(refused_numeric)
    print(f"names_window: {n_fields} fields + {len(ok_syms)} symbols + {n_enums} enums + {n_numeric} numeric to apply, "
          f"{n_refused} refused")
    if a.dry_run:
        return 0
    srcs = sorted(t for t in touched if t.startswith("src/") and t.endswith(".c"))
    r = run([sys.executable, "tools/merge_drafts.py", "snapshot", *srcs])
    if r.returncode:
        fail("snapshot", r.stdout + r.stderr)
    # value batches first, numeric before enums: both apply to the text their dry runs saw (token and field
    # renames re-scan afterwards; the reverse would move the positions these batches name)
    run_value_batches(values, dry_values)
    if rows:
        r = run(["uv", "run", "tools/rename.py", "fields", batch, *margs])
        if r.returncode not in (0, 2):
            fail("fields", r.stdout + r.stderr)
    for kind, seg, old, new in ok_syms:
        r = run(["uv", "run", "tools/rename.py", kind, seg, old, new, "--no-gen",
                 *(["--in-macros"] if old in a.in_macros else [])])
        if r.returncode:
            fail(f"{kind} {seg} {old} {new}", r.stdout + r.stderr)

    if ok_syms:  # one prototype-header regeneration for the whole batch (rename.py --no-gen)
        r = run(["uv", "run", "tools/protos.py", "gen"])
        if r.returncode:
            fail("protos.py gen", r.stdout + r.stderr)
    for step, cmd in (("make split", dk_argv("make", "split")),):
        r = run(cmd)
        if r.returncode:
            fail(step, r.stdout + r.stderr)
    for dp, _, fs in os.walk(os.path.join(ROOT, "src")):
        for f in fs:
            if f.endswith(".c"):
                os.utime(os.path.join(dp, f))
    r = run(dk_argv("make"))
    if r.returncode or not r.stdout.rstrip().endswith("build/dk64.us.z64: OK"):
        fail("make (not matching)", r.stdout + r.stderr)
    r = run(dk_argv("make", "expected"))
    if r.returncode:
        fail("make expected", r.stdout + r.stderr)
    r = run([sys.executable, "tools/unit_check.py", "vanished"])
    if "vanished OK" not in r.stdout:
        fail("vanished", r.stdout + r.stderr)

    changed = run(["git", "status", "--porcelain"]).stdout.splitlines()
    paths = [l[3:] for l in changed]
    src = [x for x in paths if x.startswith("src/")]
    stage = [x for x in paths if x.startswith(("include/", "symbol_addrs", "data_inc.us.txt"))]
    cmd = script_argv("tools/merge_gate.sh", "--commit", a.message)
    for s in stage:
        cmd += ["--stage", s]
    r = run(cmd + ["-", "-", *src])
    m = re.search(r"COMMITTED (\w+)", r.stdout)
    if "GATE_OK" not in r.stdout or not m:
        fail("merge_gate", r.stdout + r.stderr)
    gate = m.group(1)
    if not a.no_carry:
        funcs = [s for s in src if re.search(r"^[A-Za-z_][^;=]*\)\s*\{?\s*$", open(os.path.join(ROOT, s)).read(), re.M)]
        # carry compiles REV's text, whose #includes still name the old assets/inc files: alias each renamed
        # data_inc row's generated file under its old name for the duration of the carry
        diff = run(["git", "diff", f"{gate}^", gate, "--", "data_inc.us.txt"]).stdout.splitlines()
        old = [l[1:].split() for l in diff if l.startswith("-") and not l.startswith("---")]
        new = [l[1:].split() for l in diff if l.startswith("+") and not l.startswith("+++")]
        aliases = []
        for o, n in zip(old, new):
            src_inc = os.path.join(ROOT, "assets", "inc", n[0], f"{n[1]}.inc.c")
            dst_inc = os.path.join(ROOT, "assets", "inc", o[0], f"{o[1]}.inc.c")
            if o[2] == n[2] and os.path.exists(src_inc) and not os.path.exists(dst_inc):
                open(dst_inc, "w", newline="\n").write(open(src_inc).read())
                aliases.append(dst_inc)
        try:
            failed = carry_files(funcs, gate, a.unit)
        finally:
            for p_ in aliases:
                os.unlink(p_)
        if failed:
            carry_failed(*failed, gate, a.unit, header_carve=any(s.startswith("include/") for s in stage))
        if any(s.startswith("include/") for s in stage):
            # functions whose body did not change but which reach a renamed header field: their automatic
            # rungs carry only with --header-carve (field renames keep every layout)
            cmd = ["uv", "run", "tools/quality.py", "carry", "--rev", f"{gate}^", "--unit", a.unit, "--header-carve"]
            r = run(cmd)
            if r.returncode:
                carry_failed(cmd, r, [], gate, a.unit)
            print(r.stdout.strip().splitlines()[-1] if r.stdout.strip() else "carry --header-carve: nothing")
    print(f"NAMES_WINDOW_OK gate={gate} renamed={n_fields + len(ok_syms) + n_enums + n_numeric} refused={n_refused}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
