"""Marks for the extended alphabet. Match the two heights in latin.py."""
from draw import cut, join, mirror, move, outline, oval, poly, rect


def draw(g, small, big, cedilla):
    small['macron'] = rect(114, 672, 486, 746)
    big['macron'] = rect(106, 827, 494, 901)
    small['dot'] = oval(300, 722, 65, 66)
    big['dot'] = oval(300, 865, 65, 66)

    # A broad low cup, with most of the turn at the ends. The V is
    # narrower, and comes down to a point below the floor of the cup.
    small['breve'] = outline("""
        M72 804 L146 804 C150 733 210 714 300 714
        C390 714 450 733 454 804 L528 804
        C524 688 442 644 300 644 C158 644 76 688 72 804 Z""")
    big['breve'] = outline("""
        M70 954 L145 954 C151 889 210 873 300 873
        C390 873 449 889 455 954 L530 954
        C524 844 444 803 300 803 C156 803 76 844 70 954 Z""")
    small['caron'] = poly(100, 842, 194, 842, 300, 722, 406, 842, 500, 842,
                          307, 624, 293, 624)
    big['caron'] = poly(105, 956, 203, 956, 300, 868, 397, 956, 495, 956,
                        307, 786, 293, 786)
    # Open the pair further on the capitals, where there is less rise.
    pair = poly(75, 632, 190, 824, 302, 824, 157, 632)
    small['double'] = join(pair, move(pair, 223, 0))
    pair = poly(46, 790, 162, 958, 272, 958, 128, 790)
    big['double'] = join(pair, move(pair, 282, 0))

    # Centre on the crown of a bowl, or the stem under a dot. The j has
    # the same high head as i, with its upright set further to the right.
    offsets = {
        'A': 2, 'a': -2, 'C': 29, 'c': 33, 'D': -19, 'E': 4, 'e': 9,
        'G': 21, 'g': 5, 'i': 16, 'J': 10, 'j': 70, 'L': -99, 'n': 8,
        'O': 10, 'o': 13, 'R': -14, 'r': 27, 'S': 6, 's': 7,
        'Y': 4, 'y': 8,
    }
    bases = {'i': g['ı'], 'j': cut(g['j'], rect(0, 600, 600, 800))}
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

    # Lower only the heads, keeping their lift and the full length of
    # the flag on l. The accents reach the same tops as those of Ĺ and Ĥ.
    short_l = join(cut(g['l'], rect(0, 610, 310, 780)),
                   poly(81, 617, 81, 686, 294, 700, 294, 600, 200, 600, 200, 620))
    short_h = cut(g['h'], poly(75, 692, 169, 700, 169, 780, 75, 780))
    g['ĺ'] = join(short_l, poly(166, 786, 302, 942, 422, 942, 250, 786))
    g['ĥ'] = join(short_h, poly(69, 786, 219, 938, 313, 938, 463, 786,
                               365, 786, 266, 879, 167, 786))

    g['¨'] = small['dieresis']
    g['¯'] = small['macron']
    g['´'] = mirror(g[chr(96)])
    g['¸'] = cut(cedilla, rect(0, 0, 600, 50))

    # Romanian comma, and the same mark in Latvian. Leave a distinct
    # gap here even under the overshoots of the round letters.
    comma = outline("""
        M213 -212 C249 -188 269 -169 275 -151
        C254 -145 241 -128 241 -109 C241 -83 265 -65 298 -65
        C333 -65 357 -88 357 -122 C357 -164 316 -208 246 -247 Z""")
    for base, letter, dx in (
        ('S', 'Ș', -4), ('s', 'ș', -4), ('T', 'Ț', 0), ('t', 'ț', 54),
        ('G', 'Ģ', 13), ('K', 'Ķ', 0), ('k', 'ķ', 0), ('L', 'Ļ', 12),
        ('l', 'ļ', 72), ('N', 'Ņ', 0), ('n', 'ņ', 0), ('R', 'Ŗ', 2),
        ('r', 'ŗ', -52),
    ):
        g[letter] = join(g[base], move(comma, dx, 0))
    # Over g there is room to give the turned comma a longer stroke.
    g['ģ'] = join(g['g'], """
        M408 834 C356 791 325 753 317 731
        C342 725 358 709 358 687 C358 656 332 637 294 637
        C255 637 230 661 230 700 C230 756 279 817 368 882 Z""")
    for base, letter, dx in (('S', 'Ş', -4), ('s', 'ş', -4),
                             ('T', 'Ţ', 0), ('t', 'ţ', 54)):
        g[letter] = join(g[base], move(cedilla, dx, 0))

    # The upper right end of the ogonek continues the foot itself.
    # Set the width of its root to the weight of the leg it grows from.
    for base, letter, edge, root in (
        ('A', 'Ą', 574, 98), ('a', 'ą', 529, 83), ('u', 'ų', 525, 78),
        ('E', 'Ę', 544, 94), ('I', 'Į', 512, 94), ('i', 'į', 520, 94),
    ):
        tail = outline(f"""
            M0 0 C-79 -53 -130 -100 -130 -139
            C-130 -160 -115 -173 -87 -173
            C-62 -173 -36 -162 -12 -145 L12 -198
            C-20 -222 -61 -236 -104 -236
            C-167 -236 -207 -201 -207 -148
            C-207 -98 -170 -48 -{root} 0 Z""")
        g[letter] = join(g[base], move(tail, edge, 0))

    # On round letters bring the outside of the hook further up the bowl.
    tail = outline("""
        M12 41 C-75 -9 -137 -86 -137 -135
        C-137 -159 -120 -173 -92 -173 C-65 -173 -38 -162 -14 -145
        L10 -198 C-22 -222 -65 -236 -108 -236
        C-174 -236 -214 -201 -214 -146
        C-214 -82 -166 -24 -88 25 Z""")
    g['ę'] = join(g['e'], move(tail, 473, 0))
    g['Ų'] = join(g['U'], move(tail, 443, 0))
