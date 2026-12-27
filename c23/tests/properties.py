"""Replay authored properties at boot and after test inputs and clock commits."""

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

from corpus import C23, CORPUS, run


FIXTURES = CORPUS / "properties"


def check(folder, compiler, cc, app, sidecar, checks, failures=(), tests=1):
    header = run([compiler, "--test-properties", sidecar, app], folder, app)
    (folder / "app.h").write_text(header, encoding="utf-8")
    exe = folder / "check"
    run([*cc, "-DEX_TEST", "-I", folder, C23 / "exact.c", C23 / "headless.c",
         "-o", exe, "-lm"], folder, app)
    report = subprocess.run([exe], cwd=folder, capture_output=True, text=True)
    expected = f"{checks} property checks\n{tests} tests, {len(failures)} failures\n"
    if (report.returncode != int(bool(failures)) or report.stdout != expected
            or report.stderr.splitlines() != list(failures)):
        raise SystemExit(f"Unexpected property results for {app}\n{report.stdout}{report.stderr}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiler", type=Path)
    parser.add_argument("--rust", type=Path, help="also replay the original test blocks with the Rust CLI")
    args = parser.parse_args()
    compiler = args.compiler.resolve()
    cc = shlex.split(os.environ.get("HOSTCC", "cc")) + shlex.split(os.environ.get("CFLAGS", "-std=c23"))
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        app = folder / "app.contract"
        sidecar = folder / "app.test.contract"
        for name, checks in [("holds", 11), ("stays", 3)]:
            shutil.copyfile(FIXTURES / f"{name}.contract", app)
            shutil.copyfile(FIXTURES / f"{name}.test.contract", sidecar)
            check(folder, compiler, cc, app, sidecar, checks)
            # The CLI runs the test blocks. Property evaluation belongs to semantics/difftest.
            if args.rust:
                result = run([args.rust.resolve(), "test", sidecar.name], folder, app)
                if "1 tests, 0 failed" not in result:
                    raise SystemExit(f"Unexpected Rust test result for {name}\n{result}")

        # The continuation refuses after a successful input. Only the action
        # that actually failed should be counted as a counterexample.
        bad = (FIXTURES / "never-then.contract").read_text(encoding="utf-8")
        app.write_text(bad, encoding="utf-8")
        shutil.copyfile(FIXTURES / "never-then.test.contract", sidecar)
        check(folder, compiler, cc, app, sidecar, 2, ("ran then bad refused",))
        app.write_text(bad.replace("d - 1", "d + 1"), encoding="utf-8")
        check(folder, compiler, cc, app, sidecar, 2)
        app.write_text(bad.replace("press=poke", "press=bad"), encoding="utf-8")
        sidecar.write_text('never refuses "bad"\ntest "direct":\n  tap "poke"\n', encoding="utf-8")
        check(folder, compiler, cc, app, sidecar, 1, ("ran handler bad refused",))

        # Upstream's generated walks provide these inputs. Use a fixed witness
        # for the same counterexample without counting it as an authored test.
        for name, button, title in [("false", "add", "at most one"), ("stays-false", "toggle", "once ready")]:
            shutil.copyfile(FIXTURES / f"{name}.contract", app)
            rules = (FIXTURES / f"{name}.test.contract").read_text(encoding="utf-8")
            sidecar.write_text(rules + f'test "two taps":\n  tap "{button}"\n  tap "{button}"\n', encoding="utf-8")
            check(folder, compiler, cc, app, sidecar, 3, [f"property line 2 failed at step line 5: {title}"])

        # A wrong delta fails only on the named action. The derive must
        # already hold at boot, even if the first press would repair it.
        source = (FIXTURES / "holds.contract").read_text(encoding="utf-8")
        rules = (FIXTURES / "holds.test.contract").read_text(encoding="utf-8")
        app.write_text(source.replace("n * 2", 'n == 1 ? 2.5 : n * 2'), encoding="utf-8")
        sidecar.write_text(rules.replace("old + 1", "old + 2"), encoding="utf-8")
        check(folder, compiler, cc, app, sidecar, 11, [
            "property line 2 failed at boot: the state derive is even here",
            "property line 5 failed at step line 9: add advances",
            "property line 5 failed at step line 10: add advances",
        ])
        invalid = [
            ('after "add" "x":\n  expect state n stays 1', "stays requires always"),
            ('always "x":\n  expect state n == old', "old requires a numeric after property"),
            ('always "x":\n  expect state n >= n', "expected a numeric literal"),
        ]
        for rule, diagnostic in invalid:
            sidecar.write_text(rule + '\ntest "input":\n  tap "add"\n', encoding="utf-8")
            report = subprocess.run([compiler, "--test-properties", sidecar, app], capture_output=True, text=True)
            if not report.returncode or diagnostic not in report.stderr:
                raise SystemExit(f"Missing property refusal for {rule}\n{report.stderr}")
        for name, chain in [
            ("cone-clock", "`time` -> fn `readClock` -> `performanceNow(…)`"),
            ("cone-resource", "`outer` -> `inner` -> resource `data`"),
        ]:
            fixture = FIXTURES / f"{name}.contract"
            rules = FIXTURES / f"{name}.test.contract"
            report = subprocess.run([compiler, "--test-properties", rules, fixture], capture_output=True, text=True)
            if not report.returncode or chain not in report.stderr:
                raise SystemExit(f"Missing dependency path for {name}\n{report.stderr}")

        # Narrow the check to the observed derive even with a clock and a resource in the view.
        app.write_text("""type Record = {
  value: number,
}
fn tick(x: number) -> number = performanceNow() + x
fn sample() -> number = tick(1)
component App:
  state n = 2
  resource item = fetchItem() as shape Record
  derive clock = tick(n)
  derive sampleTime = sample()
  derive safe = n * 2
  view:
    text `${item.value} ${clock} ${sampleTime}`
""", encoding="utf-8")
        sidecar.write_text('always "stable":\n  expect state safe whole\ntest "read":\n  expect state safe == 4\n')
        check(folder, compiler, cc, app, sidecar, 1)
        sidecar.write_text('always "unstable":\n  expect state sampleTime whole\n')
        report = subprocess.run([compiler, "--test-properties", sidecar, app], capture_output=True, text=True)
        if not report.returncode or "fn `sample` -> fn `tick` -> `performanceNow(…)`" not in report.stderr:
            raise SystemExit(f"Missing dependency through a reused function\n{report.stderr}")
        # Like settle.rs, a wait lands data but cannot advance a timer.
        # The second script stops at its unmet wait before the reload.
        original = FIXTURES / "clock-until.contract"
        script = FIXTURES / "clock-until.test.contract"
        check(folder, compiler, cc, original, script, 5, ["unmet wait at line 12"], tests=3)

        # A bad value written by the continuation is visible before any
        # further input. The invariant reports the tap that delivered it.
        sidecar.write_text("""always "screen":
  expect state screen in "lock" "other"
test "check continuation":
  tap "start"
  expect state screen == "home"
""", encoding="utf-8")
        check(folder, compiler, cc, original, sidecar, 3, ["property line 2 failed at step line 4: screen"])

        # Reach the suffix separately and verify both sides of the reload.
        sidecar.write_text("""always "screen":
  expect state screen in "lock" "home"
test "timer and reload":
  clock +100
  expect state ticks == 1
  expect state screen == "home"
  reload
  expect state ticks == 0
  expect state screen == "lock"
  clock +100
  expect state ticks == 1
""", encoding="utf-8")
        check(folder, compiler, cc, original, sidecar, 4)

        # A second timer repairs the state before the end of one step.
        app.write_text("""component App:
  state n = 0
  action inc:
    n = n + 1
  task twice mount:
    every(10, inc)
  view:
    text "timer"
""", encoding="utf-8")
        sidecar.write_text("""always "values":
  expect state n in 0 2
test "both commits":
  clock +20
  expect state n == 2
""", encoding="utf-8")
        check(folder, compiler, cc, app, sidecar, 3, ["property line 2 failed at step line 4: values"])
    print("Eight property sidecars: four passing scripts, one unmet wait, three counterexamples and two dependency refusals.")


if __name__ == "__main__":
    main()
