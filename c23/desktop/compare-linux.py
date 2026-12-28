"""Compare the client windows of two trusted, local Exact Linux builds.

Use an app with a stable, nonblank opening screen. Pass --offline to
compare empty or failed reads without contacting remote services.
Xvfb isolates the display. The binaries still run as the current user.
"""

import argparse
from io import BytesIO
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import monotonic, sleep

from PIL import Image


def xdo(*args):
    return subprocess.check_output(["xdotool", *args], timeout=30, text=True).strip()


def stable_frame(window, expected, output):
    deadline = monotonic() + 45
    previous = None
    repeats = 0
    while monotonic() < deadline:
        png = subprocess.check_output(
            ["import", "-silent", "-window", window, "PNG24:-"], timeout=20,
        )
        with Image.open(BytesIO(png)) as image:
            frame = image.size, image.tobytes()
            ready = (expected is None or image.size == expected) and image.getcolors(1) is None
        repeats = repeats + 1 if ready and previous == frame else 0
        if repeats >= 2:
            if output:
                output.write_bytes(png)
            return frame
        previous = frame
        sleep(0.1)
    raise RuntimeError(f"Window {window} did not settle at {expected or 'its opening size'}")


def capture(binary, variant, scheme, size, output, scale=1, reduced_motion=False, launcher=()):
    with TemporaryDirectory() as home:
        env = dict(os.environ, HOME=home, XDG_CONFIG_HOME=home, XDG_RUNTIME_DIR=home,
                   XDG_DATA_HOME=home, XDG_CACHE_HOME=home, GSETTINGS_BACKEND="memory",
                   GDK_BACKEND="x11", GDK_SCALE=str(scale), GDK_DPI_SCALE="1", GSK_RENDERER="cairo",
                   GTK_A11Y="none", NO_AT_BRIDGE="1", EXACT_WAYLAND="gtk")
        env.pop("GTK_THEME", None)
        # The same preference stops GTK's built-in spinners on both hosts.
        motion = "gtk-enable-animations=false\n" if reduced_motion else ""
        # Exact reads the GTK setting when deciding which palette to paint.
        for version in ("3.0", "4.0"):
            config = Path(home) / f"gtk-{version}"
            config.mkdir()
            (config / "settings.ini").write_text(
                f"[Settings]\ngtk-theme-name=Adwaita\n{motion}"
                f"gtk-application-prefer-dark-theme={str(scheme == 'dark').lower()}\n"
            )
        with subprocess.Popen([*launcher, binary], cwd=home, env=env) as app:
            try:
                window = xdo("search", "--sync", "--onlyvisible", "--pid", str(app.pid)).splitlines()[-1]
                xdo("windowfocus", window, "mousemove", "1500", "1000")
                prefix = f"{variant}-{scheme}"
                opening = stable_frame(window, None, output and output / f"{prefix}-opening.png")
                xdo("windowsize", window, str(size[0]), str(size[1]))
                resized = stable_frame(window, size, output and output / f"{prefix}-resized.png")
                if app.poll() is not None:
                    raise RuntimeError(f"{binary} closed during capture")
                return opening, resized
            finally:
                if app.poll() is None:
                    app.terminate()
                    try:
                        app.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        app.kill()


def compare(label, reference, actual):
    size, expected = reference
    if size != actual[0]:
        print(f"FAIL {label} Rust {size}, C23 {actual[0]}")
        return False
    pixels = actual[1]
    if expected == pixels:
        print(f"PASS {label} {size[0]}x{size[1]} identical RGB")
        return True
    changed = sum(expected[i:i+3] != pixels[i:i+3] for i in range(0, len(expected), 3))
    print(f"FAIL {label} {changed} of {size[0] * size[1]} pixels differ")
    return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rust", type=Path, help="trusted published Rust app with app.exact beside it")
    parser.add_argument("c23", type=Path, help="trusted C23 executable for the same app")
    parser.add_argument("--out", type=Path, help="create this directory to retain full PNG captures")
    parser.add_argument("--scale", type=int, choices=(1, 2), default=1, help="GTK device scale")
    parser.add_argument("--reduced-motion", action="store_true",
                        help="disable GTK animations in both programs before comparing every pixel")
    parser.add_argument("--offline", action="store_true",
                        help="allow only Unix sockets in each app process (requires libseccomp.so.2)")
    parser.add_argument("--in-xvfb", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if not args.in_xvfb:
        for path in (args.rust, args.c23):
            if not path.is_file() or not os.access(path, os.X_OK):
                parser.error(f"Expected a local executable at {path}")
        screen = f"-screen 0 {1600 * args.scale}x{1100 * args.scale}x24 -dpi 96"
        command = ["xvfb-run", "-a", "-s", screen,
                   sys.executable, __file__, "--in-xvfb", *sys.argv[1:]]
        return subprocess.call(command, env=dict(os.environ, MAGICK_THREAD_LIMIT="1"))
    launcher = ()
    if args.offline:
        launcher = (sys.executable, "-I", Path(__file__).resolve().with_name("offline-linux.py"))
        # Fail before waiting for an X11 window if this kernel cannot isolate a client.
        if subprocess.run([*launcher, "--check"], timeout=10).returncode:
            parser.error("cannot run --offline; neither client was started")
    if args.out:
        args.out.mkdir(parents=True)
    passed = True
    for scheme, size in [("light", (390, 810)), ("dark", (1024, 810))]:
        pixels = tuple(value * args.scale for value in size)
        rust = capture(args.rust.resolve(), "rust", scheme, pixels, args.out, args.scale, args.reduced_motion, launcher)
        c23 = capture(args.c23.resolve(), "c23", scheme, pixels, args.out, args.scale, args.reduced_motion, launcher)
        for index, state in enumerate(("opening", "resized")):
            passed &= compare(f"{scheme} {state}", rust[index], c23[index])
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
