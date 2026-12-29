"""python3 build.py   - writes ExchequerMono-Regular.ttf and ExchequerMono-Bold.ttf to the folder above.
regular/ and bold/ draw the letters. boxes.py makes line drawing and blocks to fit the cell."""
import os, subprocess, sys, tempfile
from pathlib import Path
H = Path(__file__).resolve().parent; sys.dont_write_bytecode = True
import boxes
from fontTools.ttLib import TTFont, newTable
FAMILY = "Exchequer Mono"
COPYRIGHT = "Copyright 2026 The Exchequer Mono Project Authors (https://github.com/expo/exact)"
LICENCE = "This Font Software is licensed under the SIL Open Font License, Version 1.1. This license is available with a FAQ at: https://openfontlicense.org"
MODIFIED = 3881344606   # the date in the files, in seconds from 1904, so that every build gives the same bytes; change it with the drawings
SPACES = [0xa0, 0x2002, 0x2003, 0x2007, 0x2008, 0x2009, 0x200a, 0x202f]; HYPHENS = [0xad, 0x2010, 0x2011]
def draw(style, out):
    subprocess.run([sys.executable, str(H / style / "build.py"), str(out)], check=True, stdout=subprocess.DEVNULL, env={**os.environ, "PYTHONPATH": os.pathsep.join([str(H), *sys.path[1:]]), "PYTHONDONTWRITEBYTECODE": "1"})
def finish(f, style, lines=None, marks=None):
    cm = f.getBestCmap(); add = {}; order = f.getGlyphOrder()
    if lines:                       # the Bold uses the Regular's lines, so a table with a bold cell still joins; shapes that stand alone are its own
        for c, g in lines.getBestCmap().items():
            if c in cm: continue
            src = marks if chr(c) in boxes.MARKS and chr(c) != "⎿" else lines; assert g not in order, g
            order.append(g); f["glyf"].glyphs[g] = src["glyf"][g]; f["hmtx"].metrics[g] = src["hmtx"][g]; add[c] = g
        f.setGlyphOrder(order); f["glyf"].glyphOrder = order; f["maxp"].numGlyphs = len(order)
    add |= {c: cm[32] for c in SPACES if c not in cm} | {c: cm[45] for c in HYPHENS if c not in cm}
    for t in f["cmap"].tables:
        if t.isUnicode(): t.cmap.update(add)
    bold = style == "Bold"; ps = FAMILY.replace(" ", "") + "-" + style; f["name"].names = []
    for i, s in ((1, FAMILY), (2, style), (3, "1.000;" + ps), (4, f"{FAMILY} Bold" if bold else FAMILY), (5, "Version 1.000"), (6, ps), (0, COPYRIGHT), (13, LICENCE), (14, "https://openfontlicense.org")): f["name"].setName(s, i, 3, 1, 0x409); f["name"].setName(s, i, 1, 0, 0)
    o = f["OS/2"]; o.usWeightClass = 700 if bold else 400; o.fsSelection = 1 << 7 | (1 << 5 if bold else 1 << 6); f["head"].macStyle = int(bold); o.panose.bWeight = 8 if bold else 5
    f["head"].modified = MODIFIED; f.recalcTimestamp = False; g = f["gasp"] = newTable("gasp"); g.version = 1; g.gaspRange = {0xffff: 0xf}; o.recalcUnicodeRanges(f); f["post"].isFixedPitch = 1; return ps
def main():
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        for s in ("regular", "bold"): draw(s, t / f"{s}.ttf"); boxes.extend(t / f"{s}.ttf", t / f"{s}-boxes.ttf")
        R, B, L, M = (TTFont(t / n) for n in ("regular-boxes.ttf", "bold.ttf", "regular-boxes.ttf", "bold-boxes.ttf"))
        for f, ps in ((R, finish(R, "Regular")), (B, finish(B, "Bold", L, M))):
            f.save(H.parent / f"{ps}.ttf")
            print(ps, len(f.getBestCmap()), "characters")
if __name__ == "__main__": main()
