"""Test an AppKit bundle and compare its visible content to Rust. Requires Pillow."""
import argparse
import json
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
from tempfile import TemporaryDirectory
import time

from PIL import Image
from pixels import compare


def executable(bundle):
    contents = bundle / "Contents"
    info = plistlib.loads((contents / "Info.plist").read_bytes())
    return contents / "MacOS" / info["CFBundleExecutable"]


def capture(process, work, name, report):
    # The app reports points, while screencapture returns backing pixels and a title bar.
    # Wait for the opening animation to end and two identical content frames.
    deadline = time.monotonic() + 30
    previous = None
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise SystemExit(f"{name} exited before capture, status {process.returncode}")
        time.sleep(0.075)
        if not report.exists():
            continue
        info = (json.loads(report.read_bytes()) if name == "rust"
                else plistlib.loads(report.read_bytes()))
        row = subprocess.check_output([work / "window", str(process.pid)], text=True).split()
        if not row:
            continue
        window, width, height = map(int, row)
        if width != info["window_width"] or height < info["window_height"]:
            continue
        frame = work / f"{name}-window.png"
        try:
            subprocess.run(["screencapture", "-o", "-x", "-l", str(window), frame],
                           check=True, timeout=min(10, max(0, deadline - time.monotonic())))
        except subprocess.TimeoutExpired:
            previous = None
            continue
        with Image.open(frame) as image:
            scale = image.width / width
            if scale not in (1, 2) or image.height != scale * height:
                continue
            top = image.height - round(info["window_height"] * scale)
            page = image.crop((0, top, image.width, image.height)).convert("RGBA")
        if previous is not None and page == previous:
            page.save(work / f"{name}.png")
            return info
        previous = page
    raise SystemExit(f"No stable {name} window. Check the app and screen recording access.")


def observe(work, name, report, command, env=None):
    with subprocess.Popen(command, env=env) as process:
        try:
            if env and "EX_TEST_OPENING" in env:
                capture(process, work, "opening", Path(env["EX_TEST_OPENING"]))
                Path(env["EX_TEST_READY"]).touch()
            return capture(process, work, name, report)
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(3)
                except subprocess.TimeoutExpired:
                    process.kill()


def check_appearance(args, host, info):
    if args.appearance and info["is_dark"] != (args.appearance == "dark"):
        raise SystemExit(f"{host} did not use the {args.appearance} appearance")
    if args.size and args.size != [info["window_width"], info["window_height"]]:
        raise SystemExit(f"{host} did not reach the requested window size {args.size}")


def capture_rust(args, work):
    report = work / "rust.json"
    rust = [executable(args.rust), "--exact-probe", report]
    if args.appearance:
        rust.extend(["--exact-appearance", args.appearance])
    if args.expect:
        # The Rust probe drains image completions only when saving a snapshot.
        # Compare the actual window as usual and discard this auxiliary image.
        rust.extend(["--exact-snapshot-png", work / "probe.png"])
    if args.press:
        rust.extend(["--exact-script", "press:" + args.press + (";back" if args.back else "")])
    if args.drag:
        target, dx, dy = args.drag
        rust.extend(["--exact-script", f"drag:{target}:{dx},{dy}"])
    if args.size:
        width, height = args.size
        rust.extend(["--exact-script", f"resize:{width}:{height}"])
    info = observe(work, "rust", report, rust)
    check_appearance(args, "Rust", info)
    if info.get("script", {}).get("missed"):
        raise SystemExit(f"Rust missed the action: {info['script']['missed']}")
    if args.expect and args.expect not in info["texts"]:
        raise SystemExit(f"Rust did not present {args.expect!r}")


def capture_c23(args, work):
    # Add the observer to a copy, preserving the bundle's metadata and resources.
    objects = args.c23.parent
    bundle = shutil.copytree(args.c23, work / args.c23.name)
    binary = executable(bundle)
    media = []
    if b"#define EX_VIEWER " in (objects / "app.h").read_bytes():
        for framework in ("ImageIO", "AVFoundation", "VideoToolbox", "CoreMedia", "CoreVideo"):
            media.extend(["-framework", framework])
    subprocess.run(["xcrun", "clang", "-mmacosx-version-min=14.0", "-fobjc-arc",
                    objects / "apple.o", objects / "core.o", Path(__file__).with_suffix(".m"),
                    "-framework", "AppKit", "-framework", "QuartzCore", "-framework", "Foundation",
                    *media, "-Wl,-dead_strip", "-o", binary], check=True)
    subprocess.run(["codesign", "--force", "--sign", "-", bundle], check=True)
    report = work / "c23.plist"
    env = dict(os.environ, EX_TEST_REPORT=str(report))
    for key, value in (("EX_TEST_PRESS", args.press), ("EX_TEST_BACK", "1" if args.back else None),
                       ("EX_TEST_DRAG", args.drag[0] if args.drag else None),
                       ("EX_TEST_OPENING", str(work / "opening.plist") if args.drag else None),
                       ("EX_TEST_READY", str(work / "ready") if args.drag else None),
                       ("EX_TEST_DX", args.drag[1] if args.drag else None),
                       ("EX_TEST_DY", args.drag[2] if args.drag else None),
                       ("EX_TEST_WIDTH", str(args.size[0]) if args.size else None),
                       ("EX_TEST_HEIGHT", str(args.size[1]) if args.size else None),
                       ("EX_TEST_EXPECT", args.expect),
                       ("EX_TEST_SCROLL", args.check_scroll), ("EX_TEST_APPEARANCE", args.appearance)):
        if value:
            env[key] = value
        else:
            env.pop(key, None)
    info = observe(work, "c23", report, [binary], env)
    check_appearance(args, "C23", info)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rust", type=Path, nargs="?", help="Rust .app bundle to compare")
    parser.add_argument("c23", type=Path, help="C23 .app beside apple.o and core.o")
    parser.add_argument("output", type=Path, help="directory for captures and reports")
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--press", help="testId of a control to press before capture")
    action.add_argument("--drag", nargs=3, metavar=("TEST_ID", "DX", "DY"),
                        help="drag from the center in points, positive right and down")
    action.add_argument("--size", nargs=2, type=int, metavar=("WIDTH", "HEIGHT"),
                        help="resize both windows before capture, in points")
    parser.add_argument("--back", action="store_true", help="navigate back after pressing the control")
    parser.add_argument("--expect", help="exact text that must appear on the page")
    parser.add_argument("--check-scroll", help="testId to reveal horizontally in C23")
    parser.add_argument("--appearance", choices=["light", "dark"], help="override both apps’ appearance")
    args = parser.parse_args()
    if args.back and not args.press:
        parser.error("--back requires --press")
    args.output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.output.resolve()) as tmp:
        work = Path(tmp)
        subprocess.run(["xcrun", "clang", "-fobjc-arc", Path(__file__).with_name("window.m"),
                        "-framework", "AppKit", "-o", work / "window"], check=True)
        if args.rust:
            capture_rust(args, work)
        capture_c23(args, work)
        for path in work.iterdir():
            if path.name != "probe.png" and path.suffix in (".png", ".json", ".plist"):
                shutil.copyfile(path, args.output / path.name)
        if args.rust:
            raise SystemExit(compare(work))
