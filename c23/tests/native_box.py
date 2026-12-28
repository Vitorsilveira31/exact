"""Exercise the upstream logical spacing cases on the Linux and Android models."""
import argparse
import os
from pathlib import Path
import re
import shlex
import subprocess
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
suite = (root.parent / "contract/cli/tests/it/llp1261.rs").read_text().split(
    "fn llp1261_logical_shorthands()", 1)[1]
original = suite.split('let ok_src = r#"', 1)[1].split('"#;', 1)[0]
engine = (root.parent / "engine/core-engine/tests/layout_env_1245/inline_sides.rs").read_text()
inline = engine.split('r#"', 1)[1].split('"#,', 1)[0]
live = original.replace("state pad = 12", "state wide = false").replace(
    "padding-inline=pad", "padding-inline=(wide ? 16 : 12)").replace(
    "  view:", "  action grow:\n    wide = true\n  view:") + """\
      column testId="row" direction="rtl" padding-inline="calc(2px + 2px) 16px" margin-inline-start=4 margin-inline-end=8:
        button "Grow" press=grow
"""
from_class = """style Pair:
  padding-inline="1px 2px"
style Edge:
  padding-inline-end=2
component App:
  view:
    column:
      column testId="a" class=Pair padding-inline-start=8 margin-inline="8 16"
      column testId="b" class=Edge padding-inline="8px 12px"
"""
scroll = (root.parent / "apps/duo-lab/scroll-policies.contract").read_text()
card = next(line for line in scroll.splitlines() if 'testId="sa-scroll-card"' in line)
spacing = re.search(r'padding-inline="[^"]+"', card)[0]
fallback = f"""component App:
  state flipped = false
  action swap:
    flipped = !flipped
  view:
    column {spacing} direction=(flipped ? "rtl" : "ltr"):
      column testId="side" padding-inline-start="0.25rem" margin-inline-end=-2
      button "Swap" press=swap
"""
cases = {"original": original, "inline": inline, "live": live, "class": from_class, "fallback": fallback}


def extract(work, name):
    work.mkdir(parents=True, exist_ok=True)
    app = work / "app.contract"
    app.write_text(cases[name])
    return app


def invalid():
    yield suite.split('let class_conflict = r#"', 1)[1].split('"#;', 1)[0]
    for side in ("start", "end"):
        for physical in ("left", "right", "inset"):
            yield inline.replace('inset-inline-start="10%"', f'inset-inline-{side}=8 {physical}=0')
    for family in ("padding", "margin"):
        for axis in ("inline", "inline-start", "inline-end", "block"):
            logical = f"{family}-{axis}=8"
            sides = ("top", "bottom") if axis == "block" else ("left", "right")
            for key in (family, *(f"{family}-{side}" for side in sides)):
                for pair in (f"{key}=0 {logical}", f"{logical} {key}=4"):
                    yield f"component App:\n  view:\n    column {pair}\n"
        for attr in ('block="8px 16px"', 'inline="2px 4px 8px"'):
            yield f"component App:\n  view:\n    column {family}-{attr}\n"


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("compiler", type=Path, nargs="?")
parser.add_argument("--extract", type=Path)
parser.add_argument("--case", choices=cases, default="inline")
parser.add_argument("--rust", type=Path, help="upstream contract binary")
args = parser.parse_args()
if bool(args.compiler) == bool(args.extract):
    parser.error("specify a compiler or --extract DIRECTORY")
if args.extract:
    extract(args.extract, args.case)
    raise SystemExit

cc = shlex.split(os.getenv("HOSTCC", "cc")) + shlex.split(os.getenv("CFLAGS", "-std=c23"))
with TemporaryDirectory() as tmp:
    work = Path(tmp)
    for host in ("linux", "android"):
        app = work / "app.contract"
        if args.rust:
            rust = [args.rust, "build", app, "--target", host, "-o", work / "app.plan", "--json"]
        for name in cases:
            extract(work, name)
            if args.rust:
                subprocess.run(rust, check=True, stdout=subprocess.DEVNULL)
            header = subprocess.check_output([args.compiler, "--target", host, app])
            (work / "app.h").write_bytes(header)
            subprocess.run([*cc, "-I.", f"-I{work}", "exact.c", "tests/native-box.c",
                            "-o", work / "check", "-lm"], check=True)
            subprocess.run([work / "check", name], check=True)
        for n, source in enumerate(invalid(), 1):
            app.write_text(source)
            if args.rust:
                reference = subprocess.run(rust, capture_output=True)
                if reference.returncode != 1 or b"lower-" not in reference.stdout + reference.stderr:
                    raise SystemExit(f"Unexpected Rust result on {host} for {source}")
            result = subprocess.run([args.compiler, "--target", host, app], capture_output=True)
            if result.returncode != 1 or b"lower-" not in result.stderr:
                raise SystemExit(f"{host} accepted or misdiagnosed {source}\n{result.stderr!r}")
        print(f"{host} logical spacing passed in {len(cases)} cases with {n} rejections")
