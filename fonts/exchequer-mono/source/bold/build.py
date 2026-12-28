"""Rebuild the Bold with sh build-bold.sh [output.ttf] from the project root."""
import sys

from fontTools import agl
from fontTools.fontBuilder import FontBuilder
from fontTools.ttLib.tables.O_S_2f_2 import Panose

import lower, caps, figures, punctuation, symbols, latin
import accents, letters, signs, small
from draw import cut, make_glyph, move, rect

# As in the Regular, drawings centre on x = 300 and move 3 units into the cell.
BEARING = 3
CELL = 600 + 2 * BEARING
ASCENT, DESCENT = 960, -250
EDITION = 3881174400  # 2026-12-27, in seconds from the TrueType epoch


def outlines():
    g = {' ': None}
    for sheet in (lower, caps, figures, punctuation, symbols):
        sheet.draw(g)
    marks = latin.draw(g)
    accents.draw(g, *marks)
    for sheet in (letters, signs, small):
        sheet.draw(g)
    g = {c: move(p, BEARING, 0) if p is not None else None for c, p in g.items()}
    g['_'] = rect(0, -163, CELL, -57)
    return g


def build(path='font.ttf'):
    g = outlines()
    charmap = {u: agl.UV2AGL.get(u, f'uni{u:04X}') for u in sorted(map(ord, g))}
    missing = cut(rect(80, 0, 520, 722), rect(180, 92, 420, 630))
    glyphs = {'.notdef': make_glyph(move(missing, BEARING, 0))}
    for code, name in charmap.items():
        glyphs[name] = make_glyph(g[chr(code)], .3)

    font = FontBuilder(1000, isTTF=True)
    font.setupGlyphOrder(list(glyphs))
    font.setupCharacterMap(charmap)
    font.setupGlyf(glyphs)
    metrics = {n: (CELL, getattr(v, 'xMin', 0)) for n, v in glyphs.items()}
    font.setupHorizontalMetrics(metrics)
    font.setupHorizontalHeader(ascent=ASCENT, descent=DESCENT, lineGap=0)
    font.setupNameTable(dict(
        familyName='Exchequer Mono',
        styleName='Bold',
        uniqueFontIdentifier='1.000;ExchequerMono-Bold',
        fullName='Exchequer Mono Bold',
        psName='ExchequerMono-Bold',
        version='Version 1.000',
    ))

    panose = Panose()
    panose.bFamilyType = 2
    panose.bSerifStyle = 11
    panose.bWeight = 8
    panose.bProportion = 9
    font.setupOS2(
        version=4, achVendID='    ', fsSelection=0xA0, fsType=0,
        sTypoAscender=ASCENT, sTypoDescender=DESCENT, sTypoLineGap=0,
        usWinAscent=ASCENT, usWinDescent=-DESCENT,
        sxHeight=552, sCapHeight=722, usWeightClass=700, usWidthClass=5,
        panose=panose, yStrikeoutSize=96, yStrikeoutPosition=306,
        ySubscriptXSize=650, ySubscriptYSize=650, ySubscriptYOffset=150,
        ySuperscriptXSize=650, ySuperscriptYSize=650, ySuperscriptYOffset=350,
    )
    font.font['OS/2'].recalcCodePageRanges(font.font)
    font.setupPost(isFixedPitch=1, underlinePosition=-95, underlineThickness=100)
    font.setupMaxp()
    font.font['head'].macStyle = 1
    font.font['head'].created = font.font['head'].modified = EDITION
    font.font.recalcTimestamp = False
    font.save(path)


if __name__ == '__main__':
    build(sys.argv[1] if len(sys.argv) > 1 else 'font.ttf')
