import subprocess
import sys
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from tools import names_window  # noqa: E402


def result(rc=0, out="", err=""):
    return subprocess.CompletedProcess([], rc, out, err)


def test_carry_runs_once_over_every_file_and_prints_its_result(capsys):
    cmds = []

    def runner(cmd):
        cmds.append(cmd)
        return result(out="carry: skipped x\ncarried 3 events\n",
                      err="carry: chunk 1/1: 3 events: src/a.c src/b.c\n")

    assert names_window.carry_files(["src/a.c", "src/b.c"], "abc123", "U1", runner) is None
    assert cmds == [["uv", "run", "tools/quality.py", "carry", "--rev", "abc123^", "--unit", "U1", "src/a.c", "src/b.c"]]
    assert capsys.readouterr().out == "carry: carried 3 events\n"
    assert names_window.carry_files([], "abc123", "U1", runner) is None and len(cmds) == 1  # nothing to carry


def test_carry_failure_names_the_files_of_no_finished_chunk(capsys):
    files = ["src/a.c", "src/b.c", "src/c.c", "src/d.c"]
    # chunk 1 (a, b) was appended; b failed to compile; the run was killed before chunk 2 (c, d) finished
    err = "carry: chunk 1/2: 4 events: src/a.c\ncarry: not carried src/b.c: cannot compile src/b.c\n"
    cmd, r, left = names_window.carry_files(files, "g", "U", lambda cmd: result(rc=-9, out="", err=err))
    assert r.returncode == -9 and cmd[-4:] == files
    assert left == ["src/b.c", "src/c.c", "src/d.c"]
    assert capsys.readouterr().out == "carry: nothing\n"


def test_carry_failure_report(capsys):
    cmd = ["uv", "run", "tools/quality.py", "carry", "--rev", "g^", "--unit", "U", "src/b.c"]
    err = "".join(f"line {i}\n" for i in range(30))
    with pytest.raises(SystemExit) as ex:
        names_window.carry_failed(cmd, result(rc=3, err=err), ["src/b.c", "src/c.c"], "g", "U", header_carve=True)
    assert ex.value.code == 1
    out, e = capsys.readouterr()
    assert out == "NAMES_WINDOW_FAIL: carry (not yet carried: src/b.c src/c.c)\n"
    assert "carry failed: uv run tools/quality.py carry --rev 'g^' --unit U src/b.c\n" in e
    assert "exit code: 3\n" in e
    assert "line 29\n" in e and "line 10\n" in e and "line 9\n" not in e  # the last 20 lines
    assert "not yet carried (2): src/b.c src/c.c\n" in e
    assert "retry: uv run tools/quality.py carry --rev 'g^' --unit U src/b.c src/c.c\n" in e
    assert "not yet run: carry --header-carve\n" in e


def test_header_carve_failure_has_nothing_left(capsys):
    cmd = ["uv", "run", "tools/quality.py", "carry", "--rev", "g^", "--unit", "U", "--header-carve"]
    with pytest.raises(SystemExit):
        names_window.carry_failed(cmd, result(rc=1, err="bad\n"), [], "g", "U")
    out, e = capsys.readouterr()
    assert out == "NAMES_WINDOW_FAIL: carry --header-carve\n"
    assert "not yet carried" not in e and "not yet run" not in e and "exit code: 1\n" in e


def _inproc_rename(root):
    """A `run` stand-in executing `uv run tools/rename.py ...` in-process against ROOT."""
    import contextlib
    import io
    from tools import rename

    def runner(cmd):
        assert cmd[:3] == ["uv", "run", "tools/rename.py"]
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = rename.main(["--root", str(root), *cmd[3:]])
        return result(rc, buf.getvalue())
    return runner


def test_value_batches_same_file_enum_and_numeric(tmp_path):
    """An enum inserted into a .c moves the lines below it: the numeric tag still lands on the line its dry
    run named, and the enum applies as dry-run (both batches against the text their dry runs saw)."""
    from tools import rename
    root = rename.ROOT
    (tmp_path / "include").mkdir()
    (tmp_path / "include/common.h").write_text("typedef int s32;\ntypedef unsigned char u8;\n")
    src = tmp_path / "src/global/one.c"
    src.parent.mkdir(parents=True)
    src.write_text('#include "common.h"\ntypedef struct N {\n    u8 kind;\n} N;\n'
                   "s32 f(N *n, s32 i) {\n    switch (n->kind) {\n    case 1:\n        return 1;\n    }\n"
                   "    switch (i) {\n    case 3:\n        return 2;\n    }\n    return 0;\n}\n")
    (tmp_path / "e.txt").write_text("src/global/one.c NodeKind field:N.kind src/global/one.c NODE_ZERO=0,NODE_ONE=1\n")
    (tmp_path / "n.txt").write_text("src/global/one.c:10 loop index\n")
    values = {"enums": str(tmp_path / "e.txt"), "numeric": str(tmp_path / "n.txt")}
    runner = _inproc_rename(tmp_path)
    try:
        dry = names_window.run_value_batches(values, None, runner)
        assert dry["numeric"][1] == [] and dry["enums"][1] == []
        names_window.run_value_batches(values, dry, runner)
    finally:
        rename.set_root(root)
    text = src.read_text()
    assert text.startswith('#include "common.h"\nenum NodeKind {\n    NODE_ZERO = 0,\n    NODE_ONE = 1\n};\n\ntypedef')
    assert "    switch (i) { // NUMERIC: loop index\n" in text and "    case NODE_ONE:\n" in text


def test_value_batch_apply_differing_from_dry_run_fails(capsys):
    outs = iter([result(0, "src/a.c:3:16 → // NUMERIC: x\nnumeric: 1 applied (dry run), 0 refused\n"),
                 result(2, "REFUSE src/a.c:3 x: no `switch (` on the line\nnumeric: 0 applied, 1 refused\n")])
    values = {"numeric": "n.txt", "enums": None}
    dry = names_window.run_value_batches(values, None, lambda cmd: next(outs))
    with pytest.raises(SystemExit):
        names_window.run_value_batches(values, dry, lambda cmd: next(outs))
    assert "NAMES_WINDOW_FAIL: numeric: apply differs from its dry run" in capsys.readouterr().out


@pytest.mark.parametrize("dry", [True, False])
def test_value_batch_without_its_summary_line_fails_loudly(capsys, dry):
    """A run that died mid-batch (a crash exits non-zero, but a truncated run can also exit 0 or 2) prints no
    `enums:`/`numeric:` summary: the window must stop, not treat the partial output as its effects."""
    values = {"numeric": None, "enums": "e.txt"}
    partial = result(2, "REFUSE src/a.c x: no literal uses\nUNMAPPED src/a.c:3:4 7\n")
    good = {"enums": ([], [])}
    with pytest.raises(SystemExit):
        names_window.run_value_batches(values, good if dry else None, lambda cmd: partial)
    out = capsys.readouterr().out
    assert "NAMES_WINDOW_FAIL: enums" in out and "no `enums:` summary line" in out


def test_value_batch_with_its_summary_line_is_accepted():
    ok = result(0, "src/a.c:3:16 \u2192 // NUMERIC: x\nnumeric: 1 applied (dry run), 0 refused\n")
    effects = names_window.run_value_batches({"numeric": "n.txt", "enums": None}, None, lambda cmd: ok)
    assert effects["numeric"][1] == []
