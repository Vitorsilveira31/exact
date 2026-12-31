"""Compare the complete Android content viewport and its labels and test IDs."""

from collections import Counter
from pathlib import Path
import sys

from PIL import Image

PHASES = {
    "product-tabs": (
        "initial", "reviews", "stock", "filtered", "sorted", "reloaded", "uploaded", "hidden",
        "confirm", "cancelled", "reopened", "dismissed",
    ),
    "studio": (
        "initial", "board", "refused", "updated", "deselected", "edited", "locked", "accepted",
    ),
    "hello": ("initial",),
    "frame": ("initial", "sample", "grid", "denied"),
    "stocktake": ("initial", "typed"),
    "sentry": ("initial",),
    "process-identity": ("initial", "loaded", "refreshing", "refreshed"),
    "koma": ("initial", "pending", "done"),
    "sdui-demo": ("preview",),
    "forma-starter": ("initial", "primary", "secondary", "tertiary", "icon"),
    "notes": (
        "failed", "loaded", "pending-detail", "failed-detail", "retrying-detail", "detail", "back",
        "second-detail", "edited-detail", "failed-save-detail", "saved-detail", "updated",
        "leaving-detail", "cancelled",
    ),
    "apple-alerts": ("initial", "kept", "removed", "cancelled", "guarded-closed", "sheet-closed"),
    "apple-fields": ("initial", "full-name", "empty"),
    "apple-images": ("loaded", "tinted", "repointed", "retired"),
    "apple-text": ("initial",),
    "apple-navigation": ("initial", "transparent", "hidden", "reset", "detail", "back", "second", "returned"),
    "apple-appearance": (
        "initial", "sticky", "transparent-hit", "restored", "enabled", "styled", "half", "static", "opaque", "disabled",
    ),
    "apple-vectors": ("initial", "pressed", "disabled", "enabled", "ready", "bumped"),
    "apple-gestures": (
        "initial", "deleted", "single", "empty", "open", "closed",
        "right", "left", "rest", "reversed", "reorder", "moved", "transferred",
        "returned", "reset", "remounted", "photo-rest", "photo", "double-tap",
        "hold-drop", "height-up", "height-down", "sheet", "sheet-closed",
    ),
    "apple-list": (
        "initial", "search", "changed", "closed", "loaded", "loading-2", "loaded-2", "loading-3", "loaded-3",
        "loading-4", "loaded-4", "last", "returned",
    ),
    "apple-tabs": (
        "initial", "pending-detail", "covered-detail", "uncovered-detail", "pending-return",
        "loaded", "detail", "search", "saved", "return", "back", "covered", "uncovered",
    ),
}


def capture(directory, phase):
    with Image.open(directory / (phase + ".png")) as image:
        if image.size != (402, 920):
            raise ValueError(f"Wrong viewport {image.size} in {directory}/{phase}")
        pixels = image.convert("RGBA")
        if len(pixels.getcolors(1) or []) == 1:
            raise ValueError(f"Blank frame in {directory}/{phase}")
        rgba = pixels.tobytes()
    labels, tags = Counter(), Counter()
    for line in (directory / (phase + ".tsv")).read_text().splitlines():
        tag, label, *_ = line.split("\t")
        if tag:
            tags[tag] += 1
        if label:
            labels[label] += 1
    return memoryview(rgba).cast("I"), labels, tags


def compare(frames):
    failed = 0
    for app, phases in PHASES.items():
        for phase in phases:
            left, labels, tags = capture(frames / app / "rust", phase)
            right, actual_labels, actual_tags = capture(frames / app / "c23", phase)
            count = sum(a != b for a, b in zip(left, right, strict=True))
            print(app, phase, f"{count}/{len(left)} pixels differ ({100*count/len(left):.4f}%)")
            for field, rust, c23 in (("labels", labels, actual_labels), ("tags", tags, actual_tags)):
                if rust != c23:
                    print(f"  {field} in Rust only {rust-c23}, C23 only {c23-rust}")
            fields = [(frames / app / host / (phase + ".fields")).read_text().splitlines()
                      for host in ("rust", "c23")]
            if fields[0] != fields[1]:
                print(f"  Android field traits: Rust {fields[0]}, C23 {fields[1]}")
            failed += bool(count or labels != actual_labels or tags != actual_tags or fields[0] != fields[1])
    print(f"{failed} frames differ")
    return int(failed > 0)


if __name__ == "__main__":
    if sys.argv[2:] == ["--probe-files"]:
        print("Files layout diagnostic with the Rust fragment removed. Excluded from original app totals.")
        PHASES = {"files": ("initial", "loaded", "selected", "preview")}
    elif sys.argv[2:] == ["--modules-only"]:
        PHASES = {app: PHASES[app] for app in ("process-identity", "frame", "stocktake")}
    elif sys.argv[2:] == ["--fixtures"]:
        print("Nested Contracts. Excluded from original app totals.")
        PHASES = {
            "web-fixture/tabs": ("initial", "incremented", "collection", "search", "cart", "retained", "second"),
            "web-fixture/texts": ("initial", "added", "third"),
            "web-fixture/dialog-command": ("initial", "closed"),
        }
    elif len(sys.argv) > 3 and sys.argv[2] == "--apps":
        selected = {}
        for app in sys.argv[3:]:
            if app not in PHASES:
                sys.exit(f"Unknown comparison app: {app}")
            if app in selected:
                sys.exit(f"Repeated comparison app: {app}")
            selected[app] = PHASES[app]
        PHASES = selected
    elif len(sys.argv) != 2:
        sys.exit("Usage: compare.py OUTPUT [--probe-files|--modules-only|--fixtures|--apps APP [APP ...]]")
    sys.exit(compare(Path(sys.argv[1])))
