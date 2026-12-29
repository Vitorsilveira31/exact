"""Editorial, scientific, and monetary signs for Exeter Italic.

Everything here is leaned with the letters at the end of the build. The marks of plus,
minus and equals already lean, and the other operators follow them. An arrow says where
to look, so all four stay upright. The figure eight of infinity takes half of the slope.
"""
from drawing import adv, box, cut, ink, join, move, oval, path, put, stronger, together


def punctuation(marks, cedilla, chevron, percent_ring, still):
    for c in '‐\u00ad':
        put(c,adv('-'),ink('-'))
    put('―',1048,box(24,246,1024,288))
    put('¦',290,together(box(124,-210,166,180),box(124,358,166,748)))
    put('¨',360,move(marks['DIAERESIS'],180))
    put('´',330,move(marks['ACUTE'],165))
    put('¯',340,move(still(box(-134,640,134,692),666,.25),170))
    put('¸',330,move(cedilla,150))

    put('‹',265,chevron)
    put('›',265,move(chevron,265,0,-1,1))
    put('‚',adv(','),ink(','))
    put('„',426,together(ink(','),move(ink(','),178)))
    # A prime is slanted already. It turns only a little more.
    prime = still(path((38,427),(118,707),(207,707),(72,415)),560,.7)
    put('′',232,prime)
    put('″',402,together(prime,move(prime,170)))
    put('‰',1166,together(ink('%'),move(percent_ring,818,-360)))

    # Keep the two terminals of the double dagger at the height of the single.
    lower = path((88,145),(124,145,172,133,236,133),
                 (300,133,348,145,384,145),
                 (412,145,428,130,428,110),(428,90,412,75,384,75),
                 (348,75,300,87,236,87),(172,87,124,75,88,75),
                 (60,75,44,90,44,110),(44,130,60,145,88,145))
    put('‡',adv('†'),join(ink('†'),lower))

    put('¶',606,join(
        path((325,-176),(325,215),
             (152,215,38,305,38,449),
             (38,602,152,696,328,696),(580,696),(580,668),
             (514,657,500,640,500,572),(500,-176),(442,-176),
             (442,649),(389,649),(389,-176)),
        box(279,-182,544,-147)))


def small_letters():
    # The small raised letters share a writing line and a fine rule.
    for c,b,w in [('ª','a',344),('º','o',330)]:
        put(c,w,together(move(stronger(ink(b),15),12,350,.62,.59),
                         box(26,240,w-30,278)))
    put('№',1020,together(move(ink('N'),0,0,.95),
        move(stronger(ink('o'),15),695,258,.58,.585),
        box(704,157,958,196)))


def micro(entry, descender, arch, stem, leave):
    # u, with the first stroke carried down like that of p.
    put('µ',551,join(entry(78),descender(78,362),move(arch(170,474),552,512,-1,-1),
                     stem(382,140,512),leave(382)))


def operators(wave, still):
    put('¬',632,join(ink('−'),box(523,96,577,329)))
    put('±',632,together(join(box(55,340,577,394),box(289,146,343,588)),
                         box(55,22,577,76)))
    put('≠',632,join(ink('='),path((186,-6),(388,610),(446,610),(244,-6))))
    put('≈',632,together(move(wave,37,339,1.12,.93),
                         move(wave,37,152,1.12,.93)))
    put('≤',632,together(path((61,361),(61,407),(559,617),(559,559),
                              (138,384),(559,209),(559,151)),
                         box(61,-6,559,48)))
    put('≥',632,move(ink('≤'),632,0,-1,1))

    # Markedly contrasting strokes in the crossing, like a horizontal eight.
    put('∞',882,still(cut(
        path((44,291),(44,416,136,503,254,503),
             (340,503,401,445,456,370),
             (507,443,562,503,649,503),
             (760,503,838,420,838,313),
             (838,188,746,101,628,101),
             (542,101,481,159,426,234),
             (375,161,320,101,233,101),
             (122,101,44,184,44,291)),
        path((107,315),(107,223,162,163,240,163),
             (300,163,350,207,397,275),
             (339,363,285,436,211,436),
             (147,436,107,385,107,315)),
        path((775,289),(775,381,720,441,642,441),
             (582,441,532,397,485,329),
             (543,241,597,168,671,168),
             (735,168,775,219,775,289))),302,.5))


def arrows(still):
    # Let the head open into the shaft with a slight curve. All four arrows
    # use one head, with a little less length on the verticals.
    right = path((48,275),(682,275),
                 (630,236,575,177,541,116),(576,94),
                 (645,179,726,240,820,284),(820,320),
                 (726,364,645,425,576,510),(541,488),
                 (575,427,630,368,682,329),(48,329))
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
    return join(move(ink('c'),10,0,1.08,1.1),path((208,-92),(244,-92),(316,668),(280,668)))


def rupee():
    # There is no stem to show the slope, and the leg runs against it. So the leg falls
    # steeply, its foot stays under the bowl, and the whole sign leans a little more.
    return move(join(
        path((46,612),(64,654),(541,654),(521,612)),
        path((46,487),(64,526),(528,526),(509,487)),
        path((87,625),(167,615),
             (273,602,322,568,322,478),
             (322,385,259,340,131,340),(65,340),(65,303),
             (100,294,139,292,173,292),
             (240,206,294,108,340,48),
             (372,6,404,-12,444,-12),
             (484,-12,516,8,542,44),(527,60),
             (512,46,500,40,487,40),
             (460,40,434,66,396,118),
             (348,184,304,248,264,305),
             (372,327,426,388,426,481),
             (426,553,387,605,317,625))),-16,0,1,1,.05)


def ruble(foot):
    return cut(join(foot(125,97,L=75,R=100,h=111,d=36),
        box(125,60,222,580),
        path((50,654),(330,654),
             (499,654,595,590,595,481),
             (595,350,483,269,316,269),(21,269),(21,314),
             (155,314),(155,535),(125,535),
             (125,599,111,616,50,626)),
        box(21,159,445,201)),
        path((222,314),(309,314),
             (424,314,488,363,488,460),
             (488,564,423,610,307,610),(222,610)))


def lira(captop):
    # Stem, bars and curve all meet in a small space, so each is lighter than in ₽.
    return join(captop(135,87,y=654,L=70,R=77),
        path((135,605),(135,-9),
             (377,-9,546,126,567,351),(505,351),
             (484,190,384,74,222,40),(222,605)),
        path((26,384),(26,422),(425,575),(425,537)),
        path((26,266),(26,304),(425,457),(425,419)))


def shekel(foot):
    # Keep brackets on the light outer posts. Flat ends on the inside
    # strokes leave three equal passages of white through the middle.
    arch = join(foot(96,62,L=68,R=62,h=127,d=35),
        path((96,70),(96,518),
             (96,593,82,616,28,627),(28,654),(333,654),
             (472,654,551,582,551,445),(551,188),(465,188),(465,428),
             (465,550,412,611,313,611),(158,611),(158,70)))
    return together(arch,move(arch,820,654,-1,-1))


def hryvnia():
    return join(
        path((64,515),(83,619,165,666,282,666),
             (416,666,499,602,499,504),
             (499,401,416,344,301,288),
             (202,240,160,203,160,142),
             (160,74,213,33,296,33),
             (383,33,439,76,475,160),(503,152),
             (495,112,487,64,484,31),
             (436,4,361,-12,293,-12),
             (149,-12,61,48,61,151),
             (61,242,129,302,244,360),
             (350,413,400,447,400,509),
             (400,579,354,623,274,623),
             (197,623,140,584,92,504)),
        box(28,367,532,403),box(28,251,532,287))


def bitcoin():
    # Set the capital B at figure height. The paired ticks stop at the bowls.
    return join(move(ink('B'),12,0,.94,.94),
                box(202,631,250,759),box(341,631,389,759),
                box(202,-105,250,24),box(341,-105,389,24))


def currencies(foot, captop):
    put('¢',492,cent())
    # The ring has the thick and thin of an o, and leans as the figures do.
    put('¤',650,move(join(cut(oval(87,94,553,556),oval(150,142,490,508)),
        path((39,573),(72,606),(192,486),(159,453)),
        path((39,77),(72,44),(192,164),(159,197)),
        path((601,573),(568,606),(448,486),(481,453)),
        path((601,77),(568,44),(448,164),(481,197))),10))
    put('₹',594,rupee())
    put('₽',632,ruble(foot))
    put('₺',606,lira(captop))
    put('₩',917,join(move(ink('W'),25,0,.908,.94),
        box(28,355,889,391),box(28,248,889,284)))
    put('₪',820,shekel(foot))
    put('₴',561,hryvnia())
    put('₦',712,join(move(ink('N'),14,0,.945,.94),
        box(25,359,687,396),box(25,252,687,289)))
    put('₫',534,together(move(ink('đ'),6,0,.95,.884),box(44,-91,496,-49)))
    put('₿',638,bitcoin())
