"""Check range sizes and callback loads against contract/cli/tests/it/shared_derives.rs."""

import os
from pathlib import Path
import shlex
from subprocess import check_output, run
import sys
from tempfile import TemporaryDirectory


def main(compiler):
    root = Path(__file__).resolve().parent.parent
    cc = shlex.split(os.environ.get("HOSTCC", "cc"))
    flags = shlex.split(os.environ.get("CFLAGS", "-std=c23 -Wall -Wextra"))
    original = root.parent / "contract/corpus/derive-form/call-limit.contract"
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        source = tmp / "app.contract"
        program = tmp / "check"

        def check(contract, expected):
            source.write_text(contract)
            (tmp / "app.h").write_bytes(check_output([compiler, "--web", source]))
            run([*cc, *flags, "-I", tmp, root / "exact.c", root / "headless.c",
                 "-o", program, "-lm"], check=True)
            result = run([program], text=True, capture_output=True)
            if expected is None:
                assert result.returncode == 1 and not result.stdout, result
                assert "CallLimit" in result.stderr, result
            else:
                assert result.returncode == 0, result
                texts = [line.strip() for line in result.stdout.splitlines() if line.lstrip().startswith("text [")]
                labels = expected if isinstance(expected, dict) else {"last": expected}
                assert texts == [f"text [{key}] {value}" for key, value in labels.items()], result

        # Equal whole-number spellings must produce the same complete view.
        rows = """component App:
  view:
    column:
      for i in range(SIZE) key=i:
        text `${i}` testId=`row-${i}`
      text "end" testId="last"
"""
        for size in ("0", "0.0", "48", "48.0", "48e0"):
            expected = {f"row-{i}": i for i in range(int(float(size)))}
            check(rows.replace("SIZE", size), {**expected, "last": "end"})
        for size in ("-1", "48.5"):
            source.write_text(rows.replace("SIZE", size))
            bad = run([compiler, "--web", source], capture_output=True, text=True)
            assert bad.returncode == 1 and "whole number" in bad.stderr, bad

        # Oversized ordinary views use a template even when a caption contains "=".
        source.write_text(rows.replace("SIZE", "8192").replace("`${i}`", "`row=${i}`"))
        assert b"#define EX_PROJECTED_" in check_output([compiler, "--web", source])

        # The projected host handles press, but no pointer or menu listeners.
        pointer = root.parent / "web/tests/fixtures/pointer-rows.contract"
        source.write_text(pointer.read_text().replace("for item, i in", "for i in"))
        header = check_output([compiler, "--web", source])
        assert b"#define EX_PROJECTED_" not in header

        # Loading the mapped derive costs one call. Only callbacks which
        # read the captured derive spend further calls.
        contract = original.read_text()
        check(contract, None)
        check(contract.replace("65536", "65535"), 65535)
        check(contract.replace("1 + next", "x + 1"), 65536)
        check(contract.replace("1 + next", "x < 65535 ? next : 0"), 65536)
        check(contract.replace("1 + next", "next + next").replace("65536", "32768"), None)
        # engine/core-plan/src/state/shared_tests.rs. Two reads in one
        # display binding consume the same evaluation budget.
        twice = contract.replace("values.length", "values.length + values.length")
        check(twice.replace("65536", "32768"), None)
        check(twice.replace("65536", "32767"), 65534)
        separate = contract.replace("65536", "65535").replace(
            "    text", '    column:\n      text `${values.length}` testId="first"\n      text')
        check(separate, {"first": 65535, "last": 65535})
        filtered = contract.replace("xs.map(x => 1 + next)", "xs.filter(x => x < 3)")
        check(filtered.replace("values.length", 'values.join(",")'), "0,1,2")
        check(contract.replace("65536", "3").replace("values.length", 'values.join(",")'), "3,3,3")
        check("""component App:
  state n = 1
  state xs = range(40000)
  view:
    Child(xs=xs, lo=n + 1, hi=n + 2)
component Child(xs: number[], lo: number, hi: number):
  derive count = xs.filter(x => x >= lo && x <= hi).length
  view:
    text `${count + lo + hi}` testId="last"
""", 7)
        check("""component App:
  state n = 40000
  view:
    Child(values=range(n))
component Child(values: number[]):
  derive count = values.length
  derive after = values.length + 1
  view:
    text `${count + values.length}/${count + count}/${count + after}` testId="last"
""", "80000/80000/80001")
    print("Large range props and callback load limits passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
