# /// script
# requires-python = ">=3.12"
# dependencies = ["libclang==18.1.1"]
# ///
"""Read-only clang (libclang) analysis of the game's C: lint, struct layout, metrics, LSP database.

clang never builds anything here: IDO stays the only compiler (tools/fdiff.sh, tools/merge_gate.sh).
Every tool parses with CLANG_ARGS (the Makefile's -D/-I flags, IDO's -signed as -fsigned-char, IDO's
va_arg builtins __builtin_classof/__builtin_alignof as macros) and without -DNON_MATCHING, so parked
blocks are invisible as in the matching build.

  uv run tools/clint.py scan [src.c...]                 parse errors (werrors: of the warnings-mode parse
                                                          `uninit` uses, first one shown) and function counts
  uv run tools/clint.py uninit <copy.c> [--base <src.c>] UNINIT <file>:<line> <function> <variable>;
                                                          --base: exit 1 on a (function, variable) pair
                                                          the base lacks (NEW UNINIT ...); a local only
                                                          renamed (same function, declaration ordinal and
                                                          local types) is RENAMED UNINIT, not new; exit 3
                                                          (UNKNOWN <file> ...) when either warnings-mode
                                                          parse has errors: clang then skips the analysis
  uv run tools/clint.py layout --base <REV> <include/h.h>...
                                                          record sizes and field offsets vs REV:
                                                          LAYOUT OK (0) or LAYOUT CHANGED <Type> ... (1)
  uv run tools/clint.py compdb                          write compile_commands.json (host clangd / lsp)
  uv run tools/clint.py metrics <src.c>... [--json]     per-function gotos, empty ifs, no-op arithmetic,
                                                          punned casts, m2c names, unk fields, D_ refs,
                                                          magic case labels (integer `case` values of a
                                                          switch without `// NUMERIC:`), plus `untagged`
                                                          steering shapes without // FAKE
Exit 2: libclang unavailable. Exit 3: uninit UNKNOWN.
"""
import argparse
import glob
import json
import os
import re
import sys
import tempfile

import clang.cindex as ci
from clang.cindex import CursorKind, TypeKind
from shadow import posix  # stdlib-only sibling
import cwarn  # stdlib-only sibling

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CLANG_ARGS = ["-std=gnu89", "-target", "mips-linux-gnu", "-fsigned-char", "-nostdinc", "-Iinclude", "-Iassets/inc",
              "-Iinclude/PR",
              "-Iinclude/libultra", "-Iinclude/compiler/ido", "-D_LANGUAGE_C", "-D_FINALROM", "-DF3DEX_GBI_2",
              "-DTARGET_N64", "-D_MIPS_SZLONG=32", "-DBUILD_VERSION=VERSION_J",
              # IDO's type builtins (compiler/ido/stdarg.h va_arg); clang has neither. classof is
              # always _INT: the class only picks va_arg's alignment, which no analysis here reads.
              "-D__builtin_classof(t)=0", "-D__builtin_alignof(t)=__alignof__(t)", "-Wno-everything"]
UNINIT_FLAGS = ["-Wuninitialized", "-Wsometimes-uninitialized", "-Wconditional-uninitialized"]
FALLBACK_LIB = "/Library/Developer/CommandLineTools/usr/lib/libclang.dylib"
M2C_NAME = re.compile(r"^(sp[0-9A-F]+|var_\w+|temp_\w+|phi_\w+|arg[0-9]+)$")
UNK_FIELD = re.compile(r"^unk[0-9A-F]+$")
D_REF = re.compile(r"^D_[0-9A-F]{8}$")
NOOP_OPS = {"^", "|", "+", "&", "*"}
# `// ORIG:` citing an offset in the function's target asm: a construct the original object really
# performs, not a hack (without an offset it stays a hack site)
ORIG_OK = re.compile(r"// ORIG: .*\b0x[0-9A-Fa-f]{2,}\b")

_index = None


def index():
    """The shared clang Index; falls back to the Command Line Tools libclang, exits 2 without one."""
    global _index
    if _index is None:
        try:
            _index = ci.Index.create()
        except Exception:
            try:
                ci.Config.set_library_file(FALLBACK_LIB)
                _index = ci.Index.create()
            except Exception:
                print("clint: libclang unavailable", file=sys.stderr)
                sys.exit(2)
    return _index


def clang_args(inc="include", warnings=False):
    """CLANG_ARGS with the include root replaced by INC; WARNINGS enables the uninit set after
    -Wno-everything, and nothing else: a default-error warning such as -Wint-conversion would make
    clang skip the uninitialised-read analysis of every later function."""
    out = []
    for a in CLANG_ARGS:
        if a.startswith("-Iinclude"):
            a = "-I" + inc + a[len("-Iinclude"):]
        out.append(a)
        if a == "-Wno-everything" and warnings:
            out += UNINIT_FLAGS
    return out


def parse(path, extra=(), args=None, unsaved=None):
    """TranslationUnit for PATH parsed with CLANG_ARGS from the repo root; `tu.diagnostics_errors`
    counts error/fatal diagnostics (the TU is returned anyway)."""
    path = os.path.abspath(os.path.join(ROOT, path))
    # unsaved names in PATH's form: a virtual file (none on disk) must match it exactly
    unsaved = [(os.path.abspath(os.path.join(ROOT, n)), t) for n, t in unsaved or ()]
    a = [f"-working-directory={ROOT}", *(args if args is not None else CLANG_ARGS), *extra]
    tu = index().parse(path, args=a, unsaved_files=unsaved,
                       options=ci.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD)
    tu.diagnostics_errors = sum(1 for d in tu.diagnostics if d.severity >= ci.Diagnostic.Error)
    return tu


def same_file(cursor, path):
    f = cursor.location.file
    return f is not None and os.path.realpath(os.path.join(ROOT, f.name)) == os.path.realpath(os.path.join(ROOT, path))


def knr(c):
    """True for a K&R / empty-parameter-list definition or a no-prototype declaration. clang 18 gives
    old-style definitions a FUNCTIONPROTO type, so definitions are judged by their tokens."""
    if c.type.kind == TypeKind.FUNCTIONNOPROTO:
        return True
    if not c.is_definition():
        return False
    toks = [t.spelling for t in c.get_tokens()]
    for i in range(len(toks) - 1):
        if toks[i] == c.spelling and toks[i + 1] == "(":
            depth = 0
            for j in range(i + 1, len(toks)):
                depth += {"(": 1, ")": -1}.get(toks[j], 0)
                if depth == 0:
                    return j + 1 < len(toks) and toks[j + 1] != "{"
    return False


def functions(tu, path):
    """(name, is_static, is_definition, has_prototype, start_line, end_line, cursor) for every
    top-level FUNCTION_DECL located in PATH (has_prototype is False for K&R definitions)."""
    for c in tu.cursor.get_children():
        if c.kind == CursorKind.FUNCTION_DECL and same_file(c, path):
            yield (c.spelling, c.storage_class == ci.StorageClass.STATIC, c.is_definition(),
                   not knr(c), c.extent.start.line, c.extent.end.line, c)


def definitions(path):
    """[(name, is_static, start_line, end_line)] of the function definitions of one file."""
    tu = parse(path)
    return [(n, st, s, e) for n, st, d, _, s, e, _ in functions(tu, path) if d]


def walk(c):
    for ch in c.get_children():
        yield ch
        yield from walk(ch)


def strip(c):
    """Expression cursor without parentheses and implicit/unexposed wrappers."""
    while c.kind in (CursorKind.PAREN_EXPR, CursorKind.UNEXPOSED_EXPR):
        ch = list(c.get_children())
        if len(ch) != 1:
            break
        c = ch[0]
    return c


def is_zero(c):
    c = strip(c)
    if c.kind != CursorKind.INTEGER_LITERAL:
        return False
    toks = [t.spelling for t in c.get_tokens()]
    if len(toks) != 1:
        return False
    try:
        return int(toks[0].rstrip("uUlL"), 0) == 0
    except ValueError:
        return False


# `// NUMERIC: <what the value counts>` on a `switch` line: its value is a quantity, its labels are not magic
NUMERIC_TAG = "// NUMERIC:"
INT_HEX = re.compile(r"0[xX][0-9A-Fa-f]+")
INT_OCT = re.compile(r"0[0-7]*")
INT_DEC = re.compile(r"[1-9][0-9]*")


def int_spelling_value(s):
    """Value of a suffix-free non-negative C integer literal spelling (hex, octal, decimal), or None."""
    if INT_HEX.fullmatch(s):
        return int(s, 16)
    if INT_OCT.fullmatch(s):
        return int(s, 8)
    if INT_DEC.fullmatch(s):
        return int(s, 10)
    return None


def _literal_token(c):
    c = strip(c)
    if c.kind != CursorKind.INTEGER_LITERAL:
        return None
    toks = [t.spelling for t in c.get_tokens()]
    return toks[0] if len(toks) == 1 else None


def int_value(c):
    """Value of C when it is an INTEGER_LITERAL spelled by one suffix-free token, else None (a macro
    spells an identifier, a suffix changes signedness, `-1` is a unary operator)."""
    s = _literal_token(c)
    return None if s is None else int_spelling_value(s)


def case_value(case):
    """`int_value` of a CASE_STMT's label, a `[uUlL]` suffix allowed (the metric counts `case 2U:`)."""
    ch = list(case.get_children())
    s = _literal_token(ch[0]) if ch else None
    return None if s is None else int_spelling_value(s.rstrip("uUlL"))


def switch_cases(sw):
    """The CASE_STMT cursors of SWITCH_STMT SW (nested `case 1: case 2:` included, nested switches not)."""
    def rec(c):
        for ch in c.get_children():
            if ch.kind == CursorKind.SWITCH_STMT:
                continue
            if ch.kind == CursorKind.CASE_STMT:
                yield ch
            yield from rec(ch)
    yield from rec(sw)


def magic_switches(fn, lines):
    """(switch cursor, [its CASE_STMTs with an integer-literal label]) for every switch of FN whose line
    has no NUMERIC_TAG."""
    for sw in walk(fn):
        if sw.kind != CursorKind.SWITCH_STMT:
            continue
        ln = sw.location.line
        if 0 < ln <= len(lines) and NUMERIC_TAG in lines[ln - 1]:
            continue
        yield sw, [c for c in switch_cases(sw) if case_value(c) is not None]


def subject_key(expr, func):
    """Value-domain key of a switch/compare subject: `field:<Record>.<field>`, `local:<func>.<name>`,
    `global:<name>`, `call:<callee>`, or None (casts, parentheses and array subscripts see through)."""
    while True:
        if expr.kind in (CursorKind.PAREN_EXPR, CursorKind.UNEXPOSED_EXPR, CursorKind.CSTYLE_CAST_EXPR,
                         CursorKind.ARRAY_SUBSCRIPT_EXPR):
            ch = [x for x in expr.get_children() if x.kind != CursorKind.TYPE_REF]
            if not ch or (len(ch) != 1 and expr.kind != CursorKind.ARRAY_SUBSCRIPT_EXPR):
                return None
            expr = ch[0]
            continue
        break
    ref = expr.referenced
    if expr.kind == CursorKind.MEMBER_REF_EXPR:
        if ref is None or ref.kind != CursorKind.FIELD_DECL:
            return None
        rec = ref.semantic_parent  # an anonymous struct/union member is keyed by the named record holding it
        while UNNAMED.search(rec.type.spelling or rec.spelling) and rec.semantic_parent is not None and \
                rec.semantic_parent.kind in (CursorKind.STRUCT_DECL, CursorKind.UNION_DECL):
            rec = rec.semantic_parent
        name = re.sub(r"^(struct|union) ", "", rec.type.spelling or rec.spelling)
        return f"field:{name}.{ref.spelling}"
    if expr.kind == CursorKind.DECL_REF_EXPR:
        if ref is None or ref.kind not in (CursorKind.VAR_DECL, CursorKind.PARM_DECL):
            return None
        par = ref.semantic_parent
        if par is not None and par.kind == CursorKind.FUNCTION_DECL:
            return f"local:{func}.{ref.spelling}"
        return f"global:{ref.spelling}" if ref.kind == CursorKind.VAR_DECL else None
    if expr.kind == CursorKind.CALL_EXPR:
        return f"call:{expr.spelling}" if expr.spelling else None
    return None


def binop(c):
    """Operator token of a BINARY_OPERATOR / COMPOUND_ASSIGNMENT_OPERATOR cursor, or None."""
    ch = list(c.get_children())
    if len(ch) != 2:
        return None
    end = ch[0].extent.end.offset
    for t in c.get_tokens():
        if t.extent.start.offset >= end:
            return t.spelling
    return None


def unop(c):
    toks = list(c.get_tokens())
    return toks[0].spelling if toks else None


def punned(c):
    """A cast to a scalar pointer type of `&expr` whose type differs from the pointee: reading an
    object as another scalar (`*(s32 *)&f`, `*(u8 *)&s8var`). Void pointees and struct/union
    pointees (views and API type bridges, handled by the types phase) are excluded."""
    t = c.type.get_canonical()
    if t.kind != TypeKind.POINTER:
        return False
    ch = [x for x in c.get_children() if x.kind != CursorKind.TYPE_REF]
    if not ch:
        return False
    op = strip(ch[-1])
    if op.kind != CursorKind.UNARY_OPERATOR or unop(op) != "&":
        return False
    inner = list(op.get_children())
    if not inner:
        return False
    pointee = t.get_pointee().get_canonical()
    src = inner[0].type.get_canonical()
    if pointee.kind in (TypeKind.VOID, TypeKind.RECORD):
        return False
    return pointee.spelling.replace("volatile ", "").replace("const ", "") != \
        src.spelling.replace("volatile ", "").replace("const ", "")


def function_metrics(fn, lines):
    """Metrics dict and untagged hits [(line, kind, code)] for one definition cursor."""
    m = dict(gotos=0, empty_ifs=0, noop_arith=0, punned=0, volatile=0, m2c_names=0, unk_fields=0, d_refs=0,
             magic_cases=0, func_name=fn.spelling.startswith("func_"))
    hits, names = [], set()

    def hit(line, kind):
        code = lines[line - 1] if 0 < line <= len(lines) else ""
        if kind == "goto" or ("// FAKE" not in code and not ORIG_OK.search(code)):
            hits.append((line, kind, code.strip()))

    for c in walk(fn):
        k = c.kind
        if k == CursorKind.GOTO_STMT:
            m["gotos"] += 1
            hit(c.location.line, "goto")
        elif k == CursorKind.IF_STMT:
            ch = list(c.get_children())
            if len(ch) == 2 and ch[1].kind == CursorKind.COMPOUND_STMT and not list(ch[1].get_children()):
                m["empty_ifs"] += 1
                hit(c.location.line, "dead-if")
        elif k == CursorKind.BINARY_OPERATOR:
            ch = list(c.get_children())
            if len(ch) == 2 and binop(c) in NOOP_OPS and (is_zero(ch[0]) or is_zero(ch[1])):
                m["noop_arith"] += 1
                hit(c.location.line, "noop-arith")
        elif k == CursorKind.CSTYLE_CAST_EXPR:
            if punned(c):
                m["punned"] += 1
                hit(c.location.line, "punned-cast")
        elif k in (CursorKind.PARM_DECL, CursorKind.VAR_DECL):
            if M2C_NAME.match(c.spelling):
                names.add(c.spelling)
            if k == CursorKind.VAR_DECL and c.type.is_volatile_qualified():
                m["volatile"] += 1
                hit(c.location.line, "volatile")
        elif k == CursorKind.MEMBER_REF_EXPR:
            if UNK_FIELD.match(c.spelling):
                m["unk_fields"] += 1
        elif k == CursorKind.DECL_REF_EXPR:
            if D_REF.match(c.spelling):
                m["d_refs"] += 1
    # K&R parameters are PARM_DECL children of the definition too (walk covers them).
    m["m2c_names"] = len(names)
    m["magic_cases"] = sum(len(cs) for _, cs in magic_switches(fn, lines))
    return m, hits


def metrics(path):
    """{function name: dict(metrics..., line, end, static, untagged=[(line, kind, code)])} for one file."""
    tu = parse(path)
    lines = open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read().split("\n")
    out = {}
    for name, st, d, _, s, e, c in functions(tu, path):
        if not d:
            continue
        m, hits = function_metrics(c, lines)
        out[name] = dict(m, line=s, end=e, static=st, untagged=hits)
    return out


def src_files():
    paths = (posix(p) for p in glob.glob("src/**/*.c", root_dir=ROOT, recursive=True))
    return sorted(p for p in paths if "/libultra/" not in p)


def first_error(tu):
    """The first error/fatal diagnostic of TU, or None."""
    return next((d for d in tu.diagnostics if d.severity >= ci.Diagnostic.Error), None)


def cmd_scan(a):
    for p in a.files or src_files():
        tu = parse(p)
        wtu = parse(p, args=clang_args(warnings=True))
        n = sum(1 for f in functions(tu, p) if f[2])
        print(f"{p} errors={tu.diagnostics_errors} werrors={wtu.diagnostics_errors} functions={n}")
        if wtu.diagnostics_errors:
            print(f"  werror: {first_error(wtu)}")


VARNAME = re.compile(r"variable '(\w+)'")


def local_decls(fn):
    """[(name, canonical type spelling)] of function definition FN's local variables, in
    declaration order (parameters excluded)."""
    return [(c.spelling, c.type.get_canonical().spelling) for c in fn.walk_preorder() if c.kind == CursorKind.VAR_DECL]


def uninit_reads(path, tu=None):
    """{(function, variable): dict(line, ordinal, types, names)} of the uninitialized-read warnings
    of one file: the first warning line, the variable's position among its function's locals
    (`local_decls`, None when it is not one), the function's local types in order and its local
    names. TU: an existing parse of PATH with clang_args(warnings=True)."""
    tu = tu if tu is not None else parse(path, args=clang_args(warnings=True))
    fns = [(s, e, n, c) for n, _, d, _, s, e, c in functions(tu, path) if d]
    out, decls = {}, {}
    for d in tu.diagnostics:
        if d.severity != ci.Diagnostic.Warning or not d.location.file or not same_file(d, path):
            continue
        if "uninitialized" not in d.spelling:
            continue
        m = VARNAME.search(d.spelling)
        if not m:
            continue
        line = d.location.line
        fn, cur = next(((n, c) for s, e, n, c in fns if s <= line <= e), ("?", None))
        if (fn, m.group(1)) in out:
            continue
        if fn not in decls:
            decls[fn] = local_decls(cur) if cur is not None else []
        names = [n for n, _ in decls[fn]]
        out[(fn, m.group(1))] = dict(line=line, ordinal=names.index(m.group(1)) if m.group(1) in names else None,
                                     types=tuple(t for _, t in decls[fn]), names=frozenset(names))
    return out


def uninit(path, tu=None):
    """{(function, variable): line} of the uninitialized-read warnings of one file (TU: an existing
    parse of PATH with clang_args(warnings=True), to share one parse with other analyses)."""
    return {k: v["line"] for k, v in uninit_reads(path, tu).items()}


def new_uninit_reads(cur, base):
    """(new, renamed) of CUR's `uninit_reads` against BASE's. A pair the base has by name is old.
    So is one whose variable was only renamed: same function, base variable gone from the copy's
    locals and copy variable absent from the base's, same declaration ordinal, and the function's
    local types identical in order (a rename changes names only). Each base pair covers at most one
    copy pair. renamed = [(copy key, base variable)]."""
    new, renamed, used = [], [], {k for k in cur if k in base}
    for key, c in sorted(cur.items(), key=lambda x: x[1]["line"]):
        if key in base:
            continue
        fn, var = key
        match = next((bk for bk, b in sorted(base.items()) if bk[0] == fn and bk not in used
                      and c["ordinal"] is not None and b["ordinal"] == c["ordinal"]
                      and b["types"] == c["types"] and bk[1] not in c["names"] and var not in b["names"]), None)
        if match is None:
            new.append(key)
        else:
            used.add(match)
            renamed.append((key, match[1]))
    return new, renamed


_SHADOW_TREES = []  # TemporaryDirectory objects kept alive for the process (parses read them)


def shadow_flags(copy, dirs):
    """`-I` flags that put COPY's shadow headers (`tools/shadow.py`: headers beside the copy at an
    include/ path and in DIRS, plus their unchanged quote-includers) ahead of include/; [] when none.
    Each call materialises a fresh tree under .scratch/clint-shadow/ (removed at exit), so concurrent
    runs never delete each other's headers mid-parse."""
    import shadow  # noqa: E402 (stdlib-only sibling)
    base = os.path.join(ROOT, ".scratch", "clint-shadow")
    os.makedirs(base, exist_ok=True)
    tree = tempfile.TemporaryDirectory(dir=base)
    _SHADOW_TREES.append(tree)
    rel = lambda x: os.path.relpath(os.path.abspath(x), ROOT)  # noqa: E731
    flags = shadow.materialise(rel(copy), [rel(d) for d in dirs], rel(os.path.join(tree.name, "h")))[0]
    return [f"-I{os.path.join(ROOT, f)}" for f in flags[1::2]]


def analysed_uninit(path, shadow=()):
    """`uninit_reads(PATH)`, or None after printing `UNKNOWN` when its warnings-mode parse has
    errors: clang skips the uninitialised-read analysis of every function after a TU's first error,
    so no warning there is unknown, not none. SHADOW: shadow header dirs (`shadow_flags`)."""
    tu = parse(path, args=[*shadow_flags(path, shadow), *clang_args(warnings=True)])
    if tu.diagnostics_errors:
        print(f"UNKNOWN {path}: {tu.diagnostics_errors} error(s) in the warnings-mode parse, uninitialised "
              f"reads not analysed; first: {first_error(tu)}")
        return None
    return uninit_reads(path, tu)


def cmd_uninit(a):
    cur = analysed_uninit(a.copy, a.shadow)
    for (fn, var), r in sorted((cur or {}).items(), key=lambda x: x[1]["line"]):
        print(f"UNINIT {a.copy}:{r['line']} {fn} {var}")
    base = analysed_uninit(a.base) if a.base else {}
    if cur is None or base is None:
        sys.exit(3)
    if a.base:
        new, renamed = new_uninit_reads(cur, base)
        for (fn, var), old in renamed:
            print(f"RENAMED UNINIT {a.copy}:{cur[(fn, var)]['line']} {fn} {var} (base {old})")
        for fn, var in new:
            print(f"NEW UNINIT {a.copy}:{cur[(fn, var)]['line']} {fn} {var}")
        sys.exit(1 if new else 0)


UNNAMED = re.compile(r"\((?:unnamed|anonymous) at [^)]*\)")


def type_sig(t):
    """Canonical spelling of T with unnamed records spelled out (`struct {name@bit offset:sig; ...}`,
    anonymous members named ''), so it compares across header versions: clang spells unnamed
    records by their source location."""
    t = t.get_canonical()
    if t.kind == TypeKind.POINTER:
        return type_sig(t.get_pointee()) + " *"
    if t.kind == TypeKind.CONSTANTARRAY:
        return f"{type_sig(t.element_type)}[{t.element_count}]"
    if t.kind == TypeKind.RECORD and UNNAMED.search(t.spelling):
        return t.spelling.split(" ")[0] + " {" + "; ".join(
            f"{field_name(f)}@{f.get_field_offsetof()}:{type_sig(f.type)}" for f in t.get_fields()) + "}"
    return t.spelling


def field_name(f):
    """F's name; '' for an anonymous member (clang spells it by its type's source location)."""
    return "" if UNNAMED.search(f.spelling) else f.spelling


def record_layout(t):
    """(size, [(field name, bit offset, bit size, `type_sig`)], align) of record type T, or None
    when T is not a complete record."""
    t = t.get_canonical()
    if t.kind != TypeKind.RECORD or t.get_size() < 0:
        return None
    return (t.get_size(), [(field_name(f), f.get_field_offsetof(),
                            f.get_bitfield_width() if f.is_bitfield() else max(f.type.get_size(), 0) * 8,
                            type_sig(f.type)) for f in t.get_fields()], t.get_align())


def records(args, rel):
    """{type name: `record_layout`} of every complete named record of a TU that includes common.h
    and REL (a path under the include roots of ARGS)."""
    path = "/clint-virtual/layout.c"  # virtual: no directory whose headers could shadow REL
    tu = parse(path, args=args, unsaved=[(path, f'#include "common.h"\n#include "{rel}"\n')])
    if tu.diagnostics_errors:
        print(f"clint: {rel}: {first_error(tu)}", file=sys.stderr)
    out = {}

    def add(name, t):
        lay = record_layout(t)
        if name and lay is not None:
            out[name] = lay

    for c in walk(tu.cursor):
        if c.kind in (CursorKind.STRUCT_DECL, CursorKind.UNION_DECL) and c.is_definition() and c.spelling \
                and not c.is_anonymous():
            add(c.spelling, c.type)
        elif c.kind == CursorKind.TYPEDEF_DECL:
            add(c.spelling, c.underlying_typedef_type)
    return out


ARRAY_SIG = re.compile(r"^(.*)\[(\d+)\]$")


def layout_diff(old, new, types=False, resized=None):
    """['<Type> <detail>'] for records whose size changed, whose surviving fields moved, or whose old
    field start is no longer the start of or inside a new field (renaming or splitting padding, or
    merging fields into an array over the same bytes, keeps the layout). TYPES (quality.py carry
    --header-carve) also reports a changed alignment, a surviving field whose `type_sig` changed and
    an anonymous member not kept with the same offset and signature; with a RESIZED list, a surviving
    array that only changed its (outer) length, e.g. padding shrunk for a carved field, is appended
    there as ('<Type>', '<field>', False) instead (its accesses compile the same; `sizeof` of it does
    not), and one shrunk to a scalar of its element type (`u8 pad36[2]` -> `u8 pad36; u8 unk37`)
    as ('<Type>', '<field>', True) (only code not accessing it compiles the same)."""
    out = []
    for name, (size, fields, align) in sorted(old.items()):
        if name not in new:
            out.append(f"{name} removed")
            continue
        nsize, nfields, nalign = new[name]
        if nsize != size:
            out.append(f"{name} size 0x{size:X} -> 0x{nsize:X}")
        by_name = {f: (o, s) for f, o, _, s in nfields if f}
        for f, o, _, s in fields:
            if f in by_name and by_name[f][0] != o:
                out.append(f"{name} {f} offset 0x{o // 8:X} -> 0x{by_name[f][0] // 8:X}")
            elif f not in by_name and not any(no <= o < no + max(nb, 1) for _, no, nb, _ in nfields):
                out.append(f"{name} {f or '<anonymous>'} at 0x{o // 8:X} gone")
            elif types and f in by_name and by_name[f][1] != s:
                ns = by_name[f][1]
                a, b = ARRAY_SIG.match(s), ARRAY_SIG.match(ns)
                if resized is not None and a and (b and a[1] == b[1] or a[1] == ns):
                    resized.append((name, f, a[1] == ns))
                else:
                    out.append(f"{name} {f} type {s} -> {ns}")
            elif types and not f and (f, o, s) not in {(nf, no, ns) for nf, no, _, ns in nfields}:
                out.append(f"{name} <anonymous> at 0x{o // 8:X} changed")
        if types and nalign != align:
            out.append(f"{name} align {align} -> {nalign}")
    return out


def cmd_layout(a):
    bad = False
    with tempfile.TemporaryDirectory() as tmp:
        try:
            cwarn.export_include(a.base, tmp)
        except cwarn.CompileError as ex:
            sys.exit(f"clint: {ex.out}")
        for h in a.headers:
            h = os.path.relpath(os.path.abspath(h), ROOT)
            old_path = os.path.join(tmp, h)
            if not os.path.exists(old_path):
                print(f"LAYOUT NEW {h} (not in {a.base})")
                continue
            rel = posix(os.path.relpath(h, "include"))
            old = records(clang_args(os.path.join(tmp, "include")), rel)
            new = records([*(shadow_flags(os.path.join(a.shadow[0], "_.c"), a.shadow[1:]) if a.shadow else []),
                           *clang_args()], rel)
            for d in layout_diff(old, new):
                print(f"LAYOUT CHANGED {d}")
                bad = True
    if not bad:
        print("LAYOUT OK")
    sys.exit(1 if bad else 0)


def cmd_compdb(a):
    db = [{"directory": ROOT, "file": p, "arguments": ["clang", *CLANG_ARGS, "-c", p]} for p in src_files()]
    with open(os.path.join(ROOT, "compile_commands.json"), "w") as f:
        json.dump(db, f, indent=1)
        f.write("\n")
    print(f"compile_commands.json: {len(db)} entries")


def cmd_metrics(a):
    res = {p: metrics(p) for p in a.files}
    if a.json:
        json.dump(res, sys.stdout, indent=1)
        print()
        return
    keys = ("gotos", "empty_ifs", "noop_arith", "punned", "volatile", "m2c_names", "unk_fields", "d_refs",
            "magic_cases")
    for p, fns in res.items():
        for name, m in fns.items():
            print(f"{p}:{m['line']} {name} " + " ".join(f"{k}={m[k]}" for k in keys)
                  + (" func_name" if m["func_name"] else ""))
            for line, kind, code in m["untagged"]:
                print(f"  UNTAGGED {p}:{line} {kind} {code}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(required=True)
    s = sub.add_parser("scan")
    s.add_argument("files", nargs="*")
    s.set_defaults(fn=cmd_scan)
    s = sub.add_parser("uninit")
    s.add_argument("copy")
    s.add_argument("--base")
    s.add_argument("--shadow", action="append", default=[], metavar="DIR",
                   help="shadow header dir ahead of include/ for COPY (as fdiff.sh --shadow); a header beside COPY "
                        "at an include/ path shadows too")
    s.set_defaults(fn=cmd_uninit)
    s = sub.add_parser("layout")
    s.add_argument("--base", required=True)
    s.add_argument("headers", nargs="+")
    s.add_argument("--shadow", action="append", default=[], metavar="DIR",
                   help="compare these headers' versions in DIR (at their include/-relative paths) instead of include/")
    s.set_defaults(fn=cmd_layout)
    s = sub.add_parser("compdb")
    s.set_defaults(fn=cmd_compdb)
    s = sub.add_parser("metrics")
    s.add_argument("files", nargs="+")
    s.add_argument("--json", action="store_true")
    s.set_defaults(fn=cmd_metrics)
    a = p.parse_args()
    index()
    a.fn(a)


if __name__ == "__main__":
    main()
