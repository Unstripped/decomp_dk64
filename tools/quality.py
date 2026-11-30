# /// script
# requires-python = ">=3.12"
# dependencies = ["libclang==18.1.1"]
# ///
"""Code-quality ledger of the cleanup campaign: FAKE/goto/untagged-hack sites per C function, the
method ladder that exhausts them, and the per-function `review` coverage.

  uv run tools/quality.py sweep <src.c>... [-j N] [--copy-of <src.c>] [--func NAME]... [--no-cache] [--record --unit U]
  uv run tools/quality.py record --unit U --agent A [--base REV] [--model SEL] [--skip-missing] --batch FILE|-
  uv run tools/quality.py status [--file src/..c] [--func NAME]
  uv run tools/quality.py rank [--seg S] [--limit N] [--polish]
                                         hack queue: functions with hack sites; missing rungs
                                         first, then least recently attempted (next=retry);
                                         --polish: per file, functions without hack sites left open
  uv run tools/quality.py history FUNC [--file src/..c] [--all]
                                         the function's agent events (sweep/carry with --all)
  uv run tools/quality.py backfill-models SESSIONS_DIR [--dry-run]
                                         fill drafts/quality/models.jsonl (unit, agent) -> model
                                         from worker session transcripts
  uv run tools/quality.py permute-candidates --max-base N --out DIR [--limit N]
                                         copies + list.tsv for `tools/permute.py batch`, plus
                                         DIR/headers/ (include/ + assets/inc/ the rows build against)
  uv run tools/quality.py report [--baseline REV] [--markdown]
  uv run tools/quality.py carry --rev REV --unit U [--header-carve | --file-renames] [--dry-run] [--func NAME]...
                                [--chunk N] [--jobs N] [src.c...]
                                         re-stamp results of functions that
                                         changed since REV only by renames of declared names (same type,
                                         field offset or symbol address; clang-checked) or only by
                                         file-scope text of the .c they do not use (same body tokens,
                                         same text for every declaration/type/macro they reach; both
                                         versions parse against the current headers for these checks;
                                         a reached declaration that moved between the .c and an
                                         include/ header counts as unchanged when identical: a record
                                         with the same clint record_layout, else the same tokens;
                                         "(moved to|from <header>, identical)"; a function or
                                         variable declaration respelled, in place or so moved, with
                                         the same canonical clang type counts as unchanged too:
                                         "(<name> declaration respelled|moved ..., same type)"). REV's sites and
                                         fingerprints use REV's headers, and automatic results carry
                                         only when the reached include/ declarations apart from moved
                                         ones are unchanged since REV. A body renaming fields of a
                                         reached record (include/ or the .c's own), or unchanged while
                                         such a record's unused fields were renamed, carries
                                         (automatic results too) when its body parsed at REV with REV's
                                         headers is such a rename of (or equal to) HEAD's and every
                                         declaration it reaches (.c or header) is unchanged apart from the
                                         renames (or moved/respelled with the same type, as above), each
                                         changed record keeping its clint record_layout modulo field names
                                         (nested unnamed records' too); unused file-scope text may differ
                                         ("(renames; record field renames: <record>)"); a global replaced by
                                         a field access (a split-label fold) is no rename. A typedef or
                                         record (typedef name and/or tag) renamed with the same declaration
                                         (old name gone at HEAD, new one absent at REV, same tokens and
                                         clint record_layout once renamed) is a rename in the body, locals'
                                         types, field types and prototypes: "(type <old> renamed <new>,
                                         identical)"; with --header-carve too. Integer literals
                                         respelled as enum constants of the same value (the enum new in
                                         the .c or an include/ header) compare as the literals, the
                                         constants left out of the body's reach (automatic results
                                         carry too): "(literals respelled as enum constants (NAME = v,
                                         ...))".
                                         --header-carve: instead carry the automatic results of functions
                                         whose fp_local and sites are unchanged and whose reached include/
                                         declarations changed only by record carves keeping size, offsets,
                                         alignment and field types (clint layout_diff; REV parsed with REV's
                                         headers); any other reached change (prototype, macro, typedef,
                                         enum, layout) is listed as skipped. Only files holding
                                         automatic results (their events' `file`, or the function's
                                         name when that file is gone) are parsed.
                                         --file-renames (no --func/files): instead carry every result
                                         (automatic ones too) of the src files REV..HEAD renamed with
                                         `rename.py files` (src/<seg>/<old>.c -> <offset>_<name>.c, paired
                                         by hex prefix, proto header renamed with it: banner path and
                                         guard only) and of files whose only change is those renamed
                                         "proto/..." include paths, under HEAD's path; any other src/ or
                                         include/ change since REV, or uncommitted under src/ or include/,
                                         exits (REV must sit right before the rename commits), functions
                                         whose identity or sites differ are
                                         listed as skipped. --dry-run writes nothing.
                                         --func NAME (repeatable; REV's or HEAD's name): only those functions.
                                         A result already recorded or carried at HEAD's fingerprints (same
                                         method, time and outcome) is not carried again: reruns add nothing.
                                         Files (REV..HEAD's changed src files by default) go in chunks of
                                         --chunk N (default 25): one batched cfe compile per side per
                                         chunk, the files analysed by --jobs N worker processes (default
                                         half the cores, at most 4; --header-carve's too), each chunk's
                                         lines printed and its events appended to the ledger as it
                                         finishes, with `carry: chunk I/N: E events: <files>` on stderr. An
                                         interrupted run keeps its finished chunks. A file whose cfe compile
                                         fails is left out (`carry: not carried <file>: <error>` on stderr)
                                         and the run exits 1 once the other chunks are done.

Ledger: drafts/quality/ (env DK64_QUALITY_LEDGER overrides), append-only, sharded: units.jsonl plus
<seg>/<VRAM top 16 bits>.jsonl (one function's events always share a shard). Functions are keyed
by (seg, vram): symbol file / asm / link map via tools/ledger.py, else the build ELF symbol table,
else (statics IDO keeps out of the symbol table) the object's .mdebug procedure symbol plus its
link-map .text address; an unresolvable function is an error.

Sites: every `// FAKE` or `// PROTO:` line outside `#ifdef NON_MATCHING` (file-scope lines belong
to the first later function that names the declared symbol), plus clint's AST `untagged` hits
(gotos always), plus one `warning` site per IDO `cfe: Warning` line of the file's matching compile
(tools/cwarn.py; a header's warnings are counted but get no site). Key
`<seg>:<VRAM8>:<kind>:<sha1(code without comments/whitespace)[:6]>[#n]`; an untagged site's hash
starts with `u`; a warning site hashes `<warning code>\\0` + its line's code; #n (n >= 2) orders
identical sites within the function.

Ladder (required fresh methods per kind; first missing = next):
  dead-if                        remove cond classify, then recipe diagnose unless classify kept
  volatile do-while0 dead-store  remove cond recipe diagnose
  noop-arith comma punned-cast other  plain recipe diagnose
  proto-steer implicit-steer     consolidate diagnose
  goto                           goto-hand
  proto-type                     never exhausted (its function ignores it after a fresh `views` blocked)
  warning                        retype (`fixed`; `kept` with note `fdiff=<1|3>` of the attempted fix;
                                 `blocked` with a note naming the missing header/owner change)
permute is optional (in no ladder); an offline batch (`permute-candidates`, `permute.py batch`) runs it.
Satisfied by the method's newest event (by time) when fresh and not `blocked`; a fresh `hit` means
next=apply.
Fresh: remove/plain/cond/classify/recipe/consolidate/views/names need equal fp_local and fp_hdr2 (hash
of the include/ declarations, types and macros the function reaches, or the whole header fp_hdr when
it reaches a `##` macro; events without it: the whole
header fp_hdr); diagnose/permute/reconstruct/goto-hand/retype/review need equal fp_local and no
knowledge/ido file committed after the event that names the function (never through note text),
except an entry naming the function whose frontmatter `unit` produced the event (a carried event:
the event it copies).
`// ORIG: ... 0x<offset>` lines (a construct the target asm really performs) are not sites.
Review checklist tokens: fake goto casts views protos temps names uninit warn.
A function is EXHAUSTED with a fresh `review`, every site exhausted, and (3+ non-kept non-warning sites) a
fresh function-level `reconstruct`; without a fresh review it is OPEN next=review.
A function with a FAKE-kind site is never EXHAUSTED: once its rungs are fresh it shows OPEN next=retry.

sweep: remove (dead ifs, (void)x, dead stores, do{}while(0) wrappers, volatile; all together,
  singles, pairs if >2, triples if 3..6), plain (one rewrite per site line), cond (condition flips
  with all / each removal, pre-scored by deadsweep score --body), classify (dead if -> `if (<int
  local>) {}`: kept = class 1), recipe (tools/variants.py natural respellings, swapped comparison
  operands, float literal suffixes, local widths, declaration order; every variant scored, scanned on
  the all-removal, each single removal when there are several, and each plain rewrite). A hit needs tools/fdiff.sh --reloc-ok exit 0 (OK or RELOC-EQUIV OK) and no new clint uninit pair; it
  is written to .scratch/quality/hits/<seg>_<file>_<n>.c (`HIT <keys> <method> <path>`), never
  applied. --record appends one event per site and method (agent `sweep`), every sweep method of
  the site's ladder included: a site the sweep has no edit for (a dead test or `do {` sharing its
  line with other statements, an if with a body) records remove/cond/recipe `nohit` (`no removal`) and
  classify `nohit` (`no guard`), so the next sweep refreshes them after a header change. Warning sites are not
  swept; each prints `WARN <key> line <n> [W<code> <msg>]` (a copy's warning-site keys).
  --func NAME (repeatable): only those functions (a name no file defines exits before any check).
  Check cache (.scratch/quality/sweep-cache/): every check of an edit inside one function (remove,
  plain, cond, classify, and a recipe scan that found no variant; hits are rescanned) is stored under
  a key of what decides it: the function's edited text, every top-level declaration its tokens
  reach (`Scope.closure`: the .c's own, src/ and include/ headers' texts) and whether each .c one
  precedes it, the `#pragma`/`#undef` lines above it, its uninit pairs in the base the check diffs
  against, the src file (make flags), SWEEP_CACHE_VERSION and the digests of Makefile and the tools
  the checks run (CACHE_TOOLS). A function whose compile inputs are unchanged (e.g. a merge that
  edited other functions or unreached file-scope text) is never re-checked, yet every event is still
  recorded: a cached result is the same complete check. Uncached: libultra (-O3), a copy with shadow
  headers, a parse with errors, a function reaching a `##` macro, an edit outside the function, and a
  check without an answer (fdiff/deadsweep exit 125+: a dkd failure or killed job; it still records
  the miss it always did). --no-cache runs every check (refreshing the cache); the summary line
  counts cached checks.
record line: <site-key|func:<seg>:<name>> <method> <outcome> [quirks=Q1,Q2] [seconds=N] [base=N]
  [best=N] [commit=H] [note="..."] [new="..."]; all lines validated (keys at HEAD, fixed sites at --base REV:
  REV's text analysed and compiled against REV's headers) before anything is written. A failed
  compile exits 1 naming the file, the rev and the first `cfe: Error` line. A diagnose/permute/
  reconstruct/goto-hand line on a site (reconstruct: function) another unit or agent already tried
  with that method needs new="<what this attempt tried that earlier ones did not>". --model
  stores the worker selector on every event; --skip-missing drops lines whose key no longer
  resolves (`record: skipped line N`).
"""
import argparse
import collections
import contextlib
import datetime
import hashlib
import itertools
import json
import glob
import multiprocessing
import os
import re
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import clint  # noqa: E402
import cwarn  # noqa: E402
import ledger  # noqa: E402
import quirks  # noqa: E402
import shadow as shadow_headers  # noqa: E402
from shadow import dk_argv, posix, script_argv  # noqa: E402
from clang.cindex import CursorKind, StorageClass, TokenKind, TypeKind  # noqa: E402

ROOT = clint.ROOT
LEDGER = os.environ.get("DK64_QUALITY_LEDGER") or os.path.join(ROOT, "drafts", "quality")
SCRATCH = os.path.join(ROOT, ".scratch", "quality")
# Sweep check cache (`cached_check`, under SCRATCH/sweep-cache/): bump SWEEP_CACHE_VERSION whenever
# check(), cond_check(), recipe_check() or the edits plan_file builds change meaning, so results of
# older versions never answer; CACHE_TOOLS are the files those checks run, digested into every key.
SWEEP_CACHE_VERSION = 1
CACHE_TOOLS = ("Makefile", "tools/fdiff.sh", "tools/objdiff.py", "tools/shadow.py", "tools/clint.py",
               "tools/deadsweep.py", "tools/variants.py")
PP_STATE = re.compile(r"^\s*#\s*(pragma|undef)\b")  # compile state no declaration carries

KINDS = ("dead-if", "volatile", "do-while0", "dead-store", "noop-arith", "comma", "punned-cast",
         "proto-steer", "implicit-steer", "proto-type", "goto", "other", "warning")
FAKE_KINDS = frozenset(k for k in KINDS if k not in ("goto", "proto-type", "warning"))
LADDER = {"dead-if": ("remove", "cond", "classify", "recipe", "diagnose"),
          **dict.fromkeys(("volatile", "do-while0", "dead-store"), ("remove", "cond", "recipe", "diagnose")),
          **dict.fromkeys(("noop-arith", "comma", "punned-cast", "other"), ("plain", "recipe", "diagnose")),
          **dict.fromkeys(("proto-steer", "implicit-steer"), ("consolidate", "diagnose")),
          "goto": ("goto-hand",), "proto-type": (), "warning": ("retype",)}
METHODS = ("remove", "plain", "cond", "classify", "recipe", "consolidate", "diagnose", "permute", "reconstruct",
           "goto-hand", "views", "names", "review", "retype")
AUTO = {"remove", "plain", "cond", "classify", "recipe", "consolidate", "views", "names"}
HARD = ("diagnose", "permute", "reconstruct", "goto-hand")  # agent methods a retry must name something new for
FUNC_ONLY = {"views", "names", "review"}
OUTCOMES = ("hit", "fixed", "nohit", "kept", "blocked")
CHECKLIST = ("fake", "goto", "casts", "views", "protos", "temps", "names", "uninit", "warn")
PLAIN_KINDS = {"noop-arith", "comma", "punned-cast", "other"}

DEAD_IF = re.compile(r"if \(.*\)\s*\{\s*\}")
# `x ^ 0`, `| 0`, `& 0`, `* 0`, `+ 0`/`+ 0U`: the zero is the whole literal (not `* 0.1`, `+ 0.5f`, `& 0xFF`)
NOOP = re.compile(r"\^ ?0(?![.\w])|\| ?0(?![.\w])|& ?0(?![.\w])|\* ?0(?![.\w])|\+ ?0U?(?![.\w])")
DO_WHILE = re.compile(r"\bdo \{|while \(0\)")
PUN = re.compile(r"\*\([^)]*\*\)&")
GUARD = re.compile(r"^(\s*)if \((.*)\)\s*\{\s*\}\s*(//.*)?$")
VOID = re.compile(r"^\s*\(void\)[^;]*;\s*(//.*)?$")
STORE = re.compile(r"^\s*[A-Za-z_]\w*(\[[^\]]*\])?\s*=\s*[^=;][^;]*;\s*//")
DEAD_WORD = re.compile(r"dead|kill|no-code|extra web|ghost", re.I)
DO_OPEN = re.compile(r"^\s*do \{\s*$")
DO_CLOSE = re.compile(r"^\s*\}\s*while \(0\);\s*$")
DO_LINE = re.compile(r"^\s*do \{\s*\} while \(0\);\s*$")
GOTO = re.compile(r"\bgoto\b")
SITE_KEY = re.compile(r"^(\w+):([0-9A-F]{8}):([a-z0-9-]+):([0-9a-fu][0-9a-f]{5})(?:#(\d+))?$")
FUNC_KEY = re.compile(r"^func:(\w+):(\w+)$")
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]+"([^"]+)"', re.M)
HDR_DIRS = ("include", "include/PR", "include/libultra", "include/compiler/ido")
INT_KINDS = {TypeKind.BOOL, TypeKind.CHAR_U, TypeKind.UCHAR, TypeKind.USHORT, TypeKind.UINT, TypeKind.ULONG,
             TypeKind.ULONGLONG, TypeKind.CHAR_S, TypeKind.SCHAR, TypeKind.SHORT, TypeKind.INT, TypeKind.LONG,
             TypeKind.LONGLONG}
LVALUE = r"([A-Za-z_]\w*(?:(?:->|\.)\w+)*)"
PLAIN = [(re.compile(r"\s*\^\s*0\b(?!\.)"), ""), (re.compile(r"\s*\|\s*0\b(?!\.)"), ""), (re.compile(r"\s*\+\s*0U?\b(?!\.)"), ""),
         (re.compile(r"\s*&\s*0xFFFFFFFF\b"), ""), (re.compile(r"\(0,\s*"), "("),
         (re.compile(r"\*\(\w+\s*\*\)&(\w+)"), r"\1"), (re.compile(r"\(s16\)\(s32\)"), "(s16)"),
         (re.compile(r"\[([^\]]+) \* 1\]"), r"[\1]"),
         # the low half/byte of a wider big-endian object, `((T *)&g)[n]` / `*((T *)&g + n)` with
         # n = sizeof(g) / sizeof(T) - 1: plain `g` when a narrow assignment or parameter truncates (Q0594)
         (re.compile(r"\(\(\w+\s*\*\)&" + LVALUE + r"\)\[[1-9]\]"), r"\1"),
         (re.compile(r"\*\(\(\w+\s*\*\)&" + LVALUE + r"\s*\+\s*[1-9]\)"), r"\1")]
FLIPS = [(re.compile(r"\bif \(([^()]*?) != 0\)"), r"if (\1)"),
         (re.compile(r"\bif \(([^()]*?) == 0\)"), r"if (!\1)"),
         (re.compile(r"\bif \(!([A-Za-z_][\w\->\.\[\]]*)\)"), r"if (\1 == 0)"),
         (re.compile(r"\bif \(([A-Za-z_][\w\->\.\[\]]*)\) \{(?!\})"), r"if (\1 != 0) {")]


def rel(p):
    """ROOT-relative form of a repo path. Relative inputs are already ROOT-relative
    (git, ledger, internal joins) and are never re-resolved against the process cwd."""
    return posix(os.path.relpath(os.path.join(ROOT, p), ROOT))


def cli_path(p):
    """argparse type: a user-typed path, relative to the user's cwd, made ROOT-relative once."""
    return rel(os.path.abspath(p))


def seg_of(path):
    parts = rel(path).split("/")
    if len(parts) < 3 or parts[0] != "src":
        sys.exit(f"quality: {path}: not a src/<seg>/ file (sweep a copy with --copy-of <src.c>)")
    return parts[1]


def seg_files(seg):
    d = os.path.join(ROOT, "src", seg)
    return sorted(f"src/{seg}/{f}" for f in os.listdir(d) if f.endswith(".c"))


# ---------------------------------------------------------------- function identity

_elf, _mdebug, _text = {}, {}, {}


def elf_secs(d):
    shoff, = struct.unpack_from(">I", d, 0x20)
    shentsize, shnum = struct.unpack_from(">HH", d, 0x2E)
    return [struct.unpack_from(">IIIIIIIIII", d, shoff + i * shentsize) for i in range(shnum)]


def cstr(d, a):
    return d[a:d.index(b"\0", a)].decode("latin-1")


def elf_funcs(seg):
    """{name: [(vram, object stem)]} of every FUNC symbol of the segment's build ELF (local ones included)."""
    if seg not in _elf:
        path = os.path.join(ROOT, "build", "dk64.us.elf" if seg == "boot" else f"{seg}.elf")
        out = collections.defaultdict(list)
        if os.path.exists(path):
            d = open(path, "rb").read()
            secs = elf_secs(d)
            for s in secs:
                if s[1] != 2:  # SHT_SYMTAB
                    continue
                strtab, stem = secs[s[6]][4], None
                for i in range(s[5] // (s[9] or 16)):
                    nm, val, _, info, _, _ = struct.unpack_from(">IIIBBH", d, s[4] + i * (s[9] or 16))
                    if info & 0xF == 4:  # STT_FILE: the locals that follow belong to it
                        stem = os.path.splitext(os.path.basename(cstr(d, strtab + nm)))[0]
                    elif info & 0xF == 2:
                        out[cstr(d, strtab + nm)].append((val, stem if info >> 4 == 0 else None))
        _elf[seg] = dict(out)
    return _elf[seg]


def mdebug_procs(obj):
    """{name: .text offset} of the procedure symbols of an IDO object's .mdebug (static functions,
    which IDO leaves out of the ELF symbol table, included)."""
    if obj not in _mdebug:
        out, path = {}, os.path.join(ROOT, obj)
        if os.path.exists(path):
            d = open(path, "rb").read()
            for s in elf_secs(d):
                if s[1] != 0x70000005:  # SHT_MIPS_DEBUG (ECOFF symbolic header)
                    continue
                h = struct.unpack_from(">hh" + "I" * 23, d, s[4])[2:]
                sym_off, ss_off, nfd, fd_off = h[8], h[14], h[17], h[18]
                for f in range(nfd):
                    _, _, iss_base, _, isym_base, csym = struct.unpack_from(">IIIIII", d, fd_off + f * 72)
                    for i in range(csym):
                        iss, val, bits = struct.unpack_from(">III", d, sym_off + (isym_base + i) * 12)
                        if bits >> 26 in (6, 14):  # stProc, stStaticProc
                            out.setdefault(cstr(d, ss_off + iss_base + iss), val)
        _mdebug[obj] = out
    return _mdebug[obj]


def text_base(seg, obj):
    """Link-map .text address of one object of SEG."""
    if seg not in _text:
        path, out = os.path.join(ROOT, "build", "dk64.us.map" if seg == "boot" else f"{seg}.map"), {}
        if os.path.exists(path):
            for line in open(path):
                m = re.match(r"\s*\.text\s+0x([0-9a-f]+)\s+0x[0-9a-f]+\s+(\S+\.o)\s*$", line)
                if m:
                    out.setdefault(m.group(2), int(m.group(1), 16))
        _text[seg] = out
    return _text[seg].get(obj)


def resolve_vram(seg, name, src):
    """VRAM of function NAME defined in SRC: symbol file / asm / link map (tools/ledger.py), else the
    build ELF symbol table, else the object's .mdebug procedure plus its link-map .text address."""
    v = ledger.vram_of(seg, name)
    if v is not None:
        return v
    cands = elf_funcs(seg).get(name, [])
    stem = os.path.splitext(os.path.basename(src))[0]
    mine = [x for x, f in cands if f == stem]
    if len(mine) == 1:
        return mine[0]
    if len(cands) == 1:
        return cands[0][0]
    obj = "build/" + src[:-2] + ".o"
    off, base = mdebug_procs(obj).get(name), text_base(seg, obj)
    return None if off is None or base is None else base + off


def names_at(seg, vram):
    return [ledger.name_of(seg, vram)] + [n for n, c in elf_funcs(seg).items() if any(v == vram for v, _ in c)]


def require_resolved(analyses):
    bad = [(an["path"], n) for an in analyses for n in an["unresolved"]]
    for p, n in bad:
        print(f"quality: cannot resolve {n} ({p}): not in the symbol file, asm, link map or build ELF",
              file=sys.stderr)
    if bad:
        sys.exit(1)


# ---------------------------------------------------------------- sites

def split_comment(line):
    i = line.find("//")
    return (line, "") if i < 0 else (line[:i], line[i:])


def dead_store(line):
    code, cm = split_comment(line)
    return bool(STORE.match(line)) and code.count(";") == 1 and "while" not in code and bool(DEAD_WORD.search(cm))


def kind_of(line):
    """Kind of a tagged (`// FAKE` / `// PROTO:`) line, from its comment text and code."""
    code, cm = split_comment(line)
    if "callee prototype steer" in cm:
        return "proto-steer"
    if "implicit declaration steer" in cm:
        return "implicit-steer"
    if "// PROTO:" in line:
        return "proto-type"
    for kind, rx in (("dead-if", DEAD_IF), ("volatile", re.compile("volatile")), ("noop-arith", NOOP),
                     ("do-while0", DO_WHILE), ("comma", re.compile(r"\(0, ")), ("punned-cast", PUN)):
        if rx.search(code):
            return kind
    return "dead-store" if dead_store(line) else "other"


def norm(lines):
    return re.sub(r"\s+", "", ledger.COMMENT.sub("", "\n".join(lines)))


def parked_lines(lines):
    """Line indexes inside the NON_MATCHING side of `#ifdef NON_MATCHING` / `#ifndef` conditionals."""
    out, stack = set(), []
    for i, l in enumerate(lines):
        m = re.match(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)", l)
        if m:
            d, rest = m.groups()
            if d in ("ifdef", "ifndef", "if"):
                nm = "NON_MATCHING" in rest
                neg = d == "ifndef" or "!" in rest
                stack.append(("live" if neg else "park") if nm else "other")
            elif d in ("else", "elif") and stack:
                stack[-1] = {"park": "live", "live": "park"}.get(stack[-1], "other")
            elif d == "endif" and stack:
                stack.pop()
            continue
        if "park" in stack:
            out.add(i)
    return out


def do_pair(lines, i):
    """(open, close) line indexes of the `do {` ... `} while (0);` wrapper tagged at line I, or None."""
    code = split_comment(lines[i])[0]
    if DO_CLOSE.match(code):
        depth = 0
        for j in range(i - 1, -1, -1):
            t = split_comment(lines[j])[0]
            depth += t.count("}") - t.count("{")
            if DO_OPEN.match(t) and depth < 0:
                return (j, i)
    elif DO_OPEN.match(code):
        depth = 1
        for j in range(i + 1, len(lines)):
            t = split_comment(lines[j])[0]
            if DO_CLOSE.match(t) and depth == 1:
                return (i, j)
            depth += t.count("{") - t.count("}")
    return None


def owner_of(i, code, defs, lines):
    """Index into DEFS of the function a file-scope site at line index I serves: the first later
    definition whose body names the declared symbol, else any that does, else the next one."""
    m = (re.search(r"PROTO_SKIP_(\w+)", code) or re.search(r"(\w+)\s*\(", code)
         or re.search(r"(\w+)\s*(?:\[[^\]]*\]\s*)*[=;]", code))
    if m:
        rx = re.compile(rf"\b{re.escape(m.group(1))}\b")
        use = [k for k, d in enumerate(defs) if rx.search("\n".join(lines[d["line"]:d["end"]]))]
        after = [k for k in use if d_after(defs[k], i)]
        if after or use:
            return (after or use)[0]
    nxt = [k for k, d in enumerate(defs) if d_after(d, i)]
    return nxt[0] if nxt else (len(defs) - 1 if defs else None)


def d_after(d, i):
    return d["line"] - 1 >= i


_htext = {}


def header_text(p):
    if p not in _htext:
        _htext[p] = open(os.path.join(ROOT, p), encoding="utf-8", errors="replace").read()
    return _htext[p]


def included(text, here, hdrs=None):
    """Sorted include/ headers TEXT quote-includes, transitively. HDRS: {header path: text, or None
    when absent} overriding the working tree (the headers at another rev)."""
    hdrs, seen = hdrs or {}, set()

    def visit(text, here):
        for inc in INCLUDE.findall(text):
            for d in (here, *HDR_DIRS):
                p = posix(os.path.normpath(os.path.join(d, inc)))
                if hdrs[p] is not None if p in hdrs else os.path.isfile(os.path.join(ROOT, p)):
                    break
            else:
                continue
            if p.startswith("include/") and p not in seen:
                seen.add(p)
                visit(hdrs[p] if p in hdrs else header_text(p), os.path.dirname(p))

    visit(text, here)
    return sorted(seen)


def fp_hdr(text, here, hdrs=None):
    """sha1 of every include/ header TEXT quote-includes, transitively (HDRS: as `included`)."""
    hdrs = hdrs or {}
    h = hashlib.sha1()
    for p in included(text, here, hdrs):
        h.update(f"{p}\0{hdrs[p] if p in hdrs else header_text(p)}\0".encode("utf-8", "replace"))
    return h.hexdigest()[:16]


def rev_headers(rev):
    """{path: text at REV, or None when absent there} of every include/ file (and src/ *.h) that differs
    between REV and the working tree: `analyze`'s HDRS for REV's text."""
    hdrs = {}
    # --no-renames: a header renamed since REV must list its old path too (absent here, REV's text there)
    for p in ledger.git("diff", "--name-only", "--no-renames", rev, "--", "include", ":(glob)src/**/*.h").split():
        r = subprocess.run(["git", "show", f"{rev}:{p}"], cwd=ROOT, capture_output=True, text=True)
        hdrs[p] = r.stdout if r.returncode == 0 else None
    return hdrs


def text_metrics(text):
    c = collections.Counter()
    for line in text.split("\n"):
        if "// FAKE" in line:
            c["FAKE"] += 1
            c["FAKE " + kind_of(line)] += 1
        if "// LAYOUT" in line:
            c["LAYOUT"] += 1
        if clint.ORIG_OK.search(line):
            c["ORIG"] += 1
        if "// PROTO:" in line:
            c["proto-type"] += 1
    c["goto"] = len(GOTO.findall(ledger.COMMENT.sub("", text)))
    return c


def analyze(path, seg, text=None, uninit=False, src=None, hdrs=None, keep=False, warns=None, warnings=True,
            rev=None):
    """dict(path, seg, fp_hdr, functions=[dict(name, static, line, end, seg, vram, fp_local, fp_hdr,
    fp_hdr2 (`Scope.fp_hdr2`: only the include/ declarations the function reaches),
    metrics, int_locals, sites=[dict(key, kind, line, lines, tagged, code, name)])], unresolved,
    uninit=[(func, var, line)], text=text metrics, errors) of one C file (TEXT: its content, e.g. at a
    rev; SRC: the src file PATH is a copy of, for function identity; HDRS: {include/ path: text or
    None} overriding the working-tree headers, as `included`; KEEP adds tu, scope, toks (the file's
    own tokens) and by_line). REV: TEXT is REV's, analysed with REV's headers (HDRS default
    `rev_headers(REV)`) and compiled against them, its functions identified by REV's own symbol file
    first (`sym_addr`: a function renamed since REV). WARNINGS (not with HDRS unless REV is given): the
    IDO cfe warnings of the matching compile (`cwarn.collect`, or WARNS when given) become `warning`
    sites (plus `warning`: "<code> <msg>") and `warnings` counts them all (header paths included; None
    without WARNINGS). A failed compile raises `cwarn.CompileError`."""
    path = rel(path)
    full = os.path.join(ROOT, path)
    if rev is not None and hdrs is None:
        hdrs = rev_headers(rev)
    if warnings and (hdrs is None or rev is not None):
        if warns is None:
            try:  # REV's headers equal to the working tree's: the shared working-tree cache
                warns = cwarn.collect([(path, text, src)], rev=rev if hdrs else None)[0]
            except cwarn.CompileError as ex:
                ex.rev = ex.rev or rev
                raise
    else:
        warns = None
    if text is None:
        text = open(full, encoding="utf-8", errors="replace").read()
    lines = text.split("\n")
    args = clint.clang_args(warnings=True) if uninit else None
    over = [(os.path.join(ROOT, p), t) for p, t in (hdrs or {}).items() if t is not None]
    tu = clint.parse(path, args=args, unsaved=[(full, text), *over])
    defs = []
    for name, st, d, _, s, e, c in clint.functions(tu, path):
        if not d:
            continue
        m, hits = clint.function_metrics(c, lines)
        locs = [(x.spelling, x.location.line) for x in clint.walk(c) if x.kind == CursorKind.VAR_DECL
                and x.storage_class != StorageClass.STATIC and x.type.get_canonical().kind in INT_KINDS]
        defs.append(dict(name=name, static=st, line=s, end=e, seg=seg, metrics=m, untagged=hits,
                         int_locals=locs, sites=[]))
    inside = {i: k for k, d in enumerate(defs) for i in range(d["line"] - 1, d["end"])}
    top = "\n".join(l for i, l in enumerate(lines) if i not in inside)
    hdr = fp_hdr(text, os.path.dirname(path), hdrs)
    toks = file_tokens(tu, path)
    scope, by_line = Scope(tu, [(full, text), *over]), idents_by_line(toks)
    raw, park, paired = collections.defaultdict(list), parked_lines(lines), set()
    for i, l in enumerate(lines):
        hack_tag = "// FAKE" in l or "// PROTO:" in l or ("// ORIG" in l and not clint.ORIG_OK.search(l))
        if not hack_tag or i in park or i in paired:
            continue
        code = split_comment(l)[0]
        if GOTO.search(code):
            continue  # gotos are AST sites
        kind, idx = kind_of(l), (i,)
        if kind == "do-while0":
            idx = do_pair(lines, i) or idx
            paired.update(idx)
        k = inside.get(i)
        if k is None:
            k = owner_of(i, code, defs, lines)
        if k is not None:
            raw[k].append((idx, kind, True, None))
    for w in warns or ():
        if w["path"] != path:
            continue  # a header's warning: counted, no site
        i = w["line"] - 1
        k = inside.get(i)
        if k is None:
            k = owner_of(i, split_comment(lines[i])[0], defs, lines)
        if k is not None:
            raw[k].append(((i,), "warning", False, f"{w['code']} {w['msg']}"))
    for k, d in enumerate(defs):
        on_tagged = {j for idx, _, t, _ in raw[k] if t for j in idx}  # an ORIG line without an offset
        raw[k] += [((line - 1,), kind, False, None) for line, kind, _ in d.pop("untagged") if line - 1 not in on_tagged]
    unresolved = []
    for k, d in enumerate(defs):
        v = sym_addr(seg, d["name"], rev, own_only=True) if rev is not None else None
        if v is None:
            v = resolve_vram(seg, d["name"], src or path)
        d["vram"] = v
        if v is None:
            unresolved.append(d["name"])
        d["fp_local"] = ledger.sha1("\n".join(lines[d["line"] - 1:d["end"]]) + "\0" + top)[:16]
        d["fp_hdr"] = hdr
        d["fp_hdr2"] = scope.fp_hdr2(body_names(by_line, d), hdr)
        seen = collections.Counter()
        for idx, kind, tagged, warning in sorted(raw[k], key=lambda r: (r[0][0], not r[2])):
            if warning is not None:
                h = ledger.sha1(f"{warning.split(' ', 1)[0]}\0" + norm(lines[j] for j in idx))[:6]
            else:
                h = ledger.sha1(norm(lines[j] for j in idx))[:6]
                if not tagged:
                    h = "u" + h[1:]
            seen[(kind, h)] += 1
            n = seen[(kind, h)]
            key = None if v is None else f"{seg}:{v:08X}:{kind}:{h}" + (f"#{n}" if n > 1 else "")
            d["sites"].append(dict(key=key, kind=kind, line=idx[0] + 1, lines=list(idx), tagged=tagged,
                                   code=lines[idx[0]].strip(), name=d["name"]))
            if warning is not None:
                d["sites"][-1]["warning"] = warning
    unin = [(f, var, line) for (f, var), line in clint.uninit(path, tu).items()] if uninit else []
    out = dict(path=path, seg=seg, fp_hdr=hdr, functions=defs, unresolved=unresolved, uninit=unin,
               text=dict(text_metrics(text)), errors=tu.diagnostics_errors,
               warnings=None if warns is None else len(warns))
    if keep:
        out.update(tu=tu, scope=scope, toks=toks, by_line=by_line)
    return out


def _analyze_job(job):
    return analyze(*job)


def analyze_many(paths, uninit=False):
    warns = cwarn.collect([(p, None, None) for p in paths])
    jobs = [(p, seg_of(p), None, uninit, None, None, False, w) for p, w in zip(paths, warns)]
    if len(jobs) <= 2:
        return [_analyze_job(j) for j in jobs]
    with multiprocessing.get_context("spawn").Pool(min(os.cpu_count() or 4, len(jobs))) as pool:
        return pool.map(_analyze_job, jobs, chunksize=2)


# ---------------------------------------------------------------- ledger and exhaustion

def _shard(e):
    """Ledger file for event e: units.jsonl, or <seg>/<VRAM top 16 bits>.jsonl, so every event of one
    function lands in one shard in append order (shards stay far below GitHub's 50 MB warning)."""
    if e.get("type") == "unit":
        return os.path.join(LEDGER, "units.jsonl")
    return os.path.join(LEDGER, e["seg"], e["vram"][:4] + ".jsonl")


def load_events():
    """Unit events, then every shard in path order; each function's events keep ledger order."""
    if not os.path.isdir(LEDGER):
        return []
    units = os.path.join(LEDGER, "units.jsonl")
    paths = ([units] if os.path.exists(units) else []) + sorted(glob.glob(os.path.join(LEDGER, "*", "*.jsonl")))
    return [json.loads(line) for p in paths for line in open(p) if line.strip()]


def index_events(events, by_site=None, by_func=None):
    """(site key -> events, (seg, VRAM8) -> function-level events), each in ledger order (added to BY_SITE and
    BY_FUNC when given). BY_SITE also maps
    (seg, VRAM8) to the function's site events under every key its sites had (a site whose line changed is
    re-keyed, and carry copies its events to the new key): where `origin_unit` finds what they copy."""
    if by_site is None:
        by_site, by_func = collections.defaultdict(list), collections.defaultdict(list)
    for e in events:
        if e.get("type") == "quality":
            if e["site"]:
                by_site[e["site"]].append(e)
                by_site[(e["seg"], e["vram"])].append(e)
            else:
                by_func[(e["seg"], e["vram"])].append(e)
    return by_site, by_func


def load_units():
    """The ledger's unit records (units.jsonl), the only events `unit_events` reads."""
    p = os.path.join(LEDGER, "units.jsonl")
    return [json.loads(line) for line in open(p) if line.strip()] if os.path.exists(p) else []


class Shards:
    """`index_events` of the ledger read one shard at a time: `need(seg, vram)` indexes the shard holding
    that function's events (`_shard`: all of them share it) the first time a function in it is asked for,
    so a reader of a few functions skips most of the ledger."""

    def __init__(self):
        self.by_site, self.by_func, self.read = collections.defaultdict(list), collections.defaultdict(list), set()

    def need(self, seg, vram):
        p = _shard({"seg": seg, "vram": f"{vram:08X}"})
        if p not in self.read:
            self.read.add(p)
            if os.path.exists(p):
                with open(p) as f:
                    index_events((json.loads(line) for line in f if line.strip()), self.by_site, self.by_func)


def append_events(events):
    shards = collections.defaultdict(list)
    for e in events:
        shards[_shard(e)].append(e)
    for path, es in shards.items():
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "a", newline="\n") as f:
            f.writelines(json.dumps(e) + "\n" for e in es)


def unit_events(unit, events):
    if any(e.get("type") == "unit" and e.get("unit") == unit for e in events):
        return []
    return [{"type": "unit", "t": ledger.now(), "unit": unit, "commit": ledger.git("rev-parse", "HEAD").strip()}]


def event(unit, agent, fn, site, method, outcome, quirks=(), seconds=None, base=None, best=None, commit=None,
          note=None, model=None, new=None):
    return {"type": "quality", "t": ledger.now(), "unit": unit, "agent": agent, "seg": fn["seg"],
            "vram": f"{fn['vram']:08X}", "name": fn["name"], "file": fn["file"],
            "site": site["key"] if site else None, "kind": site["kind"] if site else None, "method": method,
            "outcome": outcome, "fp_local": fn["fp_local"], "fp_hdr": fn["fp_hdr"],
            "fp_hdr2": fn.get("fp_hdr2"), "quirks": list(quirks),
            "seconds": seconds, "base": base, "best": best, "commit": commit, "note": note,
            "model": model, "new": new}


_know = {}


def knowledge_after(name, t, unit=None):
    """Whether a knowledge/ido file committed after T names NAME (its current or func_ADDR name),
    entries filed by UNIT (frontmatter `unit`) aside: the event's own unit derived them from runs
    like it, so it already had the finding. Note text never stales: its top-8 hits matched
    unrelated broad entries and re-ran the same attempts."""
    if "times" not in _know:
        _know["times"] = ledger.knowledge_times()
        _know["newest"] = max((v for v in _know["times"].values() if v), default="")
    if _know["newest"] <= t:
        return False
    if "corpus" not in _know:
        _know["corpus"] = quirks.load()
    key = ("name", name)
    if key not in _know:
        _know[key] = ledger.related_knowledge(_know["corpus"], name, None)
    new = {p for p in _know[key] if (_know["times"].get(p) or "") > t}
    return bool(new) and not new <= own_knowledge(name, unit)


def own_knowledge(name, unit):
    """Repo-relative paths of the entries filed by UNIT that name NAME (its current or func_ADDR
    name, as `quirks.py func` matches)."""
    if not unit:
        return set()
    if "units" not in _know:
        _know["units"] = collections.defaultdict(list)
        for e in _know["corpus"].entries.values():
            if e.unit:
                _know["units"][e.unit].append(e)
    if not _know["units"].get(unit):
        return set()
    key = ("own", name, unit)
    if key not in _know:
        aliases = quirks.function_aliases(name, ledger.ROOT)
        _know[key] = {posix(os.path.relpath(str(e.path), ledger.ROOT)) for e in _know["units"][unit]
                      if aliases & set(e.functions)}
    return _know[key]


def hdr_fresh(e, now_fp):
    """Header part of an automatic method's freshness: the event's per-function `fp_hdr2` when
    both sides have one, else the whole-header `fp_hdr` (events recorded before fp_hdr2)."""
    if e.get("fp_hdr2") is not None and len(now_fp) > 2 and now_fp[2] is not None:
        return e["fp_hdr2"] == now_fp[2]
    return e["fp_hdr"] == now_fp[1]


def origin_unit(e, evs=()):
    """The unit whose agent produced E. A carried event (agent `carry`) holds an earlier result under
    the carrying unit: its producer is the uncarried event of the same method and time in EVS (for a
    site event, `index_events`' events of the function's every site key: a re-keyed site's carried
    events copy ones recorded under its earlier key), None when that is not among them."""
    if e.get("agent") != "carry":
        return e.get("unit")
    return next((x.get("unit") for x in evs
                 if x.get("agent") != "carry" and x["method"] == e["method"] and x["t"] == e["t"]), None)


def fresh(e, now_fp, name, evs=()):
    """NOW_FP = (fp_local, fp_hdr[, fp_hdr2]). Knowledge stales an agent method only through the
    function's name, never through its note (a retry must name what is new instead: `record`'s
    `new=` gate). An entry filed by the unit that produced the event (`origin_unit` over EVS) and
    naming the function does not stale it (`own_knowledge`)."""
    if e["fp_local"] != now_fp[0]:
        return False
    if e["method"] in AUTO:
        return hdr_fresh(e, now_fp)
    return not knowledge_after(name or e["name"], e["t"], origin_unit(e, evs))


def mark(evs, method, now_fp, name, origins=None):
    """('✓' | 'stale' | '—', newest event of METHOD or None, whether it is fresh). Newest by `t`
    (ties: ledger order): carried events keep their original time, so one appended after a later
    agent event must not win. ORIGINS: the events `origin_unit` searches (default EVS)."""
    e = None
    for x in evs:
        if x["method"] == method and (e is None or x["t"] >= e["t"]):
            e = x
    if e is None:
        return "—", None, False
    if not fresh(e, now_fp, name, evs if origins is None else origins):
        return "stale", e, False
    return ("—" if e["outcome"] == "blocked" else "✓"), e, True


def ladder(site, events, now_fp, origins=None):
    """dict(done, next, marks={method: mark}, kept) of one site. ORIGINS: `mark`'s."""
    evs = [e for e in events if e.get("site") == site["key"]]
    kind, name = site["kind"], site.get("name")
    marks, last = {}, {}
    for m in dict.fromkeys([*LADDER[kind], *(e["method"] for e in evs)]):
        marks[m], last[m], _ = mark(evs, m, now_fp, name, origins)
    term = {"dead-if": "classify", "goto": "goto-hand", "warning": "retype"}.get(kind)
    kept = bool(term) and marks.get(term) == "✓" and last[term]["outcome"] == "kept"
    shown = {m: marks[m] for m in LADDER[kind]}
    if kind == "proto-type":
        return dict(done=False, next="views", marks=shown, kept=False)
    if any(marks[m] == "✓" and last[m]["outcome"] == "hit" for m in marks):
        return dict(done=False, next="apply", marks=shown, kept=kept)
    need = (LADDER[kind][:3] if kind == "dead-if" else (term,)) if kept else LADDER[kind]
    missing = [m for m in need if marks[m] != "✓"]
    return dict(done=not missing, next=missing[0] if missing else None, marks=shown, kept=kept)


def exhausted(site, events, now_fp):
    """(done, next method or None, {method: '✓'|'stale'|'—'}) of SITE under EVENTS at fingerprints
    NOW_FP = (fp_local, fp_hdr)."""
    r = ladder(site, events, now_fp)
    return r["done"], r["next"], r["marks"]


def function_state(fn, by_site, by_func):
    """dict(done, next, review, reconstruct, sites=[(site, ladder)], open=[(site, ladder)], waived, fake):
    FAKE = its FAKE-kind sites; such a function is never done (next=retry once nothing else is missing)."""
    fp, name, fk = (fn["fp_local"], fn["fp_hdr"], fn.get("fp_hdr2")), fn["name"], (fn["seg"], f"{fn['vram']:08X}")
    fevs = by_func.get(fk, [])
    review = mark(fevs, "review", fp, name)[0]
    _, ve, vf = mark(fevs, "views", fp, name)
    waived = vf and ve["outcome"] == "blocked" and bool(ve["note"])
    sites = [(s, ladder(s, by_site.get(s["key"], []), fp, by_site.get(fk))) for s in fn["sites"]]
    open_ = [(s, r) for s, r in sites if not r["done"] and not (s["kind"] == "proto-type" and waived)]
    rec = (mark(fevs, "reconstruct", fp, name)[0]
           if sum(not r["kept"] for s, r in sites if s["kind"] != "warning") >= 3 else None)
    nxt = ("review" if review != "✓" else open_[0][1]["next"] if open_
           else "reconstruct" if rec not in (None, "✓") else None)
    fake = sum(s["kind"] in FAKE_KINDS for s in fn["sites"])
    if nxt is None and fake:
        nxt = "retry"  # the FAKE queue never ends: rank rotates the function back in
    return dict(done=nxt is None, next=nxt, review=review, reconstruct=rec, sites=sites, open=open_, waived=waived,
                fake=fake)


# ---------------------------------------------------------------- sweep

_seq = itertools.count(1)
_lock = threading.Lock()
_base_uninit = {}
_tools = {}
_cache_stats = collections.Counter()


def job_dir():
    d = os.path.join(SCRATCH, "sweep", f"{os.getpid()}_{next(_seq)}")
    os.makedirs(d, exist_ok=True)
    return d


def cleanup(d, copy):
    shutil.rmtree(d, ignore_errors=True)
    obj = os.path.join(ROOT, "build", ".scratch", copy.replace("/", "_") + ".o")
    if os.path.exists(obj):
        os.remove(obj)


def fdiff(copy, src):
    # --reloc-ok: a copy reaching the same addresses through other symbol names (split splat
    # labels) is a match: same instructions, same linked ROM (`RELOC-EQUIV OK`, exit 0)
    return subprocess.run(script_argv("tools/fdiff.sh", "--reloc-ok", copy, src), cwd=ROOT,
                          capture_output=True).returncode


def base_uninit(src):
    """`clint.uninit` pairs of SRC, the base every check's new pairs are diffed against (once per src)."""
    with _lock:  # one libclang user at a time
        if src not in _base_uninit:
            _base_uninit[src] = set(clint.uninit(src))
        return _base_uninit[src]


def new_uninit(copy, src):
    base = base_uninit(src)
    with _lock:
        return set(clint.uninit(copy)) - base


def tools_digest():
    """sha1 of CACHE_TOOLS (once per process)."""
    if "d" not in _tools:
        h = hashlib.sha1()
        for p in CACHE_TOOLS:
            with open(os.path.join(ROOT, p), "rb") as f:
                h.update(p.encode() + b"\0" + f.read() + b"\0")
        _tools["d"] = h.hexdigest()
    return _tools["d"]


def cacheable(an, path, src):
    """Whether checks of AN's functions (PATH a copy of SRC) may use the sweep check cache: an
    analysis with its scope (`analyze(keep=True)`) and no parse error, outside libultra (-O3 files
    may optimise across functions), and no shadow header beside a copy (clang's parse would not see
    the headers its compile uses)."""
    return ("scope" in an and not an["errors"] and "/libultra/" not in src
            and (path == src or not shadow_headers.shadowed(path)))


def reach_digest(an, fn, path, src, lines):
    """sha1 of every compile input of FN beyond its own lines, or None when unknown: the top-level
    declarations its tokens reach (`Scope.closure`, texts per file; PATH's own as `<self>`), whether
    each of PATH's precedes FN, the `#pragma`/`#undef` lines above FN, FN's uninit pairs in SRC (what
    check() diffs against), SRC (make flags) and FN's name, SWEEP_CACHE_VERSION and CACHE_TOOLS. A
    `##` macro in the closure leaves its reach incomplete: None."""
    scope = an["scope"]
    cl = scope.closure(body_names(an["by_line"], fn))
    if scope.pasted(cl):
        return None
    h = hashlib.sha1()
    for part in (f"sweep-cache-v{SWEEP_CACHE_VERSION}", tools_digest(), src, fn["name"]):
        h.update(part.encode() + b"\0")
    for name, vals in sorted(cl.items()):
        # PATH as `<self>` before ordering: a copy's path sorts before include/, the src path after it
        for f, text in sorted(("<self>" if f == path else f, text) for f, text in vals):
            h.update(f"{name}\0{f}\0{text}\0".encode("utf-8", "replace"))
        for c in scope.idx[name]:
            if rel(os.path.join(ROOT, c.location.file.name)) == path:
                h.update(f"{name}\0{c.extent.start.line < fn['line']}\0".encode())
    for line in lines[:fn["line"] - 1]:
        if PP_STATE.match(line) and "GLOBAL_ASM" not in line:
            h.update(line.strip().encode("utf-8", "replace") + b"\0")
    h.update(repr(sorted(v for f, v in base_uninit(src) if f == fn["name"])).encode())
    return h.hexdigest()


def cached_check(key, read, fn, *args):
    """FN(*ARGS) through the sweep check cache: the stored result of KEY when READ and present, else
    FN's, stored unless it is a recipe hit's variant text (a hit is rescanned, so the text written
    to hits/ is always the current file's). A ScanError propagates and stores nothing."""
    p = os.path.join(SCRATCH, "sweep-cache", key[:2], key + ".json")
    if read:
        try:
            with open(p) as f:
                r = json.load(f)["result"]
            with _lock:
                _cache_stats["cached"] += 1
            return r
        except (OSError, ValueError, KeyError):
            pass
    r = fn(*args)
    if r is not UNSURE and not isinstance(r, str):
        os.makedirs(os.path.dirname(p), exist_ok=True)
        fd, tmp = tempfile.mkstemp(dir=os.path.dirname(p), suffix=".tmp")
        with os.fdopen(fd, "w", newline="\n") as f:
            json.dump({"result": r}, f)
        try:
            os.replace(tmp, p)  # atomic: concurrent sweeps may store the same key
        except OSError:  # a concurrent reader holds P open (Windows): it already stores this result
            os.remove(tmp)
    return r


class _Unsure:
    """A check that got no answer (dkd failure, killed job): false like a miss, so the sweep records
    what it always did, but never stored in the sweep check cache."""

    def __bool__(self):
        return False

    def __repr__(self):
        return "UNSURE"


UNSURE = _Unsure()
NO_ANSWER = 125  # exit status of a dkd-level failure (tools/dkd/client.py); 128+ a killed job


def check(text, path, src, uninit=True):
    """Whole-object match of TEXT as a copy of PATH (fdiff exit 0) without a new uninitialised read;
    UNSURE when fdiff got no answer (exit 125+)."""
    d = job_dir()
    copy = rel(os.path.join(d, os.path.basename(path)))
    open(os.path.join(ROOT, copy), "w", newline="\n").write(text)
    try:
        rc = fdiff(copy, src)
        if rc >= NO_ANSWER:
            return UNSURE
        return rc == 0 and not (uninit and new_uninit(copy, src))
    finally:
        cleanup(d, copy)


def cond_check(text, body, path, src, func):
    d = job_dir()
    bf = rel(os.path.join(d, "body.c"))
    open(os.path.join(ROOT, bf), "w", newline="\n").write(body)
    try:
        r = subprocess.run(dk_argv("python3", "tools/deadsweep.py", "score", path, src, func, "--body", bf),
                           cwd=ROOT, capture_output=True, text=True)
    finally:
        shutil.rmtree(d, ignore_errors=True)
    if r.returncode >= NO_ANSWER:
        return UNSURE
    m = re.search(r" full=(\d+) ", r.stdout)
    return bool(m) and m.group(1) == "0" and check(text, path, src)


class ScanError(Exception):
    """A variants.py scan that did not complete (dkd error, crash, no JSON): not a negative search."""


def recipe_check(text, path, src, func, recipes=None):
    """Text of the first tools/variants.py recipe variant of FUNC in TEXT (a copy of PATH) that passes
    check(), or None when the scan completed without one. The scan scores every variant (`--max 0`):
    a None is a complete negative search; UNSURE when a variant's check got no answer. Raises
    ScanError when the scan itself failed (non-zero exit, missing or unreadable JSON), with the
    command's last output lines."""
    d = job_dir()
    copy = rel(os.path.join(d, os.path.basename(path)))
    open(os.path.join(ROOT, copy), "w", newline="\n").write(text)
    js = os.path.join(d, "v.json")
    try:
        rs = ["--recipes", ",".join(recipes)] if recipes else []
        r = subprocess.run(dk_argv("python3", "tools/variants.py", "scan", copy, src, func, *rs, "--max", "0",
                                   "-j", "2", "--out", rel(os.path.join(d, "zeros")), "--json", rel(js)),
                           cwd=ROOT, capture_output=True, text=True)
        tail = " | ".join(((r.stdout or "") + (r.stderr or "")).strip().splitlines()[-3:])
        if r.returncode != 0:
            raise ScanError(f"{func}: variants scan exit {r.returncode}: {tail}")
        try:
            rows = json.load(open(js))
        except (OSError, ValueError) as ex:
            raise ScanError(f"{func}: variants scan wrote no readable JSON ({ex}): {tail}") from None
        unsure = False
        for row in rows:
            if row.get("path"):
                t = open(os.path.join(ROOT, row["path"]), encoding="utf-8", errors="replace").read()
                ok = check(t, path, src)
                if ok:
                    return t
                unsure = unsure or ok is UNSURE
        return UNSURE if unsure else None
    finally:
        cleanup(d, copy)


def apply(lines, edits, lo=0, hi=None):
    """Lines LO..HI joined, with EDITS {index: replacement or None (delete)}."""
    return "\n".join(edits.get(i, l) for i, l in enumerate(lines[:hi]) if i >= lo and edits.get(i, l) is not None)


def untag(line):
    code, cm = split_comment(line)
    return code.rstrip() if "FAKE" in cm else line


def remove_edit(site, lines, fn):
    """{line index: replacement or None} deleting / neutralising SITE, or None when it has no removal."""
    idx = site["lines"]
    if not all(fn["line"] - 1 <= i < fn["end"] for i in idx):
        return None
    l = lines[idx[0]]
    if site["kind"] == "do-while0":
        if len(idx) == 2:
            return {i: None for i in idx}
        return {idx[0]: None} if DO_LINE.match(split_comment(l)[0]) else None
    if site["kind"] == "volatile" and "volatile " in split_comment(l)[0]:
        return {idx[0]: untag(l.replace("volatile ", "", 1))}
    if site["kind"] == "dead-if" and GUARD.match(l):
        return {idx[0]: None}
    if site["tagged"] and (VOID.match(l) or dead_store(l)):
        return {idx[0]: None}
    return None


def combos(items):
    n, out, seen = len(items), [tuple(items)], set()
    if n > 1:
        out += [(x,) for x in items]
    if n > 2:
        out += list(itertools.combinations(items, 2))
    if 3 <= n <= 6:
        out += list(itertools.combinations(items, 3))
    for c in out:
        k = frozenset(s["key"] for s, _ in c)
        if k not in seen:
            seen.add(k)
            yield c


def plain_edits(site, lines):
    """{line index: rewritten line} per PLAIN rule that changes SITE's line (its `// FAKE` comment
    dropped, any other comment kept)."""
    i = site["lines"][0]
    code, cm = split_comment(lines[i])
    tail = "" if "FAKE" in cm or not cm else " " + cm
    return [{i: new.rstrip() + tail} for rx, rep in PLAIN for new in [rx.sub(rep, code)] if new != code]


def plain_rewrites(site, lines):
    """Whole-file texts of `plain_edits`."""
    return [apply(lines, e) for e in plain_edits(site, lines)]


def merged(group):
    out = {}
    for _, e in group:
        out.update(e)
    return out


def annotate_reach(an, path, src, lines):
    """Set every function's `reach` (`reach_digest`, None when AN is not `cacheable` or the function
    has no sweep site), so the TU can be dropped before planning."""
    ok = cacheable(an, path, src)
    for fn in an["functions"]:
        swept = any(s["kind"] != "warning" for s in fn["sites"])
        fn["reach"] = reach_digest(an, fn, path, src, lines) if ok and swept else None


def plan_file(an, path, src, pool, read_cache=True):
    """Submit every sweep candidate of one file: dict(an, path, src, jobs=[(method, keys, future or
    classify futures, variant text)], tried={(key, method): note of a method run without a hit}).
    A check of an edit inside one function with a `reach` digest (`annotate_reach`) goes through the
    sweep check cache (`cached_check`, keyed by that digest, the method and the function's edited
    lines); READ_CACHE false runs every check (storing the results)."""
    lines = open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read().split("\n")
    jobs, tried = [], {}
    if any("reach" not in fn for fn in an["functions"]):
        annotate_reach(an, path, src, lines)

    def run(method, fn, edits, check_fn, *args):
        """A future of CHECK_FN(*ARGS), the check of EDITS to FN's lines."""
        lo, hi = fn["line"] - 1, fn["end"]
        if fn["reach"] is not None and all(lo <= i < hi for i in edits):
            key = hashlib.sha1(f"{fn['reach']}\0{method}\0{apply(lines, edits, lo, hi)}".encode(
                "utf-8", "replace")).hexdigest()
            return pool.submit(cached_check, key, read_cache, check_fn, *args)
        return pool.submit(check_fn, *args)

    def submit(method, group, fn, edits, check_fn, *args):
        text = apply(lines, edits)
        jobs.append((method, [s["key"] for s, _ in group], run(method, fn, edits, check_fn, text, *args), text))

    for fn in an["functions"]:
        sites = [s for s in fn["sites"] if s["kind"] != "warning"]  # retype is an agent method
        if not sites:
            continue
        rem = [(s, e) for s in sites if (e := remove_edit(s, lines, fn)) is not None]
        for c in combos(rem) if rem else ():
            submit("remove", c, fn, merged(c), check, path, src)
        flips = 0
        for rs in ([rem] + ([[x] for x in rem] if len(rem) > 1 else [])) if rem else ():
            base = merged(rs)
            for i in range(fn["line"] - 1, fn["end"]):
                if i in base or "// FAKE" in lines[i]:
                    continue
                for rx, rep in FLIPS:
                    if rx.search(lines[i]):
                        ed = {**base, i: rx.sub(rep, lines[i], count=1)}
                        submit("cond", rs, fn, ed, cond_check, apply(lines, ed, fn["line"] - 1, fn["end"]),
                               path, src, fn["name"])
                        flips += 1
        for s, _ in rem:
            tried[(s["key"], "remove")] = None
            tried[(s["key"], "cond")] = None if flips else "no flips"
        removable = {s["key"] for s, _ in rem}
        for s in sites:  # no edit to try still records the rung: else it stays stale after a header change
            if "remove" in LADDER[s["kind"]] and s["key"] not in removable:
                tried[(s["key"], "remove")] = tried[(s["key"], "cond")] = "no removal"
            if s["kind"] == "dead-if" and not GUARD.match(lines[s["lines"][0]]):
                tried[(s["key"], "classify")] = "no guard"
        first_plain = {}  # site key -> (site, its first plain edit): a recipe base
        for s in sites:
            i = s["lines"][0]
            if s["kind"] in PLAIN_KINDS:
                edits = plain_edits(s, lines)
                for e in edits:
                    submit("plain", [(s, None)], fn, e, check, path, src)
                if edits:
                    first_plain[s["key"]] = (s, edits[0])
                tried[(s["key"], "plain")] = None if edits else "no rewrite"
            m = GUARD.match(lines[i])
            if s["kind"] == "dead-if" and m:
                cands = [v for v, ln in fn["int_locals"] if ln < s["line"] and not re.search(rf"\b{re.escape(v)}\b", m.group(2))]
                cands = list(dict.fromkeys(cands))[:3]
                tried[(s["key"], "classify")] = None if cands else "no local"
                if cands:
                    eds = [{i: f"{m.group(1)}if ({v}) {{}}"} for v in cands]
                    futs = [run("classify", fn, e, check, apply(lines, e), path, src, False) for e in eds]
                    jobs.append(("classify", [s["key"]], futs, None))
        # recipe: natural respellings of the function around each removal / plain rewrite
        bases = []
        if rem:
            bases.append(([s for s, _ in rem], merged(rem)))
            if len(rem) > 1:
                bases += [([x[0]], merged([x])) for x in rem]
        bases += [([s], e) for s, e in first_plain.values()]
        for group, edits in bases:
            submit("recipe", [(s, None) for s in group], fn, edits, recipe_check, path, src, fn["name"])
        based = {s["key"] for group, _ in bases for s in group}
        for s in sites:
            if "recipe" in LADDER[s["kind"]]:
                tried[(s["key"], "recipe")] = None if s["key"] in based else "no removal"
    return dict(an=an, path=path, src=src, jobs=jobs, tried=tried)


def write_hit(seg, src, text):
    stem = os.path.splitext(os.path.basename(src))[0]
    d = os.path.join(SCRATCH, "hits")
    os.makedirs(d, exist_ok=True)
    for n in itertools.count(1):
        p = os.path.join(d, f"{seg}_{stem}_{n}.c")
        if not os.path.exists(p):
            open(p, "w", newline="\n").write(text)
            return rel(p)


def finish(plan):
    """({(key, method): [outcome, note]}, [(keys, method, hit text)], checks run) once PLAN's futures are done.
    A recipe scan that failed (ScanError) records nothing for its keys unless another scan hit them;
    the failures go to PLAN["failed"] as (keys, message)."""
    out = {k: ["nohit", note] for k, note in plan["tried"].items()}
    hits, checks, failed = [], 0, []
    for method, keys, fut, text in plan["jobs"]:
        if method == "classify":
            rs = [f.result() for f in fut]
            checks += len(rs)
            out[(keys[0], method)] = ["kept", "class 1"] if any(rs) else ["nohit", "class 2"]
            continue
        checks += 1
        try:
            r = fut.result()
        except ScanError as ex:
            failed.append((keys, str(ex)))
            continue
        if r:
            hits.append((keys, method, r if method == "recipe" else text))  # recipe: the matching variant
            for k in keys:
                out[(k, method)] = ["hit", None]
    for keys, _ in failed:
        for k in keys:
            if out.get((k, "recipe"), ["hit"])[0] != "hit":
                del out[(k, "recipe")]
    plan["failed"] = failed
    return out, hits, checks


def cmd_sweep(a):
    if a.copy_of and len(a.files) != 1:
        sys.exit("quality: --copy-of takes exactly one copy")
    if a.record and not a.unit:
        sys.exit("quality: --record needs --unit")
    t0, plans, events, todo = time.time(), [], [], []
    nchecks = nhits = nfail = 0
    for f in a.files:  # every analysis first: libclang only on this thread, --func checked before any check
        path = rel(f)
        src = rel(a.copy_of) if a.copy_of else path
        an = analyze(path, seg_of(src), src=src, keep=True)
        require_resolved([an])
        if a.func:
            an["functions"] = [fn for fn in an["functions"] if fn["name"] in a.func]
        annotate_reach(an, path, src, open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read().split("\n"))
        for k in ("tu", "scope", "toks", "by_line"):
            an.pop(k)
        todo.append((path, src, an))
    missing = sorted(set(a.func) - {fn["name"] for _, _, an in todo for fn in an["functions"]})
    if missing:
        sys.exit(f"quality: --func {', '.join(missing)}: not defined in {', '.join(p for p, _, _ in todo)}")
    _cache_stats.clear()
    with ThreadPoolExecutor(a.j) as pool:
        for path, src, an in todo:
            for s in (s for fn in an["functions"] for s in fn["sites"] if s["kind"] == "warning"):
                print(f"WARN {s['key']} line {s['line']} [W{s['warning']}]")  # keys of the copy's warning sites
            if not any(s["kind"] != "warning" for fn in an["functions"] for s in fn["sites"]):
                print(f"{path}: no sites")
                continue
            rc = fdiff(path, src)
            if rc != 0:
                print(f"SKIP {path}: does not match before the sweep (fdiff exit {rc})")
                continue
            plans.append(plan_file(an, path, src, pool, read_cache=not a.no_cache))
        for p in plans:
            out, hits, checks = finish(p)
            an = p["an"]
            sites = {s["key"]: (fn, s) for fn in an["functions"] for s in fn["sites"] if s["kind"] != "warning"}
            print(f"{p['path']}: {len(sites)} sites, {checks} checks, {len(hits)} hits")
            for keys, msg in p["failed"]:
                print(f"RECIPE-FAIL {','.join(keys)} {msg}")
            nfail += len(p["failed"])
            for keys, method, text in hits:
                hp = write_hit(an["seg"], p["src"], text)
                print(f"HIT {','.join(keys)} {method} {hp}")
            for (key, method), (outcome, note) in sorted(out.items(), key=lambda x: (sites[x[0][0]][1]["line"], x[0])):
                print(f"  {key} {method} {outcome}" + (f" ({note})" if note else ""))
                fn, s = sites[key]
                events.append(event(a.unit, "sweep", dict(fn, file=p["path"]), s, method, outcome, note=note))
            nchecks += checks
            nhits += len(hits)
    print(f"sweep: {len(plans)} files, {nchecks} checks ({_cache_stats['cached']} from the check cache), "
          f"{nhits} hits in {time.time() - t0:.0f}s"
          + (f", {nfail} recipe scans FAILED (their sites' recipe rung not recorded)" if nfail else ""))
    if a.record:
        ev = unit_events(a.unit, load_events()) + events
        append_events(ev)
        print(f"recorded {len(events)} events to {rel(LEDGER)}")
    if nfail:
        sys.exit(1)


# ---------------------------------------------------------------- record

def parse_line(line):
    toks = shlex.split(line)
    if len(toks) < 3:
        raise ValueError("need <key> <method> <outcome> [field=value...]")
    opts = dict(quirks=[], seconds=None, base=None, best=None, commit=None, note=None, new=None)
    for t in toks[3:]:
        k, eq, v = t.partition("=")
        if not eq or k not in opts:
            raise ValueError(f"unknown field {t!r}")
        if k == "quirks":
            opts[k] = [q for q in v.split(",") if q]
        elif k in ("seconds", "base", "best"):
            if not re.fullmatch(r"\d+", v):
                raise ValueError(f"{k} must be an integer")
            opts[k] = int(v)
        else:
            opts[k] = v
    return toks[0], toks[1], toks[2], opts


def validate(key, method, outcome, o):
    """Error message for one record line's method/outcome/evidence rules, or None."""
    fk, sk = FUNC_KEY.match(key), SITE_KEY.match(key)
    note = o["note"] or ""
    if not fk and not sk:
        return f"bad key {key!r} (<seg>:<VRAM8>:<kind>:<hash>[#n] or func:<seg>:<name>)"
    if sk and sk.group(3) not in KINDS:
        return f"unknown site kind {sk.group(3)!r}"
    if method not in METHODS:
        return f"unknown method {method!r} (one of {' '.join(METHODS)})"
    if outcome not in OUTCOMES:
        return f"unknown outcome {outcome!r} (one of {' '.join(OUTCOMES)})"
    if method in FUNC_ONLY and not fk:
        return f"{method} is function-level: key func:<seg>:<name>"
    warn_site = bool(sk) and sk.group(3) == "warning"
    if warn_site and method != "retype":
        return "warning sites take only retype"
    if method == "retype":
        if not warn_site:
            return "retype needs a warning site key"
        if outcome not in ("fixed", "kept", "blocked"):
            return "retype outcome is fixed, kept or blocked"
        if outcome == "kept" and not re.search(r"\bfdiff=[13]\b", note):
            return "retype kept needs note with fdiff=<1|3> of the attempted fix"
        if outcome == "blocked" and not note.strip():
            return "retype blocked needs a note naming the missing header/owner change"
    if fk and method not in FUNC_ONLY and method != "reconstruct":
        return f"{method} needs a site key"
    if outcome == "kept" and method != "retype" and not ((method == "classify" and "class 1" in note) or
                                                         (method == "goto-hand" and "Q0591" in note)):
        return "kept is only for classify (note \"class 1\"), goto-hand (note citing Q0591) or retype"
    if method == "diagnose" and not o["quirks"]:
        return "diagnose needs quirks=Q1,Q2"
    if method == "permute" and (o["base"] is None or o["best"] is None
                                or ((o["seconds"] or 0) < 600 and o["best"] != 0)):
        return "permute needs base= and best=, and seconds>=600 unless best=0 (a zero score settles it)"
    if method == "review":
        if outcome not in ("fixed", "nohit", "blocked"):
            return "review outcome is fixed, nohit or blocked"
        missing = [c + "=" for c in CHECKLIST if not re.search(rf"(?<![\w-]){c}=", note)]
        if missing:
            return "review note lacks " + " ".join(missing)
    return None


class Resolver:
    """Finds the function (and site) a record key names in the C files at HEAD, else at BASE."""

    def __init__(self, base):
        self.revs = ["HEAD"] + ([base] if base else [])
        self.cache, self.hdrs = {}, {}

    def analysis(self, path, seg, rev):
        if (path, rev) not in self.cache:
            text = subprocess.run(["git", "show", f"{rev}:{path}"], cwd=ROOT, capture_output=True, text=True).stdout
            if rev == "HEAD":  # HEAD's text with the working-tree headers, as sweeps and status see it
                self.cache[(path, rev)] = analyze(path, seg, text=text)
            else:
                if rev not in self.hdrs:
                    self.hdrs[rev] = rev_headers(rev)
                self.cache[(path, rev)] = analyze(path, seg, text=text, hdrs=self.hdrs[rev], rev=rev)
        return self.cache[(path, rev)]

    def files(self, seg, names, rev):
        r = subprocess.run(["git", "grep", "-l", "-w", "-F", *sum((["-e", n] for n in names), []), rev, "--",
                            f"src/{seg}"], cwd=ROOT, capture_output=True, text=True)
        paths = [line.split(":", 1)[1] for line in r.stdout.splitlines()]
        return [p for p in paths if os.path.dirname(p) == f"src/{seg}" and p.endswith(".c")]

    def find(self, key):
        """(fn with file, site or None) or an error message."""
        fk, sk = FUNC_KEY.match(key), SITE_KEY.match(key)
        seg = (fk or sk).group(1)
        if not os.path.isdir(os.path.join(ROOT, "src", seg)):
            return f"unknown segment {seg!r}"
        vram = int(sk.group(2), 16) if sk else None
        names = [fk.group(2)] if fk else names_at(seg, vram)
        for rev in self.revs:
            for path in self.files(seg, names, rev):
                an = self.analysis(path, seg, rev)
                for fn in an["functions"]:
                    if fk and fn["name"] == fk.group(2):
                        if fn["vram"] is None:
                            return f"cannot resolve {fn['name']} ({path})"
                        return dict(fn, file=path), None
                    if sk and fn["vram"] == vram:
                        s = next((s for s in fn["sites"] if s["key"] == key), None)
                        if s:
                            return dict(fn, file=path), s
        where = " or ".join(self.revs)
        return f"no {'C function' if fk else 'site'} {key} at {where}"


AGENT_ID = re.compile(r"[A-Za-z0-9_]{1,48}(\.[A-Za-z0-9_]{1,48}){0,3}")  # subagents: `Clean12E800.SnXxx`


MODEL_SEL = re.compile(r"[\w.-]+/[\w.-]+(:\w+)?")  # provider/model[:thinking level]


def retry_error(ev, by_site, by_func, unit, agent):
    """Error text when EV is a HARD-method attempt without `new=` on a site (function, for
    reconstruct) that another unit or agent already tried with that method, else None. A re-record
    of UNIT/AGENT's own attempt (merge_record.py at the merge commit) is exempt."""
    if ev["method"] not in HARD or ev.get("new"):
        return None
    prior = by_func[(ev["seg"], ev["vram"])] if ev["method"] == "reconstruct" else by_site[ev["site"]]
    prior = [e for e in prior if e["method"] == ev["method"] and e.get("agent") != "sweep"]
    if not prior or any((e.get("unit"), e.get("agent")) == (unit, agent) for e in prior):
        return None
    return (f"tried before ({len(prior)} earlier events): "
            f'add new="<what this attempt tried that earlier ones did not>"')


def cmd_record(a):
    if not AGENT_ID.fullmatch(a.agent):
        sys.exit(f"quality: bad agent name {a.agent!r}")
    if a.model is not None and not MODEL_SEL.fullmatch(a.model):
        sys.exit("quality: bad model selector")
    src = sys.stdin if a.batch == "-" else open(a.batch)
    rows, errors = [], []
    for n, line in enumerate(src.read().split("\n"), 1):
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        try:
            key, method, outcome, o = parse_line(line)
        except ValueError as ex:
            errors.append(f"line {n}: {ex}")
            continue
        err = validate(key, method, outcome, o)
        if err:
            errors.append(f"line {n}: {key} {method}: {err}")
        else:
            rows.append((n, key, method, outcome, o))
    res, events, numbered = Resolver(a.base), [], []
    for n, key, method, outcome, o in rows if not errors else ():
        found = res.find(key)
        if isinstance(found, str):
            if a.skip_missing and (found.startswith("no site") or found.startswith("no C function")):
                print(f"record: skipped line {n}: {key} (no site)", file=sys.stderr)
                continue
            errors.append(f"line {n}: {found}")
            continue
        fn, site = found
        events.append(event(a.unit, a.agent, fn, site, method, outcome, model=a.model, **o))
        numbered.append((n, key))
    old = load_events()
    by_site, by_func = index_events(old)
    for (n, key), ev in zip(numbered, events):
        err = retry_error(ev, by_site, by_func, a.unit, a.agent)
        if err:
            errors.append(f"line {n}: {key} {ev['method']}: {err}")
    if errors:
        for e in errors:
            print(f"record: {e}", file=sys.stderr)
        print("record: nothing written", file=sys.stderr)
        sys.exit(1)
    if a.dry_run:
        print(f"would record {len(events)} events (unit {a.unit}) to {rel(LEDGER)}")
        return
    append_events(unit_events(a.unit, old) + events)
    print(f"recorded {len(events)} events (unit {a.unit}) to {rel(LEDGER)}")


# ---------------------------------------------------------------- worker models

def models_path():
    """drafts/quality/models.jsonl: {unit, agent, model, src} rows, the worker model of one agent in
    one unit for events recorded without `model` (load_events reads only the shards, not this file)."""
    return os.path.join(LEDGER, "models.jsonl")


def load_models():
    """{(unit, agent): model selector}, {} when there is no sidecar."""
    if not os.path.exists(models_path()):
        return {}
    with open(models_path()) as fh:
        rows = [json.loads(line) for line in fh if line.strip()]
    return {(r["unit"], r["agent"]): r["model"] for r in rows}


def cmd_backfill_models(a):
    index, have, first = ledger.transcripts(a.sessions), load_models(), {}
    for e in load_events():
        if e.get("type") != "quality" or e.get("agent") in ("sweep", "carry"):
            continue
        k = (e["unit"], e["agent"])
        if k not in have and (k not in first or e["t"] < first[k]):
            first[k] = e["t"]
    rows, window = [], datetime.timedelta(hours=36)
    for (unit, agent), t in sorted(first.items(), key=lambda kv: kv[1]):
        ts, leaf = ledger._when(t), agent.rsplit(".", 1)[-1]
        cands = [(s, m) for name, runs in index.items() if re.fullmatch(re.escape(leaf) + r"(-\d+)?", name)
                 for s, m in runs if s <= ts and ts - s <= window]
        if cands:
            rows.append({"unit": unit, "agent": agent, "model": max(cands)[1], "src": "transcript"})
    if rows and not a.dry_run:
        os.makedirs(LEDGER, exist_ok=True)
        with open(models_path(), "a", newline="\n") as f:
            f.writelines(json.dumps(r, sort_keys=True) + "\n" for r in rows)
    print(f"filled {len(rows)} of {len(first)} agent units ({len(first) - len(rows)} without a transcript)"
          + (" (dry run)" if a.dry_run else ""))


# ---------------------------------------------------------------- status / rank / report

def grep_files(name):
    r = subprocess.run(["git", "grep", "-l", "-w", "-F", name, "--", "src"], cwd=ROOT, capture_output=True, text=True)
    return [p for p in r.stdout.split() if p.endswith(".c") and "/libultra/" not in p]


def cmd_status(a):
    files = [rel(a.file)] if a.file else grep_files(a.func) if a.func else clint.src_files()
    ans = analyze_many(files)
    require_resolved(ans)
    by_site, by_func = index_events(load_events())
    for an in ans:
        fns = [fn for fn in an["functions"] if not a.func or fn["name"] == a.func]
        if not fns:
            continue
        states = [(fn, function_state(fn, by_site, by_func)) for fn in fns]
        print(f"{an['path']}: {len(fns)} functions ({sum(st['done'] for _, st in states)} EXHAUSTED), "
              f"{sum(len(fn['sites']) for fn in fns)} sites")
        for fn, st in states:
            print(f"{fn['name']} {fn['seg']}:{fn['vram']:08X} line {fn['line']} review={st['review']}"
                  + (f" reconstruct={st['reconstruct']}" if st["reconstruct"] else "")
                  + (" EXHAUSTED" if st["done"] else f" OPEN next={st['next']}"))
            for s, r in st["sites"]:
                state = ("EXHAUSTED" if r["done"] else "WAIVED (views blocked)"
                         if s["kind"] == "proto-type" and st["waived"] else f"OPEN next={r['next']}")
                marks = " ".join(f"{m}={v}" for m, v in r["marks"].items())
                code = f"[W{s['warning']}] {s['code']}"[:100] if s["kind"] == "warning" else s["code"][:70]
                print(f"  {s['key']} line {s['line']} {s['kind']} {marks} {state} | {code}")


HACK_KINDS = set(KINDS) - {"warning", "proto-type"}
LEVEL_RANK = {"minimal": 0, "low": 0, "medium": 1, "high": 2, "xhigh": 3, "max": 3}
WEAK_MODELS = ("flash", "haiku")


def strength(sel):
    """Strength of one attempt by model selector provider/model[:level]: 0 for flash/haiku models,
    else its thinking level's LEVEL_RANK; 1 when the selector or its level is unknown."""
    if not sel:
        return 1
    model, _, level = sel.partition(":")
    if any(w in model.lower() for w in WEAK_MODELS):
        return 0
    return LEVEL_RANK.get(level, 1)


def attempts(fn, by_site, by_func, models):
    """dict(best, units, strong, last) over the HARD-method agent events on FN's hack sites plus its
    reconstruct events: per attempting unit (a carried event counts for the unit and agent of the
    event it copies) the strongest model, `best` the strongest unit (-1: none), `units` their
    count, `strong` the units at strength 3, `last` the newest counted event's time ("": none; a
    carried event keeps its original time). MODELS: load_models()."""
    fk = (fn["seg"], f"{fn['vram']:08X}")
    evs = [e for s in fn["sites"] if s["kind"] in HACK_KINDS for e in by_site.get(s["key"], [])]
    rec = [e for e in by_func.get(fk, []) if e["method"] == "reconstruct"]
    evs += rec
    origins = by_site[fk] + rec if fk in by_site else evs  # what carried events copy: earlier site keys too
    per_unit, last = {}, ""
    for e in evs:
        if e["method"] not in HARD or e.get("agent") == "sweep":
            continue
        last = max(last, e["t"])
        src = e
        if e.get("agent") == "carry":
            src = next((x for x in origins if x.get("agent") != "carry" and x["method"] == e["method"]
                        and x["t"] == e["t"]), e)
        unit = (origin_unit(e, origins) or e["unit"]) if e.get("agent") == "carry" else e["unit"]
        sel = e.get("model") or src.get("model") or models.get((src["unit"], src["agent"]))
        per_unit[unit] = max(per_unit.get(unit, 0), strength(sel))
    return dict(best=max(per_unit.values(), default=-1), units=len(per_unit),
                strong=sum(v >= 3 for v in per_unit.values()), last=last)


def cmd_rank(a):
    files = seg_files(a.seg) if a.seg else clint.src_files()
    ans = analyze_many(files)
    require_resolved(ans)
    by_site, by_func = index_events(load_events())
    if a.polish:  # file-level work: functions with no hack site left that are not done
        rows = []
        for an in ans:
            left = [st for fn in an["functions"] if not any(s["kind"] in HACK_KINDS for s in fn["sites"])
                    for st in [function_state(fn, by_site, by_func)] if not st["done"]]
            if left:
                rows.append((len(left), sum(st["review"] != "✓" for st in left), an["path"],
                             collections.Counter(st["next"] for st in left)))
        rows.sort(key=lambda r: (-r[1], -r[0], r[2]))
        print(f"{'count':>5} {'unrev':>5}  file  next")
        for n, unrev, path, nxt in rows[:a.limit]:
            print(f"{n:>5} {unrev:>5}  {path}  " + " ".join(f"{k}={v}" for k, v in sorted(nxt.items())))
        print(f"{len(rows)} files, {sum(r[0] for r in rows)} functions")
        return
    models, rows = load_models(), []
    for an in ans:
        for fn in an["functions"]:
            hacks = [s for s in fn["sites"] if s["kind"] in HACK_KINDS]
            if not hacks:
                continue
            st, at = function_state(fn, by_site, by_func), attempts(fn, by_site, by_func, models)
            kinds = " ".join(f"{k}={v}" for k, v in sorted(collections.Counter(s["kind"] for s in hacks).items()))
            order = 2 if st["done"] else 1 if st["next"] == "retry" else 0  # missing rung/review/apply first
            rows.append(dict(order=order, at=at, hacks=len(hacks), path=an["path"], name=fn["name"],
                             state="EXHAUSTED" if st["done"] else f"next={st['next']}", kinds=kinds))
    # never-attempted ("") first within a state, then least recently attempted
    rows.sort(key=lambda r: (r["order"], r["at"]["last"], -r["hacks"], r["path"], r["name"]))
    print(f"{'str':>3} {'att':>3} {'strong':>6} {'hacks':>5} {'last':>10}  state  file  function  kinds")
    for r in rows[:a.limit]:
        at = r["at"]
        print(f"{'-' if at['best'] < 0 else at['best']:>3} {at['units']:>3} {at['strong']:>6} {r['hacks']:>5} "
              f"{at['last'][:10] or '-':>10}  {r['state']}  {r['path']}  {r['name']}  {r['kinds']}")
    print(f"{len(rows)} functions with hacks ({sum(r['hacks'] for r in rows)} sites), "
          f"{sum(r['at']['strong'] >= 3 for r in rows)} with 3+ strong attempts, "
          f"{sum(r['order'] == 1 for r in rows)} at next=retry")


def cmd_history(a):
    files = [rel(a.file)] if a.file else grep_files(a.func)
    fns = [dict(fn, file=an["path"]) for an in analyze_many(files) for fn in an["functions"]
           if fn["name"] == a.func]
    if not fns:
        sys.exit(f"history: no C function {a.func}")
    events, models = load_events(), load_models()
    for fn in fns:
        if fn["vram"] is None:
            sys.exit(f"history: cannot resolve {fn['name']} ({fn['file']})")
        here = (fn["seg"], f"{fn['vram']:08X}")  # every event of the function, removed sites' too
        evs = [e for e in events if e.get("type") == "quality" and (e["seg"], e["vram"]) == here
               and (a.all or e.get("agent") not in ("sweep", "carry"))]
        print(f"{fn['name']} ({fn['seg']}:{here[1]}, {fn['file']}): {len(evs)} events")
        for e in sorted(evs, key=lambda e: e["t"]):
            model = e.get("model") or models.get((e["unit"], e["agent"])) or "-"
            new = f' new="{e["new"]}"' if e.get("new") else ""
            print(f"{e['t'][:16]} {e['unit']} {e['agent']} {model} {e['method']} {e['outcome']} "
                  f"{e['site'] or 'func'} {(e.get('note') or '')[:160]}{new}")


def cmd_permute_candidates(a):
    """Copies with one hack site removed (or plainly rewritten) for `tools/permute.py batch`: sites
    whose agent permute runs reached a base score <= --max-base, whose edit does not already match.
    OUT/headers/ snapshots include/ and assets/inc/ as the copies are written: batch builds every row
    against it, so header commits during a batch never reach the copies."""
    out = cli_path(a.out)
    if os.path.isdir(os.path.join(ROOT, out)) and os.listdir(os.path.join(ROOT, out)):
        sys.exit(f"permute-candidates: {out} is not empty")
    for d in ("include", os.path.join("assets", "inc")):
        if os.path.isdir(os.path.join(ROOT, d)):
            shutil.copytree(os.path.join(ROOT, d), os.path.join(ROOT, out, "headers", d))
    ans = analyze_many(clint.src_files())
    require_resolved(ans)
    by_site, _ = index_events(load_events())
    cands = []
    for an in ans:
        lines = open(os.path.join(ROOT, an["path"]), encoding="utf-8", errors="replace").read().split("\n")
        for fn in an["functions"]:
            for s in fn["sites"]:
                bases = [e["base"] for e in by_site.get(s["key"], []) if e["method"] == "permute"
                         and e.get("agent") != "sweep" and e.get("base") is not None]
                if s["kind"] not in HACK_KINDS or not bases or min(bases) > a.max_base:
                    continue
                ed = remove_edit(s, lines, fn)
                texts = ([apply(lines, merged([(s, ed)]))] if ed is not None
                         else plain_rewrites(s, lines)[:1] if s["kind"] in PLAIN_KINDS else [])
                if texts:
                    cands.append((an, fn, s, min(bases), texts[0]))
    rows = []
    for an, fn, s, base, text in cands:
        if a.limit and len(rows) >= a.limit:
            break
        if check(text, an["path"], an["path"], uninit=False):
            continue  # already matches: a sweep matter
        d = posix(os.path.join(out, f"{len(rows) + 1:03d}_{an['seg']}_{fn['name']}"))
        os.makedirs(os.path.join(ROOT, d))
        copy = posix(os.path.join(d, os.path.basename(an["path"])))
        open(os.path.join(ROOT, copy), "w", newline="\n").write(text)
        rows.append("\t".join((d, an["seg"], fn["name"], copy, an["path"], s["key"], str(base))))
    os.makedirs(os.path.join(ROOT, out), exist_ok=True)
    open(os.path.join(ROOT, out, "list.tsv"), "w").write("".join(r + "\n" for r in rows))
    print(f"{len(rows)} candidates ({len(cands)} sites with permute base <= {a.max_base}) in {out}/list.tsv")


# ---------------------------------------------------------------- carry (renames keep results)

SYM_LINE = re.compile(r"^\s*(\w+)\s*=\s*0x([0-9A-Fa-f]+)\s*;", re.M)
ADDR_NAME = re.compile(r"(?:D|func)_([0-9A-F]{8})")
_symtext = {}


def sym_addr(seg, name, rev, own_only=False):
    """Address of global symbol NAME seen from segment SEG in the symbol files at REV (None: the
    working tree), or None; OWN_ONLY: SEG's own symbol file only (a function SEG's C defines).
    `D_XXXXXXXX`/`func_XXXXXXXX` names carry their address."""
    m = ADDR_NAME.fullmatch(name)
    if m:
        return int(m.group(1), 16)
    own = "symbol_addrs.us.txt" if seg in ("boot", "global") else f"symbol_addrs.{seg}.us.txt"
    for f in dict.fromkeys([own] + ([] if own_only else ["symbol_addrs.us.txt", "undefined_syms.us.txt"])):
        if (f, rev) not in _symtext:
            if rev:
                text = subprocess.run(["git", "show", f"{rev}:{f}"], cwd=ROOT, capture_output=True, text=True).stdout
            else:
                p = os.path.join(ROOT, f)
                text = open(p).read() if os.path.exists(p) else ""
            d = {}
            for n, v in SYM_LINE.findall(text):
                d.setdefault(n, int(v, 16))
            _symtext[(f, rev)] = d
        if name in _symtext[(f, rev)]:
            return _symtext[(f, rev)][name]
    return None


def type_spelling(t):
    """Canonical spelling of type T with every unnamed record's source location dropped
    (`struct (unnamed)`): clang spells one by its file, line and column, which differ between REV's
    and HEAD's text of the same record. Its layout is compared with the declarations a body reaches."""
    return clint.UNNAMED.sub("(unnamed)", t.get_canonical().spelling)


def token_meaning(tok):
    """What an identifier token denotes, ignoring its spelling, or None when it is not a
    renameable declaration (type names, macros, labels, enum constants: their spelling must stay).
    A local is its canonical type (declarations are in the compared text, so the one-to-one name
    map pins which local); a global or function its kind and type (its address is checked
    separately); a field its type, offset and record size. Types as `type_spelling`."""
    c = tok.cursor
    if c is None:
        return None
    ref = c.referenced or c
    k = ref.kind
    if k in (CursorKind.VAR_DECL, CursorKind.PARM_DECL):
        local = ref.semantic_parent is not None and ref.semantic_parent.kind == CursorKind.FUNCTION_DECL
        return ("local" if local else "global", type_spelling(ref.type))
    if k == CursorKind.FUNCTION_DECL:
        return ("func", type_spelling(ref.type))
    if k == CursorKind.FIELD_DECL:
        return ("field", type_spelling(ref.type), ref.get_field_offsetof(),
                ref.semantic_parent.type.get_size() if ref.semantic_parent is not None else None)
    return None


def field_record(tok):
    """Canonical spelling of the record declaring the field identifier TOK names."""
    p = (tok.cursor.referenced or tok.cursor).semantic_parent
    return p.type.get_canonical().spelling if p is not None else None


def token_cursor(tok):
    """TOK's cursor, read once per token: `Token.cursor` annotates the token anew (clang_annotateTokens,
    about 0.5 ms) on every read, and carry checks a file's top-level tokens again for each function."""
    try:
        return tok.quality_cursor
    except AttributeError:
        tok.quality_cursor = c = tok.cursor
        return c


def type_ref(tok):
    """`type_spelling` of the type a type-name token (a typedef or record tag reference) names, else None."""
    c = token_cursor(tok)
    return type_spelling(c.type) if c is not None and c.kind == CursorKind.TYPE_REF else None


def type_respellings(old_toks, new_toks):
    """Sorted `old -> new` of the type names respelled to another name of the same canonical type
    (`JetpacSprite` -> `TextureDescriptor` with `typedef TextureDescriptor JetpacSprite;`) between
    the paired tokens."""
    return sorted({f"{x.spelling} -> {y.spelling}" for x, y in zip(old_toks, new_toks)
                   if x.kind == TokenKind.IDENTIFIER and x.spelling != y.spelling
                   and type_ref(x) is not None and type_ref(x) == type_ref(y)})


def respell(v, m):
    """V (a type spelling, or tuples and lists of them and other values: a `token_meaning`, a
    `clint.record_layout`, a `decl_signature`) with every type name M renames (`renamed_types`)
    respelled to its new name."""
    if not m or v is None:
        return v
    if isinstance(v, str):
        return re.sub(r"[A-Za-z_]\w*", lambda w: m.get(w[0], w[0]), v)
    if isinstance(v, (tuple, list)):
        return type(v)(respell(x, m) for x in v)
    return v


def macro_def(tok):
    """The MACRO_DEFINITION cursor a macro-name token expands, else None."""
    c = token_cursor(tok)
    ref = c.referenced if c is not None and c.kind == CursorKind.MACRO_INSTANTIATION else None
    return ref if ref is not None and ref.kind == CursorKind.MACRO_DEFINITION else None


def macro_signature(c):
    """(parameter count, None for an object-like macro; replacement-list tokens, each parameter as
    its position) of macro definition C: equal for two definitions differing only in their name and
    parameter names."""
    dt = decl_tokens(c)
    params, body = None, dt[1:]
    if len(dt) > 1 and dt[1].spelling == "(" and dt[1].extent.start.offset == dt[0].extent.end.offset:
        close = next((i for i, t in enumerate(dt) if t.spelling == ")"), len(dt) - 1)
        params, body = [t.spelling for t in dt[2:close] if t.spelling != ","], dt[close + 1:]
    pos = {p: f"#{i}" for i, p in enumerate(params or ())}
    return (None if params is None else len(params),
            tuple(pos.get(t.spelling, t.spelling) if t.kind == TokenKind.IDENTIFIER else t.spelling for t in body))


def macro_renames(old_toks, new_toks):
    """Sorted `old -> new` of the paired macro-name tokens that name another macro."""
    return sorted({f"{x.spelling} -> {y.spelling}" for x, y in zip(old_toks, new_toks)
                   if x.kind == TokenKind.IDENTIFIER and x.spelling != y.spelling
                   and macro_def(x) is not None and macro_def(y) is not None})


def enum_literal_pairs(old_toks, new_toks):
    """{id(new token): old token} for each position where OLD_TOKS has a suffix-free non-negative integer
    literal and NEW_TOKS an identifier naming an enum constant of the same value (`enum_value`); {} when the
    lists differ in length or no position pairs."""
    if len(old_toks) != len(new_toks):
        return {}
    out = {}
    for x, y in zip(old_toks, new_toks):
        if x.kind != TokenKind.LITERAL or y.kind != TokenKind.IDENTIFIER:
            continue
        v = clint.int_spelling_value(x.spelling)
        if v is None:
            continue
        c = y.cursor
        ref = (c.referenced if c is not None else None) or c
        if ref is not None and ref.kind == CursorKind.ENUM_CONSTANT_DECL and ref.enum_value == v:
            out[id(y)] = x
    return out


MACRO_ALIAS_DEPTH = 8


def macro_int_value(d, scope=None, chain=None):
    """Value of object-like macro definition D whose replacement list is one suffix-free non-negative integer
    literal, parenthesized or not (`#define G_IM_SIZ_8b 1`), or with SCOPE (a `Scope`) the name of another such
    macro, followed up to MACRO_ALIAS_DEPTH links (`#define PFS_ERR_CONTRFAIL CONT_OVERRUN_ERROR`; every
    definition of a link must agree, a cycle ends the chain), else None. CHAIN (a list) receives the names of the
    macros followed after D."""
    seen = set()
    for _ in range(MACRO_ALIAS_DEPTH):
        params, body = macro_signature(d)
        if params is not None:
            return None
        if len(body) == 3 and body[0] == "(" and body[2] == ")":
            body = body[1:2]
        if len(body) != 1:
            return None
        v = clint.int_spelling_value(body[0])
        if v is not None or scope is None or not re.fullmatch(r"[A-Za-z_]\w*", body[0]) or body[0] in seen:
            return v
        seen.add(body[0])
        defs = [c for c in scope.idx.get(body[0], ()) if c.kind == CursorKind.MACRO_DEFINITION]
        if not defs or len({macro_signature(c) for c in defs}) != 1:
            return None
        if chain is not None:
            chain.append(body[0])
        d = defs[0]
    return None


def macro_unchanged(names, old_scope, new_scope):
    """Whether every macro of NAMES has the same definition text at REV (OLD_SCOPE) and HEAD (NEW_SCOPE)."""
    return all(new_scope.direct(n)[0] and new_scope.direct(n)[0] == old_scope.direct(n)[0] for n in names)


def macro_literal_pairs(old_toks, new_toks, old_scope, new_scope):
    """{id(new token): old token} for each position where OLD_TOKS has a suffix-free non-negative integer
    literal and NEW_TOKS an object-like macro of that value (`macro_int_value`, through alias chains) whose
    definition, and every alias it follows, has the same text at REV (OLD_SCOPE, REV's text parsed with REV's
    headers) and HEAD (NEW_SCOPE); {} when the lists differ in length or no position pairs."""
    if len(old_toks) != len(new_toks):
        return {}
    out = {}
    for x, y in zip(old_toks, new_toks):
        if x.kind != TokenKind.LITERAL or y.kind != TokenKind.IDENTIFIER:
            continue
        v, d, chain = clint.int_spelling_value(x.spelling), macro_def(y), [y.spelling]
        if v is None or d is None or macro_int_value(d, new_scope, chain) != v:
            continue
        if macro_unchanged(chain, old_scope, new_scope):
            out[id(y)] = x
    return out


def value_of(tok, scope):
    """(integer, macros followed) a value spelling TOK denotes in SCOPE: a suffix-free non-negative integer
    literal, a reference to an enum constant (`enum_value`; not its declarator) or an object-like macro
    (`macro_int_value`, alias chains followed); (None, []) for anything else."""
    if tok.kind == TokenKind.LITERAL:
        return clint.int_spelling_value(tok.spelling), []
    if tok.kind != TokenKind.IDENTIFIER:
        return None, []
    d = macro_def(tok)
    if d is not None:
        chain = [tok.spelling]
        return macro_int_value(d, scope, chain), chain
    c = tok.cursor
    ref = c.referenced if c is not None and c.kind == CursorKind.DECL_REF_EXPR else None
    return (ref.enum_value, []) if ref is not None and ref.kind == CursorKind.ENUM_CONSTANT_DECL else (None, [])


def value_pairs(old_toks, rev_toks, new_toks, old_scope, new_scope, taken=()):
    """({id(new token): old token}, [(old, new, value)]) for each position (not in TAKEN, ids of NEW_TOKS already
    paired) where OLD_TOKS and NEW_TOKS spell the same int-range integer differently, each a literal, an enum
    constant or an object-like macro (`value_of`: `AL_MIDI_Stop` -> `CSP_CTRL_FADE_SET`, both 252): the old side
    read from REV_TOKS (OLD_TOKS' text parsed with REV's headers, OLD_SCOPE), the new from NEW_SCOPE, and every
    macro followed on either side keeping its definition text (`macro_unchanged`); ({}, []) when the lists differ
    in length or no position pairs."""
    out, respelled = {}, []
    if not len(old_toks) == len(rev_toks) == len(new_toks):
        return out, respelled
    for x, r, y in zip(old_toks, rev_toks, new_toks):
        if id(y) in taken or x.spelling == y.spelling or x.spelling != r.spelling:
            continue
        (ov, oc), (nv, nc) = value_of(r, old_scope), value_of(y, new_scope)
        if ov is None or ov != nv or not -0x80000000 <= ov < 0x80000000 or not macro_unchanged(
                oc + nc, old_scope, new_scope):
            continue
        out[id(y)] = x
        respelled.append((x.spelling, y.spelling, ov))
    return out, respelled


def enum_decl(scope, name):
    """The ENUM_DECL cursor declaring enum constant NAME in SCOPE (`top_index`), else None."""
    return next((c for c in scope.idx.get(name, ()) if c.kind == CursorKind.ENUM_DECL), None)


def enum_constants(e):
    """[(name, value)] of the constants enum declaration E declares, in order."""
    return [(c.spelling, c.enum_value) for c in e.get_children() if c.kind == CursorKind.ENUM_CONSTANT_DECL]


def enum_renamed(old_scope, new_scope, old_name, new_name):
    """(enum spelling, {old constant: new}, every name of the enum on both sides) when enum constant
    OLD_NAME of OLD_SCOPE (REV) was renamed in place to NEW_NAME of NEW_SCOPE (HEAD): both enums in the
    same file, the same constant values in order, each renamed name declared on its own side only, and
    the declaration tokens equal once the renames apply; else None."""
    oe, ne = enum_decl(old_scope, old_name), enum_decl(new_scope, new_name)
    if oe is None or ne is None or rel(os.path.join(ROOT, oe.location.file.name)) != rel(
            os.path.join(ROOT, ne.location.file.name)):
        return None
    oc, nc = enum_constants(oe), enum_constants(ne)
    if len(oc) != len(nc) or any(ov != nv for (_, ov), (_, nv) in zip(oc, nc)):
        return None
    m = {o: n for (o, _), (n, _) in zip(oc, nc) if o != n}
    if m.get(old_name) != new_name or any(new_scope.idx.get(o) for o in m) or any(
            old_scope.idx.get(n) for n in m.values()):
        return None
    if [m.get(t.spelling, t.spelling) for t in decl_tokens(oe)] != [t.spelling for t in decl_tokens(ne)]:
        return None
    names = {n for n in (oe.spelling, ne.spelling) if re.fullmatch(r"\w+", n)} | {n for n, _ in oc + nc}
    return oe.spelling, m, names


def enum_superset(old_scope, new_scope, old_name, new_name):
    """'enum <tag> superset, N constants added' when NEW_NAME is the tag or a constant (`top_index`) of an enum of
    NEW_SCOPE (HEAD) that extends, in the same file and under the same tag, the one enum of OLD_SCOPE (REV) declaring
    the constants they share: each constant that enum had at REV is still declared with the same value. OLD_NAME
    must be that REV enum's tag or constant, or undeclared at REV (a constant added). Else None: a constant removed
    or revalued, or moved in from another enum."""
    ncur, ocur = new_scope.idx.get(new_name, []), old_scope.idx.get(old_name, [])
    if len(ncur) != 1 or ncur[0].kind != CursorKind.ENUM_DECL or len(ocur) > 1:
        return None
    ne = ncur[0]
    nc = dict(enum_constants(ne))

    def key(c):
        return rel(os.path.join(ROOT, c.location.file.name)), c.extent.start.offset

    olds = {key(e): e for e in (enum_decl(old_scope, n) for n in nc) if e is not None}
    if len(olds) != 1:
        return None
    (oe,) = olds.values()
    if (ocur and key(ocur[0]) != key(oe)) or key(oe)[0] != key(ne)[0]:
        return None
    tags = [e.spelling if re.fullmatch(r"\w+", e.spelling) else None for e in (oe, ne)]
    oc = enum_constants(oe)
    if tags[0] != tags[1] or any(nc.get(n) != v for n, v in oc):
        return None
    added = len(nc) - len(oc)
    return f"enum {tags[1] or 'of ' + oc[0][0]} superset, {added} constant{'' if added == 1 else 's'} added"


def enum_constant_renames(old_toks, rev_toks, new_toks, old_scope, new_scope):
    """({id(new token): old token}, [(old, new, value, enum spelling)], names of those enums) for each
    position where REV_TOKS (OLD_TOKS' text parsed with REV's headers, OLD_SCOPE) names an enum constant
    and NEW_TOKS (NEW_SCOPE) another constant of the same value (`enum_value`) of the same enum renamed in
    place (`enum_renamed`); ({}, [], set()) when the lists differ in length or no position pairs."""
    out, renames, names = {}, [], set()
    if not len(old_toks) == len(rev_toks) == len(new_toks):
        return out, renames, names
    for x, r, y in zip(old_toks, rev_toks, new_toks):
        if r.kind != TokenKind.IDENTIFIER or y.kind != TokenKind.IDENTIFIER or r.spelling == y.spelling \
                or x.spelling != r.spelling:
            continue
        rref, yref = ((c.referenced if c is not None else None) or c for c in (r.cursor, y.cursor))
        if rref is None or yref is None or rref.kind != CursorKind.ENUM_CONSTANT_DECL \
                or yref.kind != CursorKind.ENUM_CONSTANT_DECL or rref.enum_value != yref.enum_value:
            continue
        hit = enum_renamed(old_scope, new_scope, r.spelling, y.spelling)
        if hit is None:
            continue
        out[id(y)] = x
        renames.append((r.spelling, y.spelling, yref.enum_value, hit[0]))
        names |= hit[2]
    return out, renames, names


def respelling_notes(new_toks, lit, mac, renamed, values=()):
    """Carry notes for the respellings in NEW_TOKS: `enum_literal_pairs` (LIT), `macro_literal_pairs` (MAC),
    `enum_constant_renames`' renames (RENAMED) and `value_pairs`' respellings (VALUES)."""
    notes = []
    for pairs_of, what in ((lit, "enum constants"), (mac, "macros of unchanged definitions")):
        if pairs_of:
            notes.append(f"literals respelled as {what} (" + ", ".join(sorted(
                {f"{t.spelling} = {clint.int_spelling_value(pairs_of[id(t)].spelling)}" for t in new_toks
                 if id(t) in pairs_of})) + ")")
    if renamed:
        notes.append("enum constants renamed in place (" + ", ".join(sorted(
            {f"{o} -> {n} = {v}" for o, n, v, _ in renamed})) + "), " + ", ".join(sorted(
            {e or "their enum" for *_, e in renamed})) + " otherwise identical")
    if values:
        notes.append("values respelled, same value (" + ", ".join(sorted({f"{o} -> {n} = {v}" for o, n, v in values}))
                     + ")")
    return notes


def value_respelled(old_scope, old_name, new_scope, new_name, m=None):
    """(`NEW_NAME <respelling notes>`, names) when OLD_NAME's top-level declarations in OLD_SCOPE (REV's text
    parsed with REV's headers) and NEW_NAME's in NEW_SCOPE pair one-to-one, file by file in order, with the
    same tokens once M's identifier renames apply to the old ones, apart from integer literals respelled as
    enum constants of the same value (`enum_literal_pairs`) or as object-like macros of the same value whose
    definition is unchanged (`macro_literal_pairs`), enum constants renamed in place keeping their value
    (`enum_constant_renames`), and any other value spelling respelled with the same value (`value_pairs`):
    `s32 gInitialMap = 0x28;` -> `= MAP_STARTUP;`. NAMES: every name of the enums renamed in place (their two
    versions differ only by the renames). None when nothing was respelled or anything else differs, another
    value included."""
    m = m or {}

    def decls(scope, name):
        return sorted(scope.idx.get(name, []), key=lambda c: (
            rel(os.path.join(ROOT, c.location.file.name)), c.extent.start.offset))

    ocs, ncs = decls(old_scope, old_name), decls(new_scope, new_name)
    if not ocs or len(ocs) != len(ncs):
        return None
    toks, lit, mac, ren, renamed, names, val, values = [], {}, {}, {}, [], set(), {}, []
    for oc, nc in zip(ocs, ncs):
        ot, nt = decl_tokens(oc), decl_tokens(nc)
        if len(ot) != len(nt) or rel(os.path.join(ROOT, oc.location.file.name)) != rel(
                os.path.join(ROOT, nc.location.file.name)):
            return None
        lit.update(enum_literal_pairs(ot, nt))
        mac.update(macro_literal_pairs(ot, nt, old_scope, new_scope))
        r, rn, nm = enum_constant_renames(ot, ot, nt, old_scope, new_scope)
        ren.update(r)
        renamed += rn
        names |= nm
        v, vs = value_pairs(ot, ot, nt, old_scope, new_scope, taken={**lit, **mac, **ren})
        val.update(v)
        values += vs
        for x, y in zip(ot, nt):
            if id(y) not in lit and id(y) not in mac and id(y) not in ren and id(y) not in val and y.spelling != (
                    m.get(x.spelling, x.spelling) if x.kind == TokenKind.IDENTIFIER else x.spelling):
                return None
        toks += nt
    if not (lit or mac or ren or val):
        return None
    return f"{new_name} " + "; ".join(respelling_notes(toks, lit, mac, renamed, values)), names


def file_tokens(tu, path):
    """Non-comment tokens of PATH's own text, in order. `realpath` runs once per distinct file a token
    comes from (per token it cost seconds per file on Windows)."""
    want, own, out = os.path.realpath(os.path.join(ROOT, path)), {}, []
    for t in tu.get_tokens(extent=tu.cursor.extent):
        if t.kind == TokenKind.COMMENT:
            continue
        f = t.location.file
        if f is None:
            continue
        name = f.name
        if name not in own:
            own[name] = os.path.realpath(os.path.join(ROOT, name)) == want
        if own[name]:
            out.append(t)
    return out


def rename_map(old_toks, new_toks, addr_old, addr_new, types=None):
    """{old: new} of every renamed identifier when NEW_TOKS is OLD_TOKS with only declared names
    renamed: keywords, literals, punctuation and every non-renameable identifier (types, macros,
    labels, enum constants) unchanged, except a type name respelled to another of the same
    canonical type (`type_respellings`, not in the map) and a macro renamed to another macro of the
    same definition (`macro_signature`: parameters by position; in the map); names mapped one-to-one
    (a field's name per record: keys and values ('field', record type, name)); each renamed token
    keeping its declaration kind and canonical type, a field its offset, a global or function its
    address (ADDR_OLD / ADDR_NEW: name -> address or None). `PROTO_SKIP_<name>` follows the mapping
    of <name>. TYPES (`renamed_types`, not in the map) apply to OLD_TOKS' canonical types first, so
    `G00Entry *vp;` -> `ViewportLayout *vp;` (and every use of `vp`) is a respelling. Else None."""
    if len(old_toks) != len(new_toks):
        return None
    fwd, back = {}, {}
    for x, y in zip(old_toks, new_toks):
        if x.kind != y.kind:
            return None
        xs, ys = x.spelling, y.spelling
        if x.kind != TokenKind.IDENTIFIER:
            if xs != ys:
                return None
            continue
        if xs != ys and type_ref(x) is not None and respell(type_ref(x), types) == type_ref(y):
            continue
        dx = macro_def(x) if xs != ys else None
        if dx is not None:
            dy = macro_def(y)
            if dy is None or macro_signature(dx) != macro_signature(dy):
                return None
            if fwd.setdefault(xs, ys) != ys or back.setdefault(ys, xs) != xs:
                return None
            continue
        px, py = xs.startswith("PROTO_SKIP_"), ys.startswith("PROTO_SKIP_")
        if px or py:
            if not (px and py):
                return None
            xs, ys = xs[len("PROTO_SKIP_"):], ys[len("PROTO_SKIP_"):]
        else:
            mx, my = respell(token_meaning(x), types), token_meaning(y)
            if mx != my:
                return None
            if xs != ys:
                if mx is None:
                    return None
                if mx[0] in ("global", "func"):
                    a = addr_old(xs)
                    if a is None or a != addr_new(ys):
                        return None
            if mx is not None and mx[0] == "field":
                xs, ys = ("field", respell(field_record(x), types), xs), ("field", field_record(y), ys)
        if fwd.setdefault(xs, ys) != ys or back.setdefault(ys, xs) != xs:
            return None
    return {x: y for x, y in fwd.items() if x != y}


def rename_equivalent(old_toks, new_toks, addr_old, addr_new):
    """Whether NEW_TOKS is OLD_TOKS with only declared names renamed (`rename_map`)."""
    return rename_map(old_toks, new_toks, addr_old, addr_new) is not None


def field_renames(ot, nt):
    """{(record spelling, old field name): new name} of the fields renamed between records OT and NT
    (equal `clint.record_layout` modulo field names), unnamed records nested in their field types
    (as `clint.type_sig` spells them out) included; None when an anonymous member gains or loses a
    name."""
    out = {}

    def inner(t):
        t = t.get_canonical()
        while t.kind in (TypeKind.POINTER, TypeKind.CONSTANTARRAY):
            t = (t.get_pointee() if t.kind == TypeKind.POINTER else t.element_type).get_canonical()
        return t

    def walk(a, b):
        for fa, fb in zip(a.get_fields(), b.get_fields()):
            na, nb = clint.field_name(fa), clint.field_name(fb)
            if na != nb:
                if not na or not nb:
                    return False
                out[(a.spelling, na)] = nb
            ta, tb = inner(fa.type), inner(fb.type)
            if ta.kind == TypeKind.RECORD and clint.UNNAMED.search(ta.spelling) and not walk(ta, tb):
                return False
        return True

    return out if walk(ot.get_canonical(), nt.get_canonical()) else None


def tokens_respelled(ot, nt, m):
    """`type_respellings` of declaration tokens NT when they equal OT once M's renames apply, apart
    from type names respelled to another of the same canonical type; else None."""
    if len(ot) != len(nt) or any(x.kind != y.kind or (
            (m.get(x.spelling, x.spelling) if x.kind == TokenKind.IDENTIFIER else x.spelling) != y.spelling
            and (type_ref(x) is None or type_ref(x) != type_ref(y))) for x, y in zip(ot, nt)):
        return None
    return type_respellings(ot, nt)


def alias_respelled(old_cursors, new_cursors, m):
    """Sorted `old -> new` type-name respellings when OLD_CURSORS' and NEW_CURSORS' declaration
    tokens (one name's top-level declarations, paired in order) differ only in identifiers M renames
    and in type names respelled to another of the same canonical type (`tokens_respelled`:
    `JetpacSprite *sprite;` -> `TextureDescriptor *sprite;`); else None."""
    if not old_cursors or len(old_cursors) != len(new_cursors):
        return None
    pairs = []
    for oc, nc in zip(old_cursors, new_cursors):
        tr = tokens_respelled(decl_tokens(oc), decl_tokens(nc), m)
        if tr is None:
            return None
        pairs += tr
    return sorted(set(pairs)) or None


def tag_added(old_cursors, new_cursors, name, m):
    """Sorted type-name respellings (`tokens_respelled`, often none) when NAME's top-level declarations
    only gained the tag NAME on the anonymous record their typedef defines (`typedef struct {..}
    NAME;` -> `typedef struct NAME {..} NAME;`, M's renames applied): each declaration (the typedef,
    and the record, which clang names after the typedef) the old text with NAME after its first
    `struct`/`union`; else None. The caller checks the layout (`clint.record_layout`)."""
    kinds = (CursorKind.TYPEDEF_DECL, CursorKind.STRUCT_DECL, CursorKind.UNION_DECL)
    old_cursors, new_cursors = list(old_cursors), list(new_cursors)
    if len(new_cursors) == len(old_cursors) + 1 and all(c.kind == CursorKind.TYPEDEF_DECL for c in old_cursors):
        new_cursors = [c for c in new_cursors if c.kind == CursorKind.TYPEDEF_DECL]  # the tag's own record
    if (not old_cursors or len(old_cursors) != len(new_cursors)
            or any(o.kind not in kinds or o.kind != n.kind for o, n in zip(old_cursors, new_cursors))):
        return None
    pairs = []
    for oc, nc in zip(old_cursors, new_cursors):
        ot, nt = decl_tokens(oc), decl_tokens(nc)
        i = next((k for k, t in enumerate(ot) if t.spelling in ("struct", "union")), None)
        if (i is None or i + 1 >= len(ot) or len(nt) != len(ot) + 1 or ot[i + 1].spelling != "{"
                or nt[i].spelling != ot[i].spelling or nt[i + 1].spelling != name or nt[i + 2].spelling != "{"):
            return None
        tr = tokens_respelled(ot, nt[:i + 1] + nt[i + 2:], m)
        if tr is None:
            return None
        pairs += tr
    return sorted(set(pairs))


def decl_renames(old_scope, old_closure, new_scope, new_closure, known, addr_old, addr_new):
    """{old: new} renames of names a function reaches only through other declarations (a function
    pointer table's initialiser, a `#define` alias body): identifiers that differ pairwise between a
    reached declaration's REV and HEAD tokens, where the old name is gone at HEAD, the new one did
    not exist at REV, both resolve to the same symbol address (ADDR_OLD / ADDR_NEW: name -> address
    or None, as `rename_map`; a file-local static without one is never a rename here) and the two
    declarations are the same entity modulo the rename (functions: same `decl_signature`; anything
    else: identical text with the name mapped). KNOWN renames apply first; a name mapped two ways is
    left out."""
    out = {}
    for name in set(old_closure) & set(new_closure):
        oc, nc = old_scope.idx.get(name, []), new_scope.idx.get(name, [])
        if len(oc) != len(nc):
            continue
        for a_c, b_c in zip(oc, nc):
            at, bt = decl_tokens(a_c), decl_tokens(b_c)
            if len(at) != len(bt):
                continue
            for x, y in zip(at, bt):
                a, b = known.get(x.spelling, x.spelling), y.spelling
                if x.kind != y.kind or a == b:
                    continue
                if x.kind != TokenKind.IDENTIFIER or out.get(x.spelling, b) != b:
                    out[x.spelling] = None
                    continue
                out[x.spelling] = b
    ok = {}
    for a, b in out.items():
        if b is None or a in new_scope.idx or b in old_scope.idx or a not in old_scope.idx or b not in new_scope.idx:
            continue
        addr = addr_old(a)
        if addr is None or addr != addr_new(b):
            continue  # another object of the same type, not the same one renamed
        ocs, ncs = old_scope.idx[a], new_scope.idx[b]
        if all(c.kind == CursorKind.FUNCTION_DECL for c in ocs + ncs):
            osig = {decl_signature(c) for c in ocs}
            if None not in osig and osig == {decl_signature(c) for c in ncs}:
                ok[a] = b
        elif ([" ".join(b if t.spelling == a else t.spelling for t in decl_tokens(c)) for c in ocs]
              == [" ".join(t.spelling for t in decl_tokens(c)) for c in ncs]):
            ok[a] = b
    return ok


TYPE_DECLS = (CursorKind.TYPEDEF_DECL, CursorKind.STRUCT_DECL, CursorKind.UNION_DECL)


def renamed_types(old_scope, new_scope):
    """{old: new} of the typedefs and records renamed between OLD_SCOPE and NEW_SCOPE (`Scope`s of
    REV's and HEAD's parse), typedef name and/or tag (`typedef struct G00Entry {..} G00Entry;` ->
    `typedef struct ViewportLayout {..} ViewportLayout;`, an anonymous record's `typedef struct {..}
    Struct80744464;` -> `.. ViModeByTvType;`): OLD declared only at REV and NEW only at HEAD, both by
    typedef and record declarations alone, paired in order (same kinds) with the same tokens and
    canonical types once the renames apply, a record also the same `clint.record_layout` once they
    apply to its field types (`respell`; nested records too). One-to-one: an old name matching two
    new ones (or the reverse), or whose declarations differ in any name that is not such a rename,
    is no rename."""
    def only(a, b):
        return {n: cs for n, cs in a.idx.items() if cs and n not in b.idx and all(c.kind in TYPE_DECLS for c in cs)}

    olds, news = only(old_scope, new_scope), only(new_scope, old_scope)
    if not olds or not news:
        return {}
    toks = {}

    def diff(o, n):  # {old identifier: new} of O's and N's paired declaration tokens, else None
        if len(olds[o]) != len(news[n]) or any(a.kind != b.kind for a, b in zip(olds[o], news[n])):
            return None
        d = {}
        for k in (o, n):
            if k not in toks:
                toks[k] = [decl_tokens(c) for c in (olds.get(k) or news[k])]
        for at, bt in zip(toks[o], toks[n]):
            if len(at) != len(bt) or any(x.kind != y.kind or x.spelling != y.spelling and (
                    x.kind != TokenKind.IDENTIFIER or d.setdefault(x.spelling, y.spelling) != y.spelling)
                    for x, y in zip(at, bt)):
                return None
        return d if d.get(o) == n and all(x in olds and y in news for x, y in d.items()) else None

    def same(o, n, m):  # canonical types and record layouts equal once M's renames apply
        if [respell(type_spelling(c.type), m) for c in olds[o]] != [type_spelling(c.type) for c in news[n]]:
            return False
        ot, nt = record_type(olds[o]), record_type(news[n])
        if ot is None or nt is None:
            return ot is None and nt is None
        lo, ln = clint.record_layout(ot), clint.record_layout(nt)
        return lo is not None and respell(lo, m) == ln

    pairs = {(o, n): d for o in olds for n in news if (d := diff(o, n)) is not None}
    while True:
        no, nn = collections.Counter(o for o, _ in pairs), collections.Counter(n for _, n in pairs)
        m = {o: n for o, n in pairs if no[o] == 1 and nn[n] == 1}
        bad = [(o, n) for (o, n), d in pairs.items()
               if m.get(o) != n or any(m.get(x) != y for x, y in d.items()) or not same(o, n, m)]
        if not bad:
            return m
        for k in bad:
            del pairs[k]


def renamed_texts(scope, name, m):
    """`Scope.direct`'s (file, text) pairs of NAME's top-level declarations with M's identifier renames applied."""
    return sorted({(rel(os.path.join(ROOT, c.location.file.name)),
                    " ".join(m.get(t.spelling, t.spelling) if t.kind == TokenKind.IDENTIFIER else t.spelling
                             for t in decl_tokens(c)))
                   for c in scope.idx.get(name, [])})


def header_renames(path, old_scope, old_closure, new_scope, new_closure, fwd, old_body, new_body=None,
                   addr_old=lambda n: None, addr_new=lambda n: None, types=None):
    """(sorted records whose fields were renamed, {name: `respelled_decl`/`moved_decl`/alias
    description}, None) when every declaration OLD_CLOSURE reaches (in OLD_SCOPE: REV's text parsed
    with REV's headers) has NEW_CLOSURE's text once FWD's (`rename_map`) name renames apply (a renamed
    function or global keyed by its new name), is a function or variable declaration moved or
    respelled with the same type (`moved_decl`, `respelled_decl`), or is a record (include/ or PATH's
    own) keeping size, alignment and every field offset, width and type (`clint.record_layout` modulo
    field names, nested unnamed records' too) whose text matches once its field renames apply, every
    renamed field OLD_BODY (REV's body tokens, in OLD_SCOPE's parse) uses renamed alike in FWD (an
    unchanged body uses none). A declaration (record or not) whose tokens differ otherwise only in
    type names respelled to another of the same canonical type (`alias_respelled`: `JetpacSprite *`
    -> `TextureDescriptor *` with `typedef TextureDescriptor JetpacSprite;`) counts as unchanged
    ("<name> type names respelled (<old> -> <new>), same canonical types"), as does a record whose
    anonymous typedef'd definition only gained its typedef name as tag (`tag_added`, the layout
    unchanged: "record <name> tag added, same layout"); a name then reached on
    one side only (the alias no longer used) is unchanged when only such respelled declarations, or
    body type names respelled alike (NEW_BODY: HEAD's body tokens), reach it. A typedef or record
    renamed with the same declaration (TYPES: `renamed_types`) is a rename too ("type <old> renamed
    <new>, identical"), applied to every declaration's text, record field types and function or
    variable signature (`respell`, `respelled_decl`). Else (None, None, why)."""
    types = types or {}

    def unnamed(lay):  # field names dropped, nested unnamed records' (`name@offset:`) too
        return lay[0], [(o, w, re.sub(r"\w*@", "@", s)) for _, o, w, s in lay[1]], lay[2]

    def respelled(o, name, m, rec=""):
        alias = alias_respelled(old_scope.idx[o], new_scope.idx[name], m)
        return f"{rec}{name} type names respelled ({', '.join(alias)}), same canonical types" if alias else None

    used = {(field_record(t), t.spelling) for t in old_body
            if t.kind == TokenKind.IDENTIFIER and (token_meaning(t) or ("",))[0] == "field"}
    sfwd = {**types, **{k: v for k, v in fwd.items() if isinstance(k, str)}}
    sfwd.update(decl_renames(old_scope, old_closure, new_scope, new_closure, sfwd, addr_old, addr_new))
    clash = next((f"{k} renamed {v}, which REV reaches too" for k, v in sorted(sfwd.items())
                  if k in old_closure and v in old_closure), None)
    if clash:
        return None, None, clash
    olds, recs, moved = {sfwd.get(k, k): k for k in old_closure}, [], {}
    oneside, leaves = [], set()
    # declarations whose text differs only by literals respelled as same-value enum constants or macros, or by
    # enum constants renamed in place (`value_respelled`); the enums renamed in place compare as unchanged
    vresp, vnames = {}, set()
    for name in sorted(set(olds) & set(new_closure)):
        if renamed_texts(old_scope, olds[name], sfwd) != new_closure[name]:
            vr = value_respelled(old_scope, olds[name], new_scope, name, sfwd)
            if vr is not None:
                vresp[name] = vr[0]
                vnames |= vr[1]
    for name in sorted(set(olds) | set(new_closure)):
        if name in vnames and name not in vresp:
            continue
        if name not in olds or name not in new_closure:
            # a constant added to an enum that only gained constants (`enum_superset`)
            sup = enum_superset(old_scope, new_scope, name, name) if name in new_closure else None
            if sup is not None:
                moved[name] = sup
            else:
                oneside.append((name, name in new_closure))
            continue
        o, nv = olds[name], new_closure[name]
        if renamed_texts(old_scope, o, sfwd) == nv:
            if o in types:
                moved[name] = f"type {o} renamed {name}, identical"
            continue
        ot, nt = record_type(old_scope.idx[o]), record_type(new_scope.idx[name])
        if ot is None or nt is None:
            if o != name and all(c.kind == CursorKind.MACRO_DEFINITION
                                 for c in old_scope.idx[o] + new_scope.idx[name]):
                # a macro renamed (`rename_map`): the same definition modulo parameter names, the old
                # name no longer reached and the new one not reached at REV
                osig = {macro_signature(c) for c in old_scope.idx[o]}
                if (len(osig) != 1 or osig != {macro_signature(c) for c in new_scope.idx[name]}
                        or o in new_closure or name in old_closure):
                    return None, None, f"macro {o} renamed {name}, definition or reach changed"
                ofs, nfs = sorted({f for f, _ in old_closure[o]}), sorted({f for f, _ in nv})
                moved[name] = f"macro {o} renamed {name}, same definition" + (
                    f" ({', '.join(ofs)} -> {', '.join(nfs)})" if ofs != nfs else "")
                continue
            how, mwhy = moved_decl(path, name, old_closure[o], nv, old_scope, new_scope) if o == name else (None, None)
            resp = respelled_decl(path, name, old_closure[o], nv, old_scope, new_scope, types) if o == name else None
            if how is None and resp is None and o != name and all(
                    c.kind == CursorKind.FUNCTION_DECL for c in old_scope.idx[o] + new_scope.idx[name]):
                # a callee renamed by `rename.py func` (its own body may have changed by renames too): a caller
                # depends on its signature only
                osig = {respell(decl_signature(c), types) for c in old_scope.idx[o]}
                if None not in osig and osig == {decl_signature(c) for c in new_scope.idx[name]}:
                    resp = f"function {o} renamed {name}, same type"
            if how is None and resp is None:
                resp = respelled(o, name, sfwd)
            if how is None and resp is None:
                resp = vresp.get(name)
            if how is None and resp is None:
                resp = enum_superset(old_scope, new_scope, o, name)
            if how is None and resp is None:
                return None, None, mwhy or f"{name} changed"
            moved[name] = f"{how}, identical" if how is not None else resp
            if how is None:
                leaves.add(name)
            continue
        lo, ln = respell(clint.record_layout(ot), types), clint.record_layout(nt)
        if lo is None or ln is None:
            return None, None, f"record {name} incomplete"
        if unnamed(lo) != unnamed(ln):
            diff = clint.layout_diff({name: lo}, {name: ln}, types=True)
            return None, None, "layout changed: " + ("; ".join(diff) if diff else f"{name} fields")
        frn = field_renames(ot, nt)
        fmap = dict(sfwd)
        for (_, x), y in (frn or {}).items():
            if fmap.setdefault(x, y) != y:
                frn = None
        resp = None
        if frn is not None and renamed_texts(old_scope, o, fmap) != nv:
            resp = respelled(o, name, fmap, "record ")
            if resp is None and o == name:
                tag = tag_added(old_scope.idx[o], new_scope.idx[name], name, fmap)
                if tag is not None:  # layout checked above
                    resp = f"record {name} tag added, same layout" + (
                        f"; type names respelled ({', '.join(tag)}), same canonical types" if tag else "")
            if resp is None:
                vr = value_respelled(old_scope, o, new_scope, name, fmap)
                resp = f"record {vr[0]}" if vr is not None else None
            if resp is None:
                frn = None
        if frn is None:
            return None, None, f"record {name} changed beyond field renames"
        for (r, x), y in frn.items():
            if (r, x) in used and fwd.get(("field", r, x), (None, None, x))[2] != y:
                return None, None, f"record {name} field {x} renamed {y}, body keeps {x}"
        if resp:
            moved[name] = resp
            leaves.add(name)
        if frn:
            recs.append(name)
    if oneside:
        # a name on one side only is unchanged when only respelled declarations (or body type names
        # respelled alike) reach it there
        name, new_only = oneside[0]
        why = f"{name} only {'at HEAD' if new_only else 'at REV'}"
        if not leaves or new_body is None or len(new_body) != len(old_body):
            return None, None, why
        kept = [(x, y) for x, y in zip(old_body, new_body) if x.kind == TokenKind.IDENTIFIER
                and not (x.spelling != y.spelling and type_ref(x) is not None and type_ref(x) == type_ref(y))]
        ocl = old_scope.closure({x.spelling for x, _ in kept}, pastes=True, leaves={olds.get(n, n) for n in leaves})
        ncl = new_scope.closure({y.spelling for _, y in kept}, pastes=True, leaves=leaves)
        for name, new_only in oneside:
            if name in (ncl if new_only else ocl):
                return None, None, f"{name} only {'at HEAD' if new_only else 'at REV'}"
    return recs, moved, None


def carry_lines(fns, fn, nlines):
    """1-based lines analyze() hashes into FN's fp_local: its body plus the file's top level."""
    inside = {i for f in fns for i in range(f["line"], f["end"] + 1)}
    return set(range(fn["line"], fn["end"] + 1)) | {i for i in range(1, nlines + 1) if i not in inside}


def top_index(tu):
    """name -> top-level cursors of the TU (main file and headers) declaring it: declarations,
    typedefs, record/enum definitions (forward `struct T;` lines change no layout and are left
    out), enum constants (their enum), macro definitions."""
    idx = collections.defaultdict(list)
    for c in tu.cursor.get_children():
        if c.location.file is None or c.kind in (CursorKind.MACRO_INSTANTIATION, CursorKind.INCLUSION_DIRECTIVE):
            continue
        if c.kind in (CursorKind.STRUCT_DECL, CursorKind.UNION_DECL, CursorKind.ENUM_DECL) and not c.is_definition():
            continue
        if c.spelling and re.fullmatch(r"\w+", c.spelling):
            idx[c.spelling].append(c)
        if c.kind == CursorKind.ENUM_DECL:
            for e in c.get_children():
                idx[e.spelling].append(c)
    return idx


def decl_tokens(c):
    """Non-comment tokens of a top-level cursor; a function definition only up to its body."""
    stop = next((ch.extent.start.offset for ch in c.get_children() if ch.kind == CursorKind.COMPOUND_STMT), None)
    return [t for t in c.get_tokens() if t.kind != TokenKind.COMMENT and (stop is None or t.extent.start.offset < stop)]


_DECLS = {}  # `Scope.decl` of every Scope of the process: (file, its text's sha1, extent, kind) -> result


def _text_sha(b):
    return hashlib.sha1(b).hexdigest()


class Scope:
    """Name reachability over one TU's top-level declarations (`top_index`), memoized per name. TEXTS:
    the TU's unsaved files [(path, text)] (`clint.parse`): with them, each declaration's tokens are read
    once per process for every Scope seeing the same file text (`decl`), not once per Scope."""

    def __init__(self, tu, texts=None):
        self.idx, self.memo, self.pasting, self.paste_memo = top_index(tu), {}, set(), {}
        self.texts = None if texts is None else {
            self.real(p): _text_sha(t.encode("utf-8", "replace")) for p, t in texts}
        self.files = {}  # a cursor's file name -> (real path, sha1 of the text the TU parsed)

    @staticmethod
    def real(name):
        return os.path.normcase(os.path.realpath(os.path.join(ROOT, name)))

    def decl(self, c):
        """(repo path, token text, identifiers, uses `##`) of top-level cursor C (`decl_tokens`). They are
        fixed by C's file text, extent and kind: keyed by those, shared by the process's Scopes (a file
        not among TEXTS is hashed as it is on disk now, once per Scope)."""
        key = None
        if self.texts is not None:
            name = c.location.file.name
            if name not in self.files:
                p = self.real(name)
                if p not in self.texts:
                    with open(p, "rb") as f:
                        self.texts[p] = _text_sha(f.read())
                self.files[name] = (p, self.texts[p])
            e = c.extent
            key = (*self.files[name], e.start.offset, e.end.offset, c.kind.value)
            if key in _DECLS:
                return _DECLS[key]
        dt = decl_tokens(c)
        out = (rel(os.path.join(ROOT, c.location.file.name)), " ".join(t.spelling for t in dt),
               frozenset(t.spelling for t in dt if t.kind == TokenKind.IDENTIFIER),
               c.kind == CursorKind.MACRO_DEFINITION and any(t.spelling == "##" for t in dt))
        if key is not None:
            _DECLS[key] = out
        return out

    def direct(self, name):
        """(sorted (file, text) of NAME's top-level declarations, identifiers their tokens name).
        Records NAME in `pasting` when one of its macro definitions uses `##`: the identifiers it
        pastes together are not tokens, so closures through it are incomplete."""
        if name not in self.memo:
            vals, names = set(), set()
            for c in self.idx[name]:
                path, text, ids, pasting = self.decl(c)
                vals.add((path, text))
                names.update(ids)
                if pasting:
                    self.pasting.add(name)
            self.memo[name] = (sorted(vals), names)
        return self.memo[name]

    def paste_names(self, name):
        """Names the `##` pastes of macro NAME can form, or None when one is unbounded. A paste
        `frag ## param` can only form a name starting with the literal identifier FRAG, `param ##
        frag` one ending with it (`GBL_c##clk` -> GBL_c1, GBL_c2); two parameters pasted together
        could form anything."""
        if name not in self.paste_memo:
            out = set()
            for c in self.idx[name]:
                if c.kind != CursorKind.MACRO_DEFINITION:
                    continue
                dt = decl_tokens(c)
                params = set()
                if len(dt) > 1 and dt[1].spelling == "(" and dt[1].extent.start.offset == dt[0].extent.end.offset:
                    for t in dt[2:]:
                        if t.spelling == ")":
                            break
                        if t.kind == TokenKind.IDENTIFIER:
                            params.add(t.spelling)
                for i, t in enumerate(dt):
                    if t.spelling != "##":
                        continue
                    left, right = dt[i - 1].spelling, dt[i + 1].spelling if i + 1 < len(dt) else ""
                    lfix = left if dt[i - 1].kind == TokenKind.IDENTIFIER and left not in params else None
                    rfix = right if i + 1 < len(dt) and dt[i + 1].kind in (
                        TokenKind.IDENTIFIER, TokenKind.LITERAL) and right not in params else None
                    if lfix is None and rfix is None:
                        out = None
                        break
                    out |= {n for n in self.idx if (lfix and n.startswith(lfix)) or (rfix and n.endswith(rfix))}
                if out is None:
                    break
            self.paste_memo[name] = out
        return self.paste_memo[name]

    def closure(self, names, pastes=False, leaves=()):
        """name -> sorted (file, text) of every top-level declaration NAMES reach, transitively
        through the declarations' own tokens (types, fields' types, macros, prototypes). Name-based,
        so it over-includes (a local shadowing a global name pulls the global in), never
        under-includes, except through token-pasting macros (`pasted`). PASTES follows bounded
        pastes too (`paste_names`): every name a paste could form is reached. LEAVES are reached
        but not followed."""
        seen, stack = {}, list(names)
        while stack:
            name = stack.pop()
            if name in seen or name not in self.idx:
                continue
            seen[name], more = self.direct(name)
            if name in leaves:
                continue
            if pastes and name in self.pasting:
                more = more | (self.paste_names(name) or set())
            stack += [n for n in more if n not in seen]
        return seen

    def pasted(self, closure):
        """First (sorted) token-pasting macro in CLOSURE, or None."""
        return min((n for n in closure if n in self.pasting), default=None)

    def unbounded(self, closure):
        """First (sorted) macro in CLOSURE with a paste `paste_names` cannot bound, or None."""
        return min((n for n in closure if n in self.pasting and self.paste_names(n) is None), default=None)

    def fp_hdr2(self, names, whole, skip=()):
        """sha1 of the include/ declarations NAMES reach: a function's own header fingerprint
        (a regenerated proto header or an edited struct changes it only for its users). When they
        reach a `##` macro the reached set is incomplete, so it derives from WHOLE (fp_hdr) instead.
        SKIP: names left out (declarations `scope_equivalent` found moved unchanged)."""
        inc = "include/"
        h = hashlib.sha1()
        cl = self.closure(names)
        if self.pasted(cl):
            h.update(f"whole\0{whole}".encode())
            return h.hexdigest()[:16]
        for name, vals in sorted(cl.items()):
            if name in skip:
                continue
            for f, text in vals:
                if f.startswith(inc):
                    h.update(f"{name}\0{f}\0{text}\0".encode("utf-8", "replace"))
        return h.hexdigest()[:16]


def idents_by_line(toks):
    """line -> identifier spellings of TOKS (one pass: token locations are slow to read)."""
    out = collections.defaultdict(list)
    for t in toks:
        if t.kind == TokenKind.IDENTIFIER:
            out[t.location.line].append(t.spelling)
    return out


def body_names(by_line, fn):
    return [n for i in range(fn["line"], fn["end"] + 1) for n in by_line.get(i, ())]


def moved_decl(path, name, ov, nv, old_scope, new_scope):
    """('moved to|from <header>', None) when NAME's top-level declarations only moved between PATH's
    own file scope and an include/ header: OV and NV (its `Scope.closure` values in OLD_SCOPE and
    NEW_SCOPE) differ only in entries of one file each, PATH on one side and the header on the
    other, and the moved declaration is identical: a record (typedef'd or tagged; a tag added to an
    anonymous typedef'd record keeps its name) with the same `clint.record_layout` (size, alignment,
    field names, offsets, widths and types: `clint.layout_diff` with types, plus renames), anything
    else (enum, typedef of a scalar, macro, prototype) with the same token text; else (None, why)."""
    inc = "include/"
    oe, ne = [v for v in ov if v not in nv], [v for v in nv if v not in ov]
    ofiles, nfiles = {f for f, _ in oe}, {f for f, _ in ne}
    if len(ofiles) != 1 or len(nfiles) != 1:
        return None, None
    (of,), (nf,) = ofiles, nfiles
    if of == path and nf.startswith(inc):
        how = f"moved to {nf}"
    elif nf == path and of.startswith(inc):
        how = f"moved from {of}"
    else:
        return None, None
    ot, nt = record_type(old_scope.idx.get(name, [])), record_type(new_scope.idx.get(name, []))
    if ot is not None and nt is not None:
        lo, ln = clint.record_layout(ot), clint.record_layout(nt)
        if lo is None or ln is None:
            return None, f"{name} {how}, incomplete"
        diff = clint.layout_diff({name: lo}, {name: ln}, types=True)
        if not diff and lo != ln:  # layout_diff keeps renamed fields (padding names) and bitfield widths
            diff = [f"{name} {o[0]} -> {n[0]}" if o[0] != n[0] else f"{name} {o[0]} width {o[2]} -> {n[2]}"
                    for o, n in zip(lo[1], ln[1]) if o != n] or [f"{name} fields {len(lo[1])} -> {len(ln[1])}"]
        return (None, f"{name} {how}, changed: " + "; ".join(diff)) if diff else (how, None)
    if ot is not None or nt is not None or sorted(t for _, t in oe) != sorted(t for _, t in ne):
        return None, f"{name} {how}, changed"
    return how, None


def decl_signature(c):
    """Canonical type of a function or variable declaration, or of a function definition (a caller
    depends on its callee's signature, never on its body): (kind, storage class, canonical type, and
    for a function its canonical return and parameter types, variadic-ness and written
    prototype-ness: `T f();` is unprototyped even where clang lends a builtin its prototype), else
    None (variable definitions: their initialiser is part of what a user reaches)."""
    if c.kind not in (CursorKind.FUNCTION_DECL, CursorKind.VAR_DECL) or \
            (c.is_definition() and c.kind != CursorKind.FUNCTION_DECL):
        return None
    t = c.type.get_canonical()
    sig = (c.kind.name, c.storage_class.name, t.spelling)
    if c.kind == CursorKind.FUNCTION_DECL:
        proto = t.kind == TypeKind.FUNCTIONPROTO
        toks = [x.spelling for x in c.get_tokens()]
        for i in range(len(toks) - 2):
            if toks[i] == c.spelling and toks[i + 1] == "(":
                proto = proto and toks[i + 2] != ")"  # clang gives `T builtin();` the builtin's prototype
                break
        sig += (t.get_result().spelling, proto, proto and t.is_function_variadic(),
                tuple(a.spelling for a in t.argument_types()) if proto else ())
    return sig


def respelled_decl(path, name, ov, nv, old_scope, new_scope, types=None):
    """'NAME declaration respelled|moved to|from <header>, same type' when NAME's top-level
    declarations (OV and NV, its `Scope.closure` values in OLD_SCOPE and NEW_SCOPE) are function or
    variable declarations whose text changed, possibly moving between PATH's file scope and an
    include/ header, but whose `decl_signature`s are identical (K&R vs prototyped is a change) once
    TYPES' renames (`renamed_types`) apply to OLD_SCOPE's; else None."""
    os_, ns = ([decl_signature(c) for c in sc.idx.get(name, [])] for sc in (old_scope, new_scope))
    if not os_ or not ns or None in os_ or None in ns or {respell(s, types) for s in os_} != set(ns):
        return None
    inc = "include/"
    ofiles = {f for f, _ in ov if (f, _) not in nv}
    nfiles = {f for f, _ in nv if (f, _) not in ov}
    if ofiles == {path} and len(nfiles) == 1 and next(iter(nfiles)).startswith(inc):
        return f"{name} declaration moved to {next(iter(nfiles))}, same type"
    if nfiles == {path} and len(ofiles) == 1 and next(iter(ofiles)).startswith(inc):
        return f"{name} declaration moved from {next(iter(ofiles))}, same type"
    return f"{name} declaration respelled, same type"


def type_renames(path, old_body, new_body, old_closure, new_closure, old_scope, new_scope):
    """({old: new}, closure renamer) when OLD_BODY and NEW_BODY differ only in identifiers naming a
    file-local typedef, record or enum (typedef name and/or tag) of PATH that was renamed, mapped
    one-to-one, each renamed declaration identical apart from the name (same token text once renamed;
    a record also the same `clint.record_layout`, field types included). A local type only in
    OLD_CLOSURE (reached through a declaration, not the body) pairs with the one new-only local type
    whose renamed text it matches. ({}, None) when nothing was renamed; else None. The renamer maps
    a `Scope.closure` of the old side onto new names and texts."""
    if len(old_body) != len(new_body):
        return None
    fwd, back = {}, {}
    for x, y in zip(old_body, new_body):
        if x.kind != y.kind or (x.kind != TokenKind.IDENTIFIER and x.spelling != y.spelling):
            return None
        if x.spelling != y.spelling and (fwd.setdefault(x.spelling, y.spelling) != y.spelling
                                         or back.setdefault(y.spelling, x.spelling) != x.spelling):
            return None
    want, typed = os.path.realpath(os.path.join(ROOT, path)), (
        CursorKind.TYPEDEF_DECL, CursorKind.STRUCT_DECL, CursorKind.UNION_DECL, CursorKind.ENUM_DECL)

    def local_type(scope, name):
        cs = scope.idx.get(name, [])
        return cs if cs and all(c.kind in typed and c.location.file is not None
                                and os.path.realpath(c.location.file.name) == want for c in cs) else None

    def texts(scope, name):
        return sorted((rel(os.path.join(ROOT, c.location.file.name)),
                       " ".join(fwd.get(t.spelling, t.spelling) if t.kind == TokenKind.IDENTIFIER else t.spelling
                                for t in decl_tokens(c)))
                      for c in scope.idx.get(name, []))

    news = [n for n in set(new_closure) - set(old_closure) if local_type(new_scope, n) and n not in old_scope.idx]
    for o in sorted(set(old_closure) - set(new_closure) - set(fwd)):
        if not local_type(old_scope, o):
            continue
        hits = []
        for n in news:
            if n not in back:
                fwd[o] = n
                if texts(old_scope, o) == new_scope.direct(n)[0]:
                    hits.append(n)
                del fwd[o]
        if len(hits) == 1:
            fwd[o], back[hits[0]] = hits[0], o
    if not fwd:
        return {}, None

    for o, n in fwd.items():
        oc, nc = local_type(old_scope, o), local_type(new_scope, n)
        if oc is None or nc is None or n in old_scope.idx or texts(old_scope, o) != new_scope.direct(n)[0]:
            return None
        ot, nt = record_type(oc), record_type(nc)
        if ot is not None and nt is not None:
            lo, ln = clint.record_layout(ot), clint.record_layout(nt)
            if lo is None or ln is None or clint.layout_diff({n: lo}, {n: ln}, types=True):
                return None

    def renamer(scope, closure):
        return {fwd.get(k, k): texts(scope, k) if v is not None else v for k, v in closure.items()}
    return fwd, renamer


def scope_equivalent(path, old_body, new_body, old_closure, new_closure, old_scope, new_scope, rev=None):
    """({name: 'NAME moved to|from <header>, identical' or a `respelled_decl` description}, None)
    when a function is unchanged apart from file-scope text it does not use: same body tokens, and
    every top-level declaration, typedef, record, enum or macro it reaches (its `Scope.closure` in
    each version, OLD_CLOSURE and NEW_CLOSURE) has the same text in both versions, only moved,
    identical, between PATH's file scope and an include/ header (`moved_decl`), or is a function
    or variable declaration respelled with the same canonical type (`respelled_decl`), or one whose
    tokens differ only by literals respelled as same-value enum constants or macros, by enum
    constants renamed in place, or by other same-value respellings (`value_respelled`; those enums
    compare as unchanged), or is an enum that only gained constants, the others keeping their values
    (`enum_superset`: 'enum <tag> superset, N constants added', its added constants too); names only
    reached through respelled declarations (a `size_t` in the new prototype, the enum of a new
    constant) may appear or vanish and map to None; else (None, why: '' or the changed moved
    declaration). Callers parse both versions against the current headers; REV = (scope, closure) of
    the old text parsed with REV's headers supplies the old side of a name whose declarations differ
    (the current headers may already hold a declaration moved into them, or no longer one moved out).
    A file-local typedef, record or enum renamed with an otherwise identical declaration
    (`type_renames`) maps old name to new in the body and closures: 'type OLD renamed NEW, identical'."""
    tr = type_renames(path, old_body, new_body, old_closure, new_closure,
                      rev[0] if rev is not None else old_scope, new_scope)
    if tr is None:
        return None, ""
    renamed, renamer = tr
    if renamed:
        old_closure = renamer(old_scope, old_closure)
        if rev is not None:
            rev = (rev[0], renamer(rev[0], rev[1]))
        old_body = new_body
    moved = {n: f"type {o} renamed {n}, identical" for o, n in renamed.items()}
    oneside, failed, vleaves, vnames = [], [], set(), set()
    for name in sorted(set(old_closure) | set(new_closure)):
        ov, nv, oscope = old_closure.get(name), new_closure.get(name), old_scope
        if ov == nv:
            continue
        if rev is not None:
            oscope, ov = rev[0], rev[1].get(name)
            if ov == nv:
                continue
        # an enum that only gained constants, the others keeping their values (`enum_superset`), reached under
        # its tag, a kept constant or an added one
        sup = enum_superset(oscope, new_scope, name, name) if nv is not None else None
        if sup is not None:
            moved[name] = sup
            continue
        if ov is None or nv is None:
            oneside.append((name, ov is None))
            continue
        how, why = moved_decl(path, name, ov, nv, oscope, new_scope)
        if how is not None:
            moved[name] = f"{how}, identical"
            continue
        resp = respelled_decl(path, name, ov, nv, oscope, new_scope)
        if resp is None:
            # literals respelled as same-value enum constants or macros, or enum constants renamed in place
            # (`value_respelled`: `s32 gInitialMap = 0x28;` -> `= MAP_STARTUP;`): the enums renamed in place
            # compare as unchanged, and the declaration is a leaf (its new names reached through it only)
            vr = value_respelled(oscope, name, new_scope, name)
            if vr is None:
                failed.append((name, why or ""))
                continue
            resp = vr[0]
            vleaves.add(name)
            vnames |= vr[1]
        moved[name] = resp
    failed = [why for name, why in failed if name not in vnames]
    if failed:
        return None, failed[0]
    for name in vnames & (set(old_closure) | set(new_closure)):
        moved.setdefault(name, None)
    oneside = [(name, new_only) for name, new_only in oneside if name not in vnames]
    if oneside:
        # a name on one side only is unchanged when only respelled declarations reach it there
        leaves = {n for n, m in moved.items() if m and m.endswith(", same type")} | vleaves
        if not leaves:
            return None, ""
        roots = {t.spelling for t in old_body if t.kind == TokenKind.IDENTIFIER}
        oscope = rev[0] if rev is not None else old_scope
        ocl, ncl = (sc.closure(roots, pastes=True, leaves=leaves) for sc in (oscope, new_scope))
        for name, new_only in oneside:
            if name in (ncl if new_only else ocl):
                return None, ""
            moved[name] = None
    return moved, None


PARAM_TYPE_PREFIX = {"(", ",", "const", "volatile", "unsigned", "signed", "short", "long", "struct", "union",
                     "enum", "register"}
C_TYPE_WORDS = PARAM_TYPE_PREFIX | {"void", "int", "char", "float", "double"}


def params_renamed(old_closure, new_closure, old_name, new_name):
    """NEW_CLOSURE with each function whose declarations differ from OLD_CLOSURE's only in
    parameter names (a prototype naming none counts as the same) given OLD_CLOSURE's entry;
    the carried function itself may have been renamed from OLD_NAME to NEW_NAME."""
    def proto(s, rename=None):
        w = s.split(" ")
        if rename:
            w = [old_name if x == rename else x for x in w]
        return {" ".join(x for i, x in enumerate(w) if not (
            0 < i < len(w) - 1 and w[i + 1] in (",", ")") and w[i - 1] not in PARAM_TYPE_PREFIX
            and re.fullmatch(r"[A-Za-z_]\w*", x) and x not in C_TYPE_WORDS))}

    def sig(v, rename=None):
        return set().union(*(proto(s, rename) for _, s in v)) if v else None

    out = dict(new_closure)
    if old_name != new_name:
        if old_name in out or new_name not in out or old_name not in old_closure:
            return new_closure
        nv = out.pop(new_name)
        if len(sig(old_closure[old_name])) != 1 or sig(nv, new_name) != sig(old_closure[old_name]):
            return new_closure
        out[old_name] = old_closure[old_name]
    for name, nv in out.items():
        ov = old_closure.get(name)
        if ov is not None and ov != nv and len(sig(ov)) == 1 and sig(ov) == sig(nv):
            out[name] = ov
    return out


CARRY_CHUNK = 25  # files per `carry` chunk: one batched compile per side and one ledger append each


def carry_pool_size():
    """Default `carry --jobs`: half the cores, at most 4 (the host also runs other agents' builds)."""
    return max(1, min(4, (os.cpu_count() or 2) // 2))


def _collect_each(items, rev, at=None):
    """`cwarn.collect(ITEMS, rev=REV)` as ([warnings, or None for a file that failed], {path: error}): one
    batch, or after a failed batch one call per item, so the failing file is named and the others still
    compile. AT: the rev a failure names (REV's text compiled against the working tree's headers)."""
    try:
        return cwarn.collect(items, rev=rev), {}
    except cwarn.CompileError as ex:
        if len(items) == 1:
            ex.rev = ex.rev or at
            return [None], {items[0][0]: str(ex)}
    out, bad = [], {}
    for it in items:
        try:
            out += cwarn.collect([it], rev=rev)
        except cwarn.CompileError as ex:
            ex.rev = ex.rev or at
            out.append(None)
            bad[it[0]] = str(ex)
    return out, bad


def _carry_prepare(a, files, hdrs):
    """(`_carry_job` jobs, {path: compile error}) of FILES: REV's texts, and REV's and HEAD's cfe warnings,
    compiled in one `cwarn.collect` per side (as `analyze` would: REV's headers equal to the working
    tree's use the shared working-tree cache). A file whose compile fails gets no job."""
    olds = [subprocess.run(["git", "show", f"{a.rev}:{p}"], cwd=ROOT, capture_output=True, text=True).stdout
            for p in files]
    owarns, bad = _collect_each([(p, t, None) for p, t in zip(files, olds)], a.rev if hdrs else None, a.rev)
    keep = [i for i, p in enumerate(files) if p not in bad]
    nwarns, nbad = _collect_each([(files[i], None, None) for i in keep], None)
    bad.update(nbad)
    return [(files[i], a.rev, hdrs, olds[i], owarns[i], nw, a.func)
            for i, nw in zip(keep, nwarns) if files[i] not in nbad], bad


def carry_renames(a, emit):
    """Re-stamp the newest fresh-at-REV events of every function
    that changed from REV to HEAD only by renames of declared names (`rename_equivalent` over its
    body and the file's top level), or by renames in its body or none (REV's parsed with REV's
    headers, so renamed fields of an include/ record resolve) with every declaration it reaches
    equal modulo the renames (`header_renames`: records, include/ or the .c's own, keeping their
    layout modulo field names; declarations moved or respelled with the same type; typedefs and
    records renamed with the same declaration, `renamed_types` of REV's and HEAD's parse, applied to
    the body's and those declarations' types), or only by file-scope text of the .c it does not use,
    by declarations it uses moving unchanged between the .c and an include/ header, or by an enum it
    reaches only gaining constants (`scope_equivalent`, `enum_superset`; in `header_renames` too), or by
    integer literals respelled as enum constants of the same value (`enum_literal_pairs`; the enum may be
    new in the .c or an include/ header) or as object-like macros of the same value whose definition,
    alias chain included, is unchanged (`macro_literal_pairs`), or by enum constants renamed in place
    with the same value, their enum otherwise identical (`enum_constant_renames`), or by any other
    literal, enum constant or object-like macro respelled as another of the same value (`value_pairs`:
    `AL_MIDI_Stop` -> `CSP_CTRL_FADE_SET`), in its body or in a declaration it reaches
    (`value_respelled`: `s32 gInitialMap = 0x28;` -> `= MAP_STARTUP;`), with HEAD's fingerprints and
    site keys.
    REV's text is analysed (parsed, fingerprinted and compiled for its warning sites) with REV's
    headers. A.func: only functions so named at REV or HEAD.
    Files go in chunks of A.chunk: per chunk REV's and HEAD's cfe warnings compile in one `cwarn.collect`
    each (`_carry_prepare`; the next chunk's compile runs while this one is analysed), the files'
    analyses (`_carry_job`) run in a spawn pool of A.jobs workers (in-process for one worker or at most
    two files) and replay in file order through `restamp`, which reads the ledger one shard at a time
    (`Shards`: only the shards of the functions it re-stamps), and EMIT(chunk number, chunk count, its
    analysed files, events, skipped, carried lines) takes each chunk's results as it finishes.
    Returns {path: cfe compile error} of the files left out."""
    files = [rel(p) for p in a.files or [
        p for p in ledger.git("diff", "--name-only", a.rev, "HEAD", "--", "src").split()
        if p.endswith(".c") and "/libultra/" not in p and os.path.exists(os.path.join(ROOT, p))]]
    for p in files:
        seg_of(p)  # a path outside src/<seg>/ exits before anything is compiled
    hdrs = rev_headers(a.rev)
    chunks = [files[i:i + a.chunk] for i in range(0, len(files), a.chunk)]
    workers = min(a.jobs, len(files)) if len(files) > 2 else 1
    failed, ledger_shards = {}, Shards()
    with (multiprocessing.get_context("spawn").Pool(workers) if workers > 1 else contextlib.nullcontext()) as pool:
        nxt = _carry_prepare(a, chunks[0], hdrs) if chunks else None
        for i in range(len(chunks)):
            jobs, bad = nxt
            failed.update(bad)
            pending = pool.map_async(_carry_job, jobs, chunksize=1) if pool is not None else None
            nxt = _carry_prepare(a, chunks[i + 1], hdrs) if i + 1 < len(chunks) else None
            results = pending.get() if pending is not None else [_carry_job(j) for j in jobs]
            out, skipped, lines = [], [], []
            for job, acts in zip(jobs, results):
                path = job[0]
                for act in acts:
                    if act[0] == "skip":
                        skipped.append(act[1])
                        continue
                    _, fo, fn, pairs, how, hdr_moved = act
                    nfp = (fn["fp_local"], fn["fp_hdr"], fn.get("fp_hdr2"))
                    ledger_shards.need(seg_of(path), fn["vram"])
                    restamp(a, seg_of(path), path, fo, fn, pairs, how,
                            lambda e: hdr_fresh(e, nfp) or (hdr_moved and e.get("fp_hdr2") is not None),
                            ledger_shards.by_site, ledger_shards.by_func, out, lines)
            emit(i + 1, len(chunks), [j[0] for j in jobs], out, skipped, lines)
    return failed


def _carry_job(job):
    """carry_renames' analysis of one file: [("skip", line) | ("carry", fo, fn, pairs, how, hdr_moved)] in
    its order, plain data (it runs in a spawn pool). JOB = (path, REV, REV's headers (`rev_headers`),
    REV's text, REV's and HEAD's cfe warnings, function names (`--func`))."""
    path, rev, hdrs, old_text, old_warns, new_warns, funcs = job
    seg = seg_of(path)
    new_text = open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read()
    # REV's sites (its warning sites compiled against REV's headers) and fingerprints, so events
    # recorded at REV are found; the equivalence checks below parse both texts against the current
    # headers (header changes are --header-carve's; REV's scope only for declarations moved out of
    # a header since). HEAD's analysis keeps its parse (HEAD's text, the current headers): the
    # equivalence checks' HEAD side, so HEAD is parsed once
    old = analyze(path, seg, text=old_text, hdrs=hdrs, rev=rev, keep=True, warns=old_warns)
    new = analyze(path, seg, keep=True, warns=new_warns)
    if len(old["functions"]) != len(new["functions"]):
        return [("skip", f"{path}: function count changed")]
    full = os.path.join(ROOT, path)
    otu = clint.parse(path, unsaved=[(full, old_text)])  # REV's text with the current headers (not `old`'s parse)
    otoks = [(t.location.line, t) for t in file_tokens(otu, path)]
    ntoks = [(t.location.line, t) for t in new["toks"]]
    oscope, nscope = Scope(otu, [(full, old_text)]), new["scope"]
    onames, nnames = idents_by_line(t for _, t in otoks), new["by_line"]
    types, acts = None, []  # `renamed_types` of REV's parse and HEAD's, once a function needs them
    for fo, fn in zip(old["functions"], new["functions"]):
        if funcs and fo["name"] not in funcs and fn["name"] not in funcs:
            continue
        if fn["vram"] is None or fo["vram"] not in (None, fn["vram"]):
            acts.append(("skip", f"{path}: {fn['name']}: identity changed"))
            continue
        if fo["fp_local"] == fn["fp_local"]:
            continue  # same text: its events are as fresh as they were (header changes: --header-carve)
        # file-scope sites (skip and declaration lines above the function) may be tagged, retagged
        # (`// PROTO:` -> `// FAKE: callee prototype steer`) or untagged: comments only, the tokens
        # are compared below. Body sites must keep their kinds; file-scope ones pair by key, so a
        # new or retagged one starts its own ladder.
        ob = [s for s in fo["sites"] if fo["line"] <= s["line"] <= fo["end"]]
        nb = [s for s in fn["sites"] if fn["line"] <= s["line"] <= fn["end"]]
        sites_match = [s["kind"] for s in ob] == [s["kind"] for s in nb]
        nkeys = {s["key"]: s for s in fn["sites"] if s not in nb}
        pairs = list(zip(ob, nb)) + [(s, nkeys[s["key"]]) for s in fo["sites"]
                                     if s not in ob and s["key"] in nkeys]
        lo = carry_lines(old["functions"], fo, old_text.count("\n") + 1)
        ln = carry_lines(new["functions"], fn, new_text.count("\n") + 1)
        obody = [t for i, t in otoks if fo["line"] <= i <= fo["end"]]
        nbody = [t for i, t in ntoks if fn["line"] <= i <= fn["end"]]
        how, hdr_moved = "identifier renames only", False
        otop, ntop = [t for i, t in otoks if i in lo], [t for i, t in ntoks if i in ln]
        # integer literals respelled as enum constants or as object-like macros of the same value (the macro's
        # definition unchanged since REV), enum constants renamed in place keeping their value, and any other
        # value spelling respelled with the same value (`value_pairs`), compare as REV's tokens; the new names
        # (and the old names of those other respellings) are left out of the body's reach, and a renamed enum
        # (equal to REV's modulo the renames) out of the reached declarations compared and hashed
        obt = [t for t in old["toks"] if fo["line"] <= t.location.line <= fo["end"]]
        lit = enum_literal_pairs(obody, nbody)
        mac = macro_literal_pairs(obody, nbody, old["scope"], nscope)
        ren, renamed, enum_skip = enum_constant_renames(obody, obt, nbody, old["scope"], nscope)
        val, values = value_pairs(obody, obt, nbody, old["scope"], nscope, taken={**lit, **mac, **ren})
        sub, enum_names, old_names, note = {**lit, **mac, **ren, **val}, set(), set(), None
        if sub:
            enum_names = {t.spelling for t in nbody if id(t) in sub} - {
                t.spelling for t in nbody if id(t) not in sub and t.kind == TokenKind.IDENTIFIER}
            vold = {id(x) for x in val.values()}
            old_names = {x.spelling for x in val.values()} - {
                t.spelling for t in obody if id(t) not in vold and t.kind == TokenKind.IDENTIFIER}
            note = "; ".join(respelling_notes(nbody, lit, mac, renamed, values))
            nbody = [sub.get(id(t), t) for t in nbody]
            ntop = [sub.get(id(t), t) for t in ntop]
        nfn_names = [n for n in body_names(nnames, fn) if n not in enum_names]

        def ofn_names(by_line):  # REV's body names without the old spellings of values respelled
            return [n for n in body_names(by_line, fo) if n not in old_names]

        def unrenamed(cl):  # CL without the names of the enums renamed in place
            return {k: v for k, v in cl.items() if k not in enum_skip} if enum_skip else cl

        via_rename_map = False
        # type names respelled through an alias and macros renamed take the full check below, which
        # compares the declarations they reach with REV's (automatic results carry too)
        if not sites_match or type_respellings(otop, ntop) or macro_renames(otop, ntop) or not rename_equivalent(
                otop, ntop, lambda n: sym_addr(seg, n, rev), lambda n: sym_addr(seg, n, None)):
            how = "unrelated file-scope changes only"
            if not sites_match:
                acts.append(("skip", f"{path}: {fn['name']}: sites changed"))
                continue
            ocl = unrenamed(oscope.closure(ofn_names(onames), pastes=True))
            ncl = unrenamed(nscope.closure(nfn_names, pastes=True))
            paste = oscope.unbounded(ocl) or nscope.unbounded(ncl)
            if paste:
                acts.append(("skip", f"{path}: {fn['name']}: token-pasting macro {paste}: dependencies not tracked"))
                continue
            rnames = ofn_names(old["by_line"])
            # a body differing only by renames of its own locals/params (each keeping its
            # type) is compared at file scope as REV's body: renamed names are never
            # file-scope (rename_equivalent rejects globals/functions), so the reach is the same;
            # type names respelled through an alias and macro names are file-scope names: not such a body
            body_renamed = len(obody) == len(nbody) and any(
                x.spelling != y.spelling for x, y in zip(obody, nbody)) and not type_respellings(
                obody, nbody) and not macro_renames(obody, nbody) and rename_equivalent(
                obody, nbody, lambda n: sym_addr(seg, n, rev), lambda n: sym_addr(seg, n, None))
            if body_renamed:
                ncl = params_renamed(ocl, ncl, fo["name"], fn["name"])
            moved, why = scope_equivalent(
                path, obody, obody if body_renamed else nbody, ocl, ncl, oscope, nscope,
                rev=(old["scope"], unrenamed(old["scope"].closure(rnames, pastes=True))))
            if moved is None:
                # renamed fields of a reached record only resolve in REV's text against REV's
                # headers: compare that parse of the body with HEAD's (identical, or renaming
                # names), and every declaration the body reaches (the .c's own ones too, so unused
                # file-scope text may differ) modulo the renames
                if types is None:
                    types = renamed_types(old["scope"], nscope)
                fwd = rename_map(obt, nbody, lambda n: sym_addr(seg, n, rev), lambda n: sym_addr(seg, n, None),
                                 types)
                recs = None
                if fwd is not None:
                    ocl = unrenamed(old["scope"].closure(rnames, pastes=True))
                    paste = old["scope"].unbounded(ocl)
                    recs, hmoved, hwhy = (None, None, f"token-pasting macro {paste}") if paste else header_renames(
                        path, old["scope"], ocl, nscope, unrenamed(nscope.closure(nfn_names, pastes=True)),
                        fwd, obt, nbody, lambda n: sym_addr(seg, n, rev), lambda n: sym_addr(seg, n, None),
                        types)
                    why = why or hwhy
                if recs is None:
                    acts.append(("skip", f"{path}: {fn['name']}: not a pure rename; body or a declaration it uses "
                                 "changed" + (f" ({why})" if why else "")))
                    continue
                # every reached declaration unchanged apart from the renames: automatic results carry too
                trs = type_respellings(obt, nbody)
                how = "; ".join((["renames"] if fwd else []) + (
                    ["record field renames: " + ", ".join(recs)] if recs else []) + (
                    [f"type names respelled ({', '.join(trs)}), same canonical types"] if trs else [])
                    + sorted(set(hmoved.values()))) or how
                moved, body_renamed, hdr_moved, via_rename_map = {}, False, True, True
            if moved or (sub and not via_rename_map):
                if moved:
                    how = "; ".join(sorted({m for m in moved.values() if m}))
                # the reached include/ declarations apart from the moved ones unchanged since REV:
                # automatic results carry too
                hdr_moved = old["scope"].fp_hdr2(rnames, fo["fp_hdr"], skip=set(moved) | enum_skip) == nscope.fp_hdr2(
                    nfn_names, fn["fp_hdr"], skip=set(moved) | enum_skip)
            if body_renamed:
                how = f"renames; {how}"
        elif sub:
            # the reached include/ declarations unchanged since REV apart from the new enum constants and
            # the enums renamed in place
            hdr_moved = old["scope"].fp_hdr2(ofn_names(old["by_line"]), fo["fp_hdr"],
                                             skip=enum_skip) == nscope.fp_hdr2(nfn_names, fn["fp_hdr"], skip=enum_skip)
        if sub:
            how = note if how == "identifier renames only" else f"{how}; {note}"
        acts.append(("carry", fo, fn, pairs, how, hdr_moved))
    return acts


def restamp(a, seg, path, fo, fn, pairs, how, auto_ok, by_site, by_func, out, lines):
    """Append to OUT copies of the newest fresh-at-REV events of function FO (function-level, and per
    site of PAIRS [(REV site, HEAD site)]) re-stamped with HEAD's FN: fingerprints, site keys, unit
    A.unit, agent `carry` and a note `carried from REV (HOW)`. An automatic method carries only when
    AUTO_OK(event). Results already recorded or carried at HEAD's fingerprints are not carried again.
    Appends FN's carried line to LINES."""
    vram, n0 = f"{fn['vram']:08X}", len(out)
    # a REV site of a function unresolved at REV has no key: its events are unknown
    keys = [(None, None)] + [(so["key"], sn_) for so, sn_ in pairs if so["key"] is not None]
    nfp = (fn["fp_local"], fn["fp_hdr"], fn.get("fp_hdr2"))
    ofp = (fo["fp_local"], fo["fp_hdr"], fo.get("fp_hdr2"))
    for okey, nsite in keys:
        evs = by_func[(seg, vram)] if okey is None else by_site.get(okey, [])
        here = by_func[(seg, vram)] if nsite is None else by_site.get(nsite["key"], [])
        # results already recorded or carried at HEAD's fingerprints (a carried event keeps its
        # time): a rerun of the same carry adds nothing
        done = {(x["method"], x["t"], x["outcome"]) for x in here if x["fp_local"] == fn["fp_local"]
                and (x["method"] not in AUTO or hdr_fresh(x, nfp))}
        newest = {}
        for e in evs:  # newest by time, as `mark` reads them (carried events keep their `t`)
            if e["fp_local"] == fo["fp_local"] and (e["method"] not in AUTO or hdr_fresh(e, ofp)):
                if e["method"] not in newest or e["t"] >= newest[e["method"]]["t"]:
                    newest[e["method"]] = e
        for e in newest.values():
            if (e["method"], e["t"], e["outcome"]) in done:
                continue
            if e["method"] in AUTO and not auto_ok(e):
                continue  # reached headers changed since REV, not compared: automatic results stay stale
            c = dict(e, unit=a.unit, agent="carry", name=fn["name"], file=path, fp_local=fn["fp_local"],
                     fp_hdr=fn["fp_hdr"], fp_hdr2=fn.get("fp_hdr2"), site=nsite["key"] if nsite else None,
                     note=f"carried from {a.rev} ({how})" + (f": {e['note']}" if e["note"] else ""))
            out.append(c)
    if len(out) > n0:
        lines.append(f"{path}: {fn['name']}: {', '.join(sorted({e['method'] for e in out[n0:]}))} ({how})")


def carry_file_renames(a, by_site, by_func):
    """(events, skipped, carried lines) re-stamping the newest fresh-at-REV events of every function of
    a src file that REV..HEAD renamed (`rename.py files`: src/<seg>/<old>.c -> <new>.c, sharing the hex
    offset prefix, its generated proto header renamed with it) or changed only by such renamed
    `"proto/..."` include paths, with HEAD's path, fingerprints and site keys. Every change under
    src/ and include/ since REV must be part of such renames, else it exits: REV sits right before
    rename-only commits. Automatic results carry too (the reached headers are equal modulo the
    renames). REV's text is analysed under HEAD's path (HEAD's make flags) with REV's headers."""
    import protos

    def die(msg):
        sys.exit(f"quality: carry --file-renames: {msg}")

    def show(p):
        r = subprocess.run(["git", "show", f"{a.rev}:{p}"], cwd=ROOT, capture_output=True)
        if r.returncode:
            die(f"git show {a.rev}:{p} failed")
        return r.stdout

    def head(p):
        with open(os.path.join(ROOT, p), "rb") as f:
            return f.read()

    # the checks compare REV with HEAD, but HEAD's side is analysed from the working tree: an
    # uncommitted src/ or include/ change (a shared header edit) would be carried unchecked
    dirty = ledger.git("status", "--porcelain", "--untracked-files=all", "--", "src", "include").splitlines()
    if dirty:
        die(f"uncommitted changes under src/ or include/ ({dirty[0].strip()}): commit or stash them first")
    dels, adds, mods = {}, {}, []
    for row in ledger.git("diff", "--name-status", "--no-renames", a.rev, "HEAD", "--", "src", "include").splitlines():
        st, p = row.split("\t", 1)
        parts = p.split("/")
        src = p.startswith("src/") and p.endswith(".c") and len(parts) == 3
        proto = p.startswith("include/proto/") and p.endswith(".h") and len(parts) == 4
        if "/libultra/" in p or not (src or proto):
            die(f"{p} changed since {a.rev}: carry --file-renames needs a REV right before rename-only commits")
        if st == "M" and src:
            mods.append(p)
            continue
        if st not in ("A", "D"):
            die(f"{p} changed since {a.rev}: carry --file-renames needs a REV right before rename-only commits")
        stem = os.path.splitext(parts[-1])[0]
        prefix = re.match(r"[0-9A-F]+(?=_|$)", stem)
        side = dels if st == "D" else adds
        k = ("src" if src else "proto", parts[-2], prefix.group(0) if prefix else stem)
        if not prefix or k in side:
            die(f"unpaired {st} {p}")
        side[k] = (stem, p)
    for k in sorted(dels.keys() ^ adds.keys()):
        die(f"unpaired D {dels[k][1]}" if k in dels else f"unpaired A {adds[k][1]}")
    stems = {(k[1], dels[k][0]): adds[k][0] for k in dels if k[0] == "src"}
    for k in sorted(dels):
        if k[0] != "proto":
            continue
        seg, old, new = k[1], dels[k][0], adds[k][0]
        if stems.get((seg, old)) != new:
            die(f"unpaired D {dels[k][1]}")
        want = show(dels[k][1]).replace(f"src/{seg}/{old}.c".encode(), f"src/{seg}/{new}.c".encode()).replace(
            protos.guard(seg, old).encode(), protos.guard(seg, new).encode())
        if head(adds[k][1]) != want:
            die(f"{adds[k][1]} differs beyond the rename")
    reps = [(f'"proto/{s}/{o}.h"'.encode(), f'"proto/{s}/{n}.h"'.encode()) for (s, o), n in sorted(stems.items())]
    jobs = [(adds[k][1], dels[k][1], f"file renamed from {dels[k][1]}") for k in sorted(dels) if k[0] == "src"]
    jobs += [(p, p, "proto include paths renamed") for p in mods]
    texts = {}
    for path, old_path, _ in jobs:
        raw = show(old_path)
        conv = raw
        for o, n in reps:
            conv = conv.replace(o, n)
        if conv != head(path):
            die(f"{path} changed beyond include renames")
        texts[path] = raw.decode("utf-8", errors="replace")
    out, skipped, lines = [], [], []
    hdrs = rev_headers(a.rev)
    # libclang resolves an include only through a file on disk: REV's proto headers, gone at HEAD,
    # are put back while the files are analysed (HDRS supplies their REV text either way)
    absent = [p for p, t in sorted(hdrs.items()) if t is not None and not os.path.exists(os.path.join(ROOT, p))]
    try:
        for p in absent:
            with open(os.path.join(ROOT, p), "w", encoding="utf-8", newline="\n") as f:
                f.write(hdrs[p])
        for path, old_path, how in sorted(jobs):
            seg = seg_of(path)
            old, new = analyze(path, seg, text=texts[path], hdrs=hdrs, rev=a.rev), analyze(path, seg)
            if len(old["functions"]) != len(new["functions"]):
                skipped.append(f"{path}: function count changed")
                continue
            for fo, fn in zip(old["functions"], new["functions"]):
                if fo["name"] != fn["name"] or fn["vram"] is None or fo["vram"] != fn["vram"] or [
                        (s["key"], s["kind"]) for s in fo["sites"]] != [(s["key"], s["kind"]) for s in fn["sites"]]:
                    skipped.append(f"{path}: {fn['name']}: identity or sites changed")
                    continue
                if (fo["fp_local"], fo["fp_hdr"], fo.get("fp_hdr2")) == (
                        fn["fp_local"], fn["fp_hdr"], fn.get("fp_hdr2")):
                    continue
                restamp(a, seg, path, fo, fn, list(zip(fo["sites"], fn["sites"])), how, lambda e: True,
                        by_site, by_func, out, lines)
    finally:
        for p in absent:
            os.remove(os.path.join(ROOT, p))
    return out, skipped, lines


CARVE_KIND = {CursorKind.FUNCTION_DECL: "prototype", CursorKind.MACRO_DEFINITION: "macro",
              CursorKind.TYPEDEF_DECL: "typedef", CursorKind.ENUM_DECL: "enum", CursorKind.VAR_DECL: "declaration"}


def record_type(cursors):
    """The record type a name's top-level CURSORS (`top_index`) define (struct/union definitions,
    typedefs of that record), or None when any of them is something else."""
    t = None
    for c in cursors:
        if c.kind in (CursorKind.STRUCT_DECL, CursorKind.UNION_DECL):
            u = c.type.get_canonical()
        elif c.kind == CursorKind.TYPEDEF_DECL:
            u = c.underlying_typedef_type.get_canonical()
        else:
            return None
        if u.kind != TypeKind.RECORD or (t is not None and u.spelling != t.spelling):
            return None
        t = u
    return t


SIZEOF = re.compile(r"\bsizeof\b")


def carve_changes(old_scope, new_scope, old_names, new_names, body, types=None):
    """(changed record names, None, renames) when every declaration either version's closure reaches
    has the same text in both, or is a record whose layout, alignment and surviving field types are
    kept (`clint.layout_diff` with types: padding carved into named fields; a padding array shrunk
    around them, to a shorter array or to a scalar of its element type, only when neither BODY (the
    function's text) nor a reached declaration uses `sizeof`, and to a scalar only when neither
    accesses that field) or that only one version declares (a type introduced or dropped by such a
    carve). A typedef or record renamed with the same declaration (TYPES: `renamed_types`) is
    unchanged under its new name, as is a declaration whose text, record field types (`respell`)
    or, for a function or variable declaration, `decl_signature` only differ by such renames, and
    an enum that only gained constants, the others keeping their values (`enum_superset`)
    (RENAMES: "type <old> renamed <new>, identical", "<name> declaration respelled, same type",
    "enum <tag> superset, N constants added"); else (names so far, reason, renames so far)."""
    types = types or {}
    ocl, ncl = old_scope.closure(old_names), new_scope.closure(new_names)
    olds = {types.get(k, k): k for k in ocl}
    changed, resized, renames = [], [], []
    for name in sorted(set(olds) | set(ncl)):
        o = olds.get(name, name)
        ocur, ncur = old_scope.idx.get(o, []), new_scope.idx.get(name, [])
        ov = ocl[o] if o in ocl else old_scope.direct(o)[0] if ocur else None
        nv = ncl[name] if name in ncl else new_scope.direct(name)[0] if ncur else None
        if ov == nv:
            continue
        if types and ocur and renamed_texts(old_scope, o, types) == nv:
            if o != name:
                renames.append(f"type {o} renamed {name}, identical")
            continue
        sup = enum_superset(old_scope, new_scope, o, name)
        if sup is not None:
            if sup not in renames:
                renames.append(sup)
            continue
        ot, nt = record_type(ocur), record_type(ncur)
        if (ocur and ot is None) or (ncur and nt is None):
            if types and ocur and ncur:
                os_, ns = [decl_signature(c) for c in ocur], [decl_signature(c) for c in ncur]
                if None not in os_ + ns and set(os_) != set(ns) and {respell(s, types) for s in os_} == set(ns):
                    renames.append(f"{name} declaration respelled, same type")
                    continue
            c = next((c for c in ocur + ncur if c.kind in CARVE_KIND), (ocur + ncur)[0])
            return changed, f"{CARVE_KIND.get(c.kind, 'record')} {name} changed", renames
        if ot is not None and nt is not None:
            lo, ln = respell(clint.record_layout(ot), types), clint.record_layout(nt)
            if lo is None or ln is None:
                return changed, f"record {name} incomplete", renames
            diff = clint.layout_diff({name: lo}, {name: ln}, types=True, resized=resized)
            if diff:
                return changed, "layout changed: " + "; ".join(diff), renames
        changed.append(name)
    texts = [body] + [t for cl in (ocl, ncl) for v in cl.values() for _, t in v]
    if resized and any(SIZEOF.search(t) for t in texts):
        return changed, f"array {resized[0][0]}.{resized[0][1]} resized and sizeof reached", renames
    for rec, f, scalar in resized:
        if scalar and any(re.search(rf"(?:->|\.)\s*{f}\b", t) for t in texts):
            return changed, f"array {rec}.{f} became a scalar and is accessed", renames
    return changed, None, renames


def _carve_job(job):
    """([dict(path, seg, name, vram, rev_fp, now_fp, keys, reason, how)], file-level skips) for every
    function of PATH whose fingerprints differ between REV (its text and HDRS) and the working tree."""
    path, seg, rev, hdrs, added = job
    r = subprocess.run(["git", "show", f"{rev}:{path}"], cwd=ROOT, capture_output=True, text=True)
    if r.returncode:
        return [], []  # no events can be fresh at REV
    # warning sites stay out on both sides: retype (the warning method) is not carried here
    old = analyze(path, seg, text=r.stdout, hdrs=hdrs, keep=True, warnings=False)
    new = analyze(path, seg, keep=True, warnings=False)
    shadow = sorted({rel(i.include.name) for i in old["tu"].get_includes()} & added)
    if shadow:
        return [], [f"{path}: includes {shadow[0]} at {rev}, added since"]
    if old["errors"] > new["errors"]:
        return [], [f"{path}: more clang errors at {rev} (a header deleted since?)"]
    count = collections.Counter(f["name"] for f in old["functions"])
    by_name = {f["name"]: f for f in old["functions"] if count[f["name"]] == 1}
    res, types = [], None  # `renamed_types` of REV's parse and HEAD's, once a function needs them
    for fn in new["functions"]:
        fo = by_name.get(fn["name"])
        if fn["vram"] is None or fo is None or fo["vram"] not in (None, fn["vram"]):
            continue
        rev_fp = (fo["fp_local"], fo["fp_hdr"], fo["fp_hdr2"])
        now_fp = (fn["fp_local"], fn["fp_hdr"], fn["fp_hdr2"])
        if rev_fp == now_fp:
            continue
        reason, how = None, None
        if fo["fp_local"] != fn["fp_local"]:
            reason = "body or file-scope text changed (carry without --header-carve)"
        elif [s["key"] for s in fo["sites"]] != [s["key"] for s in fn["sites"]]:
            reason = "sites changed"
        else:
            onames, nnames = body_names(old["by_line"], fo), body_names(new["by_line"], fn)
            paste = old["scope"].pasted(old["scope"].closure(onames)) or new["scope"].pasted(
                new["scope"].closure(nnames))
            if paste:
                reason = f"token-pasting macro {paste}: dependencies not tracked"
            else:
                body = "\n".join(r.stdout.split("\n")[fo["line"] - 1:fo["end"]])
                if types is None:
                    types = renamed_types(old["scope"], new["scope"])
                changed, reason, renames = carve_changes(old["scope"], new["scope"], onames, nnames, body, types)
                how = "; ".join(([f"header carve: {', '.join(changed) or 'no reached declaration changed'}"]
                                 if changed or not renames else []) + renames)
        res.append(dict(path=path, seg=seg, name=fn["name"], vram=fn["vram"], rev_fp=rev_fp, now_fp=now_fp,
                        keys=[s["key"] for s in fn["sites"]], reason=reason, how=how))
    return res, []


def carry_carves(a, by_site, by_func):
    """(events, skipped, carried lines) re-stamping the newest automatic-method events fresh at REV
    (REV's text of the file and REV's headers) of every function whose fp_local (so its body text)
    and site keys are unchanged and whose reached include/ declarations changed only by layout-
    keeping record carves, typedef/record renames or enums gaining constants (`carve_changes`,
    `renamed_types`, `enum_superset`). The other methods depend on fp_local alone and stay fresh by
    themselves. A function is listed as skipped only when it had something to carry. Only files holding
    automatic events (their `file`, or the function's name when that file is gone) are parsed, so
    file-level skips print only for them."""
    hdrs = rev_headers(a.rev)
    added = {p for p, t in hdrs.items() if t is None}
    # only a function with automatic events fresh at REV is carried or listed: parse only the files those
    # events were recorded or carried in and, for events whose file is gone (`rename.py files` keeps the
    # text, so they stay fresh under the old path), any file naming their function. A function moved
    # text-identically into another existing file is missed (its automatic rungs go stale)
    auto = [e for evs in by_func.values() for e in evs if e["method"] in AUTO] + [
        e for k, evs in by_site.items() if isinstance(k, str) for e in evs if e["method"] in AUTO]  # not (seg, vram)
    exists = {}
    for e in auto:
        if e["file"] not in exists:
            exists[e["file"]] = os.path.exists(os.path.join(ROOT, e["file"]))
    gone = sorted({e["name"] for e in auto if not exists[e["file"]]})
    named = re.compile(r"\b(?:" + "|".join(map(re.escape, gone)) + r")\b") if gone else None
    jobs = []
    for path in [rel(p) for p in a.files] or clint.src_files():
        text = open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read()
        if not exists.get(path) and not (named and named.search(text)):
            continue
        if hdrs and set(included(text, os.path.dirname(path))) & set(hdrs):
            jobs.append((path, seg_of(path), a.rev, hdrs, added))
    if len(jobs) <= 2 or a.jobs == 1:
        results = [_carve_job(j) for j in jobs]
    else:
        with multiprocessing.get_context("spawn").Pool(min(a.jobs, len(jobs))) as pool:
            results = pool.map(_carve_job, jobs, chunksize=2)
    out, skipped, lines = [], [], []
    for res, skips in results:
        skipped += skips
        for r in res:
            if a.func and r["name"] not in a.func:
                continue
            vram, rev_fp, now_fp, carry = f"{r['vram']:08X}", r["rev_fp"], r["now_fp"], []
            for key in [None] + r["keys"]:
                evs = by_func[(r["seg"], vram)] if key is None else by_site.get(key, [])
                newest = {}
                for e in evs:  # newest by time, as `mark` reads them (carried events keep their `t`)
                    if e["method"] in AUTO and e["fp_local"] == rev_fp[0] and hdr_fresh(e, rev_fp):
                        if e["method"] not in newest or e["t"] >= newest[e["method"]]["t"]:
                            newest[e["method"]] = e
                for e in newest.values():
                    if any(x["method"] == e["method"] and x["t"] >= e["t"] and x["fp_local"] == now_fp[0]
                           and hdr_fresh(x, now_fp) for x in evs):
                        continue  # already fresh at HEAD (unaffected, or carried before)
                    carry.append(dict(e, unit=a.unit, agent="carry", file=r["path"], fp_local=now_fp[0],
                                      fp_hdr=now_fp[1], fp_hdr2=now_fp[2],
                                      note=f"carried from {a.rev} ({r['how']})"
                                      + (f": {e['note']}" if e["note"] else "")))
            if not carry:
                continue
            if r["reason"]:
                skipped.append(f"{r['path']}: {r['name']}: {r['reason']}")
                continue
            out += carry
            lines.append(f"{r['path']}: {r['name']}: {', '.join(sorted({e['method'] for e in carry}))} ({r['how']})")
    return out, skipped, lines


def cmd_carry(a):
    """Re-stamp results across renames and file-scope edits (`carry_renames`), with --header-carve
    across layout-keeping header carves (`carry_carves`), or with --file-renames across src file
    renames (`carry_file_renames`). Events keep their time, so knowledge filed after them still
    makes them stale. `carry_renames` prints and appends each chunk of --chunk files as it finishes
    (stderr `carry: chunk I/N: E events: <files>`), so an interrupted run keeps its finished chunks and
    a rerun adds nothing for them; a file whose cfe compile fails is left out and named on stderr
    (`carry: not carried <file>: <error>`), and the run exits 1 after every other chunk."""
    if a.file_renames and (a.header_carve or a.func or a.files):
        sys.exit("quality: carry --file-renames: not with --header-carve, --func or files")
    if a.chunk < 1 or a.jobs < 1:
        sys.exit("quality: carry: --chunk and --jobs need a positive number")
    if a.file_renames or a.header_carve:
        events = load_events()  # once: the whole ledger takes seconds to read
        by_site, by_func = index_events(events)
    else:
        events = load_units()  # carry_renames reads only the shards of the functions it re-stamps
    unit, total = unit_events(a.unit, events), 0

    def emit(i, n, files, out, skipped, lines):
        nonlocal unit, total
        for s in skipped:
            print(f"carry: skipped {s}")
        if a.dry_run:
            for line in lines:
                print(f"carry: would carry {line}")
        elif out:
            append_events(unit + out)
            unit = []
        total += len(out)
        sys.stdout.flush()
        if n is not None:
            print(f"carry: chunk {i}/{n}: {len(out)} events{' (dry run)' if a.dry_run else ''}: {' '.join(files)}",
                  file=sys.stderr, flush=True)

    failed = {}
    if a.file_renames or a.header_carve:
        emit(None, None, None, *(carry_file_renames if a.file_renames else carry_carves)(a, by_site, by_func))
    else:
        failed = carry_renames(a, emit)
    print(f"would carry {total} events from {a.rev}" if a.dry_run else
          f"carried {total} events from {a.rev} to {rel(LEDGER)}", flush=True)
    if failed:
        for p, err in failed.items():
            print(f"carry: not carried {p}: {err}", file=sys.stderr)
        sys.exit(f"quality: carry: {len(failed)} file(s) not carried (cfe compile failed): {' '.join(failed)}")


TEXT_ROWS = ["FAKE", *(f"FAKE {k}" for k in KINDS if k in FAKE_KINDS), "LAYOUT", "ORIG",
             "goto", "proto-type"]
ROWS = TEXT_ROWS + ["protos mismatch", "sites open", "sites exhausted", "functions", "reviewed",
                    "exhausted functions", "uninit warnings", "cfe warnings", "func_ defs", "m2c names", "unk fields",
                    "D_ refs", "magic cases"]


def baseline(rev):
    """TEXT_ROWS counts summed over REV's non-libultra src/**/*.c, exported alone (`cwarn.export_rev`:
    no other path of REV is written, so a path this host cannot create elsewhere in REV is harmless)."""
    tot = collections.Counter()
    with tempfile.TemporaryDirectory() as tmp:
        try:
            cwarn.export_rev(rev, tmp, "src", want=lambda p: p.endswith(".c"))
        except cwarn.CompileError as ex:
            sys.exit(f"quality: {ex.out}")
        for root, _, names in os.walk(os.path.join(tmp, "src")):
            for n in names:
                p = os.path.join(root, n)
                if n.endswith(".c") and not os.path.relpath(p, tmp).startswith(os.path.join("src", "boot", "libultra")):
                    tot.update(text_metrics(open(p, encoding="utf-8", errors="replace").read()))
    return tot


def cmd_report(a):
    files = clint.src_files()
    ans = analyze_many(files, uninit=True)
    require_resolved(ans)
    by_site, by_func = index_events(load_events())
    cols = collections.defaultdict(collections.Counter)
    per_file = collections.defaultdict(collections.Counter)
    for an in ans:
        c = per_file[an["path"]]
        c.update(an["text"])
        c["uninit warnings"] += len(an["uninit"])
        c["cfe warnings"] += an["warnings"]
        for fn in an["functions"]:
            st = function_state(fn, by_site, by_func)
            m = fn["metrics"]
            c.update({"functions": 1, "reviewed": st["review"] == "✓", "exhausted functions": st["done"],
                      "sites open": len(st["open"]), "sites exhausted": len(st["sites"]) - len(st["open"]),
                      "func_ defs": m["func_name"], "m2c names": m["m2c_names"], "unk fields": m["unk_fields"],
                      "D_ refs": m["d_refs"], "magic cases": m["magic_cases"]})
    r = subprocess.run([sys.executable, "tools/unit_check.py", "protos", *files], cwd=ROOT, capture_output=True,
                       text=True)
    for line in r.stdout.splitlines():
        m = re.match(r"(src/\w+/[^:\s]+):\d+ ", line)
        if m:
            per_file[m.group(1)]["protos mismatch"] += 1
    for an in ans:
        cols[an["seg"]].update(per_file[an["path"]])
    segs = sorted(cols, key=lambda s: (s not in ("boot", "global"), s != "boot", s))
    total = sum(cols.values(), collections.Counter())
    if a.json:
        print(json.dumps({"total": {row: total[row] for row in ROWS},
                          "segments": {s: {row: cols[s][row] for row in ROWS} for s in segs},
                          "files": {p: {row: per_file[p][row] for row in ROWS} for p in sorted(per_file)}}, indent=1))
        return
    start = baseline(a.baseline) if a.baseline else None
    head = ["metric", *segs, "total"] + (["start"] if start is not None else [])
    body = [[row, *(str(cols[s][row]) for s in segs), str(total[row])]
            + ([str(start[row]) if row in TEXT_ROWS else "-"] if start is not None else []) for row in ROWS]
    if a.markdown:
        print("| " + " | ".join(head) + " |")
        print("|" + "|".join(["---"] + ["--:"] * (len(head) - 1)) + "|")
        for b in body:
            print("| " + " | ".join(b) + " |")
    else:
        w = [max(len(x[i]) for x in [head] + body) for i in range(len(head))]
        for b in [head] + body:
            print("  ".join(x.ljust(w[0]) if i == 0 else x.rjust(w[i]) for i, x in enumerate(b)))
    print(f"\nreviewed {total['reviewed']}/{total['functions']}")
    print(f"exhausted {total['exhausted functions']}/{total['functions']}")


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = p.add_subparsers(dest="cmd", required=True)
    c = s.add_parser("sweep")
    c.add_argument("files", nargs="+", type=cli_path)
    c.add_argument("-j", type=int, default=2)
    c.add_argument("--copy-of", type=cli_path)
    c.add_argument("--func", action="append", default=[], metavar="NAME",
                   help="only this function (repeatable); a name no file defines exits before any check")
    c.add_argument("--no-cache", action="store_true",
                   help="run every check instead of reading the sweep check cache (results are still stored)")
    c.add_argument("--record", action="store_true")
    c.add_argument("--unit")
    c.set_defaults(fn=cmd_sweep)
    c = s.add_parser("record")
    c.add_argument("--unit", required=True)
    c.add_argument("--agent", required=True)
    c.add_argument("--base")
    c.add_argument("--batch", required=True)
    c.add_argument("--model", help="worker selector provider/model[:level], stored on every event")
    c.add_argument("--skip-missing", action="store_true",
                   help="drop lines whose site or function no longer exists instead of failing")
    c.add_argument("--dry-run", action="store_true")
    c.set_defaults(fn=cmd_record)
    c = s.add_parser("status")
    c.add_argument("--file", type=cli_path)
    c.add_argument("--func")
    c.set_defaults(fn=cmd_status)
    c = s.add_parser("rank")
    c.add_argument("--seg")
    c.add_argument("--limit", type=int)
    c.add_argument("--polish", action="store_true", help="file-level queue: functions without hack sites")
    c.set_defaults(fn=cmd_rank)
    c = s.add_parser("history")
    c.add_argument("func")
    c.add_argument("--file", type=cli_path)
    c.add_argument("--all", action="store_true", help="include sweep and carry events")
    c.set_defaults(fn=cmd_history)
    c = s.add_parser("report")
    c.add_argument("--baseline")
    c.add_argument("--markdown", action="store_true")
    c.add_argument("--json", action="store_true", help="machine-readable totals and per-segment counts")
    c.set_defaults(fn=cmd_report)
    c = s.add_parser("carry")
    c.add_argument("--rev", required=True, help="commit before the renames / header carves")
    c.add_argument("--unit", required=True)
    c.add_argument("--header-carve", action="store_true",
                   help="carry automatic results across layout-keeping record carves in include/")
    c.add_argument("--file-renames", action="store_true",
                   help="carry every result across src file renames (`rename.py files`); REV right before them")
    c.add_argument("--dry-run", action="store_true", help="list what would be carried; write nothing")
    c.add_argument("--func", action="append", default=[], metavar="NAME",
                   help="only this function (REV's or HEAD's name; repeatable)")
    c.add_argument("--chunk", type=int, default=CARRY_CHUNK, metavar="N",
                   help=f"files per chunk: one batched compile per side, one ledger append (default {CARRY_CHUNK})")
    c.add_argument("--jobs", type=int, default=carry_pool_size(), metavar="N",
                   help="worker processes analysing files (default half the cores, at most 4)")
    c.add_argument("files", nargs="*", type=cli_path)
    c.set_defaults(fn=cmd_carry)
    c = s.add_parser("backfill-models")
    c.add_argument("sessions", help="omp sessions directory of this checkout")
    c.add_argument("--dry-run", action="store_true")
    c.set_defaults(fn=cmd_backfill_models)
    c = s.add_parser("permute-candidates")
    c.add_argument("--max-base", type=int, required=True, help="sites whose best permute base score is <= N")
    c.add_argument("--out", required=True, help="new or empty directory")
    c.add_argument("--limit", type=int)
    c.set_defaults(fn=cmd_permute_candidates)
    a = p.parse_args(argv)
    try:
        a.fn(a)
    except cwarn.CompileError as ex:  # e.g. REV's text of a record --base / carry --rev file
        sys.exit(f"{a.cmd}: {ex}")


if __name__ == "__main__":
    main()
