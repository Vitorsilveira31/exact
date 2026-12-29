"""python3 check.py font.ttf"""
import sys
from fontTools.ttLib import TTFont
from fontTools.pens.boundsPen import BoundsPen
import pathops
f = TTFont(sys.argv[1]); cm = f.getBestCmap(); gs = f.getGlyphSet(); bad = []
need = "".join(map(chr, range(32, 127))) + "‘’“”«»–—…•·¡¿§†©®™°×÷−€£¥áàâäãåçéèêëíìîïñóòôöõøúùûüýÿæœßðþÁÀÂÄÃÅÇÉÈÊËÍÌÎÏÑÓÒÔÖÕØÚÙÛÜÝÆŒÐÞ"
miss = [c for c in need if ord(c) not in cm]
if miss: bad.append("missing: " + "".join(miss))
if "glyf" not in f: bad.append("outlines are not TrueType (glyf)")
if f["head"].unitsPerEm != 1000: bad.append("units per em is not 1000")
h, o = f["hhea"], f["OS/2"]
if (h.ascent, h.descent, h.lineGap) != (960, -250, 0): bad.append(f"hhea ascent, descent, line gap are {h.ascent}, {h.descent}, {h.lineGap}, not 960, -250, 0")
if (o.sTypoAscender, o.sTypoDescender, o.sTypoLineGap) != (960, -250, 0): bad.append("OS/2 typo ascender, descender, line gap are not 960, -250, 0")
if "Exeter" not in str(f["name"].getBestFamilyName()): bad.append("the family name is not Exeter")
def over(g):
    p = pathops.Path(); gs[g].draw(p.getPen(glyphSet=gs)); a = abs(p.area); q = pathops.Path(); gs[g].draw(q.getPen(glyphSet=gs)); q.simplify(); s = abs(q.area)
    return s and abs(a - s) / s > .02
for c in need:
    if c in miss or c == " ": continue
    g = cm[ord(c)]; b = BoundsPen(gs); gs[g].draw(b)
    if not b.bounds: bad.append(f"{c}: empty"); continue
    if f["hmtx"][g][0] <= 0: bad.append(f"{c}: no advance")
    if b.bounds[3] > 1100 or b.bounds[1] < -350: bad.append(f"{c}: reaches from {b.bounds[1]:.0f} to {b.bounds[3]:.0f}, so lines of text would touch")
    if over(g): bad.append(f"{c}: contours overlap or run the wrong way")
used = set(cm.values())
for g in f.getGlyphOrder():
    if g not in used and g != ".notdef" and over(g): bad.append(f"{g}: contours overlap or run the wrong way")
tags = {r.FeatureTag for t in ("GPOS", "GSUB") if t in f for r in f[t].table.FeatureList.FeatureRecord}
for t in ("kern", "tnum"):
    if t not in tags: bad.append(f"no {t} feature")
print("\n".join(bad) or "ok"); sys.exit(bool(bad))
