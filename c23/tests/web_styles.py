"""Compare direct state styles with web/src/expr_finite.rs and active::writable."""
from argparse import ArgumentParser
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def check(compiler, rust):
    with TemporaryDirectory() as directory:
        app = Path(directory) / "app.contract"
        (app.parent / "app.json").write_text('{"app":{"id":"dev.exact.fixture","name":"Fixture"}}')

        def compare(source, prop=None):
            app.write_text(source)
            commands = [[compiler, "--web", app]]
            if rust:
                commands.insert(0, [rust, "check", "web", app])
            for command in commands:
                run = subprocess.run(command, capture_output=True, text=True)
                output = run.stdout + run.stderr
                assert run.returncode == int(bool(prop)), (source, command, output[:500])
                if prop:
                    assert "web.static-required" in output and prop in output, output

        fixtures = Path("../engine")
        for file, prop in (
            ("core-link/tests/fixtures/choice.contract", None),
            ("core-link/tests/fixtures/line-clamp.contract", "line-clamp"),
            ("core-plan/tests/fixtures/display-toggle.contract", "display"),
            ("core-products/fixtures/live-font.contract", "font-size"),
        ):
            compare((fixtures / file).read_text(), prop)

        def style(prop, value, initial="2", change="3"):
            return f'''component App:
  state size = {initial}
  action change:
    size = {change}
  action apply:
    change()
  view:
    column:
      button "Apply" press=apply
      text "Line" {prop}={value}
'''

        compare(style("display", "size", '"flex"', '"none"'), "display")
        compare(style("display", '(size == 2 ? "flex" : "none")'))
        compare(style("line-clamp", "size"), "line-clamp")
        compare(style("line-clamp", "(size == 2 ? 1 : 2)"))
        for unit in ("rem", "vw", "pt"):
            compare(style("font-size", "`calc(${size}" + unit + " / 2)`"), "font-size")
        for value in ("`${size}vw`", "`calc(${size}px / 2)`", "`calc(${size}% + 10px)`",
                      "`min(2rem, clamp(20px, 6vw, ${size}px))`", "`calc(${size} * 0.5px)`"):
            compare(style("font-size", value))
        # A declared action without a caller does not make a slot live.
        compare(style("font-size", "`calc(${size}rem / 16)`").replace(" press=apply", ""))


if __name__ == "__main__":
    parser = ArgumentParser()
    parser.add_argument("compiler")
    parser.add_argument("--rust")
    args = parser.parse_args()
    check(args.compiler, args.rust)
