"""Rebuild with sh build.sh [output.ttf] from the project root."""
import sys

from fontTools import agl
from fontTools.fontBuilder import FontBuilder
from fontTools.ttLib.tables.O_S_2f_2 import Panose

import core, lower, caps, figures, punctuation, symbols, revisions, latin
import accents, letters, signs, small
from draw import cut, make_glyph, move, rect

# All drawings use x = 300 as centre. Three extra units on each side put
# 154 units between two n stems, against the 155 inside each arch of m.
BEARING = 3
CELL = 600 + 2 * BEARING
ASCENT, DESCENT = 960, -250
EDITION = 3881174400  # 2026-12-27, in seconds from the TrueType epoch


def outlines():
    """Collect independent paths first, then forms which reuse those paths."""
    g = {' ': None}
    for sheet in (core, lower, caps, figures, punctuation, symbols, revisions):
        sheet.draw(g)
    lowercase, capitals, cedilla = latin.draw(g)
    original = set(g)
    accents.draw(g, lowercase, capitals, cedilla)
    for sheet in (letters, signs, small):
        sheet.draw(g)
    additions = set(g) - original
    g = {c: move(p, BEARING, 0) if p is not None else None for c, p in g.items()}
    g['_'] = rect(0, -145, CELL, -75)
    return g, additions


def build(path='font.ttf'):
    g, additions = outlines()
    charmap = {u: agl.UV2AGL.get(u, f'uni{u:04X}') for u in sorted(map(ord, g))}
    missing = cut(rect(96, 0, 504, 722), rect(155, 59, 445, 663))
    glyphs = {'.notdef': make_glyph(move(missing, BEARING, 0))}
    # Revised drawings (and those accepted earlier) convert more finely so curves stay smooth.
    fine = frozenset('(){}&mr[]-<>≤≥*\'"`|/\\nñpuúùûüµyýÿ1#wWgqb:;^~≈aáàâäãå‘’“”«»©®') | revisions.REDRAWN
    fine |= additions
    for code, name in charmap.items():
        glyphs[name] = make_glyph(g[chr(code)], .25 if chr(code) in fine else .65)

    font = FontBuilder(1000, isTTF=True)
    font.setupGlyphOrder(list(glyphs))
    font.setupCharacterMap(charmap)
    font.setupGlyf(glyphs)
    metrics = {n: (CELL, getattr(v, 'xMin', 0)) for n, v in glyphs.items()}
    font.setupHorizontalMetrics(metrics)
    font.setupHorizontalHeader(ascent=ASCENT, descent=DESCENT, lineGap=0)
    font.setupNameTable(dict(
        familyName='Exchequer Mono',
        styleName='Regular',
        uniqueFontIdentifier='1.000;ExchequerMono-Regular',
        fullName='Exchequer Mono Regular',
        psName='ExchequerMono-Regular',
        version='Version 1.000',
    ))

    panose = Panose()
    panose.bFamilyType = 2
    panose.bSerifStyle = 11
    panose.bWeight = 5
    panose.bProportion = 9
    font.setupOS2(
        version=4, achVendID='    ', fsSelection=0xC0, fsType=0,
        sTypoAscender=ASCENT, sTypoDescender=DESCENT, sTypoLineGap=0,
        usWinAscent=ASCENT, usWinDescent=-DESCENT,
        sxHeight=548, sCapHeight=722, usWeightClass=400, usWidthClass=5,
        panose=panose, yStrikeoutSize=64, yStrikeoutPosition=290,
        ySubscriptXSize=650, ySubscriptYSize=650, ySubscriptYOffset=150,
        ySuperscriptXSize=650, ySuperscriptYSize=650, ySuperscriptYOffset=350,
    )
    font.font['OS/2'].recalcCodePageRanges(font.font)
    font.setupPost(isFixedPitch=1, underlinePosition=-95, underlineThickness=70)
    font.setupMaxp()
    font.font['head'].created = font.font['head'].modified = EDITION
    font.font.recalcTimestamp = False
    font.save(path)


if __name__ == '__main__':
    build(sys.argv[1] if len(sys.argv) > 1 else 'font.ttf')
