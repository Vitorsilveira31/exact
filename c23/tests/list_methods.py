"""Run the scalar list operations lowered by contract/syntax/src/parser/vnext.rs."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory

program = '''component App:
  state recent: string[5] = ["a", "b", "a"]
  state ids: number[5] = [3, 2, 3]
  state empty: string[2] = []
  derive names = recent.join(",")
  derive numbers = ids.join(",")
  derive query = "b"
  derive found = recent.find(name => name == query) ?? "missing"
  derive first = ids.find(value => value > 2) ?? -1
  action choose:
    recent = recent.toggle("a", 3)
    ids = ids.toggle(3, 3)
  action add:
    recent = recent.append("z").prepend("x", 3)
    ids = ids.append(4).prepend(5, 3)
  view:
    column:
      text `${names}|${numbers}` testId="rows"
      text `${found} ${first}` testId="first"
      text `${recent.some(v => v == "a")} ${ids.every(v => v > 1)}` testId="flags"
      text `${empty.some(v => true)} ${empty.every(v => false)}` testId="empty"
      text `${recent.find(v => v == "b").isSome()} ${ids.find(n => n == 1).isNone()}` testId="options"
      text (["a","b","c","d","e","f","g","h","i","j","k","l","m","n","o","p"].prepend("z",16).join("")) testId="full"
      text ([true, false, true].toggle(true).append(true).join(",")) testId="bits"
      button "Choose" press=choose testId="choose"
      button "Add" press=add testId="add"
'''
cases = '''test "remove duplicates and add to front":
  expect text "rows" == "a,b,a|3,2,3"
  expect text "first" == "b 3"
  expect text "flags" == "true true"
  expect text "empty" == "false true"
  expect text "options" == "true true"
  expect text "full" == "zabcdefghijklmno"
  expect text "bits" == "false,true"
  tap "choose"
  expect text "rows" == "b|2"
  expect text "first" == "b -1"
  expect text "flags" == "false true"
  tap "choose"
  expect text "rows" == "a,b|3,2"
  tap "add"
  expect text "rows" == "x,a,b|5,3,2"
  tap "choose"
  tap "add"
  expect text "rows" == "x,x,b|5,5,2"

test "bounded insertion":
  tap "add"
  expect text "rows" == "x,a,b|5,3,2"
  tap "add"
  expect text "rows" == "x,x,a|5,5,3"
  expect text "first" == "missing 5"
  expect text "options" == "false true"
  tap "choose"
  tap "choose"
  expect text "rows" == "a,x,x|3,5,5"
'''


def main(compiler):
    root = Path(__file__).resolve().parent.parent
    cc = shlex.split(os.environ.get("HOSTCC", "cc"))
    flags = shlex.split(os.environ.get("CFLAGS", "-std=c23 -Wall -Wextra"))
    with TemporaryDirectory() as tmp:
        work = Path(tmp)
        app = work / "app.contract"
        rust = os.environ.get("RUST_EXACT")
        if rust:
            app.write_text(program)
            (work / "app.test.contract").write_text(cases)
            report = subprocess.check_output([rust, "test", "app.test.contract"], cwd=work, text=True)
            assert "2 tests, 0 failed" in report.splitlines(), report
        app.write_text(program + "\n" + cases)
        (work / "app.h").write_bytes(subprocess.check_output([compiler, app]))
        subprocess.run([*cc, *flags, "-DEX_TEST", "-I", tmp, root / "exact.c", root / "headless.c",
                        "-o", work / "check", "-lm"], check=True)
        assert subprocess.check_output([work / "check"], text=True).strip() == "2 tests, 0 failures"
        for value in ("prepend(1, 0)", "prepend(1, 1.5)", "toggle(1, -1)", "toggle(1, 2 + 1)",
                      "append(1, 3)", "some(v => v)", "every(v => v)", 'toggle("bad")',
                      "find(v => true).isNone(1)", "toggle(1, 3000000000.5)"):
            app.write_text(f'component App:\n  derive bad = [1, 2].{value}\n  view:\n    text "Bad"\n')
            result = subprocess.run([compiler, app], capture_output=True, text=True)
            assert result.returncode == 1 and "app.contract:2:" in result.stderr, (value, result)
    print("Scalar lists, predicates and invalid method arguments passed")


if __name__ == "__main__":
    main(sys.argv[1])
