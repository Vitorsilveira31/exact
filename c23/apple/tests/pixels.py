"""Count pixels with a change in any channel, including alpha."""
from PIL import Image, ImageChops


def compare(output):
    rust, c23 = (Image.open(output / name).convert("RGBA") for name in ("rust.png", "c23.png"))
    if rust.size != c23.size:
        raise SystemExit(f"Different image sizes, Rust {rust.size}, C23 {c23.size}")
    if rust.getcolors(1):
        raise SystemExit("The Rust reference is blank. Choose a visible state.")
    diff = ImageChops.difference(rust, c23)
    r, g, b, a = diff.split()
    maximum = ImageChops.lighter(ImageChops.lighter(r, g), ImageChops.lighter(b, a))
    pixels = rust.width * rust.height
    changed = pixels - maximum.histogram()[0]
    print(f"{changed}/{pixels} pixels differ at {rust.width}x{rust.height}")
    return changed != 0
