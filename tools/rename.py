# /// script
# requires-python = ">=3.12"
# dependencies = ["libclang==18.1.1"]
# ///
"""AST-backed renames: the namer rules as code.

  uv run tools/rename.py func <seg> <old> <new>      function: \\b<old>\\b tokens (GLOBAL_ASM paths included),
                                                       PROTO_SKIP_<old>, D_<VRAM8>, the symbol-file line,
                                                       drafts/<seg>/<old>.c, then tools/protos.py gen
  uv run tools/rename.py global <seg> <old> <new>    data symbol: the same without drafts/
  uv run tools/rename.py field <path> <Struct> <field> <new>
                                                     one struct's field by AST: every non-libultra src TU
                                                       when <path> is under include/, else that file only
  uv run tools/rename.py fields <batch.txt>        many `field` renames in one pass over the TUs (lines
                                                       `<path> <Struct> <field> <new>`); refused lines print
                                                       `REFUSE ...` and are skipped (exit 2), the rest apply
  uv run tools/rename.py local <file.c> <FUNC> <old> <new>
                                                     a parameter or local of FUNC (works on private copies)
  uv run tools/rename.py fold <seg> <label> <parent-expr> [--per-ref] [--held SRC...]
                                                     a split label (D_80744474, D_8002F054) becomes an access
                                                       through its parent (gFramebuffers[1], jetpacPlayer.y):
                                                       every AST reference in the segment's src is replaced,
                                                       each touched file must pass `fdiff --reloc-ok` (else
                                                       it is left alone; --per-ref keeps the references
                                                       whose fold still matches), its now-unused extern is
                                                       dropped, and the symbol-file / undefined_syms line
                                                       goes once nothing (src, include, asm) names it.
                                                       Refuses when a reference sits in a checked-out file
                                                       (--held, default the last `# Round` of
                                                       .scratch/cleanup-brief.md) or inside a macro.
                                                       Exit 2 when some references stay.
  uv run tools/rename.py file <seg> <old> <new> [--no-gen]
                                                     a C file (TU) src/<seg>/<old>.c becomes <new>.c, <new> =
                                                       <old's hex offset>_<snake_case>: its splat subsegment
                                                       names (`c` and `.data`/`.rodata`/`.bss` entries only;
                                                       `asm`/`data`/... pieces keep theirs), every
                                                       `"proto/<seg>/<old>.h"` include (src and include/),
                                                       the GLOBAL_G_FILES token in Makefile, the
                                                       data_inc.us.txt file column and src/<seg>/<old>.c /
                                                       proto/<seg>/<old>.h paths in the docs (DOC_GLOBS:
                                                       AGENTS/README/ROADMAP/METHODOLOGY, skills, cleanup
                                                       queues, yaml comments), then git mv of the file and
                                                       of include/proto/<seg>/<old>.h (banner path and guard
                                                       rewritten: regenerating it is not a fixpoint) and
                                                       tools/protos.py gen. Refuses files with GLOBAL_ASM
                                                       pragmas (their asm paths need a re-split).
  uv run tools/rename.py files <batch.txt> [--no-gen]
                                                     many `file` renames at once (lines `<seg> <old> <new>`,
                                                       # comments); every line is validated before anything
                                                       is written. Afterwards: `tools/dk make split`, and
                                                       `quality.py carry --file-renames` for the ledger.
  uv run tools/rename.py enums <batch.txt>         enum value domains, lines `<target> <EnumName> <subjects> <scope>
                                                       <constants> [@file:line:col]...`: target include/<h>.h or
                                                       src/<seg>/<file>.c; subjects a comma list of
                                                       `field:<Record>.<field>`, `global:<name>`,
                                                       `local:<FUNC>.<name>`, `call:<func>` (clint.subject_key);
                                                       scope `*` (every src file; field:/local: subjects only)
                                                       or a comma list of src/...c[:FUNC] (a FUNC the file
                                                       does not define is refused); constants
                                                       `NAME=VALUE,...` (decimal or 0x). The integer literals
                                                       of switches on a subject (none tagged `// NUMERIC:`),
                                                       of `==`/`!=` against one and assigned to one, plus each
                                                       @position (an integer literal), become the constant of
                                                       their value; `enum <EnumName> {...};` (sorted by value)
                                                       goes above the record/global's doc comment in target,
                                                       else after its last #include. A literal spelled by a
                                                       macro prints `MACRO f:l:c`, a suffixed one `SUFFIX
                                                       f:l:c 2U`, a value without a constant `UNMAPPED f:l:c v`
                                                       (each stays). A line is refused (`REFUSE <line>:
                                                       <reason>`, skipped; exit 2) for a bad enum name
                                                       (CamelCase, check_name) or constant (UPPER_CASE with
                                                       `_`, a shared `_`-terminated prefix, no segment spelling
                                                       its own value or starting UNK), duplicate or out-of-range
                                                       values, a name already a word of any src/include file
                                                       or given twice in the batch, an existing enum with other
                                                       constants (an identical one is reused, not inserted), no
                                                       literal use, or a new clang error in an edited file.
  uv run tools/rename.py numeric <batch.txt>       `// NUMERIC: <reason>` appended to switch lines (lines
                                                       `<file>:<line> <reason words...>`): its labels are a
                                                       quantity, not magic. Refused (exit 2): no `switch (` on
                                                       the line, a comment already there, the line given twice.

func/global edit src/<seg>/ for an overlay, every non-libultra src/ file plus the top-level game headers
(include/*.h) for global and boot. AST renames also parse files with #ifdef NON_MATCHING a second time
with -DNON_MATCHING, so parked C is renamed too.
Every subcommand takes --dry-run (print `file:line:col old→new`, write nothing) and --root DIR (tests).
`field --dry-run` lists every reference even when some lie inside macro expansions: those print as
`MACRO <macro> file:line:col` after the others, and the command still exits 1 at the end.
Exit 1 with nothing written when <new> encodes an address/offset or is m2c-shaped, <new> already names a
symbol, macro or field in scope, a reference lies inside a macro expansion, or (func) <old> is declared
in include/PR, include/PRinternal or include/libultra (`header-prototyped: <header>`).

A symbol named in both symbol_addrs.us.txt and an overlay's symbol_addrs.<ovl>.us.txt at one address (a global
an overlay defines) is one symbol: `global|func <seg> <old> <new>` renames <old>'s line in the other file too
(and every reference in the global side's src), and a <new> already defined at that address in the other file
(a half-applied rename, or the global side named first) is its alias, not "in use". <new> at another address,
twice in the own file, or in another overlay's file is still refused.
Overlays share VRAM 0x80024000-0x805FB300, so there the address label `D_<VRAM8>` (the fallback, or <old>
itself) is renamed only in src/boot, src/global, include/*.h and the owning overlay's src: <seg>, or for
boot/global the overlays whose symbol file defines <old> or <new> at that address. Another overlay's
`D_<VRAM8>` is its own object.
"""
import argparse
import collections
import concurrent.futures
import glob
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import clint  # noqa: E402
import ledger  # noqa: E402
from clint import CursorKind  # noqa: E402
from shadow import posix, script_argv  # noqa: E402

ROOT = clint.ROOT
IDENT = re.compile(r"[A-Za-z_]\w*")
HEXRUN = re.compile(r"[0-9A-F]{3,}")
PREFIXED = re.compile(r"^(func|D|unk|sp|var|temp|arg)_?[0-9A-Fa-f]*[0-9]")
KEYWORDS = set("auto break case char const continue default do double else enum extern float for goto if int "
               "long register return short signed sizeof static struct switch typedef union unsigned void "
               "volatile while".split())
LIBULTRA_HEADERS = ("include/PR", "include/PRinternal", "include/libultra")


class Refuse(Exception):
    pass


def set_root(root):
    global ROOT
    ROOT = clint.ROOT = ledger.ROOT = os.path.abspath(root)
    ledger._syms.clear()
    ledger._maps.clear()


def rel(p):
    return posix(os.path.relpath(os.path.join(ROOT, p), ROOT))


def repo_glob(pattern):
    """Sorted ROOT-relative paths matching PATTERN (`**` recursive)."""
    return sorted(posix(p) for p in glob.glob(pattern, root_dir=ROOT, recursive=True))


def read(p):
    with open(os.path.join(ROOT, p), encoding="latin-1", newline="") as f:
        return f.read()


def write(p, text):
    with open(os.path.join(ROOT, p), "w", encoding="latin-1", newline="") as f:
        f.write(text)


def check_name(new):
    if not IDENT.fullmatch(new) or new in KEYWORDS:
        raise Refuse(f"not an identifier: {new}")
    if HEXRUN.search(new) or PREFIXED.match(new) or clint.M2C_NAME.match(new) or clint.UNK_FIELD.match(new) \
            or clint.D_REF.match(new):
        raise Refuse(f"address-shaped name: {new}")


def word(name):
    return re.compile(rf"\b{re.escape(name)}\b")


def first_hit(rx, paths):
    """'file:line' of the first match of RX in PATHS, or None."""
    for p in paths:
        for i, line in enumerate(read(p).split("\n"), 1):
            if rx.search(line):
                return f"{p}:{i}"
    return None


def edited_texts(edits):
    """{file: text} of [(file, line, col, old, new)] applied to the on-disk texts, each file bottom-up (col 0
    inserts NEW as a line before LINE); Refuse when OLD is not at its position."""
    edits = sorted(set(edits))
    out = {}
    for f in sorted({e[0] for e in edits}):
        lines = read(f).split("\n")
        for _, l, c, o, n in sorted((e for e in edits if e[0] == f), key=lambda e: (e[1], e[2]), reverse=True):
            if c == 0:
                lines.insert(l - 1, n)
                continue
            s = lines[l - 1]
            if s[c - 1:c - 1 + len(o)] != o:
                raise Refuse(f"{f}:{l}:{c}: expected {o}")
            lines[l - 1] = s[:c - 1] + n + s[c - 1 + len(o):]
        out[f] = "\n".join(lines)
    return out


def apply(edits, dry):
    """Print and (unless DRY) apply [(file, line, col, old, new)]; col 0 inserts NEW as a line before LINE.
    Every edit is checked against the text before anything is written."""
    edits = sorted(set(edits))
    for f, l, c, o, n in edits:
        print(f"{f}:{l}:{max(c, 1)} {o}→{n}")
    out = edited_texts(edits)
    if not dry:
        for f, text in out.items():
            write(f, text)
    return len(edits)


# ---- func / global: token renames ----

def scope_files(seg):
    if seg in ("boot", "global"):
        heads = repo_glob("include/*.h")
        return clint.src_files() + heads
    if not os.path.isdir(os.path.join(ROOT, "src", seg)):
        raise Refuse(f"unknown segment: {seg}")
    return repo_glob(f"src/{seg}/**/*.c")


def define_lines(text):
    """[(line number, logical #define text)] with backslash continuations joined."""
    out, lines, i = [], text.split("\n"), 0
    while i < len(lines):
        start, s = i + 1, lines[i]
        while s.endswith("\\") and i + 1 < len(lines):
            i += 1
            s = s[:-1] + lines[i]
        if re.match(r"\s*#\s*define\b", s):
            out.append((start, s))
        i += 1
    return out


def symbol_edits(seg, old, new, vram, func):
    """Token renames of OLD in the segment's symbol file, or the new line when OLD has none."""
    sf = rel(ledger.symfile(seg))
    if not os.path.exists(os.path.join(ROOT, sf)):
        raise Refuse(f"no symbol file: {sf}")
    lines = read(sf).split("\n")
    rx, edits, has = word(old), [], False
    for i, line in enumerate(lines, 1):
        has |= bool(re.match(rf"\s*{re.escape(old)}\s*=", line))
        edits += [(sf, i, m.start() + 1, old, new) for m in rx.finditer(line)]
    if has:
        return edits
    if vram is None:
        raise Refuse(f"no vram for {old}")
    lower = first = 0
    for i, line in enumerate(lines, 1):
        m = re.match(r"\s*\w+\s*=\s*0x([0-9A-Fa-f]+)\s*;", line)
        if m:
            first = first or i
            lower = i if int(m.group(1), 16) < vram else lower
    at = lower + 1 if lower else first or len(lines) + (lines[-1] != "")
    text = f"{new} = 0x{vram:08X};" + (" // type:func" if func else "")
    return edits + [(sf, at, 0, "", text)]


def data_inc_edits(seg, old, new):
    """Renames of OLD's `data_inc.us.txt` manifest rows (ROM-extracted initialisers: the C includes
    `<seg>/<name>.inc.c`, which `tools/data_inc.py gen` writes from the row's name)."""
    mf = "data_inc.us.txt"
    if not os.path.exists(os.path.join(ROOT, mf)):
        return []
    segs = {"boot", "global"} if seg in ("boot", "global") else {seg}
    edits = []
    for i, line in enumerate(read(mf).split("\n"), 1):
        f = line.split()
        if len(f) >= 6 and not line.lstrip().startswith("#") and f[0] in segs and f[1] == old:
            edits.append((mf, i, line.index(old, len(f[0])) + 1, old, new))
    return edits


SYMDEF = re.compile(r"\s*(\w+)\s*=\s*0x([0-9A-Fa-f]+)\s*;")


def symbol_defs(name):
    """{symbol file: [(line, vram)]} of the `NAME = 0x...;` definitions in every symbol file."""
    out = {}
    for sf in repo_glob("symbol_addrs*.txt"):
        for i, line in enumerate(read(sf).split("\n"), 1):
            m = SYMDEF.match(line)
            if m and m.group(1) == name:
                out.setdefault(sf, []).append((i, int(m.group(2), 16)))
    return out


def alias_symfiles(seg):
    """Symbol files that can name the same symbol as SEG's own: the global one for an overlay (a global
    variable an overlay defines, or the reverse), every overlay's for boot/global. Two overlays share
    VRAM, so one overlay's file never aliases another's."""
    own = rel(ledger.symfile(seg))
    cand = repo_glob("symbol_addrs.*.us.txt") if seg in ("boot", "global") else ["symbol_addrs.us.txt"]
    return [f for f in cand if f != own and os.path.exists(os.path.join(ROOT, f))]


OVERLAY_VRAM = range(0x80024000, 0x805FB300)  # shared by every overlay: one address, one object per overlay


def src_seg(path):
    """The segment directory of a src/<seg>/ PATH, or None (include/ headers)."""
    parts = path.split("/")
    return parts[1] if parts[0] == "src" and len(parts) > 2 else None


def label_segs(seg, names, vram):
    """src_seg values whose files may spell VRAM's symbol `D_<VRAM>`, or None for every file (an address
    outside overlay VRAM is unique). In overlay VRAM another overlay's `D_<VRAM>` is its own object: only
    boot/global, include/ and the owning overlay(s): SEG itself, or for boot/global the overlays whose
    symbol file defines one of NAMES at VRAM."""
    if vram is None or vram not in OVERLAY_VRAM:
        return None
    if seg not in ("boot", "global"):
        return {None, "boot", "global", seg}
    files = alias_symfiles(seg)
    return {None, "boot", "global"} | {re.fullmatch(r"symbol_addrs\.(\w+)\.us\.txt", sf).group(1)
                                       for n in names for sf, defs in symbol_defs(n).items()
                                       if sf in files and any(v == vram for _, v in defs)}


def alias_state(seg, old, new, vram):
    """(alias rename edits, in-use refusal or None, same) for one symbol present in more than one segment's
    symbol file. The same symbol is OLD at VRAM in an alias file (renamed there too: one run renames every
    line) and/or NEW at VRAM in an alias file (`same`: the other side was already renamed, so NEW is not
    "in use", in the symbol files or in src). NEW at another address, twice in the own file, or in a
    non-alias file stays a collision."""
    own, aliases = rel(ledger.symfile(seg)), alias_symfiles(seg)
    new_defs = symbol_defs(new)
    for sf, defs in new_defs.items():
        if vram is None or sf == own or sf not in aliases or any(v != vram for _, v in defs):
            return [], f"in use: {new} at {sf}:{defs[0][0]}", False
    edits = []
    for sf, defs in (symbol_defs(old) if vram is not None else {}).items():
        if sf in aliases and sf not in new_defs:
            edits += [(sf, i, SYMDEF.match(read(sf).split("\n")[i - 1]).start(1) + 1, old, new)
                      for i, v in defs if v == vram]
    return edits, None, bool(new_defs)


def symbol_mentions(name, paths):
    """'file:line' of the first line of PATHS naming NAME other than as a `NAME = 0x...;` definition."""
    rx = word(name)
    for p in paths:
        for i, line in enumerate(read(p).split("\n"), 1):
            m = SYMDEF.match(line)
            if rx.search(line) and not (m and m.group(1) == name):
                return f"{p}:{i}"
    return None


def cmd_symbol(a, func):
    old, new, seg = a.old, a.new, a.seg
    check_name(new)
    m = re.fullmatch(r"D_([0-9A-F]{8})", old)
    vram = int(m.group(1), 16) if m else ledger.vram_of(seg, old)
    alias_edits, in_use, same = alias_state(seg, old, new, vram)
    if in_use:
        raise Refuse(in_use)
    aliased = same or bool(alias_edits)
    files = scope_files(seg)
    if aliased and seg not in ("boot", "global"):  # the global-VRAM side's references are in every segment's src
        files = sorted(set(files) | set(scope_files("global")))
    rx = word(old)
    heads = [p for d in LIBULTRA_HEADERS for p in repo_glob(f"{d}/**/*.h")]
    if func and (hit := first_hit(rx, heads)):
        raise Refuse(f"header-prototyped: {hit.split(':')[0]}")
    if seg in ("boot", "global") or aliased:
        ultra = repo_glob("src/**/libultra/**/*.c")
        if hit := first_hit(rx, ultra):
            raise Refuse(f"referenced in libultra: {hit}")
    # NEW already defined at VRAM in the alias file (`same`) names this symbol: its uses in src/include are not
    # collisions; any other mention of NEW (a different symbol, a comment in a symbol file) still is
    where = [] if same else files + repo_glob("include/**/*.h")
    if hit := first_hit(word(new), where) or symbol_mentions(new, repo_glob("symbol_addrs*.txt")):
        raise Refuse(f"in use: {new} at {hit}")
    addr = None if vram is None else f"D_{vram:08X}"
    segs = label_segs(seg, (old, new), vram)
    # (pattern, replacement, is the address label: only in SEGS' files); OLD may be the label itself
    pats = [(rx, new, old == addr), (word(f"PROTO_SKIP_{old}"), f"PROTO_SKIP_{new}", old == addr)]
    if addr and addr != old:
        pats.append((word(addr), new, True))
    edits, macro = [], []
    for f in files:
        fp = [(p, n) for p, n, label in pats if not label or segs is None or src_seg(f) in segs]
        if not fp:
            continue
        text = read(f)
        for ln, d in define_lines(text):
            if any(p.search(d) for p, n in fp if not n.startswith("PROTO_SKIP_")):  # skip defines are fine
                macro.append(f"{f}:{ln}")
        for i, line in enumerate(text.split("\n"), 1):
            for p, n in fp:
                edits += [(f, i, mm.start() + 1, mm.group(0), n) for mm in p.finditer(line)]
    if macro and not a.in_macros:
        raise Refuse("reference inside a macro: " + " ".join(macro)
                     + " (a global named in a #define body is one symbol: inspect the macro, then pass --in-macros)")
    if not edits and not aliased:
        raise Refuse(f"not found: {old}")
    edits += alias_edits
    edits += symbol_edits(seg, old, new, vram, func)
    inc = data_inc_edits(seg, old, new)
    edits += inc
    apply(edits, a.dry_run)
    if inc and not a.dry_run:
        r = subprocess.run([sys.executable, "tools/data_inc.py", "gen"], cwd=ROOT)
        if r.returncode:
            print(f"rename: tools/data_inc.py gen failed (exit {r.returncode})", file=sys.stderr)
            return 1
    draft = f"drafts/{seg}/{old}.c"
    if func and os.path.exists(os.path.join(ROOT, draft)):
        dst = f"drafts/{seg}/{new}.c"
        print(f"MV {draft} {dst}")
        if not a.dry_run and subprocess.run(["git", "mv", draft, dst], cwd=ROOT, capture_output=True).returncode:
            os.replace(os.path.join(ROOT, draft), os.path.join(ROOT, dst))
    if not a.dry_run and not a.no_gen and os.path.exists(os.path.join(ROOT, "tools", "protos.py")):
        r = subprocess.run(["uv", "run", "tools/protos.py", "gen"], cwd=ROOT)
        if r.returncode:
            print(f"rename: tools/protos.py gen failed (exit {r.returncode})", file=sys.stderr)
            return 1
    return 0


# ---- field / local: AST renames ----

def key(c):
    f = c.location.file
    return None if f is None else (os.path.realpath(os.path.join(ROOT, f.name)), c.location.line, c.location.column)


def site(c, old, lines_of):
    """(file, line, col) of cursor C, and whether OLD is spelled there (False: inside a macro expansion)."""
    loc = c.location
    f = rel(loc.file.name)
    line = lines_of(f)[loc.line - 1]
    m = IDENT.match(line, loc.column - 1)
    return (f, loc.line, loc.column), bool(m and m.group(0) == old)


def line_cache():
    cache = {}

    def get(f):
        if f not in cache:
            cache[f] = read(f).split("\n")
        return cache[f]
    return get


def modes(f):
    return ([], ["-DNON_MATCHING"]) if "NON_MATCHING" in read(f) else ([],)


def macro_names(tu):
    return {c.spelling for c in tu.cursor.get_children() if c.kind == CursorKind.MACRO_DEFINITION}


def scan_members(job):
    """Member references to the FIELD_DECL at KEY in one TU: ([(file, line, col)], [(file, line, col,
    macro name)] for references inside a macro expansion)."""
    root, f, k, old = job
    set_root(root)
    lines_of, hits, macro = line_cache(), set(), set()
    for extra in modes(f):
        tu = clint.parse(f, extra)
        for top in tu.cursor.get_children():
            if not clint.same_file(top, f):
                continue
            for c in clint.walk(top):
                if c.kind in (CursorKind.MEMBER_REF_EXPR, CursorKind.MEMBER_REF):
                    r = c.referenced
                    if r is not None and r.kind == CursorKind.FIELD_DECL and key(r) == k:
                        s, ok = site(c, old, lines_of)
                        if ok:
                            hits.add(s)
                        else:  # the expansion site spells the macro's name
                            m = IDENT.match(lines_of(s[0])[s[1] - 1], s[2] - 1)
                            macro.add((*s, m.group(0) if m else "?"))
    return sorted(hits), sorted(macro)


def record_fields(rec):
    for ch in rec.get_children():
        if ch.kind == CursorKind.FIELD_DECL:
            yield ch
        elif ch.kind in (CursorKind.STRUCT_DECL, CursorKind.UNION_DECL) and ch.is_anonymous():
            yield from record_fields(ch)


def find_record(tu, path, name):
    for c in clint.walk(tu.cursor):
        rec = None
        if c.kind in (CursorKind.STRUCT_DECL, CursorKind.UNION_DECL) and c.spelling == name and c.is_definition():
            rec = c
        elif c.kind == CursorKind.TYPEDEF_DECL and c.spelling == name:
            d = c.underlying_typedef_type.get_canonical().get_declaration()
            rec = d.get_definition() if d.kind in (CursorKind.STRUCT_DECL, CursorKind.UNION_DECL) else None
        if rec is not None and clint.same_file(rec, path):
            return rec
    return None


def cmd_field(a):
    path, old, new = rel(a.path), a.field, a.new
    check_name(new)
    header = path.startswith("include/")
    if header:
        virt = "/rename-virtual/field.c"
        inc = posix(os.path.relpath(path, "include"))
        tu = clint.parse(virt, unsaved=[(virt, f'#include "common.h"\n#include "{inc}"\n')])
    else:
        tu = clint.parse(path)
    rec = find_record(tu, path, a.struct)
    if rec is None:
        raise Refuse(f"{a.struct} is not defined in {path}")
    fields = list(record_fields(rec))
    target = next((f for f in fields if f.spelling == old), None)
    if target is None:
        raise Refuse(f"no field {a.struct}.{old}")
    if any(f.spelling == new for f in fields):
        raise Refuse(f"in use: field {a.struct}.{new}")
    if new in macro_names(tu):
        raise Refuse(f"in use: macro {new}")
    lines_of = line_cache()
    s, ok = site(target, old, lines_of)
    if not ok:
        raise Refuse(f"reference inside a macro: {s[0]}:{s[1]}:{s[2]}")
    files = clint.src_files() if header else [path]
    jobs = [(ROOT, f, key(target), old) for f in files]
    if a.j > 1 and len(jobs) > 1:
        with concurrent.futures.ProcessPoolExecutor(a.j) as ex:
            res = list(ex.map(scan_members, jobs))
    else:
        res = [scan_members(j) for j in jobs]
    set_root(ROOT)
    macro = sorted({m for _, ms in res for m in ms})
    edits = [(*s, old, new)] + [(f, l, c, old, new) for hs, _ in res for f, l, c in hs]
    if macro:
        if a.dry_run:  # list every reference, then refuse: a real rename cannot edit macro bodies
            apply(edits, True)
            for f, l, c, name in macro:
                print(f"MACRO {name} {f}:{l}:{c}")
        raise Refuse("reference inside a macro: " + " ".join(f"{f}:{l}:{c}" for f, l, c, _ in macro))
    apply(edits, a.dry_run)
    return 0


def scan_members_multi(job):
    """scan_members for several fields at once: ({key: [(file, line, col)]}, {key: [(file, line, col, macro)]})."""
    root, f, targets = job
    set_root(root)
    lines_of = line_cache()
    hits, macro = collections.defaultdict(set), collections.defaultdict(set)
    for extra in modes(f):
        tu = clint.parse(f, extra)
        for top in tu.cursor.get_children():
            if not clint.same_file(top, f):
                continue
            for c in clint.walk(top):
                if c.kind in (CursorKind.MEMBER_REF_EXPR, CursorKind.MEMBER_REF):
                    r = c.referenced
                    if r is None or r.kind != CursorKind.FIELD_DECL or (k := key(r)) not in targets:
                        continue
                    s, ok = site(c, targets[k], lines_of)
                    if ok:
                        hits[k].add(s)
                    else:
                        m = IDENT.match(lines_of(s[0])[s[1] - 1], s[2] - 1)
                        macro[k].add((*s, m.group(0) if m else "?"))
    return {k: sorted(v) for k, v in hits.items()}, {k: sorted(v) for k, v in macro.items()}


def cmd_fields(a):
    """Many `field` renames in one pass over the TUs: BATCH lines `<path> <Struct> <field> <new>` (# comments).
    Each line is checked as `field` checks it; a refused line (bad name, name in use, reference inside a
    macro) prints `REFUSE <line>: <reason>` and is skipped, the others are applied together. Exit 2 when any
    line was refused, else 0."""
    rows = [l.split() for l in read(rel(a.batch)).split("\n") if l.strip() and not l.lstrip().startswith("#")]
    refused, targets, tus = [], {}, {}
    lines_of = line_cache()
    news = collections.Counter((r[0], r[1], r[3]) for r in rows if len(r) == 4)
    for row in rows:
        try:
            if len(row) != 4:
                raise Refuse("expected <path> <Struct> <field> <new>")
            path, struct, old, new = rel(row[0]), *row[1:]
            check_name(new)
            if news[row[0], struct, new] > 1:
                raise Refuse(f"{new} given twice for {struct}")
            if path not in tus:
                if path.startswith("include/"):
                    virt = "/rename-virtual/field.c"
                    tus[path] = clint.parse(virt, unsaved=[(virt, f'#include "common.h"\n#include "{posix(os.path.relpath(path, "include"))}"\n')])
                else:
                    tus[path] = clint.parse(path)
            rec = find_record(tus[path], path, struct)
            if rec is None:
                raise Refuse(f"{struct} is not defined in {path}")
            fields = list(record_fields(rec))
            target = next((f for f in fields if f.spelling == old), None)
            if target is None:
                raise Refuse(f"no field {struct}.{old}")
            if any(f.spelling == new for f in fields):
                raise Refuse(f"in use: field {struct}.{new}")
            if new in macro_names(tus[path]):
                raise Refuse(f"in use: macro {new}")
            s, ok = site(target, old, lines_of)
            if not ok:
                raise Refuse(f"reference inside a macro: {s[0]}:{s[1]}:{s[2]}")
            targets[key(target)] = (row, path, old, new, s)
        except Refuse as e:
            refused.append((row, str(e)))
    header = any(p.startswith("include/") for _, p, *_ in targets.values())
    files = clint.src_files() if header else sorted({p for _, p, *_ in targets.values()})
    olds = {k: v[2] for k, v in targets.items()}
    jobs = [(ROOT, f, olds) for f in files]
    if a.j > 1 and len(jobs) > 1:
        with concurrent.futures.ProcessPoolExecutor(a.j) as ex:
            res = list(ex.map(scan_members_multi, jobs))
    else:
        res = [scan_members_multi(j) for j in jobs]
    set_root(ROOT)
    edits = []
    given = {}
    for spec in a.macro_arg:
        f, l, c = spec.rsplit(":", 2)
        given.setdefault((rel(f), int(l)), []).append(int(c))
    for k, (row, _, old, new, s) in targets.items():
        macro = sorted({m for _, ms in res for m in ms.get(k, ())})
        extra, missing = [], []
        for f, l, c, n in macro:
            cols = [col for col in given.get((f, l), ()) if IDENT.match(lines_of(f)[l - 1], col - 1)
                    and IDENT.match(lines_of(f)[l - 1], col - 1).group(0) == old]
            if cols:
                extra += [(f, l, col, old, new) for col in cols]
            else:
                missing.append((f, l, c, n))
        if missing:
            refused.append((row, "reference inside a macro: " + " ".join(f"{f}:{l}:{c} {n}" for f, l, c, n in missing)
                            + " (an argument spelled at the call site: inspect it, then pass --macro-arg FILE:LINE:COL)"))
            continue
        edits += [(*s, old, new)] + [(f, l, c, old, new) for hs, _ in res for f, l, c in hs.get(k, ())] + extra
    apply(edits, a.dry_run)
    for row, why in refused:
        print(f"REFUSE {' '.join(row)}: {why}")
    print(f"fields: {len(rows) - len(refused)} renamed{' (dry run)' if a.dry_run else ''}, {len(refused)} refused")
    return 2 if refused else 0


def cmd_local(a):
    path, old, new = rel(a.file), a.old, a.new
    check_name(new)
    lines_of, edits, macro, found = line_cache(), set(), set(), False
    for extra in modes(path):
        tu = clint.parse(path, extra)
        fn = next((c for n, _, d, _, _, _, c in clint.functions(tu, path) if n == a.func and d), None)
        if fn is None:
            continue
        decls = [c for c in clint.walk(fn) if c.kind in (CursorKind.PARM_DECL, CursorKind.VAR_DECL)]
        mine = {key(c) for c in decls}
        targets = {key(c) for c in decls if c.spelling == old}
        if not targets:
            continue
        found = True
        taken = {c.spelling for c in decls if c.spelling != old} | macro_names(tu) | {a.func}
        for c in clint.walk(fn):
            r = c.referenced if c.kind in (CursorKind.DECL_REF_EXPR, CursorKind.TYPE_REF) else None
            if r is not None and key(r) not in mine:
                taken.add(r.spelling)
        if new in taken:
            raise Refuse(f"in use in {a.func}: {new}")
        body = next(c for c in fn.get_children() if c.kind == CursorKind.COMPOUND_STMT)
        start = (body.extent.start.line, body.extent.start.column)
        for t in fn.get_tokens():  # parameter list and K&R declarations
            if (t.location.line, t.location.column) >= start:
                break
            if t.kind.name == "IDENTIFIER" and t.spelling == old:
                edits.add((path, t.location.line, t.location.column))
        for c in clint.walk(body):
            if (c.kind == CursorKind.VAR_DECL and key(c) in targets) or \
                    (c.kind == CursorKind.DECL_REF_EXPR and c.referenced is not None and key(c.referenced) in targets):
                s, ok = site(c, old, lines_of)
                (edits if ok else macro).add(s)
    if not found:
        raise Refuse(f"no parameter or local {old} in {a.func}")
    if macro:
        raise Refuse("reference inside a macro: " + " ".join(f"{f}:{l}:{c}" for f, l, c in sorted(macro)))
    apply([(*s, old, new) for s in edits], a.dry_run)
    return 0

# ---- enums / numeric: value domains ----

ENUM_NAME = re.compile(r"[A-Z][A-Za-z0-9]*")
CONST_NAME = re.compile(r"[A-Z][A-Z0-9_]*")
CONST_HEX_SEG = re.compile(r"0?X([0-9A-F]+)")
CONST_VALUE = re.compile(r"0[xX][0-9A-Fa-f]+|[0-9]+")
SUBJECT = re.compile(r"(?:field|local):\w+\.\w+|(?:global|call):\w+")
SCOPE_ITEM = re.compile(r"(src/[^:\s]+\.c)(?::(\w+))?")
POSITION = re.compile(r"@(.+):(\d+):(\d+)")
SUFFIXED = re.compile(r"(?:0[xX][0-9A-Fa-f]+|[0-9]+)[uUlL]+")
WORD = re.compile(r"\w+")
COMMENT_LINE = ("//", "/*", "*")


def check_enum_names(name, consts):
    """Refuse an enum name or constants breaking the naming rules. Constants are not `check_name`d: its
    hex-run rule would refuse upper-case words such as FADE."""
    if not ENUM_NAME.fullmatch(name):
        raise Refuse(f"enum name not CamelCase: {name}")
    check_name(name)
    for c, v in consts:
        if not CONST_NAME.fullmatch(c) or "_" not in c:
            raise Refuse(f"constant not UPPER_CASE with `_`: {c}")
        for part in c.split("_"):
            m = CONST_HEX_SEG.fullmatch(part)
            if (part.isdigit() and int(part) == v) or (m and int(m.group(1), 16) == v):
                raise Refuse(f"constant spells its value: {c} = {v}")
            if part.startswith("UNK"):
                raise Refuse(f"unk constant: {c}")
    if "_" not in os.path.commonprefix([c for c, _ in consts]):
        raise Refuse("constants share no `_`-terminated prefix: " + ",".join(c for c, _ in consts))


def parse_consts(spec):
    out = []
    for item in spec.split(","):
        n, eq, v = item.partition("=")
        if not eq or not CONST_VALUE.fullmatch(v):
            raise Refuse(f"constant not NAME=VALUE (decimal or 0x hex): {item}")
        out.append((n, int(v, 16) if v[:2] in ("0x", "0X") else int(v, 10)))
    vals = [v for _, v in out]
    if len(set(vals)) != len(vals) or len({n for n, _ in out}) != len(out):
        raise Refuse("constant names and values must be unique")
    if any(not 0 <= v <= 0x7FFFFFFF for v in vals):
        raise Refuse("constant value outside 0..0x7FFFFFFF")
    return out


def corpus_words():
    """Every \\w+ word of the src/ and include/ files (a name in use anywhere)."""
    words = set()
    for p in repo_glob("src/**/*.[ch]") + repo_glob("include/**/*.h"):
        words.update(WORD.findall(read(p)))
    return words


def target_tu(path):
    """TU of an include/ header (through a virtual file including common.h, as `field`) or a src file."""
    if path.startswith("include/"):
        virt = "/rename-virtual/enum.c"
        return clint.parse(virt, unsaved=[(virt, f'#include "common.h"\n#include "{posix(os.path.relpath(path, "include"))}"\n')])
    return clint.parse(path)


def scan_enum_uses(job):
    """([(line, col)] of the integer literals SUBJECTS are switched on (switches without `// NUMERIC:`),
    compared with (`==`/`!=`) or assigned in FILE's own function definitions (FUNCS: only those, None: all,
    () none), [(line, col)] of POSITIONS that start an INTEGER_LITERAL in FILE, the sorted names in FUNCS that
    FILE does not define). Both NON_MATCHING modes."""
    root, f, subjects, funcs, positions = job
    set_root(root)
    lines = read(f).split("\n")
    hits, found, defined = set(), set(), set()
    for extra in modes(f):
        tu = clint.parse(f, extra)
        for top in tu.cursor.get_children():
            if not clint.same_file(top, f):
                continue
            if positions:
                found |= {(c.location.line, c.location.column) for c in clint.walk(top)
                          if c.kind == CursorKind.INTEGER_LITERAL and (c.location.line, c.location.column) in positions}
            if top.kind != CursorKind.FUNCTION_DECL or not top.is_definition():
                continue
            defined.add(top.spelling)
            if funcs is not None and top.spelling not in funcs:
                continue
            fn = top.spelling
            for c in clint.walk(top):
                lits = []
                if c.kind == CursorKind.SWITCH_STMT:
                    if clint.NUMERIC_TAG not in lines[c.location.line - 1] and \
                            clint.subject_key(next(c.get_children()), fn) in subjects:
                        lits = [next(x.get_children()) for x in clint.switch_cases(c)]
                elif c.kind == CursorKind.BINARY_OPERATOR:
                    ch, op = list(c.get_children()), clint.binop(c)
                    if len(ch) == 2 and op in ("==", "!="):
                        lits = [o for s, o in ((ch[0], ch[1]), (ch[1], ch[0])) if clint.subject_key(s, fn) in subjects]
                    elif len(ch) == 2 and op == "=" and clint.subject_key(ch[0], fn) in subjects:
                        lits = [ch[1]]
                for lit in map(clint.strip, lits):
                    if lit.kind == CursorKind.INTEGER_LITERAL and clint.same_file(lit, f):
                        hits.add((lit.location.line, lit.location.column))
    return sorted(hits), sorted(found), sorted(set(funcs or ()) - defined)


def enum_anchor(tu, target, subjects, lines):
    """Insertion edit for the enum block: above the doc comment of the record (its typedef) of the first listed
    field: subject in TARGET, else of the global a subject names, else after the last #include (or the include
    guard's #define, else line 1). SUBJECTS in batch order: a set's order varies with the hash seed, so the dry
    run and the apply (separate processes) could pick different records."""
    start = None
    for s in subjects:
        kind, _, rest = s.partition(":")
        if kind == "field" and (rec := find_record(tu, target, rest.split(".")[0])) is not None:
            start = rec.extent.start
            for td in tu.cursor.get_children():
                if td.kind == CursorKind.TYPEDEF_DECL and clint.same_file(td, target) and \
                        td.extent.start.offset <= start.offset <= td.extent.end.offset:
                    start = td.extent.start
            break
    if start is None:
        names = {s.partition(":")[2] for s in subjects if s.startswith("global:")}
        start = next((c.extent.start for c in tu.cursor.get_children() if c.kind == CursorKind.VAR_DECL
                      and c.spelling in names and clint.same_file(c, target)), None)
    if start is not None:
        at = start.line
        while at > 1 and lines[at - 2].strip().startswith(COMMENT_LINE):
            at -= 1
        return at, False
    inc = [i for i, l in enumerate(lines, 1) if l.startswith("#include")]
    if inc:
        return inc[-1] + 1, True
    for i in range(len(lines) - 1):
        m = re.match(r"#ifndef\s+(\w+)", lines[i])
        if m and re.match(rf"#define\s+{m.group(1)}\b", lines[i + 1]):
            return i + 3, True
    return 1, False


def error_spellings(tu, ordered=False):
    """Spellings of TU's error/fatal diagnostics, copied out while TU (the owner of the diagnostics) is
    alive: a set, or in diagnostic order with ORDERED."""
    out = [d.spelling for d in tu.diagnostics if d.severity >= clint.ci.Diagnostic.Error]
    return out if ordered else set(out)


def enum_line(a, row, st):
    """Edits of one `enums` batch line; prints its MACRO/SUFFIX/UNMAPPED notes, raises Refuse."""
    toks = row.split()
    fixed, pos = toks[:5], toks[5:]
    if len(fixed) != 5 or any(t.startswith("@") for t in fixed) or not all(POSITION.fullmatch(t) for t in pos):
        raise Refuse("expected <target> <EnumName> <subjects> <scope> <constants> [@file:line:col]...")
    target, name, subj, scope, cspec = fixed
    target = rel(target)
    if not (target.startswith("include/") and target.endswith(".h") or SCOPE_ITEM.fullmatch(target)) \
            or not os.path.exists(os.path.join(ROOT, target)):
        raise Refuse(f"target is not an existing include/*.h or src/*.c: {target}")
    consts = parse_consts(cspec)
    check_enum_names(name, consts)
    names = [name] + [c for c, _ in consts]
    if dup := [n for n in names if n in st["seen"]]:
        raise Refuse(f"{dup[0]} given twice in the batch")
    st["seen"].update(names)
    subjects = set(subj.split(","))
    if bad := [s for s in subjects if not SUBJECT.fullmatch(s)]:
        raise Refuse(f"subject not field:/local:<Rec|FUNC>.<name> or global:/call:<name>: {bad[0]}")
    if target not in st["tus"]:
        st["tus"][target] = target_tu(target)
    tu = st["tus"][target]
    text = read(target)
    reuse = bool(re.search(rf"\benum\s+{name}\s*\{{", text))
    if reuse:
        decl = next((c for c in clint.walk(tu.cursor) if c.kind == CursorKind.ENUM_DECL and c.spelling == name
                     and c.is_definition() and clint.same_file(c, target)), None)
        have = {(c.spelling, c.enum_value) for c in decl.get_children()} if decl is not None else None
        if have != set(consts):
            raise Refuse("enum exists with other constants (extend it by hand through the gate)")
    else:
        if st["words"] is None:
            st["words"] = corpus_words()
        if used := [n for n in names if n in st["words"]]:
            files = repo_glob("src/**/*.[ch]") + repo_glob("include/**/*.h")
            raise Refuse(f"in use: {used[0]} ({first_hit(word(used[0]), files)})")
    # scope
    if scope == "*":
        if any(not s.startswith(("field:", "local:")) for s in subjects):
            raise Refuse("scope `*` needs field: or local: subjects only")
        terms = [word(s.rsplit(".", 1)[-1] if s.startswith("field:") else s.split(":")[1].split(".")[0])
                 for s in subjects]
        jobs = {f: None for f in clint.src_files() if any(t.search(read(f)) for t in terms)}
    else:
        jobs = {}
        for item in scope.split(","):
            m = SCOPE_ITEM.fullmatch(item)
            if not m or not os.path.exists(os.path.join(ROOT, m.group(1))):
                raise Refuse(f"scope item not an existing src/...c[:FUNC]: {item}")
            f = rel(m.group(1))
            if m.group(2) is None:
                jobs[f] = None
            elif f not in jobs or jobs[f] is not None:
                jobs.setdefault(f, set()).add(m.group(2))
    wanted = collections.defaultdict(set)
    for t in pos:
        f, l, c = POSITION.fullmatch(t).groups()
        wanted[rel(f)].add((int(l), int(c)))
    work = [(ROOT, f, subjects, jobs.get(f, ()), wanted.get(f, set())) for f in sorted(set(jobs) | set(wanted))]
    if a.j > 1 and len(work) > 1:
        with concurrent.futures.ProcessPoolExecutor(min(a.j, len(work))) as ex:
            res = list(ex.map(scan_enum_uses, work))
    else:
        res = [scan_enum_uses(w) for w in work]
    set_root(ROOT)
    sites = set()
    for (_, f, *_), (hits, found, undefined) in zip(work, res):
        if undefined:
            raise Refuse(f"scope function {undefined[0]} not defined in {f}")
        if missing := sorted(wanted.get(f, set()) - set(found)):
            raise Refuse(f"@{f}:{missing[0][0]}:{missing[0][1]} does not start an integer literal")
        sites |= {(f, l, c) for l, c in [*hits, *found]}
    by_value = {v: n for n, v in consts}
    lines_of, edits = st["lines_of"], []
    for f, l, c in sorted(sites):
        m = WORD.match(lines_of(f)[l - 1], c - 1)
        if not m or not m.group(0)[0].isdigit():
            print(f"MACRO {f}:{l}:{c}")
            continue
        s = m.group(0)
        v = clint.int_spelling_value(s)
        if v is None:
            if SUFFIXED.fullmatch(s):
                print(f"SUFFIX {f}:{l}:{c} {s}")
            continue
        if v not in by_value:
            print(f"UNMAPPED {f}:{l}:{c} {v}")
            continue
        if (f, l, c) in st["claimed"]:
            raise Refuse(f"{f}:{l}:{c} already converted by an earlier line")
        edits.append((f, l, c, s, by_value[v]))
    if not edits:
        raise Refuse("no literal uses")
    if not reuse:
        block = f"enum {name} {{\n" + ",\n".join(f"    {n} = {v}" for n, v in sorted(consts, key=lambda x: x[1])) + "\n};"
        at, after = enum_anchor(tu, target, list(dict.fromkeys(subj.split(","))), text.split("\n"))
        edits.append((target, at, 0, "", "\n" + block if after else block + "\n"))
    # validation: every edited src file parses without a new error (a header target through its users)
    texts = edited_texts(st["accepted"] + edits)
    unsaved = list(texts.items())
    for f in sorted({e[0] for e in edits if e[0].startswith("src/")}):
        for extra in modes(f):
            k = (f, tuple(extra))
            if k not in st["base_errors"]:
                st["base_errors"][k] = error_spellings(clint.parse(f, extra))
            # a clang Diagnostic points into its TranslationUnit: read the text while the TU is alive
            # (iterating `clint.parse(...).diagnostics` of a temporary TU read freed memory)
            new = [s for s in error_spellings(clint.parse(f, extra, unsaved=unsaved), ordered=True)
                   if s not in st["base_errors"][k]]
            if new:
                raise Refuse(f"{f}: {new[0]}")
    st["claimed"] |= {(f, l, c) for f, l, c, *_ in edits}
    return edits


def cmd_enums(a):
    """Enum value domains from BATCH lines `<target> <EnumName> <subjects> <scope> <constants> [@f:l:c]...`
    (see the module docstring); refused lines print `REFUSE <line>: <reason>` and are skipped. Exit 2 when
    any line was refused, else 0."""
    rows = [l.strip() for l in read(rel(a.batch)).split("\n") if l.strip() and not l.lstrip().startswith("#")]
    st = dict(seen=set(), tus={}, words=None, lines_of=line_cache(), claimed=set(), accepted=[], base_errors={})
    refused = 0
    for row in rows:
        try:
            st["accepted"] += enum_line(a, row, st)
        except Refuse as e:
            refused += 1
            print(f"REFUSE {row}: {e}")
    apply(st["accepted"], a.dry_run)
    print(f"enums: {len(rows) - refused} applied{' (dry run)' if a.dry_run else ''}, {refused} refused")
    return 2 if refused else 0


def cmd_numeric(a):
    """`// NUMERIC: <reason>` on switch lines from BATCH lines `<file>:<line> <reason words...>`; refused lines
    print `REFUSE <line>: <reason>`. Exit 2 when any line was refused, else 0."""
    rows = [l.strip() for l in read(rel(a.batch)).split("\n") if l.strip() and not l.lstrip().startswith("#")]
    edits, refused, seen = [], 0, set()
    for row in rows:
        try:
            loc, _, reason = row.partition(" ")
            f, _, ln = loc.rpartition(":")
            reason = " ".join(reason.split())
            if not reason or not ln.isdigit() or not f:
                raise Refuse("expected <file>:<line> <reason>")
            f, n = rel(f), int(ln)
            if not os.path.isfile(os.path.join(ROOT, f)):
                raise Refuse(f"no file {f}")
            lines = read(f).split("\n")
            if not 1 <= n <= len(lines):
                raise Refuse(f"no line {n} in {f}")
            s = lines[n - 1]
            if not re.search(r"\bswitch\s*\(", s):
                raise Refuse("no `switch (` on the line")
            if "//" in s or "/*" in s:
                raise Refuse("the line already has a comment")
            if (f, n) in seen:
                raise Refuse("given twice in the batch")
            seen.add((f, n))
            body = s.rstrip()
            edits.append((f, n, len(body) + 1, s[len(body):], f" // NUMERIC: {reason}"))
        except Refuse as e:
            refused += 1
            print(f"REFUSE {row}: {e}")
    apply(edits, a.dry_run)
    print(f"numeric: {len(rows) - refused} applied{' (dry run)' if a.dry_run else ''}, {refused} refused")
    return 2 if refused else 0


# ---- fold: a split label into an access through its parent ----

HELD_BRIEF = ".scratch/cleanup-brief.md"


def held_files():
    """src files checked out by the current cleanup round: the `- src:` lines of the last `# Round`
    section of .scratch/cleanup-brief.md (none when there is no brief)."""
    p = os.path.join(ROOT, HELD_BRIEF)
    if not os.path.exists(p):
        return set()
    text = read(HELD_BRIEF)
    rounds = [m.start() for m in re.finditer(r"(?m)^# Round ", text)]
    last = text[rounds[-1]:] if rounds else ""
    return set(re.findall(r"(?m)^- src: (src/\S+?\.c)", last))


def fdiff_reloc_ok(copy, src):
    """Exit status of tools/fdiff.sh --reloc-ok COPY SRC (0: OK or RELOC-EQUIV OK)."""
    return subprocess.run(script_argv("tools/fdiff.sh", "--reloc-ok", copy, src), cwd=ROOT,
                          capture_output=True).returncode


VERIFY = fdiff_reloc_ok


def label_sites(f, label):
    """([(line, col)] of DECL_REF_EXPRs naming LABEL, [(line, col, macro)] inside macro expansions,
    [line] of file-scope declarations of LABEL) in F."""
    lines_of, refs, macro, decls = line_cache(), set(), set(), set()
    for extra in modes(f):
        tu = clint.parse(f, extra)
        for top in tu.cursor.get_children():
            if not clint.same_file(top, f):
                continue
            if top.kind == CursorKind.VAR_DECL and top.spelling == label:
                decls.add(top.extent.start.line)
            for c in clint.walk(top):
                if c.kind == CursorKind.DECL_REF_EXPR and c.spelling == label:
                    s, ok = site(c, label, lines_of)
                    if ok:
                        refs.add(s[1:])
                    else:
                        m = IDENT.match(lines_of(s[0])[s[1] - 1], s[2] - 1)
                        macro.add((*s[1:], m.group(0) if m else "?"))
    return sorted(refs), sorted(macro), sorted(decls)


def fold_text(text, label, expr, refs, drop_decls):
    lines = text.split("\n")
    for ln, col in sorted(refs, reverse=True):
        s = lines[ln - 1]
        if s[col - 1:col - 1 + len(label)] != label:
            raise Refuse(f"line {ln}:{col}: expected {label}")
        lines[ln - 1] = s[:col - 1] + expr + s[col - 1 + len(label):]
    for ln in sorted(drop_decls, reverse=True):
        if not re.match(rf"\s*extern\b[^;]*\b{re.escape(label)}\b[^;]*;\s*(//.*)?$", lines[ln - 1]):
            raise Refuse(f"line {ln}: not a one-line extern declaration of {label}")
        del lines[ln - 1]
    return "\n".join(lines)


def cmd_fold(a):
    seg, label, expr = a.seg, a.label, a.expr
    parent = IDENT.match(expr)
    if not parent or parent.group(0) == label:
        raise Refuse(f"parent expression must start with the parent symbol: {expr}")
    files = [f for f in scope_files(seg) if f.endswith(".c") and word(label).search(read(f))]
    if not files:
        raise Refuse(f"not found: {label}")
    held = sorted(set(files) & (set(a.held) if a.held is not None else held_files()))
    if held:
        raise Refuse("referenced in checked-out files: " + " ".join(held))
    scratch = os.path.join(ROOT, ".scratch", "fold")
    folded, kept = {}, []
    for f in files:
        refs, macro, decls = label_sites(f, label)
        if macro:
            raise Refuse(f"reference inside a macro: {f}:" + " ".join(f"{l}:{c} ({m})" for l, c, m in macro))
        text = read(f)
        copy = os.path.join(scratch, f.replace("/", "_"), os.path.basename(f))
        os.makedirs(os.path.dirname(copy), exist_ok=True)

        def ok(subset):
            t = fold_text(text, label, expr, subset, decls if len(subset) == len(refs) else [])
            with open(copy, "w", encoding="latin-1", newline="") as fh:
                fh.write(t)
            return VERIFY(rel(copy), f) == 0, t

        good, t = ok(refs)
        chosen = list(refs) if good else []
        if not good and a.per_ref:  # greedy: keep each reference whose fold still matches
            for r in refs:
                g, _ = ok(chosen + [r])
                if g:
                    chosen.append(r)
            good, t = ok(chosen) if chosen else (False, text)
        for r in refs:
            print(f"{f}:{r[0]}:{r[1]} {label}→{expr}" + ("" if r in chosen else "  KEPT (fdiff mismatch)"))
        if good and (chosen or decls):  # also a file holding only the extern
            folded[f] = t
        if len(chosen) < len(refs):
            kept.append(f)
    if not a.dry_run:
        for f, t in folded.items():
            write(f, t)
    left = [f for f in scope_files(seg) if word(label).search(folded.get(f) or read(f))]
    left += [p for p in repo_glob("asm/**/*.s")
             if "nonmatchings" in p and word(label).search(read(p))][:1]
    if not left:
        for sf in repo_glob("symbol_addrs*.txt") + repo_glob("undefined_syms*.txt"):
            lines = read(sf).split("\n")
            keep = [x for x in lines if not re.match(rf"\s*{re.escape(label)}\s*=", x)]
            if len(keep) != len(lines):
                print(f"{sf}: drop {label}")
                if not a.dry_run:
                    write(sf, "\n".join(keep))
    print(f"fold: {len(folded)} file(s) folded" + (f", references kept in {' '.join(kept)}" if kept else "")
          + (" (dry run)" if a.dry_run else ""))
    return 0 if not kept else 2

# ---- file / files: a C file (TU) renamed to <offset>_<name>.c ----

FILE_STEM = re.compile(r"([0-9A-F]+)_[a-z][a-z0-9]*(?:_[a-z0-9]+)*")
OFFSET = re.compile(r"[0-9A-F]+(?=_|$)")
YAML_LIST = r"\s*- \[0x[0-9A-Fa-f]+,\s*(?:c|\.data|\.rodata|\.bss),\s*"
DOC_GLOBS = ("AGENTS.md", "README.md", "ROADMAP.md", "METHODOLOGY.md", ".omp/skills/**/*.md",
             "drafts/cleanup/pending.md", "drafts/cleanup/names-queue.md", "dk64*.us.yaml")


def yamlfile(seg):
    return {"boot": "dk64.us.yaml", "global": "dk64.global.us.yaml"}.get(seg, f"dk64.{seg}.us.yaml")


def doc_files():
    return sorted({p for g in DOC_GLOBS for p in repo_glob(g)})


def include_files():
    """Files that may quote-include a proto header: non-libultra src .c/.h, include/ outside proto/."""
    src = [p for p in repo_glob("src/**/*.[ch]") if "/libultra/" not in p]
    inc = [p for p in repo_glob("include/**/*.h") if not p.startswith("include/proto/")]
    return sorted(src + inc)


def yaml_edits(seg, old, new):
    """OLD's subsegment names in the segment's splat config: `c` and dotted data entries, list or dict form."""
    yf = yamlfile(seg)
    if not os.path.exists(os.path.join(ROOT, yf)):
        raise Refuse(f"no splat config: {yf}")
    lst = re.compile(YAML_LIST + "(" + re.escape(old) + r")\s*\]")
    name = re.compile(r"\bname:\s*(" + re.escape(old) + r")(?=\s*[,}])")
    edits = []
    for i, line in enumerate(read(yf).split("\n"), 1):
        code = line.split(" #", 1)[0]
        m = lst.match(code)
        if not m and re.match(r"\s*- \{", code) and re.search(r"type:\s*\.(?:data|rodata|bss)\b", code):
            m = name.search(code)
        if m:
            edits.append((yf, i, m.start(1) + 1, old, new))
    if not edits:
        raise Refuse(f"no subsegment named {old} in {yf}")
    return edits


def file_rows(rows):
    """Validate [(seg, old, new)] as a whole; Refuse on the first problem."""
    srcs, dsts = set(), set()
    for seg, old, new in rows:
        if seg == "libultra" or not os.path.isdir(os.path.join(ROOT, "src", seg)):
            raise Refuse(f"unknown segment: {seg}")
        path = f"src/{seg}/{old}.c"
        if not os.path.isfile(os.path.join(ROOT, path)):
            raise Refuse(f"no such file: {path}")
        prefix = OFFSET.match(old)
        if not prefix:
            raise Refuse(f"no offset prefix: {old}")
        m = FILE_STEM.fullmatch(new)
        if not m or m.group(1) != prefix.group(0):
            raise Refuse(f"new name must be {prefix.group(0)}_<snake_case>: {new}")
        dst = f"src/{seg}/{new}.c"
        if os.path.exists(os.path.join(ROOT, dst)):
            raise Refuse(f"exists: {dst}")
        if path in srcs or dst in dsts:
            raise Refuse(f"listed twice: {path if path in srcs else dst}")
        srcs.add(path)
        dsts.add(dst)
        if "GLOBAL_ASM" in read(path):
            raise Refuse(f"GLOBAL_ASM pragmas in {path}: asm paths need a re-split; not supported")


def cmd_files(a, rows):
    import protos
    file_rows(rows)
    edits, moves = [], []
    texts = {f: read(f) for f in include_files()}
    docs = {f: read(f) for f in doc_files()}
    data_inc = read("data_inc.us.txt").split("\n") if os.path.exists(os.path.join(ROOT, "data_inc.us.txt")) else []
    make = read("Makefile").split("\n") if os.path.exists(os.path.join(ROOT, "Makefile")) else []
    for seg, old, new in rows:
        moves.append((f"src/{seg}/{old}.c", f"src/{seg}/{new}.c"))
        # the generated header moves with its file (banner path and guard only): regenerating it from
        # scratch is not a fixpoint, since a definition's parameter spelling follows its header's prototype
        hdr, hdr_new = f"include/proto/{seg}/{old}.h", f"include/proto/{seg}/{new}.h"
        if os.path.exists(os.path.join(ROOT, hdr)):
            if os.path.exists(os.path.join(ROOT, hdr_new)):
                raise Refuse(f"exists: {hdr_new}")
            moves.append((hdr, hdr_new))
            for o, n in ((f"src/{seg}/{old}.c", f"src/{seg}/{new}.c"), (protos.guard(seg, old), protos.guard(seg, new))):
                for i, line in enumerate(read(hdr).split("\n"), 1):
                    edits += [(hdr, i, m.start() + 1, o, n) for m in re.finditer(rf"(?<!\w){re.escape(o)}(?!\w)", line)]
        edits += yaml_edits(seg, old, new)
        inc_old, inc_new = f'"proto/{seg}/{old}.h"', f'"proto/{seg}/{new}.h"'
        for f, text in texts.items():
            if inc_old not in text:
                continue
            for i, line in enumerate(text.split("\n"), 1):
                edits += [(f, i, m.start() + 1, inc_old, inc_new) for m in re.finditer(re.escape(inc_old), line)]
        if seg == "global":
            for i, line in enumerate(make, 1):
                if re.match(r"GLOBAL_G_FILES\s*:=", line):
                    edits += [("Makefile", i, m.start() + 1, old, new)
                              for m in re.finditer(rf"(?<!\S){re.escape(old)}(?!\S)", line)]
        path = f"src/{seg}/{old}.c"
        for i, line in enumerate(data_inc, 1):
            fields = list(re.finditer(r"\S+", line))
            if len(fields) >= 6 and not line.lstrip().startswith("#") and fields[5].group(0) == path:
                edits.append(("data_inc.us.txt", i, fields[5].start() + 1, path, f"src/{seg}/{new}.c"))
        pats = [(re.compile(rf"(?<!\w)src/{seg}/{re.escape(old)}\.c(?!\w)"), f"src/{seg}/{new}.c"),
                (re.compile(rf"(?<!\w)proto/{seg}/{re.escape(old)}\.h(?!\w)"), f"proto/{seg}/{new}.h")]
        for f, text in docs.items():
            for p, n in pats:
                if not p.search(text):
                    continue
                for i, line in enumerate(text.split("\n"), 1):
                    edits += [(f, i, m.start() + 1, m.group(0), n) for m in p.finditer(line)]
    apply(edits, a.dry_run)
    for src, dst in moves:
        print(f"MV {src} {dst}")
        if not a.dry_run and subprocess.run(["git", "mv", src, dst], cwd=ROOT, capture_output=True).returncode:
            os.replace(os.path.join(ROOT, src), os.path.join(ROOT, dst))
    if not a.dry_run and not a.no_gen and os.path.exists(os.path.join(ROOT, "tools", "protos.py")):
        r = subprocess.run(["uv", "run", "tools/protos.py", "gen"], cwd=ROOT)
        if r.returncode:
            print(f"rename: tools/protos.py gen failed (exit {r.returncode})", file=sys.stderr)
            return 1
    print(f"files: {len(rows)} renamed" + (" (dry run)" if a.dry_run else ""))
    return 0


def batch_rows(path):
    """[(seg, old, new)] of a `files` batch (blank lines and # comments skipped)."""
    rows = []
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f.read().split("\n"), 1):
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            parts = line.split()
            if len(parts) != 3:
                raise Refuse(f"{path}:{n}: expected `<seg> <old> <new>`")
            rows.append(tuple(parts))
    return rows


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--root", default=clint.ROOT, help="repository root (default: this checkout)")
    sub = p.add_subparsers(dest="cmd", required=True)
    for name in ("func", "global"):
        s = sub.add_parser(name)
        s.add_argument("seg")
        s.add_argument("old")
        s.add_argument("new")
        s.add_argument("--no-gen", action="store_true",
                       help="skip `tools/protos.py gen` (the caller runs it once after a batch of renames)")
        s.add_argument("--in-macros", action="store_true",
                       help="also rename the symbol inside #define bodies (inspected: the macro names this one symbol)")
    s = sub.add_parser("field")
    s.add_argument("path")
    s.add_argument("struct")
    s.add_argument("field")
    s.add_argument("new")
    s.add_argument("-j", type=int, default=os.cpu_count() or 1)
    s = sub.add_parser("fields", help="batch of field renames, one pass over the TUs")
    s.add_argument("--macro-arg", action="append", default=[], metavar="FILE:LINE:COL",
                   help="an inspected position where the field is spelled as a macro argument at the call site")
    s.add_argument("batch", help="lines: <path> <Struct> <field> <new>")
    s.add_argument("-j", type=int, default=os.cpu_count() or 1)
    s = sub.add_parser("local")
    s.add_argument("file")
    s.add_argument("func")
    s.add_argument("old")
    s.add_argument("new")
    s = sub.add_parser("fold")
    s.add_argument("seg")
    s.add_argument("label")
    s.add_argument("expr")
    s.add_argument("--per-ref", action="store_true", help="fold only the references whose file still matches")
    s.add_argument("--held", nargs="*", default=None, help="checked-out src files (default: the brief's last round)")
    s = sub.add_parser("file", help="rename one C file (TU) to <offset>_<name>.c")
    s.add_argument("seg")
    s.add_argument("old")
    s.add_argument("new")
    s = sub.add_parser("files", help="batch of file renames")
    s.add_argument("batch", help="lines: <seg> <old> <new>")
    s = sub.add_parser("enums", help="enum value domains from a batch")
    s.add_argument("batch", help="lines: <target> <EnumName> <subjects> <scope> <constants> [@file:line:col]...")
    s.add_argument("-j", type=int, default=os.cpu_count() or 1)
    s = sub.add_parser("numeric", help="`// NUMERIC:` tags on switch lines from a batch")
    s.add_argument("batch", help="lines: <file>:<line> <reason words...>")
    for name in ("file", "files"):
        sub.choices[name].add_argument("--no-gen", action="store_true",
                                       help="skip `tools/protos.py gen` (the caller runs it once afterwards)")
    for s in sub.choices.values():
        s.add_argument("--dry-run", action="store_true")
    a = p.parse_args(argv)
    set_root(a.root)
    try:
        if a.cmd in ("func", "global"):
            return cmd_symbol(a, a.cmd == "func")
        if a.cmd == "file":
            return cmd_files(a, [(a.seg, a.old, a.new)])
        if a.cmd == "files":
            return cmd_files(a, batch_rows(a.batch))
        if a.cmd == "fold":
            return cmd_fold(a)
        if a.cmd == "enums":
            return cmd_enums(a)
        if a.cmd == "numeric":
            return cmd_numeric(a)
        if a.cmd == "fields":
            return cmd_fields(a)
        return cmd_field(a) if a.cmd == "field" else cmd_local(a)
    except Refuse as e:
        print(f"rename: refused: {e}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
