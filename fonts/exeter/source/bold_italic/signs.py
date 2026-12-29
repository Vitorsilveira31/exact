"""Editorial, scientific, and monetary signs for Exeter Italic.

Everything here is leaned with the letters at the end of the build. The marks of plus,
minus and equals already lean, and the other operators follow them. An arrow says where
to look, so all four stay upright. The figure eight of infinity takes half of the slope.
"""
from drawing import adv, box, cut, ink, join, move, oval, path, put, stronger, together


def punctuation(marks, cedilla, chevron, percent_ring, still):
    for c in '‐\u00ad':
        put(c,adv('-'),ink('-'))
    put('―',1048,box(24,234,1024,302))
    put('¦',290,together(box(106,-210,184,180),box(106,358,184,748)))
    put('¨',408,move(marks['DIAERESIS'],204))
    put('´',352,move(marks['ACUTE'],170))
    put('¯',372,move(still(box(-152,632,152,704),668,.25),186))
    put('¸',342,move(cedilla,152))

    put('‹',278,chevron)
    put('›',278,move(chevron,278,0,-1,1))
    put('‚',adv(','),ink(','))
    put('„',493,together(ink(','),move(ink(','),217)))
    # A prime is slanted already. It turns only a little more.
    prime = still(path((32,424),(100,712),(226,712),(82,408)),560,.7)
    put('′',258,prime)
    put('″',462,together(prime,move(prime,204)))
    put('‰',1278,together(ink('%'),move(percent_ring,898,-362)))

    # Keep the two terminals of the double dagger at the height of the single.
    lower = path((88,160),(128,160,180,144,250,144),
                 (320,144,372,160,412,160),
                 (446,160,466,138,466,110),(466,82,446,60,412,60),
                 (372,60,320,76,250,76),(180,76,128,60,88,60),
                 (54,60,34,82,34,110),(34,138,54,160,88,160))
    put('‡',adv('†'),join(ink('†'),lower))

    put('¶',682,join(
        path((338,-176),(338,208),
             (150,208,30,300,30,446),
             (30,604,156,696,352,696),(652,696),(652,659),
             (582,649,568,632,568,568),(568,-176),(484,-176),
             (484,640),(424,640),(424,-176)),
        box(284,-182,624,-134)))


def small_letters():
    # The small raised letters share a writing line and a fine rule.
    for c,b,w in [('ª','a',393),('º','o',376)]:
        put(c,w,together(move(stronger(ink(b),18),13,348,.60,.60),
                         box(31,226,w-32,278)))
    put('№',1104,together(move(ink('N'),0,0,.95),
        move(stronger(ink('o'),18),745,255,.57,.595),
        box(765,140,1050,196)))


def micro(entry, descender, arch, stem, leave):
    # u, with the first stroke carried down like that of p.
    put('µ',627,join(entry(78),descender(78,362),move(arch(138,474),552,512,-1,-1),
                     stem(414,140,512),leave(414)))


def operators(wave, still):
    put('¬',632,join(ink('−'),box(492,96,582,347)))
    put('±',632,together(join(box(50,332,582,420),box(272,146,360,606)),
                         box(50,0,582,86)))
    put('≠',632,join(ink('='),path((134,-14),(402,618),(498,618),(230,-14))))
    put('≈',632,together(move(wave,37,350,1.12,.94),
                         move(wave,37,142,1.12,.94)))
    put('≤',632,together(path((54,346),(54,424),(576,650),(576,556),
                              (180,385),(576,214),(576,120)),
                         box(54,-44,576,42)))
    put('≥',632,move(ink('≤'),632,0,-1,1))

    # Markedly contrasting strokes in the crossing, like a horizontal eight.
    put('∞',892,still(cut(
        path((30,291),(30,428,130,522,262,522),
             (348,522,404,470,458,402),
             (510,468,566,522,656,522),
             (778,522,862,434,862,315),
             (862,176,762,82,632,82),
             (546,82,490,134,436,202),
             (384,136,328,82,238,82),
             (114,82,30,172,30,291)),
        path((126,312),(126,230,174,178,246,178),
             (302,178,344,216,384,272),
             (332,348,286,424,218,424),
             (160,424,126,376,126,312)),
        path((766,292),(766,374,718,426,646,426),
             (590,426,548,388,508,332),
             (560,256,606,180,674,180),
             (732,180,766,228,766,292))),302,.5))


def arrows(still):
    # Let the head open into the shaft with a slight curve. All four arrows
    # use one head, with a little less length on the verticals.
    right = path((44,256),(640,256),
                 (592,220,542,166,512,106),(568,70),
                 (646,166,728,232,824,276),(824,328),
                 (728,372,646,438,568,534),(512,498),
                 (542,438,592,384,640,348),(44,348))
    # Taking back the whole slope about the middle of the x-height, where the letters
    # are leaned, leaves an arrow exactly as it is drawn.
    put('→',868,still(right,256,1))
    put('←',868,still(move(right,868,0,-1,1),256,1))
    up = move(right,618,-104,0,0,-1,.936)
    put('↑',632,still(up,256,1))
    put('↓',632,still(move(up,0,604,1,-1),256,1))


def cent():
    # The lowercase c, a little larger and seated on the baseline of the
    # figures. At their full height it would read as a cedi sign.
    return join(move(ink('c'),8,0,1.06,1.1),path((202,-96),(256,-96),(343,672),(289,672)))


def rupee():
    # There is no stem to show the slope, and the leg runs against it. So the leg falls
    # steeply, its foot stays under the bowl, and the whole sign leans a little more.
    return move(join(
        path((36,593),(60,654),(593,654),(567,593)),
        path((36,468),(60,523),(574,523),(550,468)),
        path((86,622),(163,610),
             (262,596,310,562,310,478),
             (310,392,242,348,126,348),(58,348),(58,296),
             (91,288,124,286,153,286),
             (229,196,287,92,349,32),
             (381,1,416,-12,456,-12),
             (508,-12,548,11,580,52),(561,72),
             (544,57,531,52,516,52),
             (488,52,462,78,425,128),
             (375,195,336,252,295,303),
             (406,328,463,389,463,477),
             (463,555,422,602,347,622))),-16,0,1,1,.05)


def ruble(foot):
    return cut(join(foot(118,148,L=68,R=84,h=114,d=45),
        box(118,60,266,580),
        path((48,654),(350,654),
             (538,654,640,590,640,480),
             (640,342,520,258,338,258),(18,258),(18,316),
             (155,316),(155,535),(118,535),
             (118,590,104,608,48,618)),
        box(18,140,468,196)),
        path((266,316),(326,316),
             (438,316,487,362,487,450),
             (487,550,430,598,320,598),(266,598)))


def lira(captop):
    # Stem, bars and curve all meet in a small space, so each is lighter than in ₽.
    return join(captop(130,130,y=654,L=66,R=66),
        path((130,605),(130,-10),
             (404,-10,590,122,614,354),(515,354),
             (495,202,404,102,260,62),(260,605)),
        path((16,368),(16,425),(447,596),(447,539)),
        path((16,244),(16,301),(447,472),(447,415)))


def shekel(foot):
    # Keep brackets on the light outer posts. Flat ends on the inside
    # strokes leave three equal passages of white through the middle.
    arch = join(foot(86,88,L=58,R=52,h=127,d=44),
        path((86,70),(86,512),
             (86,580,72,602,24,612),(24,654),(352,654),
             (518,654,614,580,614,442),(614,184),(484,184),(484,428),
             (484,540,436,596,338,596),(174,596),(174,70)))
    return together(arch,move(arch,880,654,-1,-1))


def hryvnia():
    return join(
        path((56,510),(76,618,166,666,296,666),
             (450,666,540,600,540,498),
             (540,388,448,330,332,274),
             (238,228,201,200,201,148),
             (201,86,244,46,318,46),
             (400,46,458,90,494,180),(532,170),
             (522,124,514,70,510,32),
             (456,2,380,-14,304,-14),
             (144,-14,50,48,50,150),
             (50,256,128,318,246,376),
             (344,424,390,456,390,512),
             (390,574,350,610,278,610),
             (204,610,144,574,94,496)),
        box(22,360,574,414),box(22,236,574,290))


def bitcoin():
    # Set the capital B at figure height. The paired ticks stop at the bowls.
    return join(move(ink('B'),12,0,.94,.94),
                box(210,631,282,762),box(366,631,438,762),
                box(210,-108,282,24),box(366,-108,438,24))


def currencies(foot, captop):
    put('¢',553,cent())
    # The ring has the thick and thin of an o, and leans as the figures do.
    put('¤',658,move(join(cut(oval(73,80,567,570),oval(170,149,470,501)),
        path((22,574),(70,622),(204,488),(156,440)),
        path((22,76),(70,28),(204,162),(156,210)),
        path((618,574),(570,622),(436,488),(484,440)),
        path((618,76),(570,28),(436,162),(484,210))),9))
    put('₹',627,rupee())
    put('₽',670,ruble(foot))
    put('₺',644,lira(captop))
    put('₩',984,join(move(ink('W'),25,0,.908,.94),
        box(24,350,960,404),box(24,228,960,282)))
    put('₪',880,shekel(foot))
    put('₴',596,hryvnia())
    put('₦',759,join(move(ink('N'),14,0,.945,.94),
        box(20,354,739,408),box(20,232,739,286)))
    put('₫',590,together(move(ink('đ'),7,0,.94,.884),box(34,-104,560,-50)))
    put('₿',690,bitcoin())
