import argparse
import json
import os
import re
import sys
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from tools import quality as q  # noqa: E402

REAL_COLLECT = q.cwarn.collect  # the autouse no_compile fixture stubs it

FP = ("1111111111111111", "2222222222222222")
SITE = dict(key="global:80600000:dead-if:abc123", kind="dead-if", name="f", line=3, lines=[2], tagged=True,
            code="if (x) {} // FAKE")
FN = dict(name="f", seg="global", vram=0x80600000, fp_local=FP[0], fp_hdr=FP[1], sites=[])
REVIEW = "fake=0/0 goto=0 casts=0 views=ok protos=ok temps=ok names=0 uninit=0 warn=0"


def ev(site, method, outcome, fp=FP, note=None, **kw):
    e = dict(type="quality", t="2026-01-01T00:00:00Z", unit="u", agent="a", seg="global", vram="80600000",
             name="f", file="src/global/x.c", site=site["key"] if site else None,
             kind=site["kind"] if site else None, method=method, outcome=outcome, fp_local=fp[0], fp_hdr=fp[1],
             fp_hdr2=None, quirks=[], seconds=None, base=None, best=None, commit=None, note=note, model=None,
             new=None)
    e.update(kw)
    return e


@pytest.fixture(autouse=True)
def no_new_knowledge(monkeypatch):
    monkeypatch.setattr(q, "knowledge_after", lambda name, t, unit=None: False)


@pytest.fixture(autouse=True)
def no_compile(monkeypatch):
    """analyze() would compile through tools/dk; tests see no cfe warnings unless they patch them in."""
    monkeypatch.setattr(q.cwarn, "collect", lambda items, rev=None: [[] for _ in items])


def class1_events():
    return [ev(SITE, "remove", "nohit"), ev(SITE, "cond", "nohit"), ev(SITE, "classify", "kept", note="class 1")]


def test_dead_if_class1_is_exhausted():
    done, nxt, marks = q.exhausted(SITE, class1_events(), FP)
    assert (done, nxt) == (True, None)
    assert [marks[m] for m in ("remove", "cond", "classify")] == ["✓"] * 3


def test_changed_header_fingerprint_is_stale():
    done, nxt, marks = q.exhausted(SITE, class1_events(), (FP[0], "changed"))
    assert (done, nxt) == (False, "remove")
    assert marks["remove"] == "stale"


def test_class2_site_needs_recipe_then_diagnose():
    evs = [ev(SITE, "remove", "nohit"), ev(SITE, "cond", "nohit"), ev(SITE, "classify", "nohit", note="class 2")]
    assert q.exhausted(SITE, evs, FP)[:2] == (False, "recipe")
    evs += [ev(SITE, "recipe", "nohit"), ev(SITE, "diagnose", "nohit", quirks=["Q0001"])]
    assert q.exhausted(SITE, evs, FP)[:2] == (True, None)


def test_function_without_sites_needs_review():
    st = q.function_state(FN, {}, {})
    assert (st["done"], st["next"]) == (False, "review")
    st = q.function_state(FN, {}, {("global", "80600000"): [ev(None, "review", "nohit", note=REVIEW)]})
    assert (st["done"], st["next"]) == (True, None)


def test_untagged_dead_if_site(tmp_path, monkeypatch):
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    c = tmp_path / "x.c"
    c.write_text("typedef int s32;\ns32 g;\nvoid f(s32 x) {\n    if (x) {}\n    g = x;\n"
                 "    if (g) {} // FAKE: steers\n}\n")
    fn, = q.analyze(str(c), "global")["functions"]
    untagged = [s for s in fn["sites"] if not s["tagged"]]
    tagged = [s for s in fn["sites"] if s["tagged"]]
    assert [(s["kind"], s["line"]) for s in untagged] == [("dead-if", 4)]
    assert re.fullmatch(r"global:80600000:dead-if:u[0-9a-f]{5}", untagged[0]["key"])
    assert [(s["kind"], s["line"]) for s in tagged] == [("dead-if", 6)]
    assert not tagged[0]["key"].split(":")[3].startswith("u")


@pytest.mark.parametrize("comment,sites,orig", [("// ORIG: target lw at 0x1C", [], 1),
                                                ("// ORIG: looks original", [("dead-if", 4, True)], 0)])
def test_orig_tag_needs_offset(tmp_path, monkeypatch, comment, sites, orig):
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    c = tmp_path / "x.c"
    c.write_text(f"typedef int s32;\ns32 g;\nvoid f(s32 x) {{\n    if (x) {{}}  {comment}\n    g = x;\n}}\n")
    an = q.analyze(str(c), "global")
    fn, = an["functions"]
    assert [(s["kind"], s["line"], s["tagged"]) for s in fn["sites"]] == sites
    assert an["text"].get("ORIG", 0) == orig


def test_record_rejects_short_permute_and_kept_remove(tmp_path, monkeypatch, capsys):
    ledger_path = tmp_path / "quality"
    monkeypatch.setattr(q, "LEDGER", str(ledger_path))
    batch = tmp_path / "batch.txt"
    batch.write_text(f"{SITE['key']} permute nohit seconds=300 base=10 best=8\n{SITE['key']} remove kept\n")
    with pytest.raises(SystemExit) as ex:
        q.main(["record", "--unit", "u", "--agent", "a", "--batch", str(batch)])
    assert ex.value.code == 1
    assert not ledger_path.exists()
    err = capsys.readouterr().err
    assert "line 1" in err and "seconds>=600" in err
    assert "line 2" in err and "kept is only for classify" in err


def test_record_writes_full_schema(tmp_path, monkeypatch):
    ledger_path = tmp_path / "quality"
    monkeypatch.setattr(q, "LEDGER", str(ledger_path))
    monkeypatch.setattr(q.Resolver, "find", lambda self, key: (dict(FN, file="src/global/x.c"), SITE))
    batch = tmp_path / "batch.txt"
    batch.write_text(f'{SITE["key"]} diagnose nohit quirks=Q0001,Q0002 note="regalloc"\n')
    q.main(["record", "--unit", "u1", "--agent", "a", "--batch", str(batch)])
    unit, e = q.load_events()
    assert unit["type"] == "unit" and unit["unit"] == "u1" and unit["commit"]
    assert set(e) == set(ev(SITE, "diagnose", "nohit"))
    assert (e["site"], e["kind"], e["quirks"], e["fp_local"]) == (SITE["key"], "dead-if", ["Q0001", "Q0002"], FP[0])


@pytest.mark.parametrize("agent,ok", [("Clean12E800.SnXxx", True), ("a.b.c", True), ("a b", False),
                                      ("a/b", False), ("a.", False), (".a", False)])
def test_record_agent_ids(tmp_path, monkeypatch, agent, ok):
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q.Resolver, "find", lambda self, key: (dict(FN, file="src/global/x.c"), SITE))
    batch = tmp_path / "batch.txt"
    batch.write_text(f'{SITE["key"]} diagnose nohit quirks=Q0001\n')
    if ok:
        q.main(["record", "--unit", "u1", "--agent", agent, "--batch", str(batch)])
        assert q.load_events()[-1]["agent"] == agent
    else:
        with pytest.raises(SystemExit):
            q.main(["record", "--unit", "u1", "--agent", agent, "--batch", str(batch)])


def test_record_accepts_permute_stopped_on_zero(tmp_path, monkeypatch):
    ledger_path = tmp_path / "quality"
    monkeypatch.setattr(q, "LEDGER", str(ledger_path))
    monkeypatch.setattr(q.Resolver, "find", lambda self, key: (dict(FN, file="src/global/x.c"), SITE))
    batch = tmp_path / "batch.txt"
    batch.write_text(f'{SITE["key"]} permute nohit seconds=145 base=90 best=0 note="zero only via a hack"\n')
    q.main(["record", "--unit", "u1", "--agent", "a", "--batch", str(batch)])
    assert q.load_events()[-1]["seconds"] == 145


def _toks(tmp_path, name, text):
    p = tmp_path / name
    p.write_text(text)
    return q.file_tokens(q.clint.parse(str(p)), str(p))


def test_type_and_macro_lookups_read_each_token_cursor_once(tmp_path, monkeypatch):
    import clang.cindex as ci
    head = "typedef int A;\ntypedef int B;\n#define M 1\n#define N 1\n"
    old = _toks(tmp_path, "old.c", head + "A f(void) { return M; }\n")
    new = _toks(tmp_path, "new.c", head + "B f(void) { return N; }\n")
    reads, real = [], ci.Token.cursor
    monkeypatch.setattr(ci.Token, "cursor", property(lambda t: reads.append(t.spelling) or real.fget(t)))
    for _ in range(3):  # carry asks again for every function of the file
        assert q.type_respellings(old, new) == ["A -> B"]
        assert q.macro_renames(old, new) == ["M -> N"]
    assert sorted(reads) == ["A", "B", "M", "N"]  # the only respelled tokens, each annotated once


def test_file_tokens_resolves_each_file_once(tmp_path, monkeypatch):
    c = tmp_path / "x.c"
    c.write_text("typedef int s32;\ns32 g;\ns32 f(s32 x) {\n    return x + g; /* c */\n}\n")
    tu = q.clint.parse(str(c))
    want = os.path.realpath(str(c))
    # the per-token filter file_tokens replaced: same tokens, in order
    expect = [t.spelling for t in tu.get_tokens(extent=tu.cursor.extent)
              if t.kind != q.TokenKind.COMMENT and t.location.file is not None
              and os.path.realpath(os.path.join(q.ROOT, t.location.file.name)) == want]
    calls, real = [], os.path.realpath
    monkeypatch.setattr(os.path, "realpath", lambda p, *a, **k: calls.append(p) or real(p, *a, **k))
    assert [t.spelling for t in q.file_tokens(tu, str(c))] == expect
    assert len(expect) > 10 and len(calls) == 2  # PATH, then x.c once (not once per token)


def test_scope_shares_declaration_text_only_for_the_same_file_text(tmp_path, monkeypatch):
    repo = tmp_path.resolve() / "repo"
    (repo / "include").mkdir(parents=True)
    (repo / "src" / "global").mkdir(parents=True)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "_DECLS", {})
    hdr, c = repo / "include" / "s.h", "src/global/x.c"
    hdr.write_text("typedef int A;\n#define M(x) x##1\n")
    (repo / c).write_text('#include "s.h"\nA f(void) {\n    return M(0);\n}\n')
    calls, real = [], q.decl_tokens
    monkeypatch.setattr(q, "decl_tokens", lambda cur: calls.append(cur) or real(cur))

    def scope(header=None, cached=True):
        unsaved = [(str(repo / c), (repo / c).read_text())] + ([(str(hdr), header)] if header else [])
        return q.Scope(q.clint.parse(c, unsaved=unsaved), unsaved if cached else None)

    def state(s):
        return {n: s.direct(n) for n in sorted(s.idx)}, s.pasting

    want = state(scope(cached=False))
    assert want[0]["A"][0] == [("include/s.h", "typedef int A")] and want[1] == {"M"}
    assert state(scope()) == want
    n = len(calls)
    assert state(scope()) == want and len(calls) == n  # a second Scope of the same texts reads no tokens
    # REV's text of the header at the same offsets: its own entries, never the disk text's
    rev = "typedef int B;\n#define M(x) x##2\n"
    want_rev = state(scope(rev, cached=False))
    assert want_rev[0]["B"][0] == [("include/s.h", "typedef int B")] and "A" not in want_rev[0]
    assert state(scope(rev)) == want_rev and state(scope()) == want


def _equiv(tmp_path, old, new, addr_new=lambda n: None):
    return q.rename_equivalent(_toks(tmp_path, "old.c", old), _toks(tmp_path, "new.c", new),
                               lambda n: q.sym_addr("global", n, None) if n.startswith("D_") else None, addr_new)


def test_rename_equivalent_accepts_declared_name_renames(tmp_path):
    assert _equiv(tmp_path, "int f(int x) { return x; /* a */ }", "int f(int count) { return count; // b\n}")
    s = "struct S { int a; int b; };\nint f(struct S *p) { return p->%s; }\n"
    assert _equiv(tmp_path, s % "a", s.replace("int a;", "int count;") % "count")
    g = "extern int %s;\nint f(void) { return %s; }\n"
    assert _equiv(tmp_path, g % ("D_80001000", "D_80001000"), g % ("menuFade", "menuFade"),
                  addr_new={"menuFade": 0x80001000}.get)


@pytest.mark.parametrize("old,new", [
    ("int f(int x) { return x; }", "unsigned f(unsigned x) { return x; }"),  # keyword type change
    ("typedef int s32;\ntypedef unsigned u32;\ns32 f(s32 x) { return x; }",
     "typedef int s32;\ntypedef unsigned u32;\nu32 f(u32 x) { return x; }"),  # typedef name change
    ("int f(int x) { if (x) return 1; return 0; }", "int f(int x) { while (x) return 1; return 0; }"),
    ("struct S { int a; int b; };\nint f(struct S *p) { return p->a; }",
     "struct S { int a; int b; };\nint f(struct S *p) { return p->b; }"),  # another field, same type
    ("int f(int a, int b) { return a + b; }", "int f(int a, int b) { return b + b; }"),
    ("int f(short x) { return x; }", "int f(short y) { return y + 0; }"),
])
def test_rename_equivalent_rejects_semantic_changes(tmp_path, old, new):
    assert not _equiv(tmp_path, old, new)


def test_rename_equivalent_checks_global_addresses(tmp_path):
    g = "extern int %s;\nint f(void) { return %s; }\n"
    assert not _equiv(tmp_path, g % ("D_80001000", "D_80001000"), g % ("menuFade", "menuFade"),
                      addr_new={"menuFade": 0x80002000}.get)
    assert not _equiv(tmp_path, g % ("D_80001000", "D_80001000"), g % ("menuFade", "menuFade"))


def _git(repo, *args):
    import subprocess
    return subprocess.run(["git", *args], cwd=repo, capture_output=True, text=True, check=True).stdout.strip()


def test_carry_end_to_end(tmp_path, monkeypatch, capsys):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src = repo / "src" / "global" / "x.c"
    body = "int g;\nint f(int x) {\n    int %s;\n    %s = x + g;\n    if (%s) {} // FAKE: steers\n    return %s;\n}\n"
    src.write_text(body % (("y",) * 4))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    site = fn["sites"][0]
    q.append_events([q.event("u1", "a", fn, None, "review", "nohit", note="fake=1/0"),
                     q.event("u1", "a", fn, site, "diagnose", "nohit", quirks=["Q0001"])])

    src.write_text(body % (("total",) * 4))  # pure local rename
    _git(repo, "commit", "-qam", "b")
    rev_b = _git(repo, "rev-parse", "HEAD")
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    new = q.analyze("src/global/x.c", "global")["functions"][0]
    carried = [e for e in q.load_events() if e.get("agent") == "carry"]
    assert {(e["method"], e["site"]) for e in carried} == {("review", None), ("diagnose", new["sites"][0]["key"])}
    assert new["sites"][0]["key"] != site["key"] and all(e["fp_local"] == new["fp_local"] for e in carried)
    by_site, by_func = q.index_events(q.load_events())
    assert q.function_state(dict(new, file="src/global/x.c"), by_site, by_func)["review"] == "✓"

    src.write_text((body % (("total",) * 4)).replace("int total;", "unsigned total;"))  # type change
    _git(repo, "commit", "-qam", "c")
    before = len(q.load_events())
    capsys.readouterr()
    q.main(["carry", "--rev", rev_b, "--unit", "u3"])
    assert "f: not a pure rename" in capsys.readouterr().out
    assert len(q.load_events()) == before


def test_record_dry_run_validates_without_writing(tmp_path, monkeypatch, capsys):
    ledger_path = tmp_path / "quality"
    ledger_path.mkdir()
    (ledger_path / "units.jsonl").write_text('{"type": "unit", "unit": "u0"}\n')
    before = sorted((p, p.read_bytes()) for p in ledger_path.rglob("*.jsonl"))
    monkeypatch.setattr(q, "LEDGER", str(ledger_path))
    monkeypatch.setattr(q.Resolver, "find", lambda self, key: (dict(FN, file="src/global/x.c"), SITE))
    good = tmp_path / "good.txt"
    good.write_text(f'{SITE["key"]} diagnose nohit quirks=Q0001\n')
    q.main(["record", "--unit", "u1", "--agent", "a", "--batch", str(good), "--dry-run"])
    assert "would record 1 events" in capsys.readouterr().out
    assert sorted((p, p.read_bytes()) for p in ledger_path.rglob("*.jsonl")) == before
    bad = tmp_path / "bad.txt"
    bad.write_text(f"{SITE['key']} remove kept\n")
    errs = []
    for extra in (["--dry-run"], []):
        with pytest.raises(SystemExit) as ex:
            q.main(["record", "--unit", "u1", "--agent", "a", "--batch", str(bad), *extra])
        assert ex.value.code == 1
        errs.append(capsys.readouterr().err)
    assert errs[0] == errs[1] and "kept is only for classify" in errs[0]
    assert sorted((p, p.read_bytes()) for p in ledger_path.rglob("*.jsonl")) == before


def test_carry_across_unrelated_file_scope_changes(tmp_path, monkeypatch, capsys):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: {"f": 0x80600000, "h": 0x80600100}[name])
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src = repo / "src" / "global" / "x.c"
    tail = ("int f(ViewA *p) {\n    if (p->a) {} // FAKE: steers\n    return p->a;\n}\n"
            "int h(ViewB *p) {\n    return p->b;\n}\n")
    src.write_text("typedef struct { int a; } ViewA;\ntypedef struct { int b; } ViewB;\n"
                   "typedef struct { int c; } ViewC;\n" + tail)
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fns = {fn["name"]: dict(fn, file="src/global/x.c") for fn in q.analyze("src/global/x.c", "global")["functions"]}
    q.append_events([q.event("u1", "a", fns["f"], None, "review", "nohit", note="fake=1/0"),
                     q.event("u1", "a", fns["f"], fns["f"]["sites"][0], "diagnose", "nohit", quirks=["Q0001"]),
                     q.event("u1", "a", fns["h"], None, "review", "nohit", note="fake=0/0")])

    # ViewC (used by nobody) deleted, ViewB (used by h) changed layout; f's body and ViewA untouched
    src.write_text("typedef struct { int a; } ViewA;\ntypedef struct { int pad; int b; } ViewB;\n" + tail)
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    out = capsys.readouterr().out
    carried = [e for e in q.load_events() if e.get("agent") == "carry"]
    assert {(e["name"], e["method"]) for e in carried} == {("f", "review"), ("f", "diagnose")}
    assert all("unrelated file-scope changes only" in e["note"] for e in carried)
    assert "h: not a pure rename" in out
    new = {fn["name"]: dict(fn, file="src/global/x.c") for fn in q.analyze("src/global/x.c", "global")["functions"]}
    by_site, by_func = q.index_events(q.load_events())
    assert q.function_state(new["f"], by_site, by_func)["review"] == "✓"
    assert q.function_state(new["h"], by_site, by_func)["review"] != "✓"


def test_carry_renames_with_unrelated_file_scope_changes(tmp_path, monkeypatch, capsys):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    vrams = {"f": 0x80600000, "h": 0x80600100, "k": 0x80600200}
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: vrams[name])
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src = repo / "src" / "global" / "x.c"
    fns_text = ("int f(ViewA *%s) {\n    if (%s->a) {} // FAKE: steers\n    return %s->a;\n}\n"
                "int h(ViewB *%s) {\n    return %s->b;\n}\n"
                "int k(%s %s) {\n    return %s;\n}\n")
    old = "typedef struct { int a; } ViewA;\ntypedef struct { int b; } ViewB;\ntypedef struct { int c; } ViewC;\n"
    src.write_text(old + fns_text % ("arg0", "arg0", "arg0", "arg0", "arg0", "int", "arg0", "arg0"))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fns = {fn["name"]: dict(fn, file="src/global/x.c") for fn in q.analyze("src/global/x.c", "global")["functions"]}
    q.append_events([q.event("u1", "a", fns[n], None, "review", "nohit", note="fake=0/0") for n in vrams])

    # ViewC (reached by nobody) deleted, ViewB (reached by h) changed; every parameter renamed, k's retyped
    src.write_text("typedef struct { int a; } ViewA;\ntypedef struct { int pad; int b; } ViewB;\n"
                   + fns_text % ("view", "view", "view", "p", "p", "unsigned", "n", "n"))
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    assert "would carry src/global/x.c: f: review (renames; unrelated file-scope changes only)" in out
    assert "h: not a pure rename" in out and "k: not a pure rename" in out
    assert not [e for e in q.load_events() if e.get("agent") == "carry"]


_real_knowledge_after = q.knowledge_after


def test_knowledge_search_is_name_only(monkeypatch):
    calls = []

    def related(corpus, name, note):
        calls.append(note)
        return {"knowledge/ido/entries/Q9002.md"} if name == "named" else set()

    times = {"knowledge/ido/entries/Q9002.md": "2026-02-01T00:00:00Z"}
    monkeypatch.setattr(q, "_know", {"times": times, "newest": max(times.values()), "corpus": []})
    monkeypatch.setattr(q.ledger, "related_knowledge", related)
    t = "2026-01-01T00:00:00Z"
    assert not _real_knowledge_after("f", t)
    assert _real_knowledge_after("named", t)  # a file naming the function stales it
    assert calls == [None, None]  # never searched by note text


def test_note_hits_never_stale(monkeypatch):
    # rounds 18-36: top-8 note hits re-ran the same diagnose/permute attempts; a retry must name
    # what is new (record's new= gate) instead
    monkeypatch.setattr(q, "knowledge_after", _real_knowledge_after)
    monkeypatch.setattr(q.ledger, "related_knowledge", lambda corpus, name, note: (
        {"knowledge/ido/entries/Q9001.md"} if note else set()) | (
        {"knowledge/ido/entries/Q9002.md"} if name == "named" else set()))
    times = {"knowledge/ido/entries/Q9001.md": "2026-02-01T00:00:00Z",
             "knowledge/ido/entries/Q9002.md": "2026-02-01T00:00:00Z"}
    monkeypatch.setattr(q, "_know", {"times": times, "newest": max(times.values()),
                                     "corpus": q.quirks.Corpus(Path("."))})
    note = "re-read after the steer fix " + REVIEW
    for m in ("review", "goto-hand", "permute", "diagnose", "reconstruct", "retype"):
        assert q.fresh(ev(None, m, "nohit", note=note), FP, "f")  # note hit alone: still fresh
        assert not q.fresh(ev(None, m, "nohit", note=note, name="named"), FP, "named")  # name hit


def test_entry_naming_function_stales_every_method(tmp_path, monkeypatch):
    repo, kroot = _knowledge_repo(tmp_path, monkeypatch)
    (repo / "symbol_addrs.us.txt").write_text("fooBar = 0x80600000; // type:func\n")
    hit = q.quirks.add_entry(kroot, "spill across the jal", "uopt", ["regalloc"], "sp+0x34 spill across the jal")
    named = q.quirks.add_entry(kroot, "dead store kept", "uopt", ["dead-code"], "a dead store", functions=["fooBar"])
    note, t = "spill across the jal", "2026-01-20T00:00:00Z"

    def fresh(method, times):
        monkeypatch.setattr(q, "_know", {"times": times, "newest": max(times.values()),
                                         "corpus": q.quirks.load(kroot)})
        return q.fresh(ev(SITE, method, "nohit", note=note, name="fooBar", t=t), FP, "fooBar")

    newer_hit = {f"knowledge/ido/entries/{hit}.md": "2026-02-01T00:00:00Z",
                 f"knowledge/ido/entries/{named}.md": "2026-01-01T00:00:00Z"}
    newer_named = {f"knowledge/ido/entries/{hit}.md": "2026-01-01T00:00:00Z",
                   f"knowledge/ido/entries/{named}.md": "2026-02-01T00:00:00Z"}
    for m in ("permute", "diagnose", "reconstruct"):
        assert fresh(m, newer_hit)  # a newer top-8 hit for the note alone
        assert not fresh(m, newer_named)  # a newer entry naming the function


R34 = "2026-11-13: cleanup round 34"


def _knowledge_repo(tmp_path, monkeypatch):
    """(repo, its knowledge/ido root): ledger.ROOT at REPO, the real knowledge_after."""
    repo = tmp_path.resolve() / "repo"
    kroot = repo / "knowledge" / "ido"
    kroot.mkdir(parents=True)
    monkeypatch.setattr(q.ledger, "ROOT", str(repo))
    monkeypatch.setattr(q, "knowledge_after", _real_knowledge_after)
    return repo, kroot


def test_own_unit_entry_naming_function_does_not_stale(tmp_path, monkeypatch):
    # round 34: Q0704-Q0719, derived from the round's own runs, staled those very runs (circular)
    repo, kroot = _knowledge_repo(tmp_path, monkeypatch)
    (repo / "symbol_addrs.us.txt").write_text("fooBar = 0x80600000; // type:func\n")
    own = q.quirks.add_entry(kroot, "spill across the jal", "uopt", ["regalloc"], "sp+0x34 spill across the jal",
                             functions=["func_80600000"], unit=R34)  # names fooBar by its address
    older = q.quirks.add_entry(kroot, "dead store kept", "uopt", ["dead-code"], "a dead store", functions=["fooBar"])
    times = {f"knowledge/ido/entries/{own}.md": "2026-02-01T00:00:00Z",
             f"knowledge/ido/entries/{older}.md": "2026-01-15T00:00:00Z"}
    monkeypatch.setattr(q, "_know", {"times": times, "newest": max(times.values()), "corpus": q.quirks.load(kroot)})

    def fresh(name, method, unit, t="2026-01-20T00:00:00Z"):
        note = "spill across the jal" if method in ("diagnose", "reconstruct") else REVIEW
        return q.fresh(ev(None, method, "nohit", note=note, name=name, unit=unit, t=t), FP, name)

    for m in ("review", "goto-hand", "retype", "diagnose", "permute", "reconstruct"):
        assert fresh("fooBar", m, R34)  # same unit, named (also a note hit): its agents had the finding
        assert not fresh("fooBar", m, "2026-11-12: cleanup round 33")  # earlier unit: staled
        assert not fresh("fooBar", m, R34, t="2026-01-10T00:00:00Z")  # another newer entry names it
    for m in ("diagnose", "permute", "reconstruct", "review"):
        assert fresh("otherFn", m, R34)  # not in `functions`: a note hit alone never stales
    # a carried event holds an earlier agent's result under the carrying unit: the copied event's unit counts
    t = "2026-01-20T00:00:00Z"
    for orig_unit, ok in ((R34, True), ("2026-11-12: cleanup round 22", False)):
        orig = ev(SITE, "diagnose", "nohit", note="spill across the jal", name="fooBar", unit=orig_unit, t=t)
        carried = dict(orig, unit=R34, agent="carry", note="carried from abc (renames) spill across the jal")
        assert q.mark([orig, carried], "diagnose", FP, "fooBar")[2] is ok
    assert not q.mark([carried], "diagnose", FP, "fooBar")[2]  # its original not among them: unknown


def test_knowledge_times_survive_a_history_rewrite(tmp_path, monkeypatch):
    # the 2026-11-20 history rewrite re-dated the commits of Q1475-Q1571 (committer 2026-11-20T21:41Z):
    # every earlier agent rung on a function they name read as stale (3E10 menuUpdateElementTargetAndColor
    # diagnose adff82/adff82#2, Q1482/Q1537), and no carry can refresh it (carried events keep their time)
    import subprocess
    repo = tmp_path.resolve() / "repo"
    (repo / "knowledge" / "ido" / "entries").mkdir(parents=True)
    monkeypatch.setattr(q.ledger, "ROOT", str(repo))
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    (repo / "knowledge" / "ido" / "entries" / "Q0001.md").write_text("x\n")
    _git(repo, "add", "-A")
    env = dict(os.environ, GIT_AUTHOR_DATE="2026-11-19T02:45:29-07:00", GIT_COMMITTER_DATE="2026-11-20T14:41:58-07:00")
    subprocess.run(["git", "commit", "-qm", "k"], cwd=repo, env=env, check=True)
    assert q.ledger.knowledge_times() == {"knowledge/ido/entries/Q0001.md": "2026-11-19T09:45:29Z"}


def test_newest_by_time_wins_over_carried_older_event():
    fresh = ev(SITE, "diagnose", "nohit", t="2026-01-02T00:00:00Z", quirks=["Q0001"])
    carried = ev(SITE, "diagnose", "blocked", t="2026-01-01T00:00:00Z", agent="carry")
    state, e, ok = q.mark([fresh, carried], "diagnose", FP, "f")
    assert e is fresh and (state, ok) == ("✓", True)


def test_per_function_header_fingerprint(tmp_path, monkeypatch):
    root = tmp_path.resolve()
    (root / "src" / "global").mkdir(parents=True)
    (root / "include" / "proto" / "global").mkdir(parents=True)
    monkeypatch.chdir(root)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(root))
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: {"f": 0x80600000, "h": 0x80600100}[name])
    s_h, p_h = root / "include" / "s.h", root / "include" / "proto" / "global" / "p.h"
    s_h.write_text("typedef struct S { int a; int b; } S;\n")
    p_h.write_text("void g(int);\nvoid k(int);\n")
    (root / "src" / "global" / "x.c").write_text(
        '#include "s.h"\n#include "proto/global/p.h"\n'
        "int f(S *p) {\n    return p->a;\n}\n"
        "int h(int x) {\n    g(x);\n    return x;\n}\n")

    def state():
        monkeypatch.setattr(q, "_htext", {})
        fns = {fn["name"]: dict(fn, file="src/global/x.c") for fn in q.analyze("src/global/x.c", "global")["functions"]}
        return fns, {n: (fn["fp_local"], fn["fp_hdr"], fn["fp_hdr2"]) for n, fn in fns.items()}

    fns, fp0 = state()
    plain = {n: q.event("u", "sweep", fn, None, "plain", "nohit") for n, fn in fns.items()}
    p_h.write_text("void g(int);\nvoid k(short);\n")  # regenerated proto: k is called by nobody
    _, fp1 = state()
    assert fp1["f"][1] != fp0["f"][1]  # whole-header fingerprint moved for everyone
    assert q.fresh(plain["f"], fp1["f"], "f") and q.fresh(plain["h"], fp1["h"], "h")
    s_h.write_text("typedef struct S { short a; int b; } S;\n")  # f's struct changed
    _, fp2 = state()
    assert not q.fresh(plain["f"], fp2["f"], "f")
    assert q.fresh(plain["h"], fp2["h"], "h")
    old = dict(plain["h"], fp_hdr2=None)  # an event from before fp_hdr2: whole-header rule
    assert not q.fresh(old, fp2["h"], "h")


def test_token_pasting_macro_falls_back_to_whole_header(tmp_path, monkeypatch):
    root = tmp_path.resolve()
    (root / "src" / "global").mkdir(parents=True)
    monkeypatch.chdir(root)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(root))
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: {"f": 0x80600000, "h": 0x80600100}[name])
    m_h = root / "include" / "m.h"
    m_h.parent.mkdir()
    m_h.write_text("#define PICK(n) VAL_##n\n#define VAL_1 10\n#define OTHER 3\n")
    (root / "src" / "global" / "x.c").write_text(
        '#include "m.h"\nint f(void) {\n    return PICK(1);\n}\nint h(void) {\n    return OTHER;\n}\n')

    def state():
        monkeypatch.setattr(q, "_htext", {})
        return {fn["name"]: fn["fp_hdr2"] for fn in q.analyze("src/global/x.c", "global")["functions"]}

    fp0 = state()
    m_h.write_text("#define PICK(n) VAL_##n\n#define VAL_1 11\n#define OTHER 3\n")
    fp1 = state()
    assert fp1["f"] != fp0["f"]  # VAL_1 only reached through VAL_##n
    assert fp1["h"] == fp0["h"]


@pytest.mark.parametrize("macros,new_macros,expect", [
    # bounded paste (gbi.h `GBL_c##clk`): every VAL_* is in reach, an unrelated deletion carries f
    ("#define PICK(n) VAL_##n\n#define VAL_1 10\n", None, "carried"),
    # ... and a changed VAL_* keeps it stale
    ("#define PICK(n) VAL_##n\n#define VAL_1 10\n", "#define PICK(n) VAL_##n\n#define VAL_1 11\n",
     "f: not a pure rename"),
    # two parameters pasted could form any name: not tracked
    ("#define CAT(a, b) a##b\n#define PICK(n) CAT(VAL_, n)\n#define VAL_1 10\n", None,
     "f: token-pasting macro CAT: dependencies not tracked"),
])
def test_carry_token_pasting_function(tmp_path, monkeypatch, capsys, macros, new_macros, expect):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: {"f": 0x80600000, "h": 0x80600100}[name])
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src = repo / "src" / "global" / "x.c"
    tail = "int f(void) {\n    return PICK(1);\n}\nint h(void) {\n    return 2;\n}\n"
    src.write_text(macros + "typedef struct { int c; } ViewC;\n" + tail)
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fns = {fn["name"]: dict(fn, file="src/global/x.c") for fn in q.analyze("src/global/x.c", "global")["functions"]}
    q.append_events([q.event("u1", "a", fns[n], None, "review", "nohit", note="fake=0/0") for n in ("f", "h")])
    src.write_text((new_macros or macros) + tail)  # unused ViewC deleted
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    out = capsys.readouterr().out
    carried = {e["name"] for e in q.load_events() if e.get("agent") == "carry"}
    if expect == "carried":
        assert carried == {"f", "h"}
    else:
        assert carried == {"h"} and expect in out


@pytest.mark.parametrize("old,new,kinds", [
    # D5E10 c9f9b289: `// PROTO:` -> `// FAKE: callee prototype steer` on the function's skip line
    ("#define PROTO_SKIP_g // PROTO: arity\nint g();\n", "#define PROTO_SKIP_g // FAKE: callee prototype steer\nint g();\n",
     ["dead-if", "proto-type"]),
    # round 4 tag batches: an untagged steering declaration gets its tag (a new file-scope site)
    ("int g();\n", "int g(); // FAKE: callee prototype steer\n", ["dead-if"]),
])
def test_carry_across_retagged_file_scope_site(tmp_path, monkeypatch, capsys, old, new, kinds):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src = repo / "src" / "global" / "x.c"
    body = "int f(int x) {\n    if (x) {} // FAKE: steers\n    return g(x);\n}\n"
    src.write_text(old + body)
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    assert sorted(s["kind"] for s in fn["sites"]) == kinds
    dead = next(s for s in fn["sites"] if s["kind"] == "dead-if")
    q.append_events([q.event("u1", "a", fn, None, "review", "nohit", note="fake=1/0"),
                     q.event("u1", "a", fn, dead, "diagnose", "nohit", quirks=["Q0001"])])
    src.write_text(new + body)
    _git(repo, "commit", "-qam", "b")
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    carried = [e for e in q.load_events() if e.get("agent") == "carry"]
    assert sorted(e["method"] for e in carried) == ["diagnose", "review"]
    assert all(e["site"] in (None, dead["key"]) for e in carried)


def test_record_requires_new_for_retry(tmp_path, monkeypatch, capsys):
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q.Resolver, "find", lambda self, key: (dict(FN, file="src/global/x.c"), SITE))
    batch = tmp_path / "batch.txt"
    line = f'{SITE["key"]} diagnose nohit quirks=Q0001 note="regalloc"'
    batch.write_text(line + "\n")
    q.main(["record", "--unit", "u0", "--agent", "Old", "--batch", str(batch)])
    with pytest.raises(SystemExit) as ex:
        q.main(["record", "--unit", "u1", "--agent", "New", "--batch", str(batch)])
    assert ex.value.code == 1 and "tried before (1 earlier events)" in capsys.readouterr().err
    batch.write_text(line + ' new="swap"\n')
    q.main(["record", "--unit", "u1", "--agent", "New", "--batch", str(batch)])
    assert q.load_events()[-1]["new"] == "swap"
    batch.write_text(line + "\n")
    q.main(["record", "--unit", "u0", "--agent", "Old", "--batch", str(batch)])  # its own re-record
    assert [e["agent"] for e in q.load_events() if e["type"] == "quality"] == ["Old", "New", "Old"]


def test_record_model_and_skip_missing(tmp_path, monkeypatch, capsys):
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    gone = "global:80600000:dead-if:ffffff"
    monkeypatch.setattr(q.Resolver, "find", lambda self, key: (
        f"no site {key} at HEAD" if key == gone else (dict(FN, file="src/global/x.c"), SITE)))
    batch = tmp_path / "batch.txt"
    batch.write_text(f"{gone} remove nohit\n{SITE['key']} remove nohit\n")
    with pytest.raises(SystemExit):
        q.main(["record", "--unit", "u", "--agent", "a", "--batch", str(batch)])
    with pytest.raises(SystemExit):
        q.main(["record", "--unit", "u", "--agent", "a", "--model", "opus", "--batch", str(batch)])
    q.main(["record", "--unit", "u", "--agent", "a", "--model", "anthropic/claude-opus-5-5:xhigh",
            "--skip-missing", "--batch", str(batch)])
    assert "skipped line 1" in capsys.readouterr().err
    e, = [e for e in q.load_events() if e["type"] == "quality"]
    assert (e["site"], e["model"]) == (SITE["key"], "anthropic/claude-opus-5-5:xhigh")


@pytest.mark.parametrize("code, plain", [
    ("x = *(u16 *)&D_807FBB32;", "x = D_807FBB32;"),
    ("flags = ((u8 *)&anim->layerWeight)[1];", "flags = anim->layerWeight;"),
    ("v = ((s16 *)&gScore)[1] + 2;", "v = gScore + 2;"),
    ("v = *((u8 *)&state.count + 3);", "v = state.count;"),
])
def test_plain_rewrites_punned_low_part(code, plain):
    assert plain in {rx.sub(rep, code) for rx, rep in q.PLAIN}


def test_plain_rewrites_keep_high_part_puns():
    for code in ("v = ((u8 *)&gScore)[0];", "v = ((u8 *)&arr[i])[1];", "v = ((u8 *)&gScore)[i];"):
        assert {rx.sub(rep, code) for rx, rep in q.PLAIN} == {code}


def test_plain_rewrites_skip_float_literals():
    # `+ 0.5` is no `+ 0`: rewriting it made `x.5` (cfe syntax error, 42630/478F0 recipe scans)
    code = "fy = a + b * (0, (sn * 0.5 + 0.5));"
    assert {rx.sub(rep, code) for rx, rep in q.PLAIN} - {code} == {"fy = a + b * ((sn * 0.5 + 0.5));"}
    for code in ("q = q + 0.5f;", "x = y | 0.5;", "x = y ^ 0.25;"):
        assert {rx.sub(rep, code) for rx, rep in q.PLAIN} == {code}


@pytest.mark.parametrize("code,kind", [
    ("radius = (item->unk18 - item->unk10) * 0.1;", "other"),  # ACDC0 c4c287: `* 0.1` is no `* 0`
    ("z = gCurrentContPad->stick_x * 0.06f;", "other"),
    ("q = q + 0.5f;", "other"),
    ("x = y | 0.5;", "other"),
    ("x = y ^ 0.25;", "other"),
    ("x = y & 0xFF;", "other"),
    ("x = y * 0;", "noop-arith"),
    ("x = y*0;", "noop-arith"),
    ("x = y ^ 0;", "noop-arith"),
    ("x = y | 0;", "noop-arith"),
    ("x = y & 0;", "noop-arith"),
    ("x = y + 0;", "noop-arith"),
    ("x = y + 0U;", "noop-arith"),
])
def test_noop_arith_needs_a_whole_zero_literal(code, kind):
    assert q.kind_of(f"    {code} // FAKE: steers") == kind


class _NoHit:
    def result(self):
        return False


class _NoHitPool:
    """plan_file's pool, every check a miss (nothing compiles)."""

    def submit(self, fn, *args):
        return _NoHit()


SWEEP_C = ("typedef int s32;\ns32 g;\nvoid f(s32 x) {\n"
           "    do {} while (0); // FAKE: one-line block split\n"
           "    x = g; if (x) {} g = x; // FAKE: dead test sharing its line\n"
           "    if (g) {} // FAKE: steers\n"
           "    x = g; do { // FAKE: do sharing its line\n"
           "        g++;\n"
           "    } while (0);\n}\n")


def test_sweep_records_every_sweep_rung(tmp_path, monkeypatch):
    """A site whose shape the sweep cannot edit (a dead test or `do {` sharing its line) still gets a
    sweep event for every sweep method of its ladder: otherwise its hand-recorded rungs went stale on
    a header change and `sweep --record` never refreshed them (2690, 42630, 7BBD0 rounds 23-26)."""
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    c = tmp_path / "x.c"
    c.write_text(SWEEP_C)
    path = q.rel(str(c))
    an = q.analyze(path, "global")
    plan = q.plan_file(an, path, path, _NoHitPool())
    out, hits, _ = q.finish(plan)
    assert not hits
    fn, = an["functions"]
    site = {s["line"]: s for s in fn["sites"]}
    by_key = {s["key"]: s for s in fn["sites"]}
    assert {ln: s["kind"] for ln, s in site.items()} == {4: "do-while0", 5: "dead-if", 6: "dead-if", 7: "do-while0"}
    sweep = ("remove", "plain", "cond", "classify", "recipe")
    assert {(s["key"], m) for s in fn["sites"] for m in q.LADDER[s["kind"]] if m in sweep} <= set(out)
    alone = [text for method, keys, _, text in plan["jobs"] if method == "remove" and keys == [site[4]["key"]]]
    assert len(alone) == 1 and "do {} while (0);" not in alone[0]  # a one-line wrapper is deleted, like a pair
    assert out[(site[5]["key"], "remove")] == out[(site[5]["key"], "cond")] == ["nohit", "no removal"]
    assert out[(site[5]["key"], "classify")] == ["nohit", "no guard"]
    assert out[(site[7]["key"], "remove")] == out[(site[7]["key"], "cond")] == ["nohit", "no removal"]
    assert out[(site[5]["key"], "recipe")] == out[(site[7]["key"], "recipe")] == ["nohit", "no removal"]
    assert out[(site[6]["key"], "recipe")] == ["nohit", None]  # scanned around its removal, no zero
    # hand-recorded rungs at older fingerprints (a header changed since) are refreshed by the sweep
    old = ("0" * 16, "0" * 16)
    hand = [ev(s, m, "nohit", fp=old) for s in fn["sites"] for m in q.LADDER[s["kind"]] if m in sweep]
    swept = [dict(q.event("u", "sweep", dict(fn, file=path), by_key[k], m, o, note=n), t="2026-01-02T00:00:00Z")
             for (k, m), (o, n) in out.items()]
    by_site, by_func = q.index_events(hand + swept)
    st = q.function_state(fn, by_site, by_func)
    assert {v for _, r in st["sites"] for m, v in r["marks"].items() if m in sweep} == {"✓"}


class _Done:
    def __init__(self, r):
        self.r = r

    def result(self):
        return self.r


def test_sweep_recipe_hit_is_the_variant(tmp_path, monkeypatch):
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    calls = []

    def recipe(text, path, src, func):
        calls.append((text, func))
        return "VARIANT" if "if (g) {}" not in text else None

    monkeypatch.setattr(q, "recipe_check", recipe)

    class Pool:
        def submit(self, fn, *args):
            return _Done(fn(*args) if fn is recipe else False)

    c = tmp_path / "x.c"
    c.write_text("typedef int s32;\ns32 g;\nvoid f(s32 x) {\n    if (g) {} // FAKE: steers\n    g = x;\n}\n")
    path = q.rel(str(c))
    an = q.analyze(path, "global")
    out, hits, _ = q.finish(q.plan_file(an, path, path, Pool()))
    key = an["functions"][0]["sites"][0]["key"]
    assert [f for _, f in calls] == ["f"]
    assert hits == [([key], "recipe", "VARIANT")] and out[(key, "recipe")] == ["hit", None]


@pytest.mark.parametrize("rc,msg", [(125, "exit 125: dk: server unreachable"),  # dkd error
                                    (0, "no readable JSON")])  # exit 0 but no v.json
def test_recipe_scan_failure_is_not_a_nohit(tmp_path, monkeypatch, rc, msg):
    import subprocess
    monkeypatch.setattr(q, "SCRATCH", str(tmp_path / "scratch"))

    def run(cmd, **kw):
        return subprocess.CompletedProcess(cmd, rc, stdout="", stderr="dk: server unreachable\n")

    monkeypatch.setattr(q.subprocess, "run", run)
    with pytest.raises(q.ScanError, match=msg):
        q.recipe_check("int x;\n", "src/global/x.c", "src/global/x.c", "f")


def test_recipe_scan_scores_every_variant(tmp_path, monkeypatch):
    """The recorded recipe rung is a complete negative search: its scan is uncapped (`--max 0`)."""
    import subprocess
    monkeypatch.setattr(q, "SCRATCH", str(tmp_path / "scratch"))
    cmds = []

    def run(cmd, **kw):
        cmds.append(cmd)
        Path(q.ROOT, cmd[cmd.index("--json") + 1]).write_text("[]\n")
        return subprocess.CompletedProcess(cmd, 0, stdout="", stderr="")

    monkeypatch.setattr(q.subprocess, "run", run)
    assert q.recipe_check("int x;\n", "src/global/x.c", "src/global/x.c", "f") is None
    assert cmds[0][cmds[0].index("--max") + 1] == "0"


def test_failed_recipe_scan_records_nothing(tmp_path, monkeypatch):
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)

    def recipe(text, path, src, func):
        raise q.ScanError("f: variants scan exit 125: dk: no server")

    monkeypatch.setattr(q, "recipe_check", recipe)

    class Pool:
        def submit(self, fn, *args):
            if fn is recipe:
                class Failed:
                    def result(self):
                        return fn(*args)
                return Failed()
            return _Done(False)

    c = tmp_path / "x.c"
    c.write_text("typedef int s32;\ns32 g;\nvoid f(s32 x) {\n    if (g) {} // FAKE: steers\n    g = x;\n}\n")
    path = q.rel(str(c))
    an = q.analyze(path, "global")
    plan = q.plan_file(an, path, path, Pool())
    out, hits, _ = q.finish(plan)
    key = an["functions"][0]["sites"][0]["key"]
    assert not hits and (key, "recipe") not in out and out[(key, "remove")] == ["nohit", None]
    assert plan["failed"] == [([key], "f: variants scan exit 125: dk: no server")]


CACHE_C = ("typedef int s32;\ntypedef short s16;\ns32 g;\ns32 h;\n"
           "void f(s32 x) {\n    if (g) {} // FAKE: steers\n    g = x;\n}\n"
           "void k(s32 x) {\n    if (h) {} // FAKE: steers\n    h = x;\n}\n")
VRAMS = {"f": 0x80600000, "k": 0x80600100}


class _Sync:
    def submit(self, fn, *args):
        return _Done(fn(*args))


@pytest.fixture
def counted_checks(tmp_path, monkeypatch):
    """Stand-ins for every sweep check, each call logged as (kind, function): a removal of f's or
    k's dead if is f's or k's; recipe scans return RECIPE[function] (default None, no variant)."""
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: VRAMS[name])
    monkeypatch.setattr(q, "SCRATCH", str(tmp_path / "scratch"))
    calls, recipe = [], {}

    def which(text):
        return "f" if "if (g) {}" not in text else "k" if "if (h) {}" not in text else "?"

    monkeypatch.setattr(q, "check", lambda text, path, src, uninit=True: calls.append(("check", which(text))) or False)
    monkeypatch.setattr(q, "cond_check", lambda text, body, path, src, func: calls.append(("cond", func)) or False)
    monkeypatch.setattr(q, "recipe_check",
                        lambda text, path, src, func: calls.append(("recipe", func)) or recipe.get(func))
    return calls, recipe


def _cache_sweep(c, calls, read_cache=True, src=None):
    """One sweep plan of file C (a copy of SRC, default itself) through a synchronous pool: ({(key,
    method): outcome}, hits, the checks it ran, its analysis). Each call starts a new process's base
    uninit memo."""
    q._base_uninit.clear()
    path = q.rel(str(c))
    src = q.rel(str(src)) if src else path
    an = q.analyze(path, "global", src=src, keep=True)
    del calls[:]
    out, hits, _ = q.finish(q.plan_file(an, path, src, _Sync(), read_cache=read_cache))
    return out, hits, sorted(calls), an


def test_sweep_check_cache_shared_by_a_copy_and_its_src(tmp_path, counted_checks):
    """A worker's `sweep --copy-of` fills the cache the merge's in-place sweep reads: the copy's path
    never enters a key. Its declarations count as `<self>` before ordering, so f's definition sorts
    the same against its header prototype whether the main file is `A/x.c` (before `h/`) or
    `src/global/x.c` (after it)."""
    calls, _ = counted_checks
    h = tmp_path / "h" / "x.h"
    h.parent.mkdir()
    h.write_text("void f(int x);\n")
    text = f'#include "{q.posix(str(h))}"\n' + CACHE_C
    src, copy = tmp_path / "src" / "global" / "x.c", tmp_path / "A" / "x.c"
    for p in (src, copy):
        p.parent.mkdir(parents=True)
        p.write_text(text)
    out1, _, ran, _ = _cache_sweep(copy, calls, src=src)
    assert ran == [("check", "f"), ("check", "k"), ("recipe", "f"), ("recipe", "k")]
    out2, _, ran, _ = _cache_sweep(src, calls)
    assert ran == [] and out2 == out1


def test_sweep_check_cache_skips_unchanged_functions(tmp_path, counted_checks):
    """merge_record sweeps whole files after every merge: a function whose compile inputs did not change
    (its text, the declarations it reaches) is answered from the check cache, every event still recorded;
    a change to it or to a declaration it reaches checks it again."""
    calls, _ = counted_checks
    c = tmp_path / "x.c"
    c.write_text(CACHE_C)
    out1, _, ran, an1 = _cache_sweep(c, calls)
    assert ran == [("check", "f"), ("check", "k"), ("recipe", "f"), ("recipe", "k")]
    out2, _, ran, _ = _cache_sweep(c, calls)
    assert ran == [] and out2 == out1  # the same events, from the cache
    # k's body and unreached file-scope text change: f's fp_local changes, its inputs do not
    c.write_text(CACHE_C.replace("    h = x;", "    h = x + 1;").replace("s32 h;\n", "s32 h;\ns32 unused; /* new */\n"))
    out3, _, ran, an3 = _cache_sweep(c, calls)
    assert ran == [("check", "k"), ("recipe", "k")]
    assert an3["functions"][0]["fp_local"] != an1["functions"][0]["fp_local"]
    assert {k: v for k, v in out3.items() if k[0].startswith("global:80600000")} == \
        {k: v for k, v in out1.items() if k[0].startswith("global:80600000")}
    c.write_text(CACHE_C.replace("s32 g;", "s16 g;"))  # a declaration f reaches
    assert _cache_sweep(c, calls)[2] == [("check", "f"), ("recipe", "f")]
    assert _cache_sweep(c, calls, read_cache=False)[2] == [("check", "f"), ("check", "k"), ("recipe", "f"),
                                                           ("recipe", "k")]


def test_sweep_check_cache_rescans_recipe_hits(tmp_path, counted_checks):
    """A recipe hit is never stored: the variant written to hits/ is always the current file's."""
    calls, recipe = counted_checks
    recipe["f"] = "VARIANT"
    c = tmp_path / "x.c"
    c.write_text(CACHE_C)
    _cache_sweep(c, calls)
    out, hits, ran, an = _cache_sweep(c, calls)
    assert ran == [("recipe", "f")]
    key = an["functions"][0]["sites"][0]["key"]
    assert hits == [([key], "recipe", "VARIANT")] and out[(key, "recipe")] == ["hit", None]


def test_sweep_check_cache_off_without_scope_or_for_libultra(tmp_path, counted_checks):
    calls, _ = counted_checks
    c = tmp_path / "x.c"
    c.write_text(CACHE_C)
    path = q.rel(str(c))
    an = q.analyze(path, "global")  # no keep=True: no scope to digest
    assert not q.cacheable(an, path, path)
    an = q.analyze(path, "global", keep=True)
    assert q.cacheable(an, path, path) and not q.cacheable(an, path, "src/global/libultra/x.c")
    for _ in range(2):
        q.finish(q.plan_file(q.analyze(path, "global"), path, path, _Sync()))
    assert len(calls) == 8  # every check ran twice


def test_sweep_check_cache_never_stores_a_check_without_an_answer(tmp_path, counted_checks, monkeypatch):
    """A dkd failure reads as a miss, as it always did, but is checked again by the next sweep."""
    calls, _ = counted_checks
    monkeypatch.setattr(q, "check", lambda text, path, src, uninit=True: calls.append(("check", "?")) or q.UNSURE)
    c = tmp_path / "x.c"
    c.write_text(CACHE_C)
    out, _, ran, an = _cache_sweep(c, calls)
    key = an["functions"][0]["sites"][0]["key"]
    assert len(ran) == 4 and out[(key, "remove")] == ["nohit", None]
    assert _cache_sweep(c, calls)[2] == [("check", "?"), ("check", "?")]  # the recipe scans were answers


@pytest.mark.parametrize("rc, want", [(0, True), (1, False), (3, False), (125, q.UNSURE), (130, q.UNSURE)])
def test_check_without_an_answer_is_unsure(tmp_path, monkeypatch, rc, want):
    """fdiff exit 125 (a dkd-level failure) or 128+ (a killed job) is no answer, not a mismatch."""
    monkeypatch.setattr(q, "SCRATCH", str(tmp_path / "scratch"))
    monkeypatch.setattr(q, "fdiff", lambda copy, src: rc)
    monkeypatch.setattr(q, "new_uninit", lambda copy, src: set())
    assert q.check("int x;\n", "src/global/x.c", "src/global/x.c") is want


def test_sweep_func_limits_the_sweep(tmp_path, counted_checks, monkeypatch, capsys):
    calls, _ = counted_checks
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "base_uninit", lambda src: set())
    compiled = []
    monkeypatch.setattr(q, "fdiff", lambda copy, src: compiled.append(copy) or 0)
    c = tmp_path / "x.c"
    c.write_text(CACHE_C)
    with pytest.raises(SystemExit, match="--func nope: not defined in"):
        q.main(["sweep", str(c), "--copy-of", "src/global/x.c", "--func", "k", "--func", "nope"])
    assert compiled == [] and calls == []  # refused before any check
    q.main(["sweep", str(c), "--copy-of", "src/global/x.c", "--func", "k", "--record", "--unit", "u"])
    assert sorted(calls) == [("check", "k"), ("recipe", "k")]
    assert {e["name"] for e in q.load_events() if e.get("type") == "quality"} == {"k"}
    del calls[:]
    q.main(["sweep", str(c), "--copy-of", "src/global/x.c", "--func", "k"])
    assert calls == [] and "sweep: 1 files, 2 checks (2 from the check cache)" in capsys.readouterr().out


def test_carry_takes_newest_event_by_time(tmp_path, monkeypatch):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src = repo / "src" / "global" / "x.c"
    body = "int f(int x) {\n    return x + 1;\n}\n"
    src.write_text("typedef struct { int c; } ViewC;\n" + body)
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    agent = dict(q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW), t="2026-01-02T00:00:00Z")
    older = dict(agent, agent="carry", t="2026-01-01T00:00:00Z")  # an older carried event, later in file
    q.append_events([agent, older])
    src.write_text(body)  # ViewC deleted
    _git(repo, "commit", "-qam", "b")
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    carried = [e for e in q.load_events() if e.get("unit") == "u2" and e.get("type") == "quality"]
    assert [e["t"] for e in carried] == ["2026-01-02T00:00:00Z"]


CARVE_H = "void g(int);\ntypedef struct S {\n    int a;\n    char pad4[4];\n    int b;\n} S;\n"


def _carve_repo(tmp_path, monkeypatch, new_header, ret="p->b", edit=None, old_header=CARVE_H, rename=None):
    """Repo whose f (returning RET) reaches S (and g) through include/s.h, with automatic and agent
    results for f recorded under OLD_HEADER; then the header becomes NEW_HEADER (f's body untouched,
    unless EDIT rewrites the .c text in the same commit). RENAME (not with EDIT): x.c is `git mv`'d
    there (text unchanged) in a commit after the results are recorded; that commit is the returned
    rev. Returns (repo, rev before the header edit)."""
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: {"f": 0x80600000, "h": 0x80600100}[name])
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    (repo / "include" / "s.h").write_text(old_header)
    (repo / "src" / "global" / "x.c").write_text(
        ('#include "s.h"\nint f(S *p) {\n    if (p->a) {} // FAKE: steers\n    g(p->a);\n    return %s;\n}\n'
         "int h(int x) {\n    return x;\n}\n") % ret)
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fns = {fn["name"]: dict(fn, file="src/global/x.c") for fn in q.analyze("src/global/x.c", "global")["functions"]}
    f, site = fns["f"], fns["f"]["sites"][0]
    q.append_events([q.event("u1", "sweep", f, site, "remove", "nohit"),
                     q.event("u1", "a", f, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", f, None, "review", "nohit", note=REVIEW),
                     q.event("u1", "a", fns["h"], None, "views", "nohit")])
    if rename:
        _git(repo, "mv", "src/global/x.c", rename)
        _git(repo, "commit", "-qm", "r")
        rev_a = _git(repo, "rev-parse", "HEAD")
    (repo / "include" / "s.h").write_text(new_header)
    if edit:
        x = repo / "src" / "global" / "x.c"
        x.write_text(edit(x.read_text()))
    _git(repo, "commit", "-qam", "b")
    monkeypatch.setattr(q, "_htext", {})
    return repo, rev_a


def _carve_state():
    """{function: {method: '✓' | 'stale' | '—'}} for views, review and (on f's site) remove."""
    fns = {fn["name"]: fn for fn in q.analyze("src/global/x.c", "global")["functions"]}
    by_site, by_func = q.index_events(q.load_events())
    out = {}
    for n, fn in fns.items():
        fp, fevs = (fn["fp_local"], fn["fp_hdr"], fn["fp_hdr2"]), by_func[("global", f"{fn['vram']:08X}")]
        out[n] = {m: q.mark(fevs, m, fp, n)[0] for m in ("views", "review")}
        if fn["sites"]:
            out[n]["remove"] = q.mark(by_site[fn["sites"][0]["key"]], "remove", fp, n)[0]
    return out


def test_carry_header_carve_keeping_layout(tmp_path, monkeypatch, capsys):
    _, rev_a = _carve_repo(tmp_path, monkeypatch, CARVE_H.replace(
        "    char pad4[4];\n", "    short unk4;\n    char pad6[2];\n"))
    st = _carve_state()
    assert (st["f"]["views"], st["f"]["remove"]) == ("stale", "stale")  # S changed: f's automatic results
    before = q.load_events()
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve", "--dry-run"])
    out = capsys.readouterr().out
    assert "would carry src/global/x.c: f: remove, views (header carve: S)" in out
    assert "would carry 2 events" in out and q.load_events() == before
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve"])
    carried = [e for e in q.load_events() if e.get("agent") == "carry"]
    assert sorted(e["method"] for e in carried) == ["remove", "views"]  # review needs fp_local only
    assert all(e["note"].startswith(f"carried from {rev_a} (header carve: S)") for e in carried)
    st = _carve_state()
    assert st["f"] == {"views": "✓", "review": "✓", "remove": "✓"} and st["h"]["views"] == "✓"
    n = len(q.load_events())
    q.main(["carry", "--rev", rev_a, "--unit", "u3", "--header-carve"])  # nothing left to carry
    assert len(q.load_events()) == n


KEEP = CARVE_H.replace("    char pad4[4];\n", "    short unk4;\n    char pad6[2];\n")


def test_carry_header_carve_follows_events_of_a_renamed_file(tmp_path, monkeypatch, capsys):
    _, rev = _carve_repo(tmp_path, monkeypatch, KEEP, rename="src/global/x_new.c")
    capsys.readouterr()
    q.main(["carry", "--rev", rev, "--unit", "u2", "--header-carve", "--dry-run"])
    out = capsys.readouterr().out
    # the events name src/global/x.c, gone since: x_new.c is found by the function's name
    assert "would carry src/global/x_new.c: f: remove, views (header carve: S)" in out
    assert "would carry 2 events" in out


def test_carry_header_carve_parses_only_files_with_automatic_events(tmp_path, monkeypatch, capsys):
    repo, rev = _carve_repo(tmp_path, monkeypatch, KEEP)
    (repo / "src" / "global" / "y.c").write_text('#include "s.h"\nint k(S *p) {\n    return p->b;\n}\n')
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "c")
    seen, job = [], q._carve_job
    monkeypatch.setattr(q, "_carve_job", lambda j: seen.append(j[0]) or job(j))
    capsys.readouterr()
    q.main(["carry", "--rev", rev, "--unit", "u2", "--header-carve", "--dry-run"])
    out = capsys.readouterr().out
    assert seen == ["src/global/x.c"]  # y.c includes the changed header but holds no events
    assert "would carry src/global/x.c: f: remove, views (header carve: S)" in out


@pytest.mark.parametrize("old,new,reason", [
    (None, None, None),
    ("    int b;\n", "    unsigned int b;\n", ""),  # a field the body uses changed type
    ("    char pad4[4];\n", "    unsigned char pad4[4];\n", " (layout changed: S pad4 type"),  # one it does not
])
def test_carry_header_field_rename(tmp_path, monkeypatch, capsys, old, new, reason):
    # MpSettings unk4 -> gameMode (b99abd19): the body follows a field rename of a shared include/
    # record keeping its layout; with a field's type changed too the record no longer matches
    hdr = CARVE_H.replace("    int a;\n", "    int mode;\n")
    if old:
        hdr = hdr.replace(old, new)
    _, rev_a = _carve_repo(tmp_path, monkeypatch, hdr, edit=lambda s: s.replace("p->a", "p->mode"))
    before = q.load_events()
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    if reason is not None:
        assert f"skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed{reason}" in out
        assert "would carry 0 events" in out
        return
    assert "would carry src/global/x.c: f: remove, review, views (renames; record field renames: S)" in out
    assert "would carry 3 events" in out and "skipped" not in out and q.load_events() == before
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    st = _carve_state()
    assert st["f"] == {"views": "✓", "review": "✓", "remove": "✓"}
    n = len(q.load_events())  # a rerun (7beb5dbd 3E10 dry-run: "would carry 8 events" after the carry) adds nothing
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u3", "--dry-run"])
    assert "would carry 0 events" in capsys.readouterr().out
    q.main(["carry", "--rev", rev_a, "--unit", "u3"])
    assert len(q.load_events()) == n


def test_carry_header_field_fold_is_no_rename(tmp_path, monkeypatch, capsys):
    # D_807552EC -> D_807552E4.matchPhase: a global replaced by a field access changes the body
    _, rev_a = _carve_repo(tmp_path, monkeypatch, CARVE_H + "extern S gS;\n", ret="gB",
                           edit=lambda s: s.replace("return gB;", "return gS.b;"),
                           old_header=CARVE_H + "extern int gB;\nextern S gS;\n")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    assert "skipped src/global/x.c: f: not a pure rename" in out and "would carry 0 events" in out


ANON_H = ("void g(int);\ntypedef struct S {\n    int a;\n    union {\n        int raw;\n"
          "        struct {\n            short x;\n            short y;\n        } pos;\n    };\n    int b;\n} S;\n")


@pytest.mark.parametrize("ret", ["p->raw", "p->pos.y"])
def test_carry_header_field_rename_beside_anonymous_union(tmp_path, monkeypatch, capsys, ret):
    # TypesOwner batch_2: a field rename in a record holding an anonymous union moved the union's
    # lines; clang spells unnamed records by file:line:col, so a body touching a member of one (or of
    # an unnamed struct inside it) must still carry as a rename
    hdr = ANON_H.replace("void g(int);\n", "void g(int);\nvoid k(void);\n").replace("    int a;\n", "    int mode;\n")
    _, rev_a = _carve_repo(tmp_path, monkeypatch, hdr, ret=ret, old_header=ANON_H,
                           edit=lambda s: s.replace("p->a", "p->mode"))
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    assert "would carry src/global/x.c: f: remove, review, views (renames; record field renames: S)" in out
    assert "would carry 3 events" in out and "skipped" not in out


ALIAS_H = ("void g(int);\ntypedef struct T {\n    int x;\n    short y;\n} T;\ntypedef T Alias;\n"
           "typedef struct S {\n    int a;\n    Alias *t;\n    int b;\n} S;\n")
ALIAS_C = ('#include "s.h"\n%s gT = { 1, 2 };\n'
           "int f(S *p) {\n    %s *q = p->t;\n    if (p->a) {} // FAKE: steers\n    g(p->a);\n    return q->y + gT.y;\n}\n")


@pytest.mark.parametrize("field,keep_alias,reason", [
    ("T", True, None),   # the uses respelled to the aliased record's name, the alias kept
    ("T", False, None),  # ... and the alias dropped (JetpacSprite -> TextureDescriptor, TypesOwner13 batch_14 part B)
    ("U", True, ""),  # another record of the same layout: a real type change (`p->t` changes type)
])
def test_carry_typedef_alias_respelled(tmp_path, monkeypatch, capsys, field, keep_alias, reason):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    (repo / "include" / "s.h").write_text(ALIAS_H)
    src = repo / "src" / "global" / "x.c"
    src.write_text(ALIAS_C % ("Alias", "Alias"))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    q.append_events([q.event("u1", "sweep", fn, fn["sites"][0], "remove", "nohit"),
                     q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)])
    hdr = ALIAS_H.replace("    Alias *t;", f"    {field} *t;")
    if field == "U":
        hdr = hdr.replace("typedef T Alias;\n", "typedef T Alias;\ntypedef struct U {\n    int x;\n    short y;\n} U;\n")
    if not keep_alias:
        hdr = hdr.replace("typedef T Alias;\n", "")
    (repo / "include" / "s.h").write_text(hdr)
    src.write_text(ALIAS_C % ("T", "T"))  # D_8002C330, jetpacGridAddTiledSprite's `JetpacSprite *dst`
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    if reason is not None:
        assert f"skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed{reason}" in out
        assert "would carry 0 events" in out
        return
    assert ("would carry src/global/x.c: f: remove, review, views (type names respelled (Alias -> T), same "
            "canonical types; gT type names respelled (Alias -> T), same canonical types; record S type names "
            "respelled (Alias -> T), same canonical types)") in out
    assert "would carry 3 events" in out and "skipped" not in out


TAG_H = "void g(int);\ntypedef struct S {\n    int a;\n    struct W *w;\n    int b;\n} S;\n"
TAG_C = ('#include "s.h"\ntypedef struct%s {\n    int frame;\n    %s rise;\n} W;\n'
         "int f(S *p) {\n    if (p->a) {} // FAKE: steers\n    g(p->a);\n    return p->b;\n}\n")


@pytest.mark.parametrize("tag,rise,reason", [
    (" W", "float", None),  # 11BC10 WobbleRiseState (e1f618fa): the header's `struct W *` now names it
    (" W", "int", " (layout changed: W rise type"),  # tag added and a field retyped
    (" Wx", "float", ""),  # a tag other than the typedef name
])
def test_carry_anonymous_typedef_record_gains_its_tag(tmp_path, monkeypatch, capsys, tag, rise, reason):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    (repo / "include" / "s.h").write_text(TAG_H)
    src = repo / "src" / "global" / "x.c"
    src.write_text(TAG_C % ("", "float"))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    q.append_events([q.event("u1", "sweep", fn, fn["sites"][0], "remove", "nohit"),
                     q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)])
    src.write_text(TAG_C % (tag, rise))
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    if reason is not None:
        assert f"skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed{reason}" in out
        assert "would carry 0 events" in out
        return
    assert "would carry src/global/x.c: f: remove, review, views (record W tag added, same layout)" in out
    assert "would carry 3 events" in out and "skipped" not in out


REN_H = ("void g(int);\ntypedef struct GT {\n    short x;\n    short y;\n} GT;\n"
         "typedef struct {\n    int a;\n    int b;\n} AT;\ntypedef struct S {\n    int a;\n    GT *v;\n    int b;\n} S;\n")
REN_C = ('#include "s.h"\nGT gG = { 1, 2 };\n'
         "int f(S *p, AT *q) {\n    GT *v = p->v;\n    if (p->a) {} // FAKE: steers\n    g(p->a);\n"
         "    return v->y + gG.y + q->b + sizeof(GT);\n}\n")


@pytest.mark.parametrize("edit,reason", [
    # G00Entry -> ViewportLayout (typedef and tag) and Struct80744464 -> ViModeByTvType (anonymous), dcc777e3:
    # the body's type names, its locals' and the global's types and S's field type follow the renames
    (lambda h: h, None),
    (lambda h: h.replace("short y;", "int y;"), ""),  # V's layout differs from G's: no rename
    (lambda h: h + "typedef V G;\n", ""),  # G still declared at HEAD: no rename
    (lambda h: h + "typedef struct W {\n    short x;\n    short y;\n} W;\n", ""),  # G -> V or W: no rename
])
def test_carry_include_typedef_and_record_renamed(tmp_path, monkeypatch, capsys, edit, reason):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    (repo / "include" / "s.h").write_text(REN_H.replace("GT", "G").replace("AT", "A"))
    src = repo / "src" / "global" / "x.c"
    src.write_text(REN_C.replace("GT", "G").replace("AT", "A"))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    q.append_events([q.event("u1", "sweep", fn, fn["sites"][0], "remove", "nohit"),
                     q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)])
    (repo / "include" / "s.h").write_text(edit(REN_H.replace("GT", "V").replace("AT", "B")))
    src.write_text(REN_C.replace("GT", "V").replace("AT", "B"))
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    if reason is not None:
        assert f"skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed{reason}" in out
        assert "would carry 0 events" in out
        return
    how = "type A renamed B, identical; type G renamed V, identical"
    assert f"would carry src/global/x.c: f: remove, review, views ({how})" in out
    assert "would carry 3 events" in out and "skipped" not in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    new = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    by_site, by_func = q.index_events(q.load_events())
    fp, fevs = (new["fp_local"], new["fp_hdr"], new["fp_hdr2"]), by_func[("global", "80600000")]
    assert {m: q.mark(fevs, m, fp, "f")[0] for m in ("views", "review")} == {"views": "✓", "review": "✓"}
    assert q.mark(by_site[new["sites"][0]["key"]], "remove", fp, "f")[0] == "✓"


MACRO_C = ('#include "s.h"\n%s'
           "float f(float *p) {\n    if (p[0]) {} // FAKE: steers\n    return %s;\n}\n")
CAM_LERP = "#define CAM_LERP(a, b, t) ((a) + ((b) - (a)) * (t))\n"
LERP = "#define LERP(x, y, u) ((x) + ((y) - (x)) * (u))\n"


@pytest.mark.parametrize("lerp,old_ret,new_ret,keep,reason", [
    # 201B0's file-local CAM_LERP becomes the shared LERP (TypesOwner14 batch_15 part G)
    (LERP, "CAM_LERP(p[0], p[1], 0.5f)", "LERP(p[0], p[1], 0.5f)", False, None),
    (LERP.replace("* (u)", "* (u) * 2"), "CAM_LERP(p[0], p[1], 0.5f)", "LERP(p[0], p[1], 0.5f)", False, ""),
    # the old macro still reached
    (LERP, "CAM_LERP(p[0], p[1], 0.5f) + CAM_LERP(p[2], p[3], 0.5f)",
     "LERP(p[0], p[1], 0.5f) + CAM_LERP(p[2], p[3], 0.5f)", True, ""),
])
def test_carry_macro_renamed_same_definition(tmp_path, monkeypatch, capsys, lerp, old_ret, new_ret, keep, reason):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    (repo / "include" / "s.h").write_text("void g(int);\n")
    src = repo / "src" / "global" / "x.c"
    src.write_text(MACRO_C % (CAM_LERP, old_ret))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    q.append_events([q.event("u1", "sweep", fn, fn["sites"][0], "remove", "nohit"),
                     q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)])
    (repo / "include" / "s.h").write_text("void g(int);\n" + lerp)
    src.write_text(MACRO_C % (CAM_LERP if keep else "", new_ret))
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    if reason is not None:
        assert f"skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed{reason}" in out
        assert "would carry 0 events" in out
        return
    assert ("would carry src/global/x.c: f: remove, review, views (renames; macro CAM_LERP renamed LERP, same "
            "definition (src/global/x.c -> include/s.h))") in out
    assert "would carry 3 events" in out and "skipped" not in out


TABLE_C = ('#include "s.h"\n%s'
           "int f(int i) {\n    if (i) {} // FAKE: steers\n    return %s;\n}\n")


TABLE_OLD = "int func_80601000(int);\nint (*tab[1])(int) = { func_80601000 };\n"
TABLE_NEW = "int handlerA(int);\nint (*tab[1])(int) = { handlerA };\n"
HELD_OLD = "int D_80601000[4];\n#define Held D_80601000\n"
HELD_NEW = "int gPadHeld[4];\n#define Held gPadHeld\n"


@pytest.mark.parametrize("old_decl,new_decl,ret,syms,carried", [
    # names window 9: a function pointer table's entries renamed (E4090 gPlayerInputHandlers)
    (TABLE_OLD, TABLE_NEW, "tab[0](i)", "handlerA = 0x80601000;\n", True),
    # another function of the same type put in the slot (another address): not a rename
    (TABLE_OLD, TABLE_NEW, "tab[0](i)", "handlerA = 0x80602000;\n", False),
    # the new name has no symbol address (a file-local function): not provable, not carried
    (TABLE_OLD, TABLE_NEW, "tab[0](i)", "", False),
    # the entry's type changed too: not a rename
    (TABLE_OLD, "int handlerA(short);\nint (*tab[1])(int) = { (int (*)(int))handlerA };\n", "tab[0](i)",
     "handlerA = 0x80601000;\n", False),
    # names window 7: a file-local #define alias of a renamed global (F600 CtrlAHeld)
    (HELD_OLD, HELD_NEW, "Held[i]", "gPadHeld = 0x80601000;\n", True),
    (HELD_OLD, HELD_NEW, "Held[i]", "gPadHeld = 0x80601010;\n", False),
    # the old global still declared at HEAD: not a rename
    (HELD_OLD, "int D_80601000[4];\nint gPadHeld[4];\n#define Held gPadHeld\n", "Held[i]",
     "gPadHeld = 0x80601000;\n", False),
])
def test_carry_renames_reached_through_declarations(tmp_path, monkeypatch, capsys, old_decl, new_decl, ret, syms,
                                                    carried):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    (repo / "include" / "s.h").write_text("void g(int);\n")
    src = repo / "src" / "global" / "x.c"
    src.write_text(TABLE_C % (old_decl, ret))
    (repo / "symbol_addrs.us.txt").write_text("")
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    q.append_events([q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)])
    src.write_text(TABLE_C % (new_decl, ret))
    (repo / "symbol_addrs.us.txt").write_text(syms)
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    assert ("would carry 1 events" in out) == carried, out


def test_carry_func_limits_functions(tmp_path, monkeypatch, capsys):
    hdr = CARVE_H.replace("    int a;\n", "    int mode;\n")
    _, rev_a = _carve_repo(tmp_path, monkeypatch, hdr, edit=lambda s: s.replace("p->a", "p->mode").replace(
        "int h(int x) {\n    return x;", "int h(int y) {\n    return y;"))
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    assert "would carry src/global/x.c: f: " in out and "would carry src/global/x.c: h: views" in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run", "--func", "h"])
    out = capsys.readouterr().out
    assert "x.c: f:" not in out and "would carry src/global/x.c: h: views" in out
    assert "would carry 1 events" in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve", "--dry-run", "--func", "f"])
    out = capsys.readouterr().out
    assert "x.c: h:" not in out


def _two_file_repo(tmp_path, monkeypatch):
    """Repo with f in src/global/x.c and h in src/global/y.c, a review of each recorded, then a pure local
    rename in both bodies. Returns the rev before the renames."""
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: {"f": 0x80600000, "h": 0x80610000}[name])
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    body = "int %s(int x) {\n    int %s;\n    %s = x + 1;\n    return %s;\n}\n"
    for name, f in (("f", "x.c"), ("h", "y.c")):
        (repo / "src" / "global" / f).write_text(body % (name, "y", "y", "y"))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    for name, f in (("f", "x.c"), ("h", "y.c")):
        fn = dict(q.analyze(f"src/global/{f}", "global")["functions"][0], file=f"src/global/{f}")
        q.append_events([q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)])
        (repo / "src" / "global" / f).write_text(body % (name, "total", "total", "total"))
    _git(repo, "commit", "-qam", "b")
    return rev_a


def _carried():
    return sorted(e["name"] for e in q.load_events() if e.get("agent") == "carry")


def test_carry_appends_each_chunk_and_names_a_file_that_does_not_compile(tmp_path, monkeypatch, capsys):
    rev_a = _two_file_repo(tmp_path, monkeypatch)

    def collect(items, rev=None):
        if any(p == "src/global/y.c" for p, _, _ in items):
            raise q.cwarn.CompileError("src/global/y.c", "cfe: Error: y.c, line 2: boom\n", rev)
        return [[] for _ in items]

    monkeypatch.setattr(q.cwarn, "collect", collect)
    capsys.readouterr()
    with pytest.raises(SystemExit) as ex:
        q.main(["carry", "--rev", rev_a, "--unit", "u2", "--chunk", "1", "src/global/x.c", "src/global/y.c"])
    assert "1 file(s) not carried (cfe compile failed): src/global/y.c" in str(ex.value.code)
    out, err = capsys.readouterr()
    assert f"carried 1 events from {rev_a}" in out
    assert "carry: chunk 1/2: 1 events: src/global/x.c\n" in err
    assert f"carry: not carried src/global/y.c: cannot compile src/global/y.c at {rev_a}: cfe: Error" in err
    assert _carried() == ["f"]  # x.c's chunk was appended; y.c is left for a rerun


def test_carry_keeps_finished_chunks_when_a_later_chunk_dies(tmp_path, monkeypatch, capsys):
    rev_a = _two_file_repo(tmp_path, monkeypatch)
    job = q._carry_job

    def dies_on_y(j):
        if j[0] == "src/global/y.c":
            raise RuntimeError("killed")
        return job(j)

    monkeypatch.setattr(q, "_carry_job", dies_on_y)
    args = ["carry", "--rev", rev_a, "--unit", "u2", "--chunk", "1", "src/global/x.c", "src/global/y.c"]
    with pytest.raises(RuntimeError):
        q.main(args)
    assert _carried() == ["f"]
    units = [e for e in q.load_events() if e.get("type") == "unit" and e["unit"] == "u2"]
    assert len(units) == 1
    monkeypatch.setattr(q, "_carry_job", job)
    q.main(args)  # the rerun carries y.c and adds nothing for x.c
    assert _carried() == ["f", "h"]
    assert len([e for e in q.load_events() if e.get("type") == "unit" and e["unit"] == "u2"]) == 1


def test_carry_reads_only_the_shards_of_the_functions_it_restamps(tmp_path, monkeypatch, capsys):
    rev_a = _two_file_repo(tmp_path, monkeypatch)
    # h's shard (global/8061.jsonl) unreadable: carrying x.c (f, global/8060.jsonl) never opens it
    h_shard = tmp_path / "quality" / "global" / "8061.jsonl"
    good = h_shard.read_text()
    h_shard.write_text("not json\n")
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "src/global/x.c"])
    h_shard.write_text(good)
    assert _carried() == ["f"]
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "src/global/x.c", "src/global/y.c"])
    assert _carried() == ["f", "h"]  # and nothing again for f


def test_carry_header_carve_rejects_shifted_offset(tmp_path, monkeypatch, capsys):
    _, rev_a = _carve_repo(tmp_path, monkeypatch, CARVE_H.replace(
        "    char pad4[4];\n", "    short unk4;\n    char pad6[4];\n"))
    before = q.load_events()
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve"])
    out = capsys.readouterr().out
    assert "skipped src/global/x.c: f: layout changed: S size 0xC -> 0x10; S b offset 0x8 -> 0xC" in out
    assert "carried 0 events" in out and q.load_events() == before


def test_carry_header_carve_rejects_reached_prototype_change(tmp_path, monkeypatch, capsys):
    _, rev_a = _carve_repo(tmp_path, monkeypatch, CARVE_H.replace(
        "    char pad4[4];\n", "    short unk4;\n    char pad6[2];\n").replace("void g(int);", "void g(short);"))
    before = q.load_events()
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve"])
    out = capsys.readouterr().out
    assert "skipped src/global/x.c: f: prototype g changed" in out
    assert "carried 0 events" in out and q.load_events() == before


@pytest.mark.parametrize("ret,carried", [("p->b", True), ("p->b + sizeof(p->pad4)", False)])
def test_carry_header_carve_shrunk_padding_array(tmp_path, monkeypatch, capsys, ret, carried):
    # pad4 keeps its name and start, shrinks to make room (Actor.unk08[76] -> unk08[4] + modelMtx)
    _, rev_a = _carve_repo(tmp_path, monkeypatch, CARVE_H.replace(
        "    char pad4[4];\n", "    char pad4[2];\n    short unk6;\n"), ret)
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve"])
    out = capsys.readouterr().out
    assert ("carried 2 events" in out) == carried
    assert ("f: array S.pad4 resized and sizeof reached" in out) != carried


@pytest.mark.parametrize("ret,reason", [
    ("p->b", None),
    ("p->b + sizeof(p->a)", "f: array S.pad4 resized and sizeof reached"),
    ("p->b + (int)p->pad4", "f: array S.pad4 became a scalar and is accessed"),
])
def test_carry_header_carve_padding_array_to_scalar(tmp_path, monkeypatch, capsys, ret, reason):
    # pad4 keeps its name and start as a scalar of its element type (7e4bbf00: u8 pad36[2] -> pad36 + unk37)
    _, rev_a = _carve_repo(tmp_path, monkeypatch, CARVE_H.replace(
        "    char pad4[4];\n", "    char pad4;\n    char unk5;\n    short unk6;\n"), ret)
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve"])
    out = capsys.readouterr().out
    if reason is None:
        assert "carried 2 events" in out and "skipped" not in out
        assert _carve_state()["f"] == {"views": "✓", "review": "✓", "remove": "✓"}
    else:
        assert reason in out and "carried 0 events" in out


CARVE_REN_H = ("void g(int);\ntypedef struct GT {\n    short x;\n    short y;\n} GT;\n"
               "typedef struct S {\n    int a;\n    GT *v;\n    int b;\n} S;\n")


@pytest.mark.parametrize("y,reason", [
    ("short", None),  # RaceParticipant viewport: struct G00Entry * -> struct ViewportLayout * (dcc777e3)
    ("int", "layout changed: S v type struct G * -> struct V *"),  # V's layout differs from G's: no rename
])
def test_carry_header_carve_field_type_through_renamed_record(tmp_path, monkeypatch, capsys, y, reason):
    _, rev_a = _carve_repo(tmp_path, monkeypatch, CARVE_REN_H.replace("GT", "V").replace("short y;", f"{y} y;"),
                           old_header=CARVE_REN_H.replace("GT", "G"))
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve", "--dry-run"])
    out = capsys.readouterr().out
    if reason is not None:
        assert f"skipped src/global/x.c: f: {reason}" in out and "would carry 0 events" in out
        return
    assert "would carry src/global/x.c: f: remove, views (type G renamed V, identical)" in out
    assert "would carry 2 events" in out and "skipped" not in out


CARVE_ENUM = "enum MapKind {\n    MAP_SPLIT = 0,\n    MAP_LEAF = 2,\n    MAP_HUB = 4\n};\n"


@pytest.mark.parametrize("new,reason", [
    # fa50c402: MapId gained 61 maps, every other one kept its value
    (CARVE_ENUM.replace("    MAP_LEAF", "    MAP_ROOT = 1,\n    MAP_LEAF").replace("= 4\n", "= 4,\n    MAP_END = 7\n"),
     None),
    # one the body does not use revalued (beside one added), or one removed
    (CARVE_ENUM.replace("MAP_SPLIT = 0", "MAP_SPLIT = 1").replace("    MAP_HUB", "    MAP_ROOT = 3,\n    MAP_HUB"),
     "enum MAP_HUB changed"),
    (CARVE_ENUM.replace(",\n    MAP_HUB = 4", ""), "enum MAP_HUB changed"),
])
def test_carry_header_carve_enum_superset(tmp_path, monkeypatch, capsys, new, reason):
    _, rev_a = _carve_repo(tmp_path, monkeypatch, CARVE_H + new, ret="p->b + MAP_LEAF", old_header=CARVE_H + CARVE_ENUM)
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve", "--dry-run"])
    out = capsys.readouterr().out
    if reason is not None:
        assert f"skipped src/global/x.c: f: {reason}" in out and "would carry 0 events" in out, out
        return
    assert "would carry src/global/x.c: f: remove, views (enum MapKind superset, 2 constants added)" in out, out
    assert "would carry 2 events" in out and "skipped" not in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--header-carve"])
    assert _carve_state()["f"] == {"views": "✓", "review": "✓", "remove": "✓"}


MOVE_REC = "    int a;\n    char b;\n    short pad6;\n"
MOVE_FN = "extern Info gInfo[];\nint f(int i) {\n    if (gInfo[i].a) {} // FAKE: steers\n    return gInfo[i].b;\n}\n"


@pytest.mark.parametrize("direction,new_rec,reason", [
    ("to", MOVE_REC, None),  # anonymous typedef in x.c -> tagged typedef in include/info.h
    ("to", MOVE_REC.replace("pad6", "unk6"), "Info moved to include/info.h, changed: Info pad6 -> unk6"),
    ("to", MOVE_REC.replace("short pad6", "u16 pad6"), "Info moved to include/info.h, changed: "
                                                       "Info pad6 type short -> unsigned short"),
    ("from", MOVE_REC, None),  # include/info.h keeps other declarations, x.c gains Info
])
def test_carry_declaration_moved_between_file_and_header(tmp_path, monkeypatch, capsys, direction, new_rec, reason):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src, hdr = repo / "src" / "global" / "x.c", repo / "include" / "info.h"
    local = "typedef struct {\n%s} Info;\n"
    shared = "typedef unsigned short u16;\n"
    tagged = shared + "typedef struct Info {\n%s} Info;\n"
    if direction == "to":
        hdr.write_text(shared)
        src.write_text('#include "info.h"\n' + local % MOVE_REC + MOVE_FN)
    else:
        hdr.write_text(tagged % MOVE_REC)
        src.write_text('#include "info.h"\n' + MOVE_FN)
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    site = fn["sites"][0]
    q.append_events([q.event("u1", "sweep", fn, site, "remove", "nohit"),
                     q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW),
                     q.event("u1", "a", fn, site, "diagnose", "nohit", quirks=["Q0001"])])
    if direction == "to":
        hdr.write_text(tagged % new_rec)
        src.write_text('#include "info.h"\n' + MOVE_FN)
    else:
        hdr.write_text(shared)
        src.write_text('#include "info.h"\n' + local % new_rec + MOVE_FN)
    _git(repo, "commit", "-qam", "b")
    monkeypatch.setattr(q, "_htext", {})
    new = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    by_site, by_func = q.index_events(q.load_events())
    assert q.function_state(new, by_site, by_func)["review"] != "✓"  # x.c's file scope changed
    before = q.load_events()
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    assert q.load_events() == before
    if reason is not None:
        assert f"skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed ({reason})" in out
        assert "would carry 0 events" in out
        return
    how = f"moved {direction} include/info.h, identical"
    assert f"would carry src/global/x.c: f: diagnose, remove, review, views ({how})" in out
    assert "would carry 4 events" in out and "skipped" not in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    carried = [e for e in q.load_events() if e.get("agent") == "carry"]
    assert all(e["note"].startswith(f"carried from {rev_a} ({how})") for e in carried)
    by_site, by_func = q.index_events(q.load_events())
    fp, fevs = (new["fp_local"], new["fp_hdr"], new["fp_hdr2"]), by_func[("global", "80600000")]
    assert {m: q.mark(fevs, m, fp, "f")[0] for m in ("views", "review")} == {"views": "✓", "review": "✓"}
    assert q.mark(by_site[new["sites"][0]["key"]], "remove", fp, "f")[0] == "✓"


ENUM_FN = "int f(int k) {\n    switch (k) {\n    case %s:\n        return 1;\n    }\n    return 0;\n}\n"
ENUM_G = "int g(int k) {\n    return k + 1;\n}\n"
ENUM_DEF = "enum MapKind {\n    MAP_SPLIT = 0,\n    MAP_LEAF = %d\n};\n"


def _enum_repo(tmp_path, monkeypatch, old, new, diagnose=False, syms=None):
    """Repo with (include/s.h, src/global/x.c) texts OLD committed, review/views events on every function
    (DIAGNOSE: and a diagnose on each of its sites), then NEW committed; returns REV of OLD. SYMS: the (OLD,
    NEW) symbol_addrs.us.txt texts the functions resolve through, else f and g at fixed VRAMs."""
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    if syms:
        monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: q.sym_addr(seg, name, None))
        (repo / "symbol_addrs.us.txt").write_text(syms[0])
    else:
        vrams = {"f": 0x80600000, "g": 0x80600100}
        monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: vrams[name])
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    hdr, src = repo / "include" / "s.h", repo / "src" / "global" / "x.c"
    hdr.write_text(old[0])
    src.write_text(old[1])
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    evs = []
    for fn in q.analyze("src/global/x.c", "global")["functions"]:
        fn = dict(fn, file="src/global/x.c")
        evs += [q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)]
        evs += [q.event("u1", "a", fn, s, "diagnose", "nohit", quirks=["Q0001"]) for s in fn["sites"] if diagnose]
    q.append_events(evs)
    hdr.write_text(new[0])
    src.write_text(new[1])
    if syms:
        (repo / "symbol_addrs.us.txt").write_text(syms[1])
    _git(repo, "commit", "-qam", "b")
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "_symtext", {})
    return rev_a


def _enum_carry(rev_a, capsys):
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    return capsys.readouterr().out


def test_carry_literal_to_enum_header(tmp_path, monkeypatch, capsys):
    base = "typedef int s32;\n"
    rev_a = _enum_repo(tmp_path, monkeypatch, (base, '#include "s.h"\n' + ENUM_FN % "2"),
                       (base + ENUM_DEF % 2, '#include "s.h"\n' + ENUM_FN % "MAP_LEAF"))
    out = _enum_carry(rev_a, capsys)
    assert ("would carry src/global/x.c: f: review, views (literals respelled as enum constants (MAP_LEAF = 2))"
            in out), out
    assert "would carry 2 events" in out and "skipped" not in out


def test_carry_literal_to_enum_file_scope(tmp_path, monkeypatch, capsys):
    rev_a = _enum_repo(tmp_path, monkeypatch, ("typedef int s32;\n", '#include "s.h"\n' + ENUM_FN % "2" + ENUM_G),
                       ("typedef int s32;\n", '#include "s.h"\n' + ENUM_DEF % 2 + ENUM_FN % "MAP_LEAF" + ENUM_G))
    out = _enum_carry(rev_a, capsys)
    assert ("would carry src/global/x.c: f: review, views (unrelated file-scope changes only; literals respelled "
            "as enum constants (MAP_LEAF = 2))" in out), out
    assert "would carry src/global/x.c: g: review, views (unrelated file-scope changes only)" in out
    assert "would carry 4 events" in out and "skipped" not in out


def test_carry_literal_to_enum_value_mismatch(tmp_path, monkeypatch, capsys):
    base = "typedef int s32;\n"
    rev_a = _enum_repo(tmp_path, monkeypatch, (base, '#include "s.h"\n' + ENUM_FN % "2"),
                       (base + ENUM_DEF % 1, '#include "s.h"\n' + ENUM_FN % "MAP_LEAF"))
    out = _enum_carry(rev_a, capsys)
    assert "skipped src/global/x.c: f: not a pure rename" in out, out
    assert "would carry 0 events" in out


ENUM_RENAMED = "enum MapKind {\n    MAP_SPLIT = 0,\n    MAP_LEAF_NODE = %d\n};\n"


@pytest.mark.parametrize("value,carried", [(2, True), (3, False)])
def test_carry_enum_constant_renamed_in_place(tmp_path, monkeypatch, capsys, value, carried):
    # 4a2f4d0f: CAM_MODE_CROUCH -> CAM_MODE_GUN_CROUCH in include/actor.h and its users, value kept
    base = "typedef int s32;\n"
    rev_a = _enum_repo(tmp_path, monkeypatch, (base + ENUM_DEF % 2, '#include "s.h"\n' + ENUM_FN % "MAP_LEAF"),
                       (base + ENUM_RENAMED % value, '#include "s.h"\n' + ENUM_FN % "MAP_LEAF_NODE"))
    out = _enum_carry(rev_a, capsys)
    if carried:
        assert ("would carry src/global/x.c: f: review, views (enum constants renamed in place "
                "(MAP_LEAF -> MAP_LEAF_NODE = 2), MapKind otherwise identical)" in out), out
        assert "would carry 2 events" in out and "skipped" not in out
    else:
        assert "skipped src/global/x.c: f: not a pure rename" in out, out
        assert "would carry 0 events" in out


@pytest.mark.parametrize("old_value,new_value,carried", [(1, 1, True), (2, 2, False), (2, 1, False)])
def test_carry_literal_to_macro(tmp_path, monkeypatch, capsys, old_value, new_value, carried):
    # b9b56c11: `case 1:` -> `case G_IM_SIZ_8b:` (`#define G_IM_SIZ_8b 1`, unchanged); a macro of another
    # value, or one whose definition changed since REV, is no respelling
    hdr = "typedef int s32;\n#define SIZ_8b %d\n"
    rev_a = _enum_repo(tmp_path, monkeypatch, (hdr % old_value, '#include "s.h"\n' + ENUM_FN % "1"),
                       (hdr % new_value, '#include "s.h"\n' + ENUM_FN % "SIZ_8b"))
    out = _enum_carry(rev_a, capsys)
    if carried:
        assert ("would carry src/global/x.c: f: review, views (literals respelled as macros of unchanged "
                "definitions (SIZ_8b = 1))" in out), out
        assert "would carry 2 events" in out and "skipped" not in out
    else:
        assert "skipped src/global/x.c: f: not a pure rename" in out, out
        assert "would carry 0 events" in out


@pytest.mark.parametrize("old_hdr,new_hdr,carried", [
    # e4f0bf54: `== 4` -> `== PFS_ERR_CONTRFAIL` (`#define PFS_ERR_CONTRFAIL CONT_OVERRUN_ERROR`, `... 0x4`)
    ("#define OVERRUN 0x4\n#define CONTRFAIL OVERRUN\n",) * 2 + (True,),
    ("#define OVERRUN 0x5\n#define CONTRFAIL OVERRUN\n",) * 2 + (False,),  # another value
    ("#define OVERRUN 0x5\n#define CONTRFAIL OVERRUN\n", "#define OVERRUN 0x4\n#define CONTRFAIL OVERRUN\n",
     False),  # a link's definition changed since REV
    ("#define OVERRUN CONTRFAIL\n#define CONTRFAIL OVERRUN\n",) * 2 + (False,),  # a cycle
])
def test_carry_literal_to_macro_alias_chain(tmp_path, monkeypatch, capsys, old_hdr, new_hdr, carried):
    base = "typedef int s32;\n"
    rev_a = _enum_repo(tmp_path, monkeypatch, (base + old_hdr, '#include "s.h"\n' + ENUM_FN % "4"),
                       (base + new_hdr, '#include "s.h"\n' + ENUM_FN % "CONTRFAIL"))
    out = _enum_carry(rev_a, capsys)
    if carried:
        assert ("would carry src/global/x.c: f: review, views (literals respelled as macros of unchanged "
                "definitions (CONTRFAIL = 4))" in out), out
        assert "would carry 2 events" in out and "skipped" not in out
    else:
        assert "skipped src/global/x.c: f: not a pure rename" in out, out
        assert "would carry 0 events" in out


VALUE_HDR = "typedef int s32;\n#define MIDI_STOP_M 0xFC\nenum MidiOp {\n    MIDI_STOP = 0xFC\n};\n" \
            "enum CspCtrl {\n    CSP_FADE_SET = %d\n};\n#define CSP_FADE_M %d\n"


@pytest.mark.parametrize("old,new,value,carried", [
    ("MIDI_STOP", "CSP_FADE_SET", 252, True),  # e4f0bf54: AL_MIDI_Stop -> CSP_CTRL_FADE_SET, two enums
    ("MIDI_STOP_M", "CSP_FADE_SET", 252, True),  # macro -> enum constant
    ("MIDI_STOP", "CSP_FADE_M", 252, True),  # enum constant -> macro
    ("MIDI_STOP", "CSP_FADE_SET", 251, False),  # another value
    ("MIDI_STOP_M", "CSP_FADE_M", 251, False),
])
def test_carry_constant_respelled_same_value(tmp_path, monkeypatch, capsys, old, new, value, carried):
    hdr = VALUE_HDR % (value, value)
    rev_a = _enum_repo(tmp_path, monkeypatch, (hdr, '#include "s.h"\n' + ENUM_FN % old),
                       (hdr, '#include "s.h"\n' + ENUM_FN % new))
    out = _enum_carry(rev_a, capsys)
    if carried:
        assert (f"would carry src/global/x.c: f: review, views (values respelled, same value ({old} -> {new} = 252))"
                in out), out
        assert "would carry 2 events" in out and "skipped" not in out
    else:
        assert "skipped src/global/x.c: f: not a pure rename" in out, out
        assert "would carry 0 events" in out


LOCAL_ENUM = "enum MapKind {\n    MAP_SPLIT = 0,\n    MAP_LEAF = 2,\n    MAP_HUB = 4\n};\n"
LOCAL_ENUM_FN = "int f(int k) {\n    switch (k) {\n    case MAP_LEAF:\n        return 1;\n    case %s:\n" \
                "        return 2;\n    }\n    return 0;\n}\n"


@pytest.mark.parametrize("new,case,reason", [
    # 4b359ee6 / e4f0bf54: a file-local enum gained constants (CamPathCommand 22/32, CamBoundaryCondition 0-3/7),
    # its old constants keeping their values; the body unchanged, or a literal respelled as an added constant
    (LOCAL_ENUM.replace("    MAP_LEAF", "    MAP_ROOT = 1,\n    MAP_LEAF").replace("= 4\n", "= 4,\n    MAP_END = 7\n"),
     "MAP_HUB", "enum MapKind superset, 2 constants added"),
    (LOCAL_ENUM.replace("    MAP_LEAF", "    MAP_ROOT = 1,\n    MAP_LEAF"), "MAP_ROOT",
     "enum MapKind superset, 1 constant added; literals respelled as enum constants (MAP_ROOT = 1)"),
    # one revalued (beside one added), or one removed
    (LOCAL_ENUM.replace("MAP_SPLIT = 0", "MAP_SPLIT = 1").replace("    MAP_HUB", "    MAP_ROOT = 3,\n    MAP_HUB"),
     "MAP_HUB", None),
    (LOCAL_ENUM.replace("    MAP_SPLIT = 0,\n", ""), "MAP_HUB", None),
])
def test_carry_file_local_enum_superset(tmp_path, monkeypatch, capsys, new, case, reason):
    base = "typedef int s32;\n"
    old_case = "1" if case == "MAP_ROOT" else case
    rev_a = _enum_repo(tmp_path, monkeypatch,
                       (base, '#include "s.h"\n' + LOCAL_ENUM + LOCAL_ENUM_FN % old_case + ENUM_G),
                       (base, '#include "s.h"\n' + new + LOCAL_ENUM_FN % case + ENUM_G))
    out = _enum_carry(rev_a, capsys)
    assert "would carry src/global/x.c: g: review, views (unrelated file-scope changes only)" in out, out
    if reason is None:
        assert "skipped src/global/x.c: f: not a pure rename" in out, out
        assert "would carry 2 events" in out
        return
    assert f"would carry src/global/x.c: f: review, views ({reason})" in out, out
    assert "would carry 4 events" in out and "skipped" not in out


GLOBAL_FN = "s32 gInit = %s;\n\nint f(int k) {\n    return k + gInit;\n}\n"


@pytest.mark.parametrize("value,carried", [(2, True), (1, False)])
def test_carry_global_initializer_literal_to_enum(tmp_path, monkeypatch, capsys, value, carried):
    # 85a8ba70: `s32 gInitialMap = 0x28;` -> `= MAP_STARTUP;`, reached by the carried function's body; a
    # constant of another value is a changed initializer
    base = "typedef int s32;\n"
    rev_a = _enum_repo(tmp_path, monkeypatch, (base, '#include "s.h"\n' + GLOBAL_FN % "2"),
                       (base + ENUM_DEF % value, '#include "s.h"\n' + GLOBAL_FN % "MAP_LEAF"))
    out = _enum_carry(rev_a, capsys)
    if carried:
        assert ("would carry src/global/x.c: f: review, views (gInit literals respelled as enum constants "
                "(MAP_LEAF = 2))" in out), out
        assert "would carry 2 events" in out and "skipped" not in out
    else:
        assert "skipped src/global/x.c: f: not a pure rename" in out, out
        assert "would carry 0 events" in out


SITE_FN = "int %s(int k) {\n    if (k == %s) {} // FAKE: steers\n    return k + 1;\n}\n"


@pytest.mark.parametrize("value,carried", [(2, True), (1, False)])
def test_carry_fake_line_literal_to_enum(tmp_path, monkeypatch, capsys, value, carried):
    # 85a8ba70: `displayMode == 2` -> `== SLOT_DISPLAY_VALUE` on FCCD0 slotQueueDrawLabel's FAKE line re-keys its
    # site; the diagnose carries to the new key and stays fresh under an entry its own unit filed naming the
    # function (the event it copies sits under the old key). A constant of another value carries nothing
    base = "typedef int s32;\n"
    rev_a = _enum_repo(tmp_path, monkeypatch, (base, '#include "s.h"\n' + SITE_FN % ("f", "2")),
                       (base + ENUM_DEF % value, '#include "s.h"\n' + SITE_FN % ("f", "MAP_LEAF")), diagnose=True)
    old_key = next(e["site"] for e in q.load_events() if e["method"] == "diagnose")
    out = _enum_carry(rev_a, capsys)
    if carried:
        assert ("would carry src/global/x.c: f: diagnose, review, views (literals respelled as enum constants "
                "(MAP_LEAF = 2))" in out), out
        assert "would carry 3 events" in out and "skipped" not in out
    else:
        assert "skipped src/global/x.c: f: not a pure rename" in out, out
        assert "would carry 0 events" in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    assert fn["sites"][0]["key"] != old_key
    monkeypatch.setattr(q, "knowledge_after", lambda name, t, unit=None: unit != "u1")  # u1's entry names f
    by_site, by_func = q.index_events(q.load_events())
    assert q.function_state(fn, by_site, by_func)["sites"][0][1]["marks"]["diagnose"] == ("✓" if carried else "—")
    # rank counts the carried attempt for the unit and agent it copies
    assert q.attempts(fn, by_site, by_func, {("u1", "a"): "anthropic/x:xhigh"})["best"] == (3 if carried else -1)


def test_carry_renamed_function_keeps_site_events(tmp_path, monkeypatch, capsys):
    # a64f1cbb: playerStateApproachVelocity -> playerStateAirAttack (0x806D4758). REV's name resolves only through
    # REV's symbol file: unresolved, REV's site keys were None and carry re-stamped the function's review onto the
    # unchanged dead-if site in place of the site's diagnose
    base, sym = "typedef int s32;\n", "%s = 0x80600000; // type:func\n"
    rev_a = _enum_repo(tmp_path, monkeypatch, (base, '#include "s.h"\n' + SITE_FN % ("f", "2")),
                       (base, '#include "s.h"\n' + SITE_FN % ("fNew", "2")), diagnose=True,
                       syms=(sym % "f", sym % "fNew"))
    key = next(e["site"] for e in q.load_events() if e["method"] == "diagnose")
    out = _enum_carry(rev_a, capsys)
    assert "would carry src/global/x.c: fNew: diagnose, review, views (identifier renames only)" in out, out
    assert "would carry 3 events" in out and "skipped" not in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    carried = {(e["method"], e["site"]) for e in q.load_events() if e.get("agent") == "carry"}
    assert carried == {("review", None), ("views", None), ("diagnose", key)}


PROTO_H = ("/* Generated by tools/protos.py gen from src/global/%s.c: do not edit. */\n"
           "#ifndef %s\n#define %s\n\nint f(int);\n" + "".join(f"int h{i}(int);\n" for i in range(12)) + "\n#endif\n")
RENAME_FNS = {"A1": "int f(int i) {\n    if (i) {} // FAKE: steers\n    return i + 1;\n}\n",
              "B2": "int g(int i) {\n    if (i) {} // FAKE: steers\n    return f(i);\n}\n"}


def test_carry_file_renames(tmp_path, monkeypatch, capsys):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include" / "proto" / "global").mkdir(parents=True)
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: {"f": 0x80600000, "g": 0x80600100}.get(name))
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src = repo / "src" / "global"
    # LF as in the repo: carry --file-renames compares REV's raw text with the working tree's
    (repo / "include/proto/global/A1.h").write_text(PROTO_H % ("A1", "PROTO_GLOBAL_A1_H", "PROTO_GLOBAL_A1_H"),
                                                    newline="\n")
    (repo / "include/types.h").write_text("typedef int s32;\n", newline="\n")
    for stem, body in RENAME_FNS.items():
        (src / f"{stem}.c").write_text('#include "types.h"\n#include "proto/global/A1.h"\n' + body, newline="\n")
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    for stem in RENAME_FNS:
        path = f"src/global/{stem}.c"
        fn = dict(q.analyze(path, "global")["functions"][0], file=path)
        site = fn["sites"][0]
        q.append_events([q.event("u1", "sweep", fn, site, "remove", "nohit"),
                         q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW),
                         q.event("u1", "a", fn, site, "diagnose", "nohit", quirks=["Q0001"])])
    _git(repo, "mv", "src/global/A1.c", "src/global/A1_alpha.c")
    _git(repo, "mv", "include/proto/global/A1.h", "include/proto/global/A1_alpha.h")
    (repo / "include/proto/global/A1_alpha.h").write_text(
        PROTO_H % ("A1_alpha", "PROTO_GLOBAL_A1_ALPHA_H", "PROTO_GLOBAL_A1_ALPHA_H"), newline="\n")
    for stem in ("A1_alpha", "B2"):
        p = src / f"{stem}.c"
        p.write_text(p.read_text().replace('"proto/global/A1.h"', '"proto/global/A1_alpha.h"'), newline="\n")
    _git(repo, "commit", "-qam", "b")
    monkeypatch.setattr(q, "_htext", {})
    new = {stem: q.analyze(f"src/global/{stem}.c", "global")["functions"][0] for stem in ("A1_alpha", "B2")}
    by_site, by_func = q.index_events(q.load_events())
    assert all(q.function_state(fn, by_site, by_func)["review"] != "✓" for fn in new.values())
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--file-renames", "--dry-run"])
    out = capsys.readouterr().out
    assert "would carry src/global/A1_alpha.c: f: diagnose, remove, review (file renamed from src/global/A1.c)" in out
    assert "would carry src/global/B2.c: g: diagnose, remove, review (proto include paths renamed)" in out
    assert "would carry 6 events" in out and "skipped" not in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--file-renames"])
    carried = [e for e in q.load_events() if e.get("agent") == "carry"]
    assert sorted((e["name"], e["method"]) for e in carried) == [
        ("f", "diagnose"), ("f", "remove"), ("f", "review"), ("g", "diagnose"), ("g", "remove"), ("g", "review")]
    for e in carried:
        fn = new["A1_alpha" if e["name"] == "f" else "B2"]
        assert (e["fp_local"], e["fp_hdr"], e["fp_hdr2"]) == (fn["fp_local"], fn["fp_hdr"], fn["fp_hdr2"])
        assert e["file"] == ("src/global/A1_alpha.c" if e["name"] == "f" else "src/global/B2.c")
    by_site, by_func = q.index_events(q.load_events())
    for fn in new.values():
        state = q.function_state(fn, by_site, by_func)
        assert state["review"] == "✓" and state["sites"][0][1]["marks"]["remove"] == "✓"
    # an uncommitted shared-header edit (not in REV..HEAD) is refused before anything is analysed
    (repo / "include/types.h").write_text("typedef short s32;\n", newline="\n")
    before = q.load_events()
    with pytest.raises(SystemExit) as ex:
        q.main(["carry", "--rev", rev_a, "--unit", "u3", "--file-renames"])
    assert "uncommitted changes under src/ or include/" in str(ex.value)
    assert q.load_events() == before and not (repo / "include/proto/global/A1.h").exists()
    _git(repo, "checkout", "--", "include/types.h")
    # a body change on top of the renames: refused, nothing written
    (src / "A1_alpha.c").write_text((src / "A1_alpha.c").read_text().replace("i + 1", "i + 2"), newline="\n")
    _git(repo, "commit", "-qam", "c")
    before = q.load_events()
    with pytest.raises(SystemExit) as ex:
        q.main(["carry", "--rev", rev_a, "--unit", "u3", "--file-renames"])
    assert "src/global/A1_alpha.c changed beyond include renames" in str(ex.value)
    assert q.load_events() == before


RESPELL_FN = "int f(char *d, char *s) {\n    if (d) {} // FAKE: steers\n    memcpy(d, s, 4);\n    return d[0];\n}\n"


@pytest.mark.parametrize("hdr_decl,reason", [
    ("typedef unsigned int size_t;\nvoid *memcpy(void *, const void *, size_t);\n", None),
    ("typedef int size_t;\nvoid *memcpy(void *, const void *, size_t);\n",  # parameter type differs
     "memcpy moved to include/memory.h, changed"),
    ("void *memcpy();\n", "memcpy moved to include/memory.h, changed"),  # K&R vs prototyped
])
def test_carry_declaration_respelled_same_type(tmp_path, monkeypatch, capsys, hdr_decl, reason):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src, hdr = repo / "src" / "global" / "x.c", repo / "include" / "memory.h"
    src.write_text("void *memcpy(void *, const void *, unsigned int);\n" + RESPELL_FN)
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    site = fn["sites"][0]
    q.append_events([q.event("u1", "sweep", fn, site, "remove", "nohit"),
                     q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW),
                     q.event("u1", "a", fn, site, "diagnose", "nohit", quirks=["Q0001"])])
    hdr.write_text(hdr_decl)
    src.write_text('#include "memory.h"\n' + RESPELL_FN)
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "b")
    monkeypatch.setattr(q, "_htext", {})
    new = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    before = q.load_events()
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    assert q.load_events() == before
    if reason is not None:
        assert f"skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed ({reason})" in out
        assert "would carry 0 events" in out
        return
    how = "memcpy declaration moved to include/memory.h, same type"
    assert f"would carry src/global/x.c: f: diagnose, remove, review, views ({how})" in out
    assert "would carry 4 events" in out and "skipped" not in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    by_site, by_func = q.index_events(q.load_events())
    fp, fevs = (new["fp_local"], new["fp_hdr"], new["fp_hdr2"]), by_func[("global", "80600000")]
    assert {m: q.mark(fevs, m, fp, "f")[0] for m in ("views", "review")} == {"views": "✓", "review": "✓"}
    assert q.mark(by_site[new["sites"][0]["key"]], "remove", fp, "f")[0] == "✓"


TYPE_FN = ("typedef struct %s {\n    char pad0[4];\n    %s a;\n} %s;\n\nextern %s *gSlots;\n\n"
           "int f(int i) {\n    %s *p = &gSlots[i];\n    if (p) {} // FAKE: steers\n"
           "    return p->a + sizeof(%s);\n}\n")


@pytest.mark.parametrize("field,reason", [("int", None), ("short", "")])  # field type changed: not identical
def test_carry_local_type_renamed(tmp_path, monkeypatch, capsys, field, reason):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    src = repo / "src" / "global" / "x.c"
    src.write_text(TYPE_FN % ("Slot", "int", "Slot", "Slot", "Slot", "Slot"))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    q.append_events([q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)])
    src.write_text(TYPE_FN % ("SlotView", field, "SlotView", "SlotView", "SlotView", "SlotView"))
    _git(repo, "commit", "-qam", "b")
    new = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    if reason is not None:
        assert "skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed" in out
        assert "would carry 0 events" in out
        return
    how = "type Slot renamed SlotView, identical"
    assert f"would carry src/global/x.c: f: review, views ({how})" in out
    assert "would carry 2 events" in out and "skipped" not in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    by_site, by_func = q.index_events(q.load_events())
    fp, fevs = (new["fp_local"], new["fp_hdr"], new["fp_hdr2"]), by_func[("global", "80600000")]
    assert {m: q.mark(fevs, m, fp, "f")[0] for m in ("views", "review")} == {"views": "✓", "review": "✓"}


LOCAL_REC = ("typedef struct T {\n    int unk0;\n    short unk4;\n    short unk6;\n"
             "    struct {\n        short unk0;\n        short unk2;\n    } arr[2];\n} T;\n")
LOCAL_FN = ('#include "g.h"\n%s%s'
            "int f(T *p) {\n    if (p) {} // FAKE: steers\n    return p->unk0 + gG.v + %s;\n}\n")


@pytest.mark.parametrize("rec,body,how", [
    # 80150.c TagBarrelActorState (23d222d5): unread fields renamed, body unchanged
    ((("unk4", "destMap"), ("unk6", "pad6"), ("unk2", "frame")), "0", "record field renames: T"),
    # ... and the body following the renames, a nested unnamed record's field too (ActorAnimLookup)
    ((("unk4", "destMap"), ("unk2", "frame")), "p->unk4 + p->arr[1].unk2", "renames; record field renames: T"),
    ((("short unk4", "int destMap"), ("short unk6;\n", "")), "0", None),  # layout changed
    ((("short unk4", "unsigned short destMap"),), "0", None),  # a field's type changed
    ((("short unk2", "unsigned short frame"),), "0", None),  # a nested field's type changed
])
def test_carry_local_record_field_rename(tmp_path, monkeypatch, capsys, rec, body, how):
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    (repo / "include" / "g.h").write_text("typedef struct G {\n    int v;\n} G;\nextern G gG;\n")
    src = repo / "src" / "global" / "x.c"
    # gActorGlobalState: a redundant extern, declared identically in an included header, removed
    src.write_text(LOCAL_FN % (LOCAL_REC, "extern G gG;\n", body))
    _git(repo, "add", "-A")
    _git(repo, "commit", "-qm", "a")
    rev_a = _git(repo, "rev-parse", "HEAD")
    fn = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    q.append_events([q.event("u1", "sweep", fn, fn["sites"][0], "remove", "nohit"),
                     q.event("u1", "a", fn, None, "views", "nohit", note="no views left"),
                     q.event("u1", "a", fn, None, "review", "nohit", note=REVIEW)])
    new_rec, new_body = LOCAL_REC, body
    for old, new in rec:
        new_rec = new_rec.replace(old, new)
        new_body = new_body.replace(old.split()[-1], new.split()[-1] if new else "")
    src.write_text(LOCAL_FN % (new_rec, "", new_body))
    _git(repo, "commit", "-qam", "b")
    capsys.readouterr()
    q.main(["carry", "--rev", rev_a, "--unit", "u2", "--dry-run"])
    out = capsys.readouterr().out
    if how is None:
        assert "skipped src/global/x.c: f: not a pure rename; body or a declaration it uses changed (layout changed: T" \
            in out
        assert "would carry 0 events" in out
        return
    how += "; gG declaration respelled, same type"
    assert f"would carry src/global/x.c: f: remove, review, views ({how})" in out
    assert "would carry 3 events" in out and "skipped" not in out
    q.main(["carry", "--rev", rev_a, "--unit", "u2"])
    new = dict(q.analyze("src/global/x.c", "global")["functions"][0], file="src/global/x.c")
    by_site, by_func = q.index_events(q.load_events())
    fp, fevs = (new["fp_local"], new["fp_hdr"], new["fp_hdr2"]), by_func[("global", "80600000")]
    assert {m: q.mark(fevs, m, fp, "f")[0] for m in ("views", "review")} == {"views": "✓", "review": "✓"}
    assert q.mark(by_site[new["sites"][0]["key"]], "remove", fp, "f")[0] == "✓"


WSITE = dict(key="global:80600000:warning:abc123", kind="warning", name="f", line=4, lines=[3], tagged=False,
             code="g = x;", warning="712 illegal combination of pointer and integer")


def test_warning_site_ladder():
    assert q.exhausted(WSITE, [], FP)[:2] == (False, "retype")
    assert q.exhausted(WSITE, [ev(WSITE, "retype", "kept", note="tried s32 *g; fdiff=1")], FP)[:2] == (True, None)
    assert q.exhausted(WSITE, [ev(WSITE, "retype", "blocked", note="needs Actor.unk0 typed")], FP)[:2] == (
        False, "retype")


def test_warning_sites_need_no_reconstruct():
    fn = dict(FN, sites=[dict(WSITE, key=WSITE["key"] + (f"#{n}" if n > 1 else "")) for n in (1, 2, 3)])
    st = q.function_state(fn, {}, {("global", "80600000"): [ev(None, "review", "nohit", note=REVIEW)]})
    assert (st["reconstruct"], st["next"]) == (None, "retype")


@pytest.mark.parametrize("line,msg", [
    (f"{WSITE['key']} retype nohit", "retype outcome is fixed, kept or blocked"),
    (f'{WSITE["key"]} retype kept note="tried s32 *g"', "retype kept needs note with fdiff=<1|3>"),
    (f"{SITE['key']} retype fixed", "retype needs a warning site key"),
    (f"{WSITE['key']} diagnose nohit quirks=Q0001", "warning sites take only retype"),
    (f"{WSITE['key']} retype blocked", "retype blocked needs a note"),
])
def test_record_rejects_bad_retype(tmp_path, monkeypatch, capsys, line, msg):
    ledger_path = tmp_path / "quality"
    monkeypatch.setattr(q, "LEDGER", str(ledger_path))
    monkeypatch.setattr(q.Resolver, "find", lambda self, key: (dict(FN, file="src/global/x.c"), WSITE))
    batch = tmp_path / "batch.txt"
    batch.write_text(line + "\n")
    with pytest.raises(SystemExit) as ex:
        q.main(["record", "--unit", "u1", "--agent", "a", "--batch", str(batch), "--dry-run"])
    assert ex.value.code == 1
    assert msg in capsys.readouterr().err
    assert not ledger_path.exists()


def test_record_accepts_retype_kept_with_fdiff(tmp_path, monkeypatch, capsys):
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q.Resolver, "find", lambda self, key: (dict(FN, file="src/global/x.c"), WSITE))
    batch = tmp_path / "batch.txt"
    batch.write_text(f'{WSITE["key"]} retype kept note="tried s32 *g; fdiff=3"\n')
    q.main(["record", "--unit", "u1", "--agent", "a", "--batch", str(batch), "--dry-run"])
    assert "would record 1 events" in capsys.readouterr().out


def test_analyze_warning_site(tmp_path, monkeypatch):
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    c = tmp_path / "x.c"
    c.write_text("typedef int s32;\ns32 *g;\nvoid f(s32 x) {\n    g = x;\n}\n")
    path = q.rel(str(c))
    warns = [dict(code=712, path=path, line=4, col=6, msg="illegal combination of pointer and integer"),
             dict(code=709, path="include/x.h", line=1, col=-1, msg="incompatible pointer type")]
    monkeypatch.setattr(q.cwarn, "collect", lambda items, rev=None: [warns])
    an = q.analyze(str(c), "global")
    fn, = an["functions"]
    s, = fn["sites"]
    assert (s["kind"], s["line"], s["warning"]) == ("warning", 4, "712 illegal combination of pointer and integer")
    assert re.fullmatch(r"global:80600000:warning:[0-9a-f]{6}", s["key"])
    assert an["warnings"] == 2


def test_analyze_warning_site_from_subdirectory_cwd(tmp_path, monkeypatch):
    """ROOT-relative paths (from git grep, the ledger) are never re-resolved against the process cwd:
    run from a subdirectory, the cfe warning (path rel()'d by cwarn) still lands on the analysed file."""
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    c = tmp_path / "x.c"
    c.write_text("typedef int s32;\ns32 *g;\nvoid f(s32 x) {\n    g = x;\n}\n")
    path = q.rel(str(c))  # ROOT-relative, as Resolver.files() gets it from git grep
    monkeypatch.setattr(q.cwarn, "collect", lambda items, rev=None: [
        [dict(code=712, path=q.cwarn.rel(p), line=4, col=6, msg="illegal combination of pointer and integer")]
        for p, _, _ in items])
    monkeypatch.chdir(os.path.join(q.ROOT, "tools", "tests"))
    assert q.rel(path) == path and q.cwarn.rel(path) == path
    assert q.cli_path("test_quality.py") == "tools/tests/test_quality.py"
    an = q.analyze(path, "global")
    fn, = an["functions"]
    s, = fn["sites"]
    assert (s["kind"], s["line"]) == ("warning", 4)


def test_record_base_compiles_rev_text_against_rev_headers(tmp_path, monkeypatch):
    """A merge renamed S.b to S.c in include/s.h: the base text no longer compiles against the current
    include/. record --base compiles it against the base's include/ (exported, cwd of the compile) and
    resolves the base's warning site; a base that cannot compile names the file, rev and cfe error."""
    repo = tmp_path.resolve() / "repo"
    (repo / "src" / "global").mkdir(parents=True)
    (repo / "include").mkdir()
    monkeypatch.chdir(repo)
    for mod in (q, q.clint, q.ledger, q.cwarn):
        monkeypatch.setattr(mod, "ROOT", str(repo))
    monkeypatch.setattr(q.cwarn, "SCRATCH", str(repo / ".scratch" / "cwarn"))
    monkeypatch.setattr(q.cwarn, "_static", {"key": ("makefile", "include")})
    monkeypatch.setattr(q.cwarn, "collect", REAL_COLLECT)
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    monkeypatch.setattr(q, "_know", {})
    monkeypatch.setattr(q, "_symtext", {})
    monkeypatch.setattr(q, "_htext", {})
    monkeypatch.setattr(q, "resolve_vram", lambda seg, name, src: 0x80600000)
    monkeypatch.setattr(q, "names_at", lambda seg, vram: ["f"])

    def run_jobs(jobs):  # IDO stand-in: `p->F` needs `int F;` in include/s.h of the compile's cwd
        out = []
        for job in jobs:
            cwd = repo / job.get("cwd", "")
            hdr = (cwd / "include" / "s.h").read_text()
            res = {"rc": 0, "out": ""}
            for n, line in enumerate((cwd / job["input"]).read_text().split("\n"), 1):
                for f in re.findall(r"p->(\w+)", line):
                    if f"int {f};" in hdr:
                        res["out"] += f"cfe: Warning 712: {job['input']}, line {n}: illegal combination\n"
                    else:
                        res = {"rc": 1, "out": f"cfe: Error: {job['input']}, line {n}: unknown field {f}\n"}
            out.append(res)
        return out

    monkeypatch.setattr(q.cwarn, "run_jobs", run_jobs)
    # a host without the symlink privilege has the container link asm/assets: a directory stands in
    monkeypatch.setattr(q.cwarn, "container_symlink", lambda target, link: os.mkdir(link))
    _git(repo, "init", "-q")
    _git(repo, "config", "user.email", "t@example.com")
    _git(repo, "config", "user.name", "t")
    hdr = "typedef struct S {\n    int a;\n    int %s;\n} S;\n"
    body = '#include "s.h"\nint f(S *p) {\n    return p->%s;\n}\n'
    revs = {}
    for name, field, used in (("broken", "b", "z"), ("base", "b", "b"), ("head", "c", "c")):
        (repo / "include" / "s.h").write_text(hdr % field)
        (repo / "src" / "global" / "x.c").write_text(body % used)
        _git(repo, "add", "-A", "include", "src")
        _git(repo, "commit", "-qm", name)
        revs[name] = _git(repo, "rev-parse", "HEAD")
    base_text = body % "b"
    with pytest.raises(q.cwarn.CompileError):  # the bug: base text, current headers
        q.analyze("src/global/x.c", "global", text=base_text)
    key = "global:80600000:warning:" + q.ledger.sha1("712\0" + q.norm(["    return p->b;"]))[:6]
    batch = tmp_path / "batch.txt"
    batch.write_text(f'{key} retype kept note="tried s32 *g; fdiff=3"\n')
    q.main(["record", "--unit", "u1", "--agent", "a", "--base", revs["base"], "--batch", str(batch)])
    e, = [e for e in q.load_events() if e.get("type") == "quality"]
    assert (e["site"], e["method"]) == (key, "retype")
    assert e["fp_hdr"] == q.fp_hdr(base_text, "src/global", {"include/s.h": hdr % "b"})

    with pytest.raises(SystemExit) as ex:
        q.main(["record", "--unit", "u1", "--agent", "a", "--base", revs["broken"], "--batch", str(batch)])
    msg = str(ex.value.code)
    assert msg.startswith(f"record: cannot compile src/global/x.c at {revs['broken']}: cfe: Error: ")
    assert msg.endswith("line 3: unknown field z")


def test_backfill_models_from_transcripts(tmp_path, monkeypatch, capsys):
    monkeypatch.setattr(q, "LEDGER", str(tmp_path / "quality"))
    sess = tmp_path / "S" / "2026-01-01T00-00-00-000Z_x"
    sess.mkdir(parents=True)
    rows = [{"type": "session", "timestamp": "2026-01-01T10:00:00.000Z"},
            {"type": "thinking_level_change", "timestamp": "2026-01-01T10:00:00.100Z", "thinkingLevel": "xhigh"},
            {"type": "message", "timestamp": "2026-01-01T10:00:01.000Z",
             "message": {"role": "assistant", "provider": "anthropic", "model": "claude-opus-5-5"}}]
    (sess / "CleanX.jsonl").write_text("".join(json.dumps(r) + "\n" for r in rows))
    q.append_events([ev(SITE, "diagnose", "nohit", unit="u", agent="CleanX", t="2026-01-01T11:00:00Z"),
                     ev(SITE, "remove", "nohit", unit="u", agent="sweep", t="2026-01-01T11:00:00Z"),
                     ev(SITE, "diagnose", "nohit", unit="u2", agent="Other", t="2026-01-01T11:00:00Z")])
    q.main(["backfill-models", str(tmp_path / "S")])
    assert "filled 1 of 2 agent units (1 without a transcript)" in capsys.readouterr().out
    assert q.load_models() == {("u", "CleanX"): "anthropic/claude-opus-5-5:xhigh"}
    q.main(["backfill-models", str(tmp_path / "S")])  # already filled: nothing appended
    assert len((tmp_path / "quality" / "models.jsonl").read_text().splitlines()) == 1


def test_attempt_strength():
    assert q.strength("anthropic/claude-opus-5-5:xhigh") == 3
    assert q.strength("google-antigravity/gemini-3.8-flash:high") == 0
    assert q.strength("anthropic/claude-opus-5-5:medium") == 1
    assert q.strength("anthropic/claude-opus-5-5") == 1
    assert q.strength(None) == 1


def test_attempts_take_strongest_model_per_unit():
    fn = dict(FN, sites=[SITE])
    by_site = {SITE["key"]: [ev(SITE, "diagnose", "nohit", unit="u1", agent="A", model="anthropic/x:low"),
                             ev(SITE, "diagnose", "nohit", unit="u2", agent="B"),
                             ev(SITE, "remove", "nohit", unit="u3", agent="sweep")]}
    at = q.attempts(fn, by_site, {}, {("u2", "B"): "anthropic/x:xhigh"})
    assert at == dict(best=3, units=2, strong=1, last="2026-01-01T00:00:00Z")
    assert q.attempts(fn, {}, {}, {}) == dict(best=-1, units=0, strong=0, last="")


def test_fake_function_is_never_done():
    review = {("global", "80600000"): [ev(None, "review", "nohit", note=REVIEW)]}
    st = q.function_state(dict(FN, sites=[SITE]), {SITE["key"]: class1_events()}, review)
    assert (st["done"], st["next"], st["fake"]) == (False, "retry", 1)
    goto = dict(SITE, key="global:80600000:goto:abc123", kind="goto", code="goto end;")
    st = q.function_state(dict(FN, sites=[goto]), {goto["key"]: [ev(goto, "goto-hand", "kept")]}, review)
    assert (st["done"], st["next"]) == (True, None)


def test_rank_rotates_least_recent_first(monkeypatch, capsys):
    fns, events = [], []
    for name, vram, t in (("f", 0x80600000, "2026-01-02T00:00:00Z"), ("g", 0x80600010, "2026-01-01T00:00:00Z")):
        v = f"{vram:08X}"
        site = dict(SITE, key=f"global:{v}:dead-if:abc123", name=name)
        fns.append(dict(FN, name=name, vram=vram, sites=[site]))
        kw = dict(vram=v, name=name)
        events += [ev(site, "remove", "nohit", **kw), ev(site, "cond", "nohit", **kw),
                   ev(site, "classify", "kept", note="class 1", **kw), ev(None, "review", "nohit", note=REVIEW, **kw),
                   ev(site, "diagnose", "nohit", quirks=["Q0001"], t=t, **kw)]
    monkeypatch.setattr(q, "analyze_many", lambda paths, uninit=False: [dict(path="src/global/x.c", functions=fns)])
    monkeypatch.setattr(q.clint, "src_files", lambda *a, **k: ["src/global/x.c"])
    monkeypatch.setattr(q, "require_resolved", lambda ans: None)
    monkeypatch.setattr(q, "load_models", lambda: {})
    monkeypatch.setattr(q, "load_events", lambda: events)
    q.cmd_rank(argparse.Namespace(seg=None, limit=None, polish=False))
    rows = [l for l in capsys.readouterr().out.splitlines() if "src/global/x.c" in l]
    assert [re.search(r"src/global/x\.c  (\w+)  ", l).group(1) for l in rows] == ["g", "f"]
    assert all("next=retry" in l for l in rows)


def test_baseline_reads_rev_c_files_only(tmp_path, monkeypatch):
    """`report --baseline REV`: REV holds `src/arcade/lso ` (a path Windows cannot create, as before
    2ddb60d1); the counts come from REV's non-libultra src/**/*.c alone, as the old `git archive src
    include | tar` path counted them (compared directly on hosts where that path works)."""
    import subprocess
    import tempfile
    monkeypatch.setattr(q.cwarn, "ROOT", str(tmp_path))

    def git(*args, data=None):
        return subprocess.run(["git", *args], cwd=tmp_path, input=data, check=True, capture_output=True).stdout

    def tree(*entries):  # (name, blob bytes or tree id)
        def row(name, v):
            if isinstance(v, bytes):
                return f"100644 blob {git('hash-object', '-w', '--stdin', data=v).decode().strip()}\t{name}\0"
            return f"040000 tree {v}\t{name}\0"
        return git("mktree", "-z", data="".join(row(n, v) for n, v in entries).encode()).decode().strip()

    git("init", "-q")
    git("config", "core.autocrlf", "false")
    fake = b"    if (g) {} // FAKE: steers\n    x = 1; // LAYOUT: joined\n"
    src = tree(("arcade", tree(("lso ", b"// FAKE: not C\n"), ("0_game.c", fake))),
               ("boot", tree(("libultra", tree(("os.c", fake))), ("b.c", b"goto end; // FAKE: x\n"))),
               ("global", tree(("g.c", fake), ("g.h", fake))))
    rev = git("-c", "user.email=t@example.com", "-c", "user.name=t", "commit-tree",
              tree(("src", src), ("include", tree(("x.h", fake)))), "-m", "a").decode().strip()
    got = q.baseline(rev)
    assert {k: got[k] for k in ("FAKE", "FAKE dead-if", "LAYOUT", "goto")} == {"FAKE": 3, "FAKE dead-if": 2,
                                                                               "LAYOUT": 2, "goto": 1}
    if os.name != "nt":  # the pre-export_rev code path
        old = q.collections.Counter()
        with tempfile.TemporaryDirectory() as tmp:
            arc = subprocess.Popen(["git", "archive", rev, "src", "include"], cwd=tmp_path, stdout=subprocess.PIPE)
            subprocess.run(["tar", "-x", "-C", tmp], stdin=arc.stdout, check=True)
            assert arc.wait() == 0
            for root, _, names in os.walk(os.path.join(tmp, "src")):
                for n in names:
                    p = os.path.join(root, n)
                    if n.endswith(".c") and not os.path.relpath(p, tmp).startswith(os.path.join("src", "boot", "libultra")):
                        old.update(q.text_metrics(open(p, encoding="utf-8", errors="replace").read()))
        assert got == old
