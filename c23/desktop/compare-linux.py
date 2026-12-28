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


def open_library(pid, picker, folder):
    # The published GTK 4 app always asks for a folder before showing
    # the workspace. Keep both libraries under their temporary homes.
    sleep(.75)
    xdo("key", "ctrl+l")
    sleep(.25)
    xdo("key", "ctrl+a")
    xdo("type", "--delay", "0", str(folder))
    sleep(.4)
    xdo("key", "Return")
    deadline = monotonic() + 15
    while monotonic() < deadline:
        sleep(.25)
        try:
            windows = xdo("search", "--onlyvisible", "--pid", str(pid)).splitlines()
        except subprocess.CalledProcessError:
            continue
        if windows and picker not in windows and any(folder.iterdir()):
            return windows[-1]
    raise RuntimeError("Fieldbook did not open the temporary library")


def capture(binary, variant, scheme, size, output, scale=1, reduced_motion=False, launcher=(),
            interact=None, repaint=False):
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
        argv = [*launcher, binary]
        if interact == "fieldbook":
            folder = Path(home) / "Library"
            folder.mkdir(mode=0o700)
            if variant == "c23":
                argv.extend(["--library", folder])
        with subprocess.Popen(argv, cwd=home, env=env) as app:
            try:
                window = xdo("search", "--sync", "--onlyvisible", "--pid", str(app.pid)).splitlines()[-1]
                away = ("mousemove", str(1500 * scale), str(1000 * scale))
                xdo("windowfocus", window, *away)
                if interact == "fieldbook" and variant == "rust":
                    window = open_library(app.pid, window, folder)
                    xdo("windowfocus", window, *away)
                prefix = f"{variant}-{scheme}"
                frames = {}

                def resize(to):
                    xdo("windowsize", "--sync", window, str(to[0]), str(to[1]))

                def save(name, expected=None):
                    path = output and output / f"{prefix}-{name}.png"
                    frames[name] = stable_frame(window, expected, path)
                    return frames[name]

                def exercise(steps, current, other):
                    previous = frames[current]
                    for name, x, y, *distance in steps:
                        def move(left):
                            xdo("mousemove", "--window", window, str(left * scale), str(y * scale))

                        if distance:
                            move(x)
                            xdo("mousedown", "1")
                            try:
                                for k in range(1, 11):
                                    move(x + round(distance[0] * k / 10))
                                    sleep(0.02)
                            finally:
                                xdo("mouseup", "1", *away)
                        else:
                            xdo("mousemove", "--window", window, str(x * scale), str(y * scale),
                                "click", "1", *away)
                        if repaint:
                            resize(other)
                            stable_frame(window, other, None)
                            resize(previous[0])
                        # A GTK overlay scrollbar can remain motionless for
                        # two seconds after the pointer leaves, then fade.
                        # In Notebook, typing also enables a transient focus
                        # ring. GTK schedules its expiry in whole seconds.
                        sleep(4.25 if interact in ("notebook", "notes") else 2.25)
                        frame = save(name, previous[0])
                        # Adwaita dark renders both radio and toggle states alike.
                        if frame == previous and not (scheme == "dark" and name in ("open", "sort")):
                            raise RuntimeError(f"{prefix}: no visual change after {name}")
                        previous = frame

                # The Vulkan surface can initially show an empty slot while
                # the driver loads. Compare settled clients after startup.
                if interact in ("surface-meter", "surface-terminal"):
                    sleep(2.25)
                if interact == "surface-terminal":
                    # The first pane streams a different number of lines on
                    # each run. Stop it and close it using the actual controls.
                    def tap(x, y, wait):
                        xdo("mousemove", "--window", window, str(x * scale), str(y * scale),
                            "click", "1", *away)
                        sleep(wait)

                    tap(245, 27, .5)
                    tap(496, 70, .6)
                    opening = save("closed")
                    exercise([("reopened", 40, 25)], "closed", size)
                    tap(178, 27, .9)
                    tap(245, 27, 2.25)
                    # Drag the first visible HTTP 500 to the bottom of the
                    # pane. Compare the entire window, including its header.
                    (width, height), rgb = stable_frame(window, opening[0], None)
                    error = next((j // 3 // width for j in range(0, len(rgb), 3)
                                  if rgb[j] > rgb[j + 1] + 50), None)
                    if error is None:
                        raise RuntimeError(f"{prefix}: missing failed request in the log")
                    xdo("mousemove", "--window", window, str(50 * scale), str(error), "mousedown", "1",
                        "sleep", ".12", "mousemove", "--window", window, str(50 * scale), str(height - 30 * scale),
                        "sleep", ".12", "mouseup", "1", *away)
                    sleep(2.25)
                    review = save("review", opening[0])
                    xdo("mousemove", "--window", window, str(124 * scale), str(200 * scale),
                        "click", "--repeat", "12", "--delay", "60", "4", *away)
                    sleep(2.25)
                    if save("wheel", opening[0]) == review:
                        raise RuntimeError(f"{prefix}: scrolling did not change the visible history")
                else:
                    opening = save("opening")
                if interact == "product-tabs":
                    exercise([("reviews", 180, 22), ("open", 270, 110),
                              ("sort", 90, 154), ("upload", 180, 282)], "opening", size)
                elif interact == "forma-starter":
                    exercise([("task", 255, 114), ("note", 255, 158),
                              ("list", 255, 205), ("add", 34, 243)], "opening", size)
                elif interact == "apple-appearance":
                    exercise([("half", 145, 66), ("opaque", 145, 66), ("enable", 145, 257),
                              ("press", 145, 294), ("disable", 145, 257)], "opening", size)
                elif interact == "apple-vectors":
                    exercise([("pressed", 20, 20), ("ready", 20, 20),
                              ("disabled", 30, 415), ("enabled", 30, 415)], "opening", size)
                elif interact == "apple-tabs":
                    exercise([("detail", 270, 80), ("search", 265, 401),
                              ("saved", 440, 401), ("home", 90, 401),
                              ("cover", 270, 450), ("uncover", 270, 140),
                              ("back", 42, 25)], "opening", size)
                elif interact == "surface-meter":
                    exercise([("low", 52, 240), ("tap", 120, 182),
                              ("high", 134, 240)], "opening", size)
                elif interact == "apple-gestures":
                    # The last two swipes cross the 64 px knee but stay
                    # short of the 110 px motion target. Each changes the count.
                    exercise([("right", 250, 140, 125), ("left", 250, 140, -120),
                              ("short-left", 250, 140, -80), ("short-right", 250, 140, 80)],
                             "opening", size)
                elif interact == "notes":
                    exercise([("detail", 270, 87)], "opening", size)
                    xdo("mousemove", "--window", window, str(120 * scale), str(67 * scale), "click", "1")
                    xdo("key", "ctrl+a")
                    xdo("type", "--delay", "3", "Weekend plans")
                    exercise([("saved", 90, 109), ("list", 42, 25), ("reopened", 270, 87)],
                             "detail", size)
                    if frames["list"] == opening:
                        raise RuntimeError(f"{prefix}: the edited title did not appear in the list")
                elif interact == "notebook":
                    def enter_title(text):
                        xdo("mousemove", "--window", window, str(120 * scale), str(67 * scale), "click", "1")
                        xdo("key", "ctrl+a")
                        xdo("type", "--delay", "3", text)

                    enter_title("Olive")
                    exercise([("added", 90, 109), ("edit", 37, 159)], "opening", size)
                    enter_title("Cedar")
                    exercise([("saved", 90, 109), ("done", 90, 153)], "edit", size)
                    enter_title("A very long note title " * 4)
                    exercise([("long", 90, 109)], "done", size)
                elif interact == "apple-navigation":
                    exercise([("detail", 270, 125), ("back", 42, 25)], "opening", size)
                resize(size)
                if interact == "surface-terminal":
                    sleep(2.25)
                save("resized", size)
                if interact == "stocktake":
                    width = size[0] // scale
                    exercise([("sample", width // 2, 666), ("list", width - 73, 89),
                              ("done", width - 60, 89)], "resized", opening[0])
                if interact == "fieldbook":
                    minimum = (820 * scale, 540 * scale)
                    resize(minimum)
                    save("minimum", minimum)
                    resize(size)
                    save("restored", size)
                if interact == "tier2-text":
                    exercise([("190pt", 58, 222), ("270pt", 123, 222), ("330pt", 186, 222)],
                             "resized", opening[0])
                if app.poll() is not None:
                    raise RuntimeError(f"{binary} closed during capture")
                return frames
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
    parser.add_argument("--interact", choices=("product-tabs", "tier2-text", "forma-starter",
                                               "apple-vectors", "apple-appearance", "apple-tabs",
                                               "apple-navigation", "notebook", "notes", "apple-gestures",
                                               "surface-meter", "surface-terminal", "fieldbook", "stocktake"),
                        help="exercise the original example's controls and compare every step")
    redraw = parser.add_mutually_exclusive_group()
    redraw.add_argument("--full-redraw", action="store_true",
                        help="render the full client area in both GTK hosts without extra resizes")
    redraw.add_argument("--repaint", action="store_true",
                        help="resize away and back after each click to compare fully repainted windows")
    parser.add_argument("--reduced-motion", action="store_true",
                        help="disable GTK animations in both programs before comparing every pixel")
    parser.add_argument("--offline", action="store_true",
                        help="allow only Unix sockets in each app process (requires libseccomp.so.2)")
    parser.add_argument("--in-xvfb", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.repaint and not args.interact:
        parser.error("--repaint requires --interact")
    if not args.in_xvfb:
        for path in (args.rust, args.c23):
            if not path.is_file() or not os.access(path, os.X_OK):
                parser.error(f"Expected a local executable at {path}")
        screen = f"-screen 0 {1600 * args.scale}x{1100 * args.scale}x24 -dpi 96"
        command = ["xvfb-run", "-a", "-s", screen,
                   sys.executable, __file__, "--in-xvfb", *sys.argv[1:]]
        return subprocess.call(command, env=dict(os.environ, MAGICK_THREAD_LIMIT="1"))
    if args.full_redraw:
        os.environ["GSK_DEBUG"] = "full-redraw"
    launcher = ()
    if args.offline:
        launcher = (sys.executable, "-I", Path(__file__).resolve().with_name("offline-linux.py"))
        # Fail before waiting for an X11 window if this kernel cannot isolate a client.
        if subprocess.run([*launcher, "--check"], timeout=10).returncode:
            parser.error("cannot run --offline; neither client was started")
    if args.out:
        args.out.mkdir(parents=True)
    passed = True
    sizes = [("light", (390, 810)), ("dark", (1024, 810))]
    if args.interact == "fieldbook":
        # The declared desktop minimum is 820 × 540.
        sizes = [("light", (1024, 810)), ("dark", (1280, 900))]
    for scheme, size in sizes:
        pixels = tuple(value * args.scale for value in size)
        options = (scheme, pixels, args.out, args.scale, args.reduced_motion, launcher, args.interact, args.repaint)
        rust = capture(args.rust.resolve(), "rust", *options)
        c23 = capture(args.c23.resolve(), "c23", *options)
        for state in rust:
            passed &= compare(f"{scheme} {state}", rust[state], c23[state])
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())
