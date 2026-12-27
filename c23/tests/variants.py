"""Exercise tagged and string enums with the same compiler as the examples."""

import os
from pathlib import Path
import re
import shlex
from subprocess import check_output, run
import sys
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parent.parent
FIXTURE = ROOT / "tests/variants.contract"


def render(app, *keys):
    args = [arg for key in keys for arg in ("tap", key)]
    tree = check_output([app, *args], text=True)
    return dict(re.findall(r"^ *text \[([^\]]+)\] (.*)$", tree, re.MULTILINE))


def check_views(app):
    assert render(app) == {
        "status": "failed 404", "mode": "read", "previous": "-",
        "sort": "asc sorted low", "fallback": "else",
    }
    assert render(app, "next") == {
        "status": "write", "mode": "write", "previous": "other",
        "sort": "desc sorted high", "same": "same", "message": "Missing write",
    }
    assert render(app, "next", "last") == {
        "status": "done", "mode": "pause", "previous": "Missing",
        "sort": "none unsorted low", "fallback": "else",
    }
    assert render(app, "next", "last", "last") == {
        "status": "idle", "mode": "pause", "previous": "other",
        "sort": "none unsorted low", "idle": "nothing",
    }


def check_rejections(compiler, invalid):
    source = FIXTURE.read_text()
    for before, after, error in [
        ("enum Load =", "enum Mode =", "duplicate type"),
        ("Read | Write", "Read | Read", "duplicate variant"),
        ("explanation:", "code:", "duplicate variant field"),
        ("Pause\n", "pause\n", "uppercase"),
        ("Mode.Read\n", "Mode.Absent\n", "unknown variant"),
        ("Mode.Read\n", "Load.Done\n", "type mismatch"),
        ("404,", '"404",', "type mismatch"),
        ('404, "Missing"', "404", "expected ','"),
        ("case Load.Failed", "case Mode.Failed", "expected a 'Load' pattern"),
        ("case Idle =>", "case Done =>", "duplicate match pattern"),
        ("Ready(_, selected, _)", "Ready(x, x, _)", "duplicate binding"),
        ("Ready(_, selected, _)", "Ready(_, selected)", "expected ','"),
        ('case Done => "done",', "", "incomplete match"),
        ("case Write =>", "case _ =>", "unreachable arm"),
        ('*"asc"', '*"asc" | *"up"', "duplicate default"),
        ('"asc" | "desc" =>', '"asc" | "asc" =>', "duplicate match pattern"),
        ('"asc" | "desc" =>', '"asc" | "up" =>', "unknown string enum member"),
        ('"asc" | "desc" =>', '"asc" =>', "incomplete string enum match"),
        ('sort: Sort = "asc"', 'sort: Sort = "up"', "type mismatch"),
        ('level = "high"', 'level = "bad"', "type mismatch"),
    ]:
        assert before in source
        invalid.write_text(source.replace(before, after, 1))
        result = run([compiler, invalid], capture_output=True, text=True)
        assert result.returncode == 1 and error in result.stderr, (after, result.stderr)


def main(compiler):
    cc = shlex.split(os.environ.get("HOSTCC", "cc"))
    flags = shlex.split(os.environ.get("CFLAGS", "-std=c23 -Wall -Wextra"))
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        (tmp / "app.h").write_bytes(check_output([compiler, FIXTURE]))
        app = tmp / "app"
        run([*cc, *flags, "-I", tmp, ROOT / "exact.c", ROOT / "headless.c",
             "-o", app, "-lm"], check=True)
        check_views(app)
        check_rejections(compiler, tmp / "invalid.contract")
    print("variants: 0 failures")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
