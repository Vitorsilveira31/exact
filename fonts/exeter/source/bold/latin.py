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
s_offset = 6


def breve():
    # A shaded arc with fine, slightly splayed ends.
    return path((-158,736),(-118,746),
                (-102,690,-58,668,-2,668),
                (54,668,94,690,118,746),(158,738),
                (146,626,88,564,-4,564),
                (-94,564,-148,626,-158,736))


def draw_above(marks, centers, dot, accent_ring):
    anchor = dict(centers, C=407, D=348, G=426, H=392, J=206, L=170,
                  R=342, S=302+s_offset, T=351, W=519, Z=340,
                  g=268, h=163, j=157, l=151, r=234, s=246+s_offset, w=411, z=262)
    high = dict(marks,
                MACRON=box(-152,632,152,704),
                BREVE=breve(),
                CARON=move(marks['CIRCUMFLEX'],0,1322,1,-1))
    high['DOT ABOVE'] = dot(0)
    high['RING ABOVE'] = accent_ring(0,686,113,55,44)
    acute = move(marks['ACUTE'],0,0,.87)
    high['DOUBLE ACUTE'] = together(move(acute,-94),move(acute,94))

    for c in above:
        b,mark = unicodedata.normalize('NFD',c)
        name = unicodedata.name(mark).removeprefix('COMBINING ').removesuffix(' ACCENT')
        base = ink(b)
        accent = high[name]
        if b == 'i':
            base = ink('ı')
            accent = move(accent,0,0,{'MACRON':.84, 'BREVE':.86, 'TILDE':.82}[name])
        if b == 'j':
            base = cut(base,box(50,580,260,780))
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


def draw_side():
    # Upright wedge. The round shoulder is above the neighbouring x-height,
    # so ordinary vowels can come close under it. The t has a lower ascender.
    wedge = path((-6,556),(12,700),(17,738,38,758,72,758),
                 (110,758,128,732,116,698),(40,548))
    # Keep the shoulder level with the ascender. Raise the point clear of
    # the head serif of a following u without moving that letter away.
    high = move(wedge,0,105,1,.86)
    put('ď',adv('d')+26,together(ink('d'),move(high,597)))
    put('ľ',adv('l')+30,together(ink('l'),move(high,280)))
    # A shorter point keeps the cut clear of the cross stroke.
    put('ť',adv('t'),together(ink('t'),move(wedge,276,142,1,.82)))
    put('Ľ',adv('L'),together(ink('L'),move(wedge,376,-155,1.06,1.15)))


def comma_below():
    # Start at the cut on the tail, keeping air all around the round end.
    return path((-55,-228),(-16,-202,2,-171,0,-145),
                (-5,-147,-10,-148,-16,-148),
                (-50,-148,-74,-124,-74,-93),
                (-74,-61,-48,-38,-12,-38),
                (36,-38,68,-68,68,-118),
                (68,-177,24,-226,-42,-248))


def hook():
    # The right corner of a serif is also the start of the downstroke.
    return path((-120,25),(0,25),(0,0),
                (-62,-32,-104,-70,-104,-112),
                (-104,-144,-84,-164,-52,-164),
                (-26,-164,-4,-152,14,-134),(36,-156),
                (10,-202,-34,-230,-86,-230),
                (-162,-230,-212,-192,-212,-130),
                (-212,-70,-150,-24,-72,9))


# The turn and the upward cut are common to ą, ę, Ų and ų.
round_turn = ((-62,-146,-42,-164,-10,-164),
              (16,-164,38,-152,56,-134),(78,-156),
              (52,-202,8,-230,-44,-230),
              (-120,-230,-170,-192,-170,-130))


def round_hook():
    # Set further inside a curved terminal, with a sloping entry to the bowl.
    return path((-84,27),(50,34),
                (-24,-14,-62,-68,-62,-112),
                *round_turn,
                (-170,-70,-110,-22,-48,12))


def u_without_corner():
    # Keep the upper bracket through the cut at the tip. Both ogoneks
    # replace the sloping underside, all the way back to the stem.
    return cut(ink('u'),box(400,-15,632,22))


def draw_below(cedilla):
    for b,c,x in [('A','Ą',748),('I','Į',318),('i','į',287),('E','Ę',618)]:
        put(c,adv(b),join(ink(b),move(hook(),x)))
    for b,c,x in [('a','ą',480),('e','ę',380),('U','Ų',486)]:
        put(c,adv(b),join(ink(b),move(round_hook(),x)))

    put('ų',adv('u'),join(u_without_corner(),
        move(path((-124,42),(82,42),(82,22),
                  (-16,-12,-62,-64,-62,-112),
                  *round_turn,(-170,-72,-124,-34,-124,17)),546)))

    # Use the same cedilla as in Ç and ç. Centre its neck on the stroke.
    for b,c,x in [('S','Ş',290+s_offset),('s','ş',228+s_offset),('T','Ţ',342),('t','ţ',220)]:
        put(c,adv(b),join(ink(b),move(cedilla,x)))

    comma = comma_below()
    for c,x in [('Ģ',424),('Ķ',374),('ķ',290),('Ļ',302),('ļ',152),
                ('Ņ',382),('ņ',326),('Ŗ',352),('ŗ',170),('Ș',300+s_offset),
                ('ș',246+s_offset),('Ț',352),('ț',228)]:
        b = unicodedata.normalize('NFD',c)[0]
        put(c,adv(b),together(ink(b),move(comma,x)))
    # Above the g the comma turns to the right, like a small opening quote.
    put('ģ',adv('g'),together(ink('g'),move(comma,268,534,-1,-1)))


def barred_ascender(b, x, bar, reach=56, shoulder=636, tip=682):
    # Give the flag a shorter, higher bracket. Its lower curve on the
    # ordinary ascender would run straight into the cross stroke.
    base = cut(ink(b),box(x-90,560,x+160,760))
    flag = path((x,540),(x,shoulder),
                (x,tip-22,x-12,tip-9,x-reach,tip),(x-reach,tip+30),
                (x-14,tip+37,x+92,735,x+130,746),(x+146,746),(x+146,540))
    return join(base,flag,bar)


def barred():
    put('Đ',adv('Ð'),ink('Ð'))
    dx = 0
    put('đ',630+dx,barred_ascender('d',396+dx,box(318+dx,564,626+dx,616),
                                  reach=52,shoulder=650,tip=690))
    put('ħ',648,barred_ascender('h',76,box(4,562,336,614)))
    put('Ħ',832,move(join(ink('H'),box(-6,484,790,542)),24))
    put('Ŧ',adv('T'),join(ink('T'),box(140,300,562,358)))
    put('ŧ',adv('t'),join(ink('t'),box(4,262,336,316)))
    put('ł',360,move(join(ink('l'),
        path((-20,270),(322,448),(322,372),(-20,194))),29))
    put('Ł',660,move(join(ink('L'),
        path((-14,306),(410,512),(410,432),(-14,226))),24))
    put('Ŀ',adv('L'),together(ink('L'),move(ink('·'),338,76)))
    put('ŀ',484,together(ink('l'),move(ink('·'),238)))


def schwas():
    # A little more air below the cross stroke than a turned e would give.
    # The light end rises from the beak on the left, as in the capital C.
    put('ə',556,cut(
        path((378,256),(378,382,308,461,208,461),
              (146,461,98,427,58,364),(35,381),
              (80,472,154,524,266,524),
              (420,524,522,426,522,276),
              (522,118,408,-12,252,-12),
              (110,-12,34,82,34,228),(34,256)),
        path((377,210),(162,210),
              (164,114,210,40,286,40),
              (342,40,372,110,377,210))))
    put('Ə',762,cut(
        path((542,336),(532,520,448,649,306,649),
             (206,649,134,600,98,504),(60,511),
             (70,560,78,618,81,664),(146,696,222,710,316,710),
             (564,710,724,576,724,369),
             (724,140,574,-14,362,-14),
             (162,-14,38,112,38,314),(38,336)),
        path((542,274),(214,273),
             (218,134,284,47,404,47),
             (492,47,538,138,542,274))))


def eszett(capfoot):
    # Broad arch, abrupt turn into the diagonal and a low, open S terminal.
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
             (532,46,568,84,568,142),
             (568,222,492,276,336,338),
             (336,394),(508,590),
             (476,628,436,648,388,648),
             (302,648,252,580,252,434),(252,72))))


def dutch(head, foot, capfoot, captop, dot):
    # Shorten the inward serifs to fit the two capitals close together.
    # Keep the longer return under the foot of I.
    put('Ĳ',712,together(
        join(capfoot(92,R=50),box(92,60,252,634),captop(92,R=54)),
        join(captop(450,L=66),
             path((450,620),(450,146),(450,-8,396,-108,244,-158),
                  (252,-195),(474,-174,610,-58,610,130),(610,620)))))
    # Paired heads and a longer sweep under the right serif than in i + j.
    put('ĳ',582,together(dot(149),dot(431),
        join(head(78),box(78,60,224,420),foot(78,L=60,R=46)),
        join(head(360,reach=54),
             path((360,420),(360,-14),
                  (360,-118,330,-184,284,-184),
                  (266,-184,256,-172,246,-152),
                  (235,-128,216,-112,188,-112),
                  (155,-112,132,-136,132,-170),
                  (132,-214,174,-246,236,-246),
                  (404,-246,506,-152,506,-10),(506,420)))))


def eng(head, foot, arch, narrow_base, narrow_top):
    put('ŋ',650,join(foot(80,R=49),box(80,51,226,425),head(80),
        arch(226,574),
        path((428,95),(428,-14),
             (428,-118,402,-184,356,-184),
             (338,-184,328,-172,318,-152),
             (307,-128,290,-112,262,-112),
             (229,-112,206,-136,206,-170),
             (206,-214,246,-246,308,-246),
             (474,-246,574,-150,574,-14),(574,95))))
    # Follow N down to the diagonal. Gain weight as the stem turns below it.
    put('Ŋ',766,join(narrow_base(108,72),narrow_top(600,72),
        path((26,696),(274,696),(600,202),(600,600),(672,600),
              (672,29),(672,-142,572,-246,422,-246),
              (334,-246,278,-210,278,-152),
              (278,-116,304,-90,342,-90),
              (376,-90,394,-114,410,-144),
              (422,-168,434,-180,454,-180),
              (512,-180,564,-104,572,10),
              (180,544),(180,121),(108,121),
              (108,566),(108,628,92,647,26,659))))


def historical(head, foot, wing, gniw):
    put('ſ',370,join(foot(84,L=62,R=60),
        path((84,63),(84,456),(12,456),(12,494),(84,512),(84,531),
             (84,677,161,759,277,759),
             (345,759,387,728,387,686),
             (387,653,366,629,335,629),
             (305,629,295,658,286,680),
             (279,698,269,708,255,708),
             (234,708,230,666,230,586),
             (230,63))))
    # A short k with a wide fork. Take the diagonal a little higher than in k.
    top = (512,-1)
    a,b,c,d = ((206,214),(378,420),(460,412),(206,138))
    leg = [(254,234),(326,326),
         (414,268,466,174,522,98),
         (552,58,574,38,616,34),(616,0),(438,0),
         (376,72,328,182,254,234)]
    put('ĸ',628,join(head(80),box(80,51,226,425),foot(80,R=44),
        path(a,*gniw(350,b,a,top),
             *wing(566,c,d,top),d),
        path(*leg)))


# Before j the tail would compete with its ball terminal. Turn back under
# the bowl earlier, keeping the rising tip and all three points of entry.
def before_j(c):
    return glyphname(c) + '.beforej'


def draw_short_hooks():
    # Called after spacing, so these unencoded drawings take the same bearings.
    turn = [(-98,-148,-80,-164,-52,-164),
            (-30,-164,-12,-152,4,-134),(26,-156),
            (2,-202,-38,-230,-86,-230),
            (-156,-230,-202,-192,-202,-132)]
    put(before_j('ą'),adv('ą'),join(ink('a'),
        move(path((-66,22),(62,32),
                  (-12,-26,-98,-54,-98,-114),
                  *turn,(-202,-72,-126,-38,-44,14)),462)))
    put(before_j('į'),adv('į'),join(ink('i'),
        move(path((-74,22),(51,22),(51,0),
                  (-32,-38,-98,-58,-98,-114),
                  *turn,(-202,-68,-122,-38,0,20)),238)))
    put(before_j('ų'),adv('ų'),join(u_without_corner(),
        move(path((-124,42),(82,42),(82,22),
                  (-20,-18,-98,-56,-98,-114),
                  *turn,(-202,-66,-124,-34,-124,17)),548)))
