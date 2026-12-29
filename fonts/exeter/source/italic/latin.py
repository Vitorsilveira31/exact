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
    return path((-140,727),(-114,736),
                (-97,675,-56,645,-3,645),
                (53,645,96,675,119,736),(145,727),
                (131,632,78,573,-7,573),
                (-86,573,-128,632,-140,727))


def draw_above(marks, centers, tittle, accent_ring, still):
    anchor = dict(centers, C=392, D=326, G=409, H=361, J=188, L=150,
                  R=320, S=284, T=334, W=484, Z=320,
                  c=248, g=256, h=128, j=130, l=126, r=226, s=224, w=370, z=226)
    # Turn the hat over as it was drawn, then give it the slope of the other marks.
    hat = still(marks['CIRCUMFLEX'],600,-.4)
    high = dict(marks,
                MACRON=still(box(-134,640,134,692),666,.25),
                BREVE=still(breve(),655,.4),
                CARON=still(move(hat,0,1307,1,-1),660,.4))
    high['DOT ABOVE'] = tittle(0)
    high['RING ABOVE'] = accent_ring(0,677,96,41,31)
    acute = move(marks['ACUTE'],0,0,.87)
    high['DOUBLE ACUTE'] = together(move(acute,-70),move(acute,78))

    for c in above:
        b,mark = unicodedata.normalize('NFD',c)
        name = unicodedata.name(mark).removeprefix('COMBINING ').removesuffix(' ACCENT')
        base = ink(b)
        accent = high[name]
        if b == 'i':
            base = ink('ı')
            accent = move(accent,0,0,{'MACRON':.76, 'BREVE':.79, 'TILDE':.76}[name])
        if b == 'j':
            base = cut(base,box(50,592,215,748))
            accent = move(accent,0,0,.86)
        if b == 'I' and name != 'DOT ABOVE':
            accent = move(accent,0,0,.91)
        if b.isupper() or b in 'hl':
            if name == 'RING ABOVE':
                accent = accent_ring(0,838,91,39,29)
            elif name in ('DOT ABOVE','DIAERESIS','MACRON'):
                accent = move(accent,0,157)
            else:
                accent = move(accent,0,334 if b in 'hl' else 294,1,.81)
        put(c,adv(b),together(base,move(accent,anchor[b])))


def draw_side(still):
    # Upright wedge, full at the top like an apostrophe. Its point stays clear of the
    # x-height, so that ordinary vowels can come close under it.
    wedge = still(path((0,563),(20,705),(24,733,38,750,65,750),
                       (94,750,108,729,99,702),(31,556)),700,.45)
    high = move(wedge,0,105,1,.86)
    put('ď',adv('d')+14,together(ink('d'),move(high,482)))
    put('ľ',adv('l')+16,together(ink('l'),move(high,216)))
    # The t is lower. A shorter point keeps the cut clear of the cross stroke.
    put('ť',adv('t')+6,together(ink('t'),move(wedge,206,142,1,.82)))
    put('Ľ',adv('L'),together(ink('L'),move(wedge,322,-155,1.06,1.15)))


def comma_below(still):
    # Start at the cut on the tail, keeping air all around the round end.
    return still(path((-51,-231),(-13,-202,3,-164,2,-133),
                (-2,-134,-7,-135,-12,-135),
                (-39,-135,-58,-116,-58,-90),
                (-58,-64,-38,-44,-10,-44),
                (28,-44,53,-70,53,-113),
                (53,-167,15,-217,-39,-246)),-90,.35)


def hook(still):
    # The right corner of a serif is also the start of the downstroke.
    return path((-92,19),(0,19),(0,0),
                (-60,-34,-101,-73,-101,-116),
                (-101,-149,-82,-169,-52,-169),
                (-27,-169,-4,-157,15,-137),(33,-153),
                (8,-195,-29,-220,-73,-220),
                (-137,-220,-177,-188,-177,-134),
                (-177,-77,-122,-30,-50,9))


# The turn and the upward cut are common to ą, ę, į, ų and Ų.
round_turn = ((-74,-149,-53,-169,-22,-169),
              (6,-169,29,-157,50,-137),(68,-153),
              (43,-195,4,-220,-43,-220),
              (-107,-220,-150,-188,-150,-134))


def round_hook():
    # Leaves the underside of a short tail or a round, inside the stroke, and thickens
    # as it comes down.
    return path((-61,23),(39,30),
                (-33,-17,-74,-71,-74,-116),
                *round_turn,
                (-150,-76,-100,-25,-46,8))


def draw_below(cedilla, still):
    for b,c,x in [('A','Ą',701),('I','Į',277),('E','Ę',587)]:
        put(c,adv(b),join(ink(b),move(hook(still),x)))
    for b,c,x in [('a','ą',461),('e','ę',314),('i','į',197),('u','ų',501),('U','Ų',462)]:
        put(c,adv(b),join(ink(b),move(round_hook(),x)))

    # The same cedilla as in Ç and ç, its neck on the middle of the stroke.
    for b,c,x in [('S','Ş',271),('s','ş',198),('T','Ţ',322),('t','ţ',146)]:
        put(c,adv(b),join(ink(b),move(cedilla,x)))

    comma = comma_below(still)
    for c,x in [('Ģ',406),('Ķ',335),('ķ',268),('Ļ',284),('ļ',146),
                ('Ņ',361),('ņ',284),('Ŗ',335),('ŗ',138),('Ș',282),
                ('ș',216),('Ț',335),('ț',166)]:
        b = unicodedata.normalize('NFD',c)[0]
        put(c,adv(b),together(ink(b),move(comma,x)))
    # Above the g the comma turns to the right, like a small opening quote.
    put('ģ',adv('g'),together(ink('g'),move(comma,250,532,-1,-.96)))


def barred_ascender(b, x, bar):
    # A shorter, higher flag than on the ordinary ascender, whose underside would run
    # straight into the cross stroke.
    base = cut(ink(b),box(x-90,556,x+110,760))
    flag = path((x,540),(x,662),
                (x,682,x-12,691,x-52,681),(x-62,704),
                (x-28,720,x+42,731,x+80,746),(x+92,746),(x+92,540))
    return join(base,flag,bar)


def barred():
    put('Đ',adv('Ð'),ink('Ð'))
    put('đ',528,barred_ascender('d',344,box(262,574,520,614)))
    put('ħ',555,move(barred_ascender('h',78,box(-6,572,264,612)),4))
    put('Ħ',771,move(join(ink('H'),box(-5,492,728,538)),24))
    put('Ŧ',adv('T'),join(ink('T'),box(128,309,540,356)))
    put('ŧ',adv('t')+4,move(join(ink('t'),box(-10,268,248,310)),4))
    # The cut crosses the stem a little above its middle and rises to the right.
    put('ł',301,move(join(ink('l'),
        path((-18,268),(266,429),(266,374),(-18,213))),26))
    put('Ł',625,move(join(ink('L'),
        path((-9,299),(383,491),(383,432),(-9,240))),21))
    put('Ŀ',adv('L'),together(ink('L'),move(ink('·'),323,76)))
    put('ŀ',406,together(ink('l'),move(ink('·'),204,20)))


def schwas(roll):
    # The e turned round, then drawn again: a deeper bowl to stand on, a longer thin
    # stroke above, and the eye tipped the same way as in e.
    put('ə',462,cut(
        path((430,296),(430,112,326,-12,186,-12),
             (92,-12,36,36,36,108),
             (36,214,150,284,336,303),
             (336,400,278,468,199,468),
             (138,468,86,437,41,382),(26,396),
             (77,483,148,524,234,524),
             (346,524,430,424,430,296)),
        path((331,266),(192,258,114,196,114,111),
             (114,62,142,31,188,31),
             (265,31,319,136,331,266))))
    # The bowl swings like O; the bar stays level and the beak is that of C.
    put('Ə',735,cut(
        path((577,331),(566,522,475,660,319,660),
             (213,660,135,613,94,519),(64,525),
             (73,569,80,626,83,669),(146,697,220,710,307,710),
             (540,710,692,580,692,373),
             (692,149,548,-14,345,-14),
             (156,-14,43,110,43,307),(43,331)),
        path((578,283),(158,282),
             (163,125,242,35,386,35),
             (499,35,574,133,578,283))))


def eszett(capfoot):
    # A broad arch from one written stem, an abrupt turn into the diagonal and a low bowl
    # that ends in the open cut of S.
    put('ẞ',714,join(capfoot(103,R=49),
        path((103,72),(103,416),
             (103,607,217,710,398,710),
             (487,710,566,687,627,645),
             (627,607),(420,408),
             (568,356,668,291,668,184),
             (668,62,563,-14,425,-14),
             (380,-14,340,-3,307,13),
             (303,56,296,114,288,151),(317,158),
             (343,73,383,33,449,33),
             (520,33,564,81,564,147),
             (564,228,487,284,339,346),
             (339,389),(517,603),
             (482,643,433,661,377,661),
             (274,661,206,588,206,433),(206,72))))


def dutch(entry, leave, stem, capfoot, captop, tittle):
    # Shorten the inward serifs to fit the two capitals close together.
    # Keep the longer return under the foot of I.
    put('Ĳ',629,together(
        join(capfoot(103,R=57),box(103,60,206,634),captop(103,R=62)),
        join(captop(410,L=76),
             path((410,620),(410,142),(410,-16,351,-115,210,-163),
                  (216,-191),(403,-171,513,-57,513,127),(513,620)))))
    # One word of two strokes: a shorter tail on the i, and a j that sweeps under it.
    put('ĳ',482,together(tittle(124),tittle(361),
        join(entry(78),stem(78,100,362),leave(78,tail=88)),
        join(entry(315,90),
             path((315,400),(315,-18),
                  (315,-122,287,-191,238,-191),
                  (221,-191,212,-181,203,-162),
                  (193,-140,179,-128,158,-128),
                  (133,-128,115,-146,115,-172),
                  (115,-208,151,-235,202,-235),
                  (328,-235,405,-147,405,-19),(405,400)))))


def eng(entry, arch, stem, narrow_base, narrow_top):
    # n, with the hook of j in place of its tail.
    put('ŋ',528,join(entry(78),stem(78,0,362),arch(170,474),
        path((382,120),(382,-20),(382,-125,358,-191,312,-191),
             (296,-191,288,-181,279,-161),
             (269,-139,256,-127,236,-127),
             (211,-127,194,-144,194,-170),
             (194,-206,228,-235,276,-235),
             (394,-235,474,-147,474,-19),(474,120))))
    # Follow N down to the diagonal. Gain weight as the stem turns below it.
    put('Ŋ',734,join(narrow_base(115),narrow_top(562),
        path((28,696),(213,696),(562,164),(562,600),(617,600),
             (617,29),(617,-135,529,-235,397,-235),
             (326,-235,281,-206,281,-162),
             (281,-135,300,-115,329,-115),
             (355,-115,369,-132,382,-157),
             (393,-177,406,-187,427,-187),
             (491,-187,540,-112,542,8),
             (170,556),(170,121),(115,121),
             (115,572),(115,640,98,657,28,668))))


def historical(entry, stem):
    # The long stroke of f. Of the cross stroke only the entry on the left remains, so that
    # it stays a letter and does not turn into an integral.
    s,w = 114,88
    put('ſ',352,path((s,468),(s-58,468),(s-58,494),(s,514),
        (s,670,s+58,757,s+145,757),
        (s+190,757,s+218,736,s+218,705),
        (s+218,682,s+203,668,s+181,668),
        (s+159,668,s+150,687,s+141,706),
        (s+135,717,s+129,723,s+119,723),
        (s+94,723,s+w,660,s+w,568),
        (s+w,50),(s+w,-106,s+16,-204,s-84,-226),
        (s-92,-199),(s-20,-172,s,-92,s,40)))
    # A short k that opens at the top: a branch from deep in the stem to the drop of x,
    # and the leg of k.
    z = 170
    put('ĸ',474,join(entry(78),stem(78,0,362),
        path((z-14,196),(z+56,246,z+92,330,z+128,408),
             (z+144,443,z+158,454,z+178,454),
             (z+192,454,z+200,444,z+216,444),
             (z+240,444,z+256,460,z+256,484),
             (z+256,508,z+238,524,z+210,524),
             (z+140,524,z+104,452,z+72,372),
             (z+48,312,z+26,262,z-14,236)),
        path((z+62,286),(z+120,276,z+154,166,z+194,82),
             (z+206,58,z+220,45,z+236,45),
             (z+252,45,z+266,59,z+284,86),(z+298,74),
             (z+270,18,z+236,-12,z+196,-12),
             (z+148,-12,z+124,28,z+98,90),
             (z+80,140,z+66,214,z+26,244))))


# Before j the tail would run into its hook. Turn back under the bowl earlier.
def before_j(c):
    return glyphname(c) + '.beforej'


def draw_short_hooks():
    # Called after spacing, so these unencoded drawings take the same bearings.
    hook = path((-61,23),(39,30),
                (-30,-22,-116,-60,-116,-122),
                (-116,-152,-98,-170,-74,-170),
                (-55,-170,-41,-161,-28,-146),(-12,-161),
                (-30,-197,-59,-220,-97,-220),
                (-153,-220,-188,-188,-188,-137),
                (-188,-78,-116,-34,-54,6))
    for b,c,x in [('a','ą',461),('i','į',200),('u','ų',502)]:
        put(before_j(c),adv(c),join(ink(b),move(hook,x)))
