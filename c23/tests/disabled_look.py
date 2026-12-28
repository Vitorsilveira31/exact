"""Check the Contract disabled-look rule through the Web and Android models."""

import os
from pathlib import Path
import shlex
from subprocess import check_output, run
import sys
from tempfile import TemporaryDirectory


# Cases from contract/cli/tests/it/disabled_look.rs, plus a parameterized style.
CONTRACT = """style Tint(muted: bool):
  color=(muted ? "gray" : "blue")

fn tint(busy: bool) -> string = busy ? "red" : "blue"

component App:
  state busy = true
  state dirty = false
  state email = ""
  derive ready = typed && !busy
  derive typed = email.trim() != ""
  derive chosen = email == "a"
  view:
    column:
      button "A" disabled=(busy || !dirty) background-color=(dirty ? "red" : "blue") testId="shared"
      button "A" disabled=(!ready) color=(email == "" ? "red" : "blue") testId="derived"
      button "A" disabled=(email == "") border=(ready ? "none" : "solid") testId="reverse"
      button "A" disabled=(!ready) color=(chosen ? "red" : "blue") testId="siblings"
      button "A" disabled=busy color=(dirty ? "blue" : "red") testId="other"
      button "A" disabled=true background-color="gray" testId="literal"
      button "A" disabled=busy color=(busy ? "red" : "blue") opacity=0 testId="opacity"
      button "A" disabled=busy style=[Tint(busy)] testId="style"
      button "A" disabled=busy style=[Tint(busy)] color="red" testId="override"
      button "A" disabled=busy color=tint(dirty) testId="shadowed"
      button "A" disabled=busy color=tint(busy) testId="argument"
      button "A" disabled=busy opacity=0.5 testId="half"
      button "A" disabled=busy opacity=6e-1 testId="exponent"
      Send(email=email)
component Send(email: string):
  derive empty = email == ""
  view:
    button "B" disabled=empty color=(email == "" ? "red" : "blue") testId="component"
"""

READ_STYLES = """
#include "exact.h"
#include <stdio.h>
#include <string.h>
int main(void) {
    ex_init();
    if (!ex_ready()) return 1;
    for (int i = 0; i < ex_count(); ++i) {
        if (!*ex_id(i)) continue;
        const char *opacity = "auto";
        for (int j = 0; j < ex_style_count(i); ++j)
            if (!strcmp(ex_style_key(i,j), "opacity") || !strcmp(ex_style_key(i,j), "disabled-opacity"))
                opacity = ex_style_value(i,j);
        printf("%s %s\\n", ex_id(i), opacity);
    }
}
"""


def check(compiler, target):
    root = Path(__file__).resolve().parent.parent
    cc = shlex.split(os.environ.get("HOSTCC", "cc"))
    flags = shlex.split(os.environ.get("CFLAGS", "-std=c23 -Wall -Wextra"))
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        source = tmp / "app.contract"
        source.write_text(CONTRACT)
        (tmp / "app.h").write_bytes(check_output([compiler, *target, source]))
        reader = tmp / "check"
        run([*cc, *flags, "-I", tmp, "-I", root, root / "exact.c", "-x", "c", "-",
             "-o", reader, "-lm"], input=READ_STYLES, text=True, check=True)
        actual = dict(line.split() for line in check_output([reader], text=True).splitlines())
    assert actual == {
        "shared": "1", "derived": "1", "reverse": "1", "siblings": "auto",
        "other": "auto", "literal": "auto", "opacity": "0", "style": "1",
        "half": "0.5", "exponent": "0.6",
        "override": "auto", "component": "1", "shadowed": "auto", "argument": "1",
    }, (target, actual)


if __name__ == "__main__":
    for target in (["--web"], ["--target", "android"]):
        check(Path(sys.argv[1]).resolve(), target)
    print("disabled look: 0 failures")
