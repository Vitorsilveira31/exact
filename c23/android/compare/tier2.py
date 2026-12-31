"""Compare the visible Tier2 Text page at four widths on a portrait Android emulator.

Build Rust with --core --tier2 on a copy of apps/tier2-text containing
app.json with {"app":{"id":"dev.exact.fixture","name":"Fixture"}}.
Install both APKs on a dedicated API 31+ emulator. Run with adb on PATH
and Pillow installed. The comparison excludes only the system bars.

    python3 tier2.py emulator-5554 OUTPUT
"""

import argparse
from io import BytesIO
from pathlib import Path
import re
import subprocess
import time
from xml.etree import ElementTree

from PIL import Image


WIDTHS = (280, 190, 270, 330)
BOUNDS = r"\[(\d+),(\d+)\]\[(\d+),(\d+)\]"


def content_bounds(display, size):
    width, height = size
    bars = {}
    source = r"(?:type|mType)=(statusBars|navigationBars) (?:frame|mFrame)=" + BOUNDS
    for name, *bounds in re.findall(source + r" (?:visible|mVisible)=true\b", display):
        bars[name] = tuple(map(int, bounds))
    if len(bars) != 2:
        raise ValueError(f"Could not locate both Android system bars, got {bars}")
    top = bars["statusBars"][3]
    bottom = bars["navigationBars"][1]
    if not (bars["statusBars"] == (0, 0, width, top)
            and bars["navigationBars"] == (0, bottom, width, height)
            and 0 <= top < bottom <= height):
        raise ValueError(f"Expected portrait display with horizontal system bars, got {bars}")
    return 0, top, width, bottom


def wait_for_page(adb, package, width, output):
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        dump = adb("exec-out", "uiautomator", "dump", "/dev/tty")
        xml, end, _ = dump.partition(b"</hierarchy>")
        if not end:
            continue
        page = ElementTree.fromstring(xml + end)
        labels = {
            node.get("text") or node.get("content-desc"): node.get("bounds")
            for node in page.iter("node") if node.get("package") == package
        }
        subtitle = f"Contract → CoreLayout → exact-text · {width} pt · Long-press text to select & copy"
        if {subtitle, "Tier-2 Contract Slice", "TEXT-WRAP: BALANCE VS AUTO"} <= labels.keys():
            output.with_suffix(".xml").write_bytes(xml + end)
            return labels
    raise TimeoutError(f"Missing Tier2 Text at {width} pt in {package}")


def capture(adb, package, output):
    display = adb("shell", "dumpsys", "window", "displays").decode()
    if not re.search(r"mCurrentFocus=.* " + re.escape(package) + "/", display):
        raise ValueError(f"{package} lost focus")
    deadline = time.monotonic() + 30
    previous = None
    while time.monotonic() < deadline:
        with Image.open(BytesIO(adb("exec-out", "screencap", "-p"))) as raw:
            bounds = content_bounds(display, raw.size)
            frame = raw.crop(bounds).convert("RGBA")
        if frame == previous and frame.getcolors(1) is None:
            frame.save(output.with_suffix(".png"))
            return bounds
        previous = frame
    raise TimeoutError(f"No stable frame in {package}")


def run(adb, component, destination):
    destination.mkdir(parents=True, exist_ok=True)
    package = component.split("/")[0]
    result = adb("shell", "am", "start", "-W", "-S", "-n", component)
    if b"Status: ok" not in result:
        raise RuntimeError(result.decode())
    frames = {}
    labels = None
    for width in WIDTHS:
        if labels is not None:
            bounds = re.fullmatch(BOUNDS, labels.get(f"{width} pt", ""))
            if not bounds:
                raise ValueError(f"Missing {width} pt button in {package}")
            x, y, right, bottom = map(int, bounds.groups())
            adb("shell", "input", "tap", str((x + right) // 2), str((y + bottom) // 2))
        output = destination / str(width)
        labels = wait_for_page(adb, package, width, output)
        frames[width] = capture(adb, package, output)
    return frames


def text_and_buttons(path):
    # The canvas exposes virtual buttons. Native buttons also accept keyboard focus.
    fields = ("class", "text", "content-desc", "bounds", "enabled", "clickable", "long-clickable",
              "checkable", "checked", "selected", "password")
    nodes = []
    for node in ElementTree.parse(path).iter("node"):
        kind = node.get("class")
        if kind not in ("android.widget.TextView", "android.widget.Button"):
            continue
        keys = fields + ("focusable", "focused") if kind == "android.widget.TextView" else fields
        nodes.append(tuple(node.attrib[k] for k in keys))
    if {row[0] for row in nodes} != {"android.widget.TextView", "android.widget.Button"}:
        raise ValueError(f"Missing Tier2 Text or buttons in {path}")
    return nodes


def compare(directory):
    failed = 0
    for width in WIDTHS:
        oracle = text_and_buttons(directory / "rust" / f"{width}.xml")
        candidate = text_and_buttons(directory / "c23" / f"{width}.xml")
        if oracle != candidate:
            print(f"Tier2 Text {width} pt has different labels, states or bounds in XML")
            failed += 1
        with Image.open(directory / "rust" / f"{width}.png") as rust, \
                Image.open(directory / "c23" / f"{width}.png") as c23:
            if rust.size != c23.size or rust.mode != "RGBA" or c23.mode != "RGBA":
                raise ValueError(f"Viewports differ at {width} pt")
            left = memoryview(rust.tobytes()).cast("I")
            right = memoryview(c23.tobytes()).cast("I")
            count = sum(a != b for a, b in zip(left, right))
            pixels = len(left)
            print(f"Tier2 Text {width} pt {count}/{pixels} pixels differ ({100*count/pixels:.5f}%)")
            failed += count != 0
    return int(failed > 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("serial")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"emulator-\d+", args.serial):
        parser.error("Use a dedicated Android emulator")

    def adb(*command):
        return subprocess.check_output(["adb", "-s", args.serial, *command], timeout=45)

    if int(adb("shell", "getprop", "ro.build.version.sdk")) < 31:
        parser.error("Tier2 Text requires Android API 31 or newer")
    rust = run(adb, "dev.exact.fixture/exact.android.ExactActivity", args.output / "rust")
    c23 = run(adb, "dev.exact.c23/.Main", args.output / "c23")
    if rust != c23:
        raise ValueError(f"Viewports differ. Rust {rust}, C23 {c23}")
    return compare(args.output)


if __name__ == "__main__":
    raise SystemExit(main())
