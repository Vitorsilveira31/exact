"""Compare two full-resolution iOS Simulator screens. Requires Xcode and Pillow."""
import argparse
import json
from pathlib import Path
import plistlib
import shutil
import subprocess
from tempfile import TemporaryDirectory

from pixels import compare


def run(*command):
    subprocess.run(command, check=True, timeout=180)


def capture(args, work):
    env = {"EX_EXPECT": args.expect}
    if args.press:
        env["EX_PRESS"] = args.press
    for key, bundle in (("EX_RUST", args.rust), ("EX_C23", args.c23)):
        info = plistlib.loads((bundle / "Info.plist").read_bytes())
        env[key] = info["CFBundleIdentifier"]
    if env["EX_RUST"] == env["EX_C23"]:
        raise SystemExit("Build the apps with different bundle IDs so both stay installed.")

    tests = Path(__file__).resolve().parents[3] / "apple/tool/tests"
    project = work / "Observe.xcodeproj"
    shutil.copytree(tests / "dialog_access" / project.name, project)
    shutil.copyfile(Path(__file__).with_suffix(".swift"), work / "Observe.swift")
    derived = work / "build"
    run("xcodebuild", "-project", project, "-scheme", "Observe", "-derivedDataPath", derived,
        "-destination", "generic/platform=iOS Simulator", "ARCHS=arm64", "CODE_SIGNING_ALLOWED=NO",
        "-quiet", "build-for-testing")
    plan, = (derived / "Build/Products").glob("*.xctestrun")
    settings = plistlib.loads(plan.read_bytes())
    settings["Observe"]["EnvironmentVariables"].update(env)
    plan.write_bytes(plistlib.dumps(settings))

    for bundle in (args.rust, args.c23):
        run("xcrun", "simctl", "install", args.sim, bundle)
    result = work / "screens.xcresult"
    run("xcodebuild", "-xctestrun", plan, "-destination", f"id={args.sim}",
        "-parallel-testing-enabled", "NO", "-resultBundlePath", result, "test-without-building")
    frames = work / "frames"
    run("xcrun", "xcresulttool", "export", "attachments", "--path", result, "--output-path", frames)
    report, = json.loads((frames / "manifest.json").read_text())
    for key, filename in (("EX_RUST", "rust.png"), ("EX_C23", "c23.png")):
        image, = (a for a in report["attachments"] if a["suggestedHumanReadableName"].startswith(key + "_"))
        shutil.copyfile(frames / image["exportedFileName"], args.output / filename)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rust", type=Path, help="Rust Simulator .app")
    parser.add_argument("c23", type=Path, help="C23 Simulator .app")
    parser.add_argument("output", type=Path, help="directory for both PNGs")
    parser.add_argument("--sim", required=True, help="UDID of a booted test simulator with a fixed status bar")
    parser.add_argument("--expect", required=True, help="accessible label required on both screens")
    parser.add_argument("--press", help="button testId or label to tap before checking the screen")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory() as tmp:
        capture(args, Path(tmp))
    raise SystemExit(compare(args.output))
