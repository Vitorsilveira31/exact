"""Replay authored properties at boot and after synchronous input."""

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

from corpus import C23, CORPUS, run


FIXTURES = CORPUS / "properties"


def check(folder, compiler, cc, app, sidecar, checks, failures=()):
    header = run([compiler, "--test-properties", sidecar, app], folder, app)
    (folder / "app.h").write_text(header, encoding="utf-8")
    exe = folder / "check"
    run([*cc, "-DEX_TEST", "-I", folder, C23 / "exact.c", C23 / "headless.c",
         "-o", exe, "-lm"], folder, app)
    report = subprocess.run([exe], cwd=folder, capture_output=True, text=True)
    expected = f"{checks} property checks\n1 tests, {len(failures)} failures\n"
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
    print("Six property sidecars: two authored tests, two counterexamples and two dependency refusals.")


if __name__ == "__main__":
    main()
