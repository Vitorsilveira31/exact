"""Further Latin designs, in the same coordinates as the original letters.

Draw before the final sidebearing adjustments. The accents on the narrow stems
and the hooks below the line need their own landmarks.
"""
import unicodedata
from drawing import adv, box, cut, glyphname, ink, join, move, path, put, together

# Only letters new to the face. Keep the original accents and their metrics.
above = ('ĀāĂăĆćĈĉĊċČčĎĒēĔĕĖėĚěĜĝĞğĠġĤĥĨĩĪīĬĭİĴĵĹĺŃńŇň'
         'ŌōŎŏŐőŔŕŘřŚśŜŝŠšŤŨũŪūŬŭŮůŰűŴŵŶŷŹźŻżŽžẀẁẂẃẄẅỲỳ')
below = 'ĄąĘęĮįŲųĢģĶķĻļŅņŖŗŞşŢţȘșȚț'
beside = 'ďľťĽ'
short_hooks = 'ąįų'


def breve():
    # A shaded arc with fine, slightly splayed ends.
    return path((-151,727),(-123,736),
                (-105,674,-61,644,-3,644),
                (56,644,99,674,122,736),(150,728),
                (137,632,82,573,-4,573),
                (-88,573,-140,631,-151,727))


def draw_above(marks, centers, dot, accent_ring):
    anchor = dict(centers, C=383, D=326, G=405, H=361, J=188, L=150,
                  R=320, S=284, T=334, W=484, Z=320,
                  g=256, h=145, j=139, l=134, r=211, s=231, w=378, z=245)
    high = dict(marks,
                MACRON=box(-147,639,147,693),
                BREVE=breve(),
                CARON=move(marks['CIRCUMFLEX'],0,1307,1,-1))
    high['DOT ABOVE'] = dot(0)
    high['RING ABOVE'] = accent_ring(0,677,98,44,33)
    acute = move(marks['ACUTE'],0,0,.87)
    high['DOUBLE ACUTE'] = together(move(acute,-76),move(acute,76))

    for c in above:
        b,mark = unicodedata.normalize('NFD',c)
        name = unicodedata.name(mark).removeprefix('COMBINING ').removesuffix(' ACCENT')
        base = ink(b)
        accent = high[name]
        if b == 'i':
            base = ink('ı')
            accent = move(accent,0,0,{'MACRON':.79, 'BREVE':.83, 'TILDE':.82}[name])
        if b == 'j':
            base = cut(base,box(55,592,215,748))
            accent = move(accent,0,0,.89)
        if b == 'I' and name != 'DOT ABOVE':
            accent = move(accent,0,0,.91)
        if b.isupper() or b in 'hl':
            if name == 'RING ABOVE':
                accent = accent_ring(0,838,93,42,31)
            elif name in ('DOT ABOVE','DIAERESIS','MACRON'):
                accent = move(accent,0,157)
            else:
                accent = move(accent,0,334 if b in 'hl' else 294,1,.81)
        put(c,adv(b),together(base,move(accent,anchor[b])))


def draw_side():
    # Upright wedge. The round shoulder is above the neighbouring x-height,
    # so ordinary vowels can come close under it. The t has a lower ascender.
    wedge = path((0,563),(20,705),(24,733,38,750,65,750),
                 (94,750,108,729,99,702),(31,556))
    # Keep the shoulder level with the ascender. Raise the point clear of
    # the head serif of a following u without moving that letter away.
    high = move(wedge,0,105,1,.86)
    put('ď',adv('d')+10,together(ink('d'),move(high,545)))
    put('ľ',adv('l')+14,together(ink('l'),move(high,234)))
    # A shorter point keeps the cut clear of the cross stroke.
    put('ť',adv('t'),together(ink('t'),move(wedge,236,142,1,.82)))
    put('Ľ',adv('L'),together(ink('L'),move(wedge,328,-155,1.06,1.15)))


def comma_below():
    # Start at the cut on the tail, keeping air all around the round end.
    return path((-51,-231),(-13,-202,3,-164,2,-133),
                (-2,-134,-7,-135,-12,-135),
                (-39,-135,-58,-116,-58,-90),
                (-58,-64,-38,-44,-10,-44),
                (28,-44,53,-70,53,-113),
                (53,-167,15,-217,-39,-246))


def hook():
    # The right corner of a serif is also the start of the downstroke.
    return path((-92,19),(0,19),(0,0),
                (-68,-34,-114,-73,-114,-116),
                (-114,-149,-94,-169,-64,-169),
                (-39,-169,-16,-157,1,-139),(19,-155),
                (-4,-196,-41,-220,-85,-220),
                (-148,-220,-190,-188,-190,-134),
                (-190,-77,-130,-30,-54,9))


# The turn and the upward cut are common to ą, ę, Ų and ų.
round_turn = ((-83,-149,-62,-169,-31,-169),
              (-3,-169,19,-158,40,-139),(58,-155),
              (34,-196,-4,-220,-52,-220),
              (-115,-220,-159,-188,-159,-134))


def round_hook():
    # Set further inside a curved terminal, with a sloping entry to the bowl.
    return path((-61,23),(39,30),
                (-37,-17,-83,-71,-83,-116),
                *round_turn,
                (-159,-76,-102,-25,-42,11))


def u_without_corner():
    # Keep the upper bracket through the cut at the tip. Both ogoneks
    # replace the sloping underside, all the way back to the stem.
    return cut(ink('u'),box(380,-15,570,23))


def draw_below(cedilla):
    for b,c,x in [('A','Ą',701),('I','Į',277),('i','į',252),('E','Ę',587)]:
        put(c,adv(b),join(ink(b),move(hook(),x)))
    for b,c,x in [('a','ą',458),('e','ę',361),('U','Ų',459)]:
        put(c,adv(b),join(ink(b),move(round_hook(),x)))

    put('ų',adv('u'),join(u_without_corner(),
        move(path((-86,36),(77,36),(77,23),
                  (-30,-12,-83,-66,-83,-116),
                  *round_turn,(-159,-79,-86,-36,-86,19)),483)))

    # Use the same cedilla as in Ç and ç. Centre its neck on the stroke.
    for b,c,x in [('S','Ş',273),('s','ş',217),('T','Ţ',322),('t','ţ',200)]:
        put(c,adv(b),join(ink(b),move(cedilla,x)))

    comma = comma_below()
    for c,x in [('Ģ',406),('Ķ',335),('ķ',257),('Ļ',284),('ļ',135),
                ('Ņ',361),('ņ',291),('Ŗ',327),('ŗ',159),('Ș',282),
                ('ș',230),('Ț',335),('ț',209)]:
        b = unicodedata.normalize('NFD',c)[0]
        put(c,adv(b),together(ink(b),move(comma,x)))
    # Above the g the comma turns to the right, like a small opening quote.
    put('ģ',adv('g'),together(ink('g'),move(comma,256,532,-1,-.96)))


def barred_ascender(b, x, bar, reach=62, shoulder=636, tip=689):
    # Give the flag a shorter, higher bracket. Its lower curve on the
    # ordinary ascender would run straight into the cross stroke.
    base = cut(ink(b),box(x-90,560,x+110,760))
    flag = path((x,540),(x,shoulder),
                (x,tip-21,x-12,tip-8,x-reach,tip),(x-reach,tip+24),
                (x-20,tip+31,x+48,735,x+82,746),(x+95,746),(x+95,540))
    return join(base,flag,bar)


def barred():
    put('Đ',adv('Ð'),ink('Ð'))
    put('đ',592,barred_ascender('d',398,box(320,577,578,618),
                               reach=54,shoulder=653,tip=695))
    put('ħ',584,barred_ascender('h',85,box(8,569,291,611)))
    put('Ħ',771,move(join(ink('H'),box(-5,492,728,538)),24))
    put('Ŧ',adv('T'),join(ink('T'),box(128,309,540,356)))
    put('ŧ',adv('t'),join(ink('t'),box(7,269,303,313)))
    put('ł',328,move(join(ink('l'),
        path((-16,268),(286,429),(286,373),(-16,212))),29))
    put('Ł',625,move(join(ink('L'),
        path((-9,299),(383,491),(383,432),(-9,240))),21))
    put('Ŀ',adv('L'),together(ink('L'),move(ink('·'),323,76)))
    put('ŀ',419,together(ink('l'),move(ink('·'),211)))


def schwas():
    # A little more air below the cross stroke than a turned e would give.
    # The light end rises from the beak on the left, as in the capital C.
    put('ə',521,cut(
        path((380,244),(380,377,307,470,201,470),
             (131,470,80,435,42,372),(25,385),
             (67,475,143,524,245,524),
             (385,524,483,427,483,277),
             (483,120,382,-12,239,-12),
             (113,-12,41,81,41,229),(41,244)),
        path((378,203),(138,202),
             (138,105,190,31,271,31),
             (338,31,372,97,378,203))))
    put('Ə',735,cut(
        path((577,331),(566,520,475,660,317,660),
             (211,660,135,613,94,519),(64,525),
             (73,569,80,626,83,669),(146,697,218,710,303,710),
             (536,710,692,578,692,369),
             (692,147,550,-14,349,-14),
             (160,-14,43,112,43,311),(43,331)),
        path((578,283),(158,282),
             (163,127,244,35,390,35),
             (501,35,574,135,578,283))))


def eszett(capfoot):
    # Broad arch, abrupt turn into the diagonal and a low, open S terminal.
    put('ẞ',714,join(capfoot(103,R=49),
        path((103,72),(103,416),
             (103,607,217,710,398,710),
             (485,710,564,687,625,645),
             (625,607),(420,408),
             (568,356,672,291,672,182),
             (672,62,567,-14,429,-14),
             (384,-14,342,-3,309,13),
             (305,56,298,114,290,151),(319,158),
             (345,73,385,33,451,33),
             (522,33,568,81,568,146),
             (568,228,487,284,339,346),
             (339,389),(517,603),
             (482,643,433,661,377,661),
             (274,661,206,588,206,433),(206,72))))


def dutch(head, foot, capfoot, captop, dot):
    # Shorten the inward serifs to fit the two capitals close together.
    # Keep the longer return under the foot of I.
    put('Ĳ',629,together(
        join(capfoot(103,R=57),box(103,60,206,634),captop(103,R=62)),
        join(captop(410,L=76),
             path((410,620),(410,142),(410,-16,351,-115,210,-163),
                  (216,-191),(403,-171,513,-57,513,127),(513,620)))))
    # Paired heads and a longer sweep under the right serif than in i + j.
    put('ĳ',519,together(dot(133),dot(380),
        join(head(87),box(87,60,182,420),foot(87,L=67,R=53)),
        join(head(334,reach=60),
             path((334,420),(334,-18),
                  (334,-120,302,-191,251,-191),
                  (233,-191,223,-180,214,-161),
                  (204,-139,190,-127,168,-127),
                  (142,-127,124,-145,124,-172),
                  (124,-208,161,-235,212,-235),
                  (345,-235,429,-148,429,-19),(429,420)))))


def eng(head, foot, arch, narrow_base, narrow_top):
    put('ŋ',584,join(foot(90,R=59),box(90,51,185,425),head(90),
        arch(185,498),
        path((403,95),(403,-16),
             (403,-128,376,-192,325,-192),
             (307,-192,296,-178,288,-160),
             (278,-138,264,-126,243,-126),
             (217,-126,199,-145,199,-171),
             (199,-208,236,-235,286,-235),
             (416,-235,498,-145,498,-19),(498,95))))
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


def historical(head, foot, wing, gniw):
    put('ſ',334,join(foot(95,L=70,R=72),
        path((95,63),(95,468),(18,468),(18,500),(95,514),(95,531),
             (95,675,165,757,262,757),
             (318,757,354,731,354,696),
             (354,668,337,649,311,649),
             (285,649,274,672,265,695),
             (259,710,250,717,237,717),
             (204,717,190,666,190,581),(190,63))))
    # A short k with a wide fork. Take the diagonal a little higher than in k.
    top = (512,-1)
    put('ĸ',560,join(head(90),box(90,51,185,425),foot(90,R=56),
        path((164,213),*gniw(296,(336,420),(164,213),top),
             *wing(497,(387,412),(164,161),top),(164,161)),
        path((218,251),(270,311),
             (351,255,398,169,453,95),
             (482,56,505,33,547,27),(547,0),(427,0),
             (368,67,313,190,218,251))))


# Before j the tail would compete with its ball terminal. Turn back under
# the bowl earlier, keeping the rising tip and all three points of entry.
def before_j(c):
    return glyphname(c) + '.beforej'


def draw_short_hooks():
    # Called after spacing, so these unencoded drawings take the same bearings.
    turn = [(-118,-151,-99,-169,-71,-169),
            (-49,-169,-32,-158,-17,-141),(0,-157),
            (-20,-195,-51,-220,-94,-220),
            (-153,-220,-192,-188,-192,-137)]
    put(before_j('ą'),adv('ą'),join(ink('a'),
        move(path((-44,18),(51,28),
                  (-28,-30,-118,-57,-118,-119),
                  *turn,(-192,-76,-117,-40,-35,14)),440)))
    put(before_j('į'),adv('į'),join(ink('i'),
        move(path((-64,18),(50,18),(50,0),
                  (-39,-39,-118,-61,-118,-119),
                  *turn,(-192,-73,-114,-39,6,17)),204)))
    put(before_j('ų'),adv('ų'),join(u_without_corner(),
        move(path((-88,36),(75,36),(75,23),
                  (-30,-20,-118,-59,-118,-119),
                  *turn,(-192,-68,-88,-37,-88,18)),487)))
