import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
if str(REPO_ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(REPO_ROOT / "tools"))

import clint  # noqa: E402

BASE = """#include "common.h"
void f(void) {
    s32 x;
    x = 0;
    if (x) {}
}
"""


def uninit_cli(copy, base):
    return subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "clint.py"), "uninit", str(copy), "--base", str(base)],
                          capture_output=True, text=True)


def test_uninit_base_flags_new_uninitialised_read(tmp_path):
    base = tmp_path / "base.c"
    base.write_text(BASE)
    same = tmp_path / "same.c"
    same.write_text(BASE)
    cut = tmp_path / "cut.c"
    cut.write_text(BASE.replace("    x = 0;\n", ""))
    r = uninit_cli(cut, base)
    assert r.returncode == 1, r.stdout + r.stderr
    assert "NEW UNINIT" in r.stdout and " f x" in r.stdout
    r = uninit_cli(same, base)
    assert r.returncode == 0, r.stdout + r.stderr
    assert "NEW UNINIT" not in r.stdout


def test_uninit_default_error_warnings_and_parse_errors(tmp_path):
    # critter/0: a default-error -Wint-conversion in the warnings-mode parse made clang skip the
    # base's analysis, so its pre-existing reads looked new; only the uninit warnings are enabled now
    head = "void g(void *p);\nvoid h(s32 v) {\n    g(%s);\n}\nvoid f(void)"
    conv = tmp_path / "conv.c"
    conv.write_text(BASE.replace("void f(void)", head % "v").replace("    x = 0;\n", ""))
    fixed = tmp_path / "fixed.c"
    fixed.write_text(BASE.replace("void f(void)", head % "(void *)v").replace("    x = 0;\n", ""))
    r = uninit_cli(fixed, conv)
    assert r.returncode == 0, r.stdout + r.stderr
    assert f"UNINIT {fixed}:" in r.stdout and "NEW UNINIT" not in r.stdout
    # a real parse error before f still hides its reads: unknown, not clean
    broken = tmp_path / "broken.c"
    broken.write_text(BASE.replace("void f(void)", "void h(void) {\n    undeclared = 1;\n}\nvoid f(void)")
                      .replace("    x = 0;\n", ""))
    r = uninit_cli(fixed, broken)
    assert r.returncode == 3, r.stdout + r.stderr
    assert f"UNKNOWN {broken}: 1 error(s)" in r.stdout and "undeclared" in r.stdout
    assert f"UNINIT {fixed}:" in r.stdout and "NEW UNINIT" not in r.stdout
    assert uninit_cli(broken, broken).returncode == 3
    r = subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "clint.py"), "scan", str(broken), str(conv)],
                       capture_output=True, text=True)
    assert f"{broken} errors=1 werrors=1 functions=2" in r.stdout and "  werror: " in r.stdout
    assert f"{conv} errors=0 werrors=0 functions=2" in r.stdout


def test_uninit_base_survives_local_renames(tmp_path):
    # F9450 round 5: renaming m2c locals already read uninitialised in the base (sp7C -> x) is not new
    fn = ('#include "common.h"\nvoid f(void) {\n    s32 %(a)s;\n    s32 %(b)s;\n%(init)s'
          '    if (%(a)s) {}\n    if (%(b)s) {}\n}\n')
    base = tmp_path / "base.c"
    base.write_text(fn % dict(a="sp7C", b="sp78", init="    sp78 = 1;\n"))
    renamed = tmp_path / "renamed.c"
    renamed.write_text(fn % dict(a="x", b="y", init="    y = 1;\n"))
    r = uninit_cli(renamed, base)
    assert r.returncode == 0, r.stdout + r.stderr
    assert "RENAMED UNINIT" in r.stdout and " f x (base sp7C)" in r.stdout and "NEW UNINIT" not in r.stdout
    # the same renames plus a genuinely new uninitialised read of y in that function
    worse = tmp_path / "worse.c"
    worse.write_text(fn % dict(a="x", b="y", init=""))
    r = uninit_cli(worse, base)
    assert r.returncode == 1, r.stdout + r.stderr
    assert " f x (base sp7C)" in r.stdout and "NEW UNINIT" in r.stdout and " f y" in r.stdout.split("NEW UNINIT")[1]
    # a retyped local is not matched by position: its read stays new
    retyped = tmp_path / "retyped.c"
    retyped.write_text(fn.replace("    s32 %(a)s;", "    u8 %(a)s;") % dict(a="x", b="y", init="    y = 1;\n"))
    r = uninit_cli(retyped, base)
    assert r.returncode == 1 and "NEW UNINIT" in r.stdout, r.stdout + r.stderr


HEADER = """typedef struct Fix {
    s32 unk0;
    char pad4[0xC];
    f32 unk10;
} Fix;
"""


def layout(tmp_path, new_header):
    (tmp_path / "old").mkdir()
    (tmp_path / "new").mkdir()
    (tmp_path / "old" / "fix.h").write_text(HEADER)
    (tmp_path / "new" / "fix.h").write_text(new_header)
    old = clint.records(clint.clang_args() + [f"-I{tmp_path / 'old'}"], "fix.h")
    new = clint.records(clint.clang_args() + [f"-I{tmp_path / 'new'}"], "fix.h")
    assert "Fix" in old
    return clint.layout_diff(old, new)


def test_layout_rejects_appended_field(tmp_path):
    diffs = layout(tmp_path, HEADER.replace("    f32 unk10;\n", "    f32 unk10;\n    void *unk14;\n"))
    assert any(d.startswith("Fix size") for d in diffs)


def test_layout_accepts_named_padding_at_same_offset(tmp_path):
    assert layout(tmp_path, HEADER.replace("    char pad4[0xC];\n", "    s32 unk4;\n    char pad8[0x8];\n")) == []

def test_layout_accepts_array_over_same_bytes(tmp_path):
    assert layout(tmp_path, HEADER.replace("    s32 unk0;\n    char pad4[0xC];\n", "    s32 unk0[4];\n")) == []



def test_layout_rejects_shifted_field(tmp_path):
    diffs = layout(tmp_path, HEADER.replace("char pad4[0xC]", "char pad4[0x10]"))
    assert "Fix unk10 offset 0x10 -> 0x14" in diffs


def test_layout_base_reads_rev_include(tmp_path, monkeypatch, capsys):
    """`layout --base REV` exports REV's include/ with `cwarn.export_include`: a symlink there
    (include/libultra/PR) needs no symlink privilege on the host."""
    import argparse
    import pytest
    monkeypatch.setattr(clint, "ROOT", str(tmp_path))
    monkeypatch.setattr(clint.cwarn, "ROOT", str(tmp_path))

    def git(*args, data=None):
        return subprocess.run(["git", *args], cwd=tmp_path, input=data, check=True, capture_output=True).stdout

    def tree(*entries):  # (name, mode, blob bytes or tree id)
        def row(name, mode, v):
            if isinstance(v, bytes):
                return f"{mode} blob {git('hash-object', '-w', '--stdin', data=v).decode().strip()}\t{name}\0"
            return f"040000 tree {v}\t{name}\0"
        return git("mktree", "-z", data="".join(row(*e) for e in entries).encode()).decode().strip()

    git("init", "-q")
    git("config", "core.autocrlf", "false")
    common = b"typedef int s32;\ntypedef float f32;\n"
    inc = tree(("common.h", "100644", common), ("fix.h", "100644", HEADER.encode()),
               ("libultra", None, tree(("PR", "120000", b"../PR"))))
    rev = git("-c", "user.email=t@example.com", "-c", "user.name=t", "commit-tree", tree(("include", None, inc)),
              "-m", "a").decode().strip()
    (tmp_path / "include").mkdir()
    (tmp_path / "include" / "common.h").write_bytes(common)
    (tmp_path / "include" / "fix.h").write_text(HEADER.replace("char pad4[0xC]", "char pad4[0x10]"))
    with pytest.raises(SystemExit) as ex:
        clint.cmd_layout(argparse.Namespace(base=rev, headers=[str(tmp_path / "include" / "fix.h")], shadow=None))
    assert ex.value.code == 1 and "LAYOUT CHANGED Fix unk10 offset 0x10 -> 0x14" in capsys.readouterr().out


def test_metrics_punned_scalar_only(tmp_path):
    c = tmp_path / "p.c"
    c.write_text('#include "common.h"\ntypedef struct A { s32 x; } A;\ntypedef struct B { s32 y; } B;\n'
                 "f32 g; A a;\ns32 f(void) {\n    B *b = (B *)&a;\n    return *(s32 *)&g + b->y;\n}\n")
    m = clint.metrics(str(c))["f"]
    assert m["punned"] == 1
    assert [(line, kind) for line, kind, _ in m["untagged"]] == [(7, "punned-cast")]


def test_metrics_magic_cases(tmp_path):
    """Integer case labels count; character literals, macros, negative values, nested switches' own labels
    (counted once, by their own switch) and a `// NUMERIC:` switch do not add."""
    c = tmp_path / "m.c"
    c.write_text('#include "common.h"\n#define FOO 5\n'
                 "s32 f(s32 x, s32 i) {\n"
                 "    switch (x) { case 0: case 2: return 1; case 'a': return 2; case -1: return 3; case FOO: return 4; }\n"
                 "    switch (i) { // NUMERIC: loop index\n"
                 "    case 1: return 5; }\n"
                 "    switch (x) { case 3: switch (i) { case 4: return 6; } }\n"
                 "    return 0;\n}\n")
    assert clint.metrics(str(c))["f"]["magic_cases"] == 4


def test_uninit_shadow_header_is_parsed_and_trees_are_private():
    """--shadow puts a private copy's header ahead of include/, in a fresh tree per call (concurrent runs with
    the same copy must not delete each other's headers)."""
    import tempfile
    (REPO_ROOT / ".scratch").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=REPO_ROOT / ".scratch") as d:
        d = Path(d)
        (d / "sh").mkdir()
        # shadow a real include/ header (water.h) with a version that adds a type: a materialised tree
        (d / "sh" / "water.h").write_text((REPO_ROOT / "include" / "water.h").read_text()
                                          + "typedef struct { int only_in_shadow; } ShadowProbe;\n")
        copy = d / "x.c"
        copy.write_text('#include "common.h"\n#include "water.h"\n'
                        "int f(void) { ShadowProbe p; int y; p.only_in_shadow = 1; return p.only_in_shadow + y; }\n")
        plain = subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "clint.py"), "uninit", str(copy)],
                               capture_output=True, text=True)
        assert plain.returncode == 3 and "UNKNOWN" in plain.stdout  # the header is not in include/
        shadowed = subprocess.run([sys.executable, str(REPO_ROOT / "tools" / "clint.py"), "uninit", str(copy),
                                   "--shadow", str(d / "sh")], capture_output=True, text=True)
        assert "UNINIT" in shadowed.stdout and " f y" in shadowed.stdout, shadowed.stdout + shadowed.stderr
        a = clint.shadow_flags(str(copy), [str(d / "sh")])
        b = clint.shadow_flags(str(copy), [str(d / "sh")])
        assert a and b and a != b
        assert all(Path(f[2:]).is_dir() for f in a + b if ".scratch/clint-shadow" in f)
