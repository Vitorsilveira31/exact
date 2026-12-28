"""Marks for the extended alphabet. Match the two heights in latin.py."""
from draw import cut, join, mirror, move, outline, oval, poly, rect


def draw(g, small, big, cedilla):
    small['macron'] = rect(102, 656, 498, 758)
    big['macron'] = rect(94, 808, 506, 908)
    small['dot'] = oval(300, 728, 85, 85)
    big['dot'] = oval(300, 877, 80, 80)

    # A broad low cup; the caron is a V that comes down to a blunt point.
    small['breve'] = outline("""
        M56 820 L168 820 C176 758 222 740 300 740
        C378 740 424 758 432 820 L544 820
        C536 694 446 638 300 638 C154 638 64 694 56 820 Z""")
    big['breve'] = outline("""
        M54 958 L166 958 C174 908 222 892 300 892
        C378 892 426 908 434 958 L546 958
        C536 848 446 798 300 798 C154 798 64 848 54 958 Z""")
    small['caron'] = poly(74, 842, 210, 842, 300, 742, 390, 842, 526, 842,
                          319, 624, 281, 624)
    big['caron'] = poly(74, 958, 214, 958, 300, 880, 386, 958, 526, 958,
                        320, 785, 280, 785)
    pair = poly(44, 634, 146, 830, 292, 830, 158, 634)
    small['double'] = join(pair, move(pair, 264, 0))
    pair = poly(20, 794, 142, 958, 292, 958, 134, 794)
    big['double'] = join(pair, move(pair, 290, 0))

    offsets = {
        'A': 0, 'a': 0, 'C': 34, 'c': 36, 'D': -14, 'E': 8, 'e': 13,
        'G': 24, 'g': 0, 'i': 17, 'J': 8, 'j': 68, 'L': -100, 'n': 8,
        'O': 11, 'o': 15, 'R': -12, 'r': 34, 'S': 6, 's': 8,
        'Y': 0, 'y': 4,
    }
    bases = {'i': g['ı'], 'j': cut(g['j'], rect(0, 600, 600, 830))}
    for accent, plain, accented in (
        ('macron', 'AaEeIiOoUu', 'ĀāĒēĪīŌōŪū'),
        ('breve', 'AaEeGgIiOoUu', 'ĂăĔĕĞğĬĭŎŏŬŭ'),
        ('caron', 'CcDEeNnRrSsTZz', 'ČčĎĚěŇňŘřŠšŤŽž'),
        ('acute', 'CcLNnRrSsWwZz', 'ĆćĹŃńŔŕŚśẂẃŹź'),
        ('grave', 'WwYy', 'ẀẁỲỳ'),
        ('dot', 'CcEeGgIZz', 'ĊċĖėĠġİŻż'),
        ('double', 'OoUu', 'ŐőŰű'),
        ('circumflex', 'CcGgHJjSsWwYy', 'ĈĉĜĝĤĴĵŜŝŴŵŶŷ'),
        ('tilde', 'EeIiUu', 'ẼẽĨĩŨũ'),
        ('dieresis', 'WwY', 'ẄẅŸ'),
        ('ring', 'Uu', 'Ůů'),
    ):
        assert len(plain) == len(accented)
        for base, letter in zip(plain, accented):
            marks = big if base.isupper() else small
            mark = move(marks[accent], offsets.get(base, 0), 0)
            g[letter] = join(bases.get(base, g[base]), mark)

    # Lower only the heads, keeping their lift, to make room for the mark.
    short_l = join(cut(g['l'], rect(0, 580, 330, 790)),
                   poly(66, 592, 66, 688, 318, 703, 318, 570, 178, 570, 178, 597))
    short_h = cut(g['h'], poly(40, 689, 210, 703, 210, 800, 40, 800))
    g['ĺ'] = join(short_l, poly(142, 788, 276, 952, 454, 952, 264, 788))
    g['ĥ'] = join(short_h, poly(46, 788, 208, 950, 352, 950, 514, 788,
                                374, 788, 280, 874, 186, 788))

    g['¨'] = small['dieresis']
    g['¯'] = rect(102, 652, 498, 760)
    g['´'] = mirror(g[chr(96)])
    g['¸'] = cut(cedilla, rect(0, 0, 600, 50))

    # The comma below stays clear of the overshoots of the round letters.
    comma = outline("""
        M190 -206 C228 -188 250 -170 256 -153
        C234 -146 220 -128 220 -106 C220 -77 247 -57 288 -57
        C336 -57 366 -85 366 -126 C366 -176 318 -218 226 -250 Z""")
    for base, letter, dx in (
        ('S', 'Ș', 0), ('s', 'ș', 2), ('T', 'Ț', 6), ('t', 'ț', 72),
        ('G', 'Ģ', 24), ('K', 'Ķ', 8), ('k', 'ķ', 8), ('L', 'Ļ', 24),
        ('l', 'ļ', 84), ('N', 'Ņ', 6), ('n', 'ņ', 6), ('R', 'Ŗ', 8),
        ('r', 'ŗ', -62),
    ):
        g[letter] = join(g[base], move(comma, dx, 0))
    g['ģ'] = join(g['g'], """
        M412 806 C374 784 352 764 344 746
        C368 737 384 716 384 690 C384 654 354 628 310 628
        C258 628 224 662 224 716 C224 784 278 838 372 880 Z""")
    for base, letter, dx in (('S', 'Ş', 0), ('s', 'ş', 2),
                             ('T', 'Ţ', 6), ('t', 'ţ', 72)):
        g[letter] = join(g[base], move(cedilla, dx, 0))

    # The ogonek grows from the foot, as wide at the root as the leg itself.
    for base, letter, edge, root in (
        ('A', 'Ą', 582, 140), ('a', 'ą', 550, 124), ('u', 'ų', 543, 119),
        ('E', 'Ę', 556, 126), ('I', 'Į', 530, 126), ('i', 'į', 528, 126),
    ):
        tail = outline(f"""
            M0 0 C-68 -46 -108 -92 -108 -126
            C-108 -147 -94 -159 -70 -159
            C-48 -159 -24 -150 -2 -134 L24 -206
            C-12 -232 -56 -246 -102 -246
            C-178 -246 -224 -206 -224 -146
            C-224 -96 -188 -46 -{root} 0 Z""")
        g[letter] = join(g[base], move(tail, edge, 0))

    tail = outline("""
        M20 46 C-62 -6 -114 -80 -114 -126
        C-114 -147 -100 -159 -76 -159 C-54 -159 -28 -150 -6 -134
        L20 -206 C-16 -232 -62 -246 -110 -246
        C-186 -246 -232 -206 -232 -142
        C-232 -80 -190 -26 -116 26 Z""")
    g['ę'] = join(g['e'], move(tail, 484, 0))
    g['Ų'] = join(g['U'], move(tail, 452, 0))
