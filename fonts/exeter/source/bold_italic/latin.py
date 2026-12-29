"""Further Latin letters of the Italic, drawn upright like the rest and leaned with them.

Letters come from the Italic's own strokes: its entry, its branch, its short tail, the drop
and hook of j, the long stroke of f. Marks turn a little less than the letters, as the
acute and the dots already do. Draw before the final sidebearing adjustments.
"""
import unicodedata
from drawing import adv, box, cut, glyphname, ink, join, move, path, put, together

# Only letters new to the face. The original accents and their metrics stay.
above = ('ĀāĂăĆćĈĉĊċČčĎĒēĔĕĖėĚěĜĝĞğĠġĤĥĨĩĪīĬĭİĴĵĹĺŃńŇň'
         'ŌōŎŏŐőŔŕŘřŚśŜŝŠšŤŨũŪūŬŭŮůŰűŴŵŶŷŹźŻżŽžẀẁẂẃẄẅỲỳ')
below = 'ĄąĘęĮįŲųĢģĶķĻļŅņŖŗŞşŢţȘșȚț'
beside = 'ďľťĽ'
short_hooks = 'ąįų'


def breve():
    # Held like the pen of the tilde: a little fuller before the lowest point than after.
    return path((-158,736),(-118,746),
                (-102,690,-58,668,-2,668),
                (54,668,94,690,118,746),(158,738),
                (146,626,88,564,-4,564),
                (-94,564,-148,626,-158,736))


def draw_above(marks, centers, tittle, accent_ring, still):
    anchor = dict(centers, C=408, D=350, G=426, H=393, J=208, L=171,
                  R=344, S=304, T=351, W=518+0, Z=336,
                  c=272, g=270, h=142, j=143, l=141, r=250, s=242, w=419, z=256)
    # Turn the hat over as it was drawn, then give it the slope of the other marks.
    hat = still(marks['CIRCUMFLEX'],600,-.4)
    high = dict(marks,
                MACRON=still(box(-152,632,152,704),668,.25),
                BREVE=still(breve(),655,.4),
                CARON=still(move(hat,0,1322,1,-1),660,.4))
    high['DOT ABOVE'] = tittle(0)
    high['RING ABOVE'] = accent_ring(0,686,113,55,44)
    acute = move(marks['ACUTE'],0,0,.87)
    high['DOUBLE ACUTE'] = together(move(acute,-89),move(acute,92))

    for c in above:
        b,mark = unicodedata.normalize('NFD',c)
        name = unicodedata.name(mark).removeprefix('COMBINING ').removesuffix(' ACCENT')
        base = ink(b)
        accent = high[name]
        if b == 'i':
            base = ink('ı')
            accent = move(accent,0,0,{'MACRON':.81, 'BREVE':.82, 'TILDE':.79}[name])
        if b == 'j':
            base = cut(base,box(42,577,249,775))
            accent = move(accent,0,0,.86)
        if b == 'I' and name != 'DOT ABOVE':
            accent = move(accent,0,0,.91)
        if b.isupper() or b in 'hl':
            if name == 'RING ABOVE':
                accent = accent_ring(0,842,103,49,40)
            elif name in ('DOT ABOVE','DIAERESIS','MACRON'):
                accent = move(accent,0,157)
            else:
                accent = move(accent,0,334 if b in 'hl' else 294,1,.81)
        put(c,adv(b),together(base,move(accent,anchor[b])))


def draw_side(still):
    # Upright wedge, full at the top like an apostrophe. Its point stays clear of the
    # x-height, so that ordinary vowels can come close under it.
    wedge = still(path((0,566),(16,705),(20,738,40,758,74,758),
                       (112,758,130,732,118,698),(44,558)),700,.45)
    high = move(wedge,0,105,1,.86)
    put('ď',adv('d')+86,together(ink('d'),move(high,568)))
    put('ľ',adv('l')+86,together(ink('l'),move(high,252)))
    # The t is lower. A shorter point keeps the cut clear of the cross stroke.
    put('ť',adv('t')+46,together(ink('t'),move(wedge,246,142,1,.82)))
    put('Ľ',adv('L'),together(ink('L'),move(wedge,370,-155,1.06,1.15)))


def comma_below(still):
    # Start at the cut on the tail, keeping air all around the round end.
    return still(path((-55,-228),(-16,-202,2,-171,0,-145),
                (-5,-147,-10,-148,-16,-148),
                (-50,-148,-74,-124,-74,-93),
                (-74,-61,-48,-38,-12,-38),
                (36,-38,68,-68,68,-118),
                (68,-177,24,-226,-42,-248)),-93,.35)


def hook(still):
    # The right corner of a serif is also the start of the downstroke.
    return path((-120,25),(0,25),(0,0),
                (-62,-32,-104,-70,-104,-112),
                (-104,-144,-84,-164,-52,-164),
                (-26,-164,-4,-152,14,-134),(36,-156),
                (10,-202,-34,-230,-86,-230),
                (-162,-230,-212,-192,-212,-130),
                (-212,-70,-150,-24,-72,9))


# The turn and the upward cut are common to ą, ę, į, ų and Ų.
round_turn = ((-62,-146,-42,-164,-10,-164),
              (16,-164,38,-152,56,-134),(78,-156),
              (52,-202,8,-230,-44,-230),
              (-120,-230,-170,-192,-170,-130))


def round_hook():
    # Leaves the underside of a short tail or a round, inside the stroke, and thickens
    # as it comes down.
    return path((-84,27),(50,34),
                (-24,-14,-62,-68,-62,-112),
                *round_turn,
                (-170,-70,-110,-22,-48,12))


def draw_below(cedilla, still):
    for b,c,x in [('A','Ą',752),('I','Į',322),('E','Ę',618)]:
        put(c,adv(b),join(ink(b),move(hook(still),x)))
    for b,c,x in [('a','ą',538),('e','ę',338),('i','į',225),('u','ų',561),('U','Ų',486)]:
        put(c,adv(b),join(ink(b),move(round_hook(),x)))

    # The same cedilla as in Ç and ç, its neck on the middle of the stroke.
    for b,c,x in [('S','Ş',290),('s','ş',226),('T','Ţ',342),('t','ţ',171)]:
        put(c,adv(b),join(ink(b),move(cedilla,x)))

    comma = comma_below(still)
    for c,x in [('Ģ',424),('Ķ',374),('ķ',301),('Ļ',302),('ļ',164),
                ('Ņ',382),('ņ',319),('Ŗ',352),('ŗ',154),('Ș',300),
                ('ș',237),('Ț',351),('ț',188)]:
        b = unicodedata.normalize('NFD',c)[0]
        put(c,adv(b),together(ink(b),move(comma,x)))
    # Above the g the comma turns to the right, like a small opening quote.
    put('ģ',adv('g'),together(ink('g'),move(comma,267,538,-1,-.97)))


def barred_ascender(b, x, bar):
    # A shorter, higher flag than on the ordinary ascender, whose underside would run
    # straight into the cross stroke.
    base = cut(ink(b),box(x-90,554,x+160,760))
    flag = path((x,540),(x,650),
                (x,678,x-10,683,x-46,674),(x-58,703),
                (x-12,717,x+85,732,x+124,746),(x+144,746),(x+144,540))
    return join(base,flag,bar)


def barred():
    put('Đ',adv('Ð'),ink('Ð'))
    put('đ',626,barred_ascender('d',384,box(304,568,600,620)))
    put('ħ',629,move(barred_ascender('h',68,box(-6,568,303,620)),9))
    put('Ħ',839,move(join(ink('H'),box(-5,484,790,542)),24))
    put('Ŧ',adv('T'),join(ink('T'),box(140,300,562,358)))
    put('ŧ',adv('t')+8,move(join(ink('t'),box(-10,262,287,316)),8))
    # The cut crosses the stem a little above its middle and rises to the right.
    put('ł',342,move(join(ink('l'),
        path((-19,271),(302,440),(302,362),(-19,193))),29))
    put('Ł',660,move(join(ink('L'),
        path((-14,306),(410,512),(410,432),(-14,226))),24))
    put('Ŀ',adv('L'),together(ink('L'),move(ink('·'),326,76)))
    put('ŀ',464,together(ink('l'),move(ink('·'),223,24)))


def schwas(roll):
    # The e turned round, then drawn again: a deeper bowl to stand on, a longer thin
    # stroke above, and the eye tipped the same way as in e.
    put('ə',518,cut(
        path((487,302),(487,114,367,-12,206,-12),
             (98,-12,30,42,30,116),
             (30,230,163,288,345,309),
             (344,401,295,459,217,459),
             (147,459,90,425,44,367),(24,384),
             (79,477,158,524,259,524),
             (401,524,487,428,487,302)),
        path((342,262),(214,252,144,199,144,117),
             (144,70,168,38,208,38),
             (280,38,331,140,342,262))))
    # The bowl swings like O; the bar stays level and the beak is that of C.
    put('Ə',762,cut(
        path((542,336),(532,520,448,649,306,649),
             (206,649,134,600,98,504),(60,511),
             (70,560,78,618,81,664),(146,696,222,710,316,710),
             (564,710,724,576,724,369),
             (724,140,574,-14,362,-14),
             (162,-14,38,112,38,314),(38,336)),
        path((542,274),(213,273),
             (217,134,284,47,404,47),
             (492,47,538,138,542,274))))


def eszett(capfoot):
    # A broad arch from one written stem, an abrupt turn into the diagonal and a low bowl
    # that ends in the open cut of S.
    put('ẞ',760,join(capfoot(92,R=40),
        path((92,72),(92,412),
             (92,604,216,710,416,710),
             (520,710,610,686,678,642),
             (678,592),(476,410),
             (628,356,724,288,724,184),
             (724,62,610,-14,462,-14),
             (412,-14,366,-4,330,14),
             (324,60,316,118,306,160),(343,168),
             (368,86,408,46,472,46),
             (532,46,566,84,566,135),
             (566,217,492,276,336,338),
             (336,394),(508,590),
             (476,628,436,648,388,648),
             (302,648,256,580,256,434),(256,72))))


def dutch(entry, leave, stem, capfoot, captop, tittle):
    # Shorten the inward serifs to fit the two capitals close together.
    # Keep the longer return under the foot of I.
    put('Ĳ',708,together(
        join(capfoot(92,R=50),box(92,60,256,634),captop(92,R=54)),
        join(captop(444,L=66),
             path((444,620),(444,146),(444,-8,390,-108,240,-158),
                  (248,-195),(468,-174,608,-58,608,130),(608,620)))))
    # One word of two strokes: a shorter tail on the i, and a j that sweeps under it.
    put('ĳ',563,together(tittle(140),tittle(413),
        join(entry(68),stem(68,100,362),leave(68,tail=82)),
        join(entry(343,140),
             path((343,400),(343,-12),
                  (343,-116,316,-187,272,-187),
                  (254,-187,244,-174,235,-155),
                  (224,-133,208,-117,182,-117),
                  (151,-117,129,-139,129,-170),
                  (129,-211,170,-237,229,-237),
                  (389,-237,483,-155,483,-12),(483,400)))))


def eng(entry, arch, stem, narrow_base, narrow_top):
    # n, with the hook of j in place of its tail.
    r = 548
    put('ŋ',606,join(entry(68),stem(68,0,362),arch(212,r),
        path((r-144,120),(r-144,-12),(r-144,-116,r-169,-187,r-214,-187),
             (r-232,-187,r-242,-174,r-251,-155),
             (r-262,-133,r-278,-117,r-304,-117),
             (r-335,-117,r-357,-139,r-357,-170),
             (r-357,-211,r-316,-237,r-257,-237),
             (r-100,-237,r,-155,r,-12),(r,120))))
    # Follow N down to the diagonal. Gain weight as the stem turns below it.
    put('Ŋ',776,join(narrow_base(108),narrow_top(600),
        path((26,696),(268,696),(600,200),(600,600),(678,600),
             (678,29),(678,-137,574,-237,426,-237),
             (338,-237,282,-203,282,-148),
             (282,-113,308,-89,344,-89),
             (377,-89,395,-110,411,-140),
             (423,-163,435,-176,455,-176),
             (513,-176,561,-104,570,10),
             (186,540),(186,121),(108,121),
             (108,566),(108,628,92,648,26,659))))


def historical(entry, stem):
    # The long stroke of f. Of the cross stroke only the entry on the left remains, so that
    # it stays a letter and does not turn into an integral.
    s,w = 105,139
    put('ſ',417,path((s,456),(s-64,456),(s-64,494),(s,512),
        *[(s,675,s+80,757,s+186,757),
         (s+247,757,s+285,729,s+285,688),
         (s+285,656,s+265,635,s+236,635),
         (s+209,635,s+198,658,s+189,682),
         (s+182,700,s+176,711,s+165,711),
         (s+143,711,s+w,653,s+w,562)],
        (s+w,52),(s+w,-112,s+23,-211,s-98,-232),
        (s-108,-197),(s-23,-165,s,-84,s,44)))
    # A short k that opens at the top: a branch from deep in the stem to the drop of x,
    # and the leg of k.
    z = 212
    put('ĸ',554,join(entry(68),stem(68,0,362),
        path((z-14,188),(z+65,248,z+104,326,z+141,393),
             (z+152,413,z+164,427,z+182,427),
             (z+198,427,z+208,416,z+232,416),
             (z+264,416,z+286,439,z+286,469),
             (z+286,501,z+262,524,z+226,524),
             (z+149,524,z+103,444,z+68,366),
             (z+42,308,z+22,269,z-14,244)),
        path((z+71,300),(z+148,279,z+184,159,z+225,83),
             (z+237,61,z+248,54,z+261,54),
             (z+277,54,z+290,68,z+307,92),(z+325,77),
             (z+293,18,z+251,-12,z+197,-12),
             (z+137,-12,z+106,30,z+82,96),
             (z+63,148,z+52,210,z+10,241))))


# Before j the tail would run into its hook. Turn back under the bowl earlier.
def before_j(c):
    return glyphname(c) + '.beforej'


def draw_short_hooks():
    # Called after spacing, so these unencoded drawings take the same bearings.
    hook = path((-84,27),(50,34),
                (-27,-20,-118,-58,-118,-119),
                (-118,-147,-102,-164,-79,-164),
                (-61,-164,-49,-155,-35,-139),(-14,-157),
                (-36,-201,-66,-230,-111,-230),
                (-175,-230,-220,-193,-220,-133),
                (-220,-73,-138,-28,-61,9))
    for b,c,x in [('a','ą',541),('i','į',232),('u','ų',567)]:
        put(before_j(c),adv(c),join(ink(b),move(hook,x)))
