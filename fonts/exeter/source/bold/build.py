"""Draw Exeter in a 1000-unit design square. Run from the project root."""
import math
import sys
import unicodedata
from drawing import *
from drawing import po
from spacing import accents, pairs, context_pairs
import latin
from figures import draw_figures
import signs
from fontTools.fontBuilder import FontBuilder
from fontTools.feaLib.builder import addOpenTypeFeaturesFromString

# Shared landmarks
X, CAP, ASC, DESC = 512, 696, 746, -220
ST, CS = 146, 160
def build(features='',out='font.ttf'):
    fb = FontBuilder(1000,isTTF=True)
    fb.setupGlyphOrder(list(drawings))
    fb.setupCharacterMap(encoding)
    glyphs = {n: convert(p) for n,(_,p) in drawings.items()}
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({n:(w,getattr(glyphs[n],'xMin',0))
                               for n,(w,_) in drawings.items()})
    fb.setupHorizontalHeader(ascent=960, descent=-250,lineGap=0)
    fb.setupNameTable(dict(familyName="Exeter",styleName="Bold",
                           uniqueFontIdentifier="1.000;Exeter-Bold",
                           fullName="Exeter Bold",psName="Exeter-Bold",
                           version="Version 1.000"))
    fb.setupOS2(version=4,sTypoAscender=960,sTypoDescender=-250,sTypoLineGap=0,
                usWinAscent=960,usWinDescent=250,sxHeight=X,sCapHeight=CAP,
                usWeightClass=700,usWidthClass=5,fsSelection=160,
                fsType=0,achVendID='    ',
                ySubscriptXSize=660,ySubscriptYSize=660,ySubscriptYOffset=145,
                ySuperscriptXSize=660,ySuperscriptYSize=660,ySuperscriptYOffset=340,
                yStrikeoutPosition=278,yStrikeoutSize=46)
    fb.setupPost(underlinePosition=-110,underlineThickness=48)
    fb.setupMaxp()
    fb.font['head'].created=fb.font['head'].modified=3870633600
    fb.font['head'].macStyle=1
    fb.font.recalcTimestamp=False
    if features:
        addOpenTypeFeaturesFromString(fb.font, features)
    fb.save(out)

put('.notdef',550,cut(box(70,0,480,CAP),box(134,64,416,CAP-64)))
put(' ',228,po.Path())

# Brackets and entry strokes. The corner at the tip catches a little extra light.
def foot(x,w=ST,y=0,L=60,R=60,h=104,d=43):
    # The left bracket turns a little later. The right opens out earlier.
    z=x+w
    e=d-8
    return path((x,y+h+5),
                (x,y+h*.47,x-L*.19,y+e+11,x-L,y+e),
                (x-L,y),(z+R,y),(z+R,y+e),
                (z+R*.21,y+e+13,z,y+h*.59,z,y+h+24))

def head(x,w=ST,y=X+14,reach=60):
    z=x+w
    return path((x,y-166),(x,y-112,x-reach*.16,y-90,x-reach,y-80),
                (x-reach,y-47),
                (x-12,y-36,z-58,y-18,z-16,y),(z,y),
                (z,y-159))

def corner(x,tip=20):
    """Entry to the stem of N, M, P or R."""
    return [(x,566),(x,628,x-(x-tip)*.19,648,tip,659)]

LOW,XTOP,CTOP=(0,1),(X,-1),(CAP,-1)

def wing(tip,near,far,stand,h=112,e=35):
    """A serif on a slanted stroke, from its tip to where it has become the stroke.

    near and far are two points on that edge of the stroke. The bracket ends
    exactly along the edge, so the stroke stays straight and does not bend."""
    edge,up=stand
    m=(near[0]-far[0])/(near[1]-far[1])
    on=lambda v: near[0]+(edge+up*v-near[1])*m
    x=on(e)
    L=tip-x
    if (on(h)-x)*L>0:       # the stroke leans over the serif
        a,b,c=.74,.23,.49
    else:                   # it leans away, and needs only a short turn
        a,b,c,h=.74,.15,.48,h*.92/(1+.35*abs(m))
    return [(tip,edge),(tip,edge+up*e),(x+L*a,edge+up*(e+3)),
            (x+L*b,edge+up*(e+9),on(h*c),edge+up*h*c,on(h),edge+up*h)]

def gniw(*a,**k):
    """The same serif drawn from the stroke to its tip."""
    t,u,v,(a1,b1,a2,b2,a3,b3)=wing(*a,**k)
    return [(a3,b3),(a2,b2,a1,b1,*v),u,t]
CAPW=dict(h=130,e=37)

def capfoot(x,w=CS,y=0,L=68,R=68):
    return foot(x,w,y,L,R,122,45)

def captop(x,w=CS,y=CAP,L=68,R=68):
    return move(capfoot(x,w,0,L,R),0,y,1,-1)

def post(x,w=CS,y=0,t=CAP,L=68,R=68):
    return join(box(x,y+44,x+w,t-44),capfoot(x,w,y,L,R),captop(x,w,t,L,R))

# Open the arch roofs, counters and lower turn of n, h, m, u and ŋ
# while keeping warm, sturdy stem joins.
def arch(x,r,w=ST,drop=0):
    # A deep fork, a quick upstroke, then a long turn down the outside.
    z=r-w
    inset=(342-(r-x))*.50
    outside = [(x-12,372-drop),
               (x+34,466-drop,x+98-inset,524,x+178-inset,524),
               (r-56+inset*.45,524,r,466,r,344)]
    inside = [(z,348),
              (z,430,z-26+inset*.5,474,z-78+inset,474),
              (x+54-inset*.6,474,x+24,400,x-12,306-drop)]
    return path(*outside,(r,65),(z,65),*inside)

def n():
    x,r=78,572
    return join(foot(x,R=49),box(x,51,x+ST,425),head(x),
                arch(x+ST,r),foot(r-ST,L=50))
put('n',648,n())

# Leave the sides as strong as the n stems. The extra width goes inside
# the bowl, with the white turning earlier on the left than on the right.
bowl_width = 0

def small_round():
    outside = [(34,233),(34,404,150,524,312,524),
         (466,524,560,430,560,280),
         (560,108,442,-12,284,-12),
         (132,-12,34,82,34,233)]
    inside = [(186,288),(186,154,238,45,328,45),
         (389,45,408,124,408,224),
         (408,357,358,467,272,467),
         (206,467,186,388,186,288)]
    return cut(path(*outside),path(*inside))
put('o',594+bowl_width,small_round())

put('H',784,
    join(post(90),post(534),
         box(181,328,560,390)))

def capital_round():
    return cut(path((38,321),(38,544,194,710,416,710),
                    (620,710,750,570,750,375),
                    (750,150,592,-14,374,-14),
                    (170,-14,38,126,38,321)),
               path((212,388),(212,204,290,46,428,46),
                    (532,46,576,157,576,308),
                    (576,491,498,650,362,650),
                    (262,650,212,540,212,388)))
put('O',787,capital_round())

# Let the bowl rise to a fine join at the stem. Keep the curve of
# the bowl and the crown together in both a and æ.
def a_tip():
    # The drop hangs slightly to the left of the narrowest part of the stroke.
    return ([(110,356),(72,356,45,382,45,417),(45,477,138,524,268,524)],
            [(212,473,194,450,184,414),
             (174,376,151,356,110,356)])

def toe():
    return [(476,144),(475,82,482,53,505,53),(520,53,531,64,544,82),
            (559,67),(533,16,495,-12,443,-12)]

def a_bowl():
    return [(28,215,98,268,211,305),(269,324,305,340,342,366)]

def a_eye():
    return [(342,325),(298,304,264,292,231,276),(175,249,149,211,149,151)]

def a_crown():
    return [(342,370),(342,438,306,473,248,473)]

def small_a():
    tip,back=a_tip()
    return cut(path(*tip,
                    (410,524,480,461,480,344),
                    *toe(),
                    (389,-12,358,18,348,69),
                    (296,14,239,-12,170,-12),
                    (85,-12,28,42,28,129),
                    *a_bowl(),*a_crown(),*back),
               path(*a_eye(),
                    (149,84,186,40,242,40),
                    (282,40,318,64,340,110)))
put('a',560,small_a())

# Lower and trim the level crossbar to open the eye of e, æ and œ,
# keeping the full reach of the lower curve.
def sweep(x=0):
    pts = [(412,51,460,85,498,148),(521,131),(478,40,402,-12,290,-12)]
    return [tuple(v+x*(i%2==0) for i,v in enumerate(p)) for p in pts]

def e_eye(x=0):
    return path((x+178,301),(x+408,301),
                (x+406,400,x+354,476,x+272,476),
                (x+214,476,x+183,404,x+178,301))

def e_bar(x=0):
    # Shared by the three bowls, translated by the width of the join.
    return [(x+522,255),(x+177,255),(x+177,134,x+248,51,x+348,51)]

def small_e():
    bar, start, turn = e_bar()
    return cut(path(start,turn,*sweep(),
                    (136,-12,34,86,34,236),
                    (34,394,148,524,304,524),
                    (446,524,522,430,522,284),bar),
               e_eye())
put('e',556,small_e())

# Carry weight out to the beaks and let the inside curves turn
# farther into each end of the stroke.
def small_s():
    return path(*[(32,157),(65,165),
         (101,82,162,37,244,37),
         (313,37,357,68,357,111),
         (357,154,312,174,214,207),
         (104,244,42,289,42,373),
         (42,465,125,524,248,524),
         (310,524,369,512,418,490),
         (422,453,431,405,442,367),(409,359),
         (374,435,318,475,240,475),
         (186,475,150,449,150,413),
         (150,374,202,354,297,323),
         (412,285,474,239,474,154),
         (474,54,380,-12,241,-12),
         (163,-12,104,3,56,26),
         (52,70,44,116,32,157)])
put('s',510,small_s())

def small_g():
    ear = [(442,494,478,512,512,524),
         (532,531,550,521,552,502),
         (554,483,542,469,518,463),
         (492,457,466,454,437,457)]

    # Tuck in the turn under the bowl. Let the return across the loop run
    # from the thin end of the link into the full, high right shoulder.
    waist = [(472,425,490,392,490,356),
         (490,252,398,172,264,172),
         (232,172,206,175,184,181),
         (156,166,136,146,136,125),
         (136,102,172,94,240,86),
         (326,76,402,64,456,42),
         (514,18,544,-14,544,-58),
         (544,-172,398,-248,228,-248),
         (90,-248,10,-198,10,-120),
         (10,-60,54,-10,122,28),
         (80,40,56,64,56,94),
         (56,132,88,168,142,196),
         (82,222,46,272,46,338)]
    outer=path((46,338),(46,442,142,524,282,524),
               (330,524,370,514,402,494),*ear,*waist)
    top=path(*[(171,364),(171,282,216,220,284,220),
         (340,220,363,268,363,334),
         (363,414,320,474,250,474),
         (196,474,171,428,171,364)])
    lower=path(*[(188,30),(142,0,118,-42,118,-92),
         (118,-154,170,-190,260,-190),
         (354,-190,426,-152,426,-88),
         (426,-44,398,-12,346,4),
         (294,18,244,22,188,30)])
    return cut(outer,top,lower)
put('g',578,small_g())

# Let the white run a little farther along the top stroke of R, B
# and P before it rolls into the shoulder.
def capital_R():
    return cut(join(box(90,50,250,638),capfoot(90),
        path(*[(20,CAP),(312,CAP),(512,CAP,622,630,622,518),
             (622,420,548,356,436,332),
             (512,306,550,236,600,160),
             (654,80,688,50,742,42),(740,0),
             (716,-3,694,-5,666,-5),
             (588,-5,548,22,470,152),
             (396,272,362,302,300,302),(232,302),
             (232,564)],*corner(90))),
        path(*[(250,354),(290,354),(408,354,456,402,456,498),
             (456,594,398,637,290,637),(250,637)]))
put('R',738,capital_R())

# Lowercase. Tall stems have a slightly longer entrance.
def tall(x=76,y=ASC):
    return join(box(x,60,x+ST,y-81),head(x,ST,y,66))

def exit_corner(x,y=-9,reach=60):
    z=x+ST
    return path((x,y+156),(x,y),(x+15,y),
                (x+66,y+14,z+reach-42,y+25,z+reach,y+31),
                (z+reach,y+65),
                (z+13,y+72,z,y+95,z,y+152),(z,y+156))

def dot(x,y=679):
    return oval(x-73,y-73,x+73,y+73,.564)

put('h',644,join(tall(),foot(76,R=49),arch(222,570),foot(424,L=50)))
put('l',303,join(tall(78),foot(78,L=61,R=61)))
idotless=join(head(80),box(80,60,226,420),foot(80,L=61,R=61))
put('i',304,together(dot(151),idotless))

def small_j():
    return together(dot(155),join(head(84),
          path((84,420),(84,-14),
               (84,-118,70,-184,38,-184),
               (22,-184,14,-172,5,-152),
               (-6,-128,-24,-112,-52,-112),
               (-85,-112,-107,-136,-107,-170),
               (-107,-214,-66,-246,-6,-246),
               (128,-246,230,-152,230,-10),(230,419))))
put('j',306,small_j())

def small_m():
    r1, f1, r2, f2 = (551,405,878,732)
    return join(head(78),box(78,51,224,425),foot(78,R=45),
                arch(224,r1),foot(f1,L=44,R=44),
                arch(r1,r2,drop=-5),foot(f2,L=46))
put('m',954,small_m())

def small_u():
    # The turn takes a little longer on the baseline than on the shoulder.
    rx = 422
    bowl = [(74,160),(74,44,132,-12,242,-12),
            (322,-12,388,40,434,122),(434,186),
            (392,106,344,42,290,42),(236,42,220,90,220,192)]
    return join(head(74,ST,524),head(rx,ST,524),
        path((74,420),*bowl,(220,420)),
        box(rx,78,rx+ST,430),exit_corner(rx))
put('u',642,small_u())

# Give the drops on r and f a little more air underneath. Keep the
# reach of the arm, and balance the open side of r with a longer foot.
def flag():
    return path((212,338),(245,451,295,524,360,524),
                (402,524,426,494,426,456),
                (426,422,402,395,367,395),
                (336,395,321,422,296,422),
                (267,422,236,362,212,256))
put('r',456,join(head(78),box(78,51,224,425),foot(78,R=89),flag()))

# A longer turn below a finer cross stroke, with the clipped head left high.
def small_t():
    return path(*[(82,456),(14,456),(14,494),
         (86,516,146,570,172,652),(228,674),(228,512),
         (372,512),(363,456),(228,456),(228,164),
         (228,88,248,52,290,52),(326,52,356,74,380,112),(404,96),
         (366,24,304,-12,230,-12),
         (136,-12,82,36,82,134)])
put('t',400,small_t())

def ef():
    return join(foot(86,L=62,R=74),
        path((86,63),(86,456),(14,456),(14,494),(86,512),(86,530),
             (86,677,163,759,288,759),
             (356,759,399,729,399,689),
             (399,658,379,635,350,635),
             (321,635,312,661,303,682),
             (295,701,285,711,269,711),
             (241,711,232,668,232,585),
             (232,512),
             (368,512),(359,456),(232,456),(232,63)))
put('f',396,ef())

def small_c():
    return path((34,233),
        (34,392,158,524,328,524),
        (424,524,488,482,488,424),
        (488,385,461,358,422,358),
        (381,358,362,388,348,420),
        (334,452,318,466,286,466),
        (216,466,186,386,186,286),
        (186,138,254,54,350,54),
        (403,54,451,86,489,148),(512,131),(469,40,393,-12,281,-12),
        (138,-12,34,90,34,233))
put('c',520,small_c())

def right_bowl(b=True):
    x=76 if b else 78
    z=x+ST
    edge = [(z+48,482,304,524,384,524),
         (502,524,580,432,580,282),
         (580,108,466,-12,290,-12)]
    outside=path((x,402),(z,402),*edge,
        *(([(212,-12,144,2,x,22),(x,110)] if b else
           [(234,-12,196,-4,158,8),(x,8)])))
    white=path(*[(z,330),(z+30,404,272,464,320,464),
         (392,464,428,384,428,248),(428,126,388,45,312,45),
         (268,45,242,64,z,96)])
    return cut(outside,white)

put('b',611+bowl_width,join(tall(),right_bowl()))
put('p',613+bowl_width,join(head(78),box(78,-156,224,440),foot(78,y=DESC,R=66),right_bowl(False)))

# Carry the stem and its two sloping cuts together on the reverse bowl.
d_stem = 396

def left_bowl():
    outside=path(*[(34,231),(34,404,152,524,328,524),
         (404,524,466,508,530,480),
         (530,92),(396,92),(354,22,304,-12,236,-12),
         (112,-12,34,80,34,231)])
    white=path(*[(184,262),(184,134,222,49,294,49),
         (340,49,368,92,396,160),(396,416),
         (376,448,348,467,302,467),
         (222,467,184,384,184,262)])
    return cut(outside,white)

put('d',625,join(tall(d_stem),exit_corner(d_stem),left_bowl()))
put('q',621,join(left_bowl(),
    path((d_stem,432),(d_stem,496),
         (441,496,489,507,525,524),(542,524),
         (542,-161),(d_stem,-161)),
    foot(d_stem,y=DESC,L=64,R=58)))

# Diagonals. The serif brackets follow the angle of the stroke.
# Sharpen the two points and the central ridge of w. Keep the weight
# at the upper serifs and taper the descending strokes into the forks.
def slanted_v():
    fork, right, left = ((321,162),(300,-13),(260,-13))
    return path(*wing(284,(232,425),fork,XTOP),fork,
        *gniw(372,(423,415),fork,XTOP),
        *wing(562,(484,407),right,XTOP),
        right,left,*gniw(2,(76,412),left,XTOP))

def slanted_y():
    tail = [(247,-168,180,-242,88,-242),
           (30,-242,-8,-212,-8,-172),(-8,-138,14,-114,48,-114),
           (76,-114,92,-130,103,-152),(113,-172,124,-180,140,-180),
           (176,-180,224,-106,257,4)]
    inner=tail[-1][-2:]
    fork = (323,162)
    return path(*wing(284,(232,425),fork,XTOP),fork,
        *gniw(374,(423,415),fork,XTOP),
        *wing(562,(485,407),(299,-38),XTOP),
        (299,-38),*tail,*gniw(2,(76,412),inner,XTOP))

def slanted_w():
    top = [(302,168),(416,517),(464,517),(600,168)]
    base = [(584,-11),(540,-11),(406,336),(286,-11),(246,-11)]
    return path(*wing(274,(225,418),top[0],XTOP),
        *top,*gniw(636,(684,412),top[-1],XTOP),
        *wing(818,(747,412),base[0],XTOP),
        *base,*gniw(2,(72,415),base[-1],XTOP))
put('v',564,slanted_v())
put('y',564,slanted_y())
put('w',820,slanted_w())

# Crisp vertices, deeper forks and balanced diagonals on A, M, N, X and x.
def small_x():
    a,b,c,d = ((253,426),(474,92),(308,89),(93,414))
    shade=path(*wing(284,a,b,XTOP),*gniw(566,b,a,LOW),
               *wing(284,c,d,LOW),*gniw(4,d,c,XTOP))
    a,b,c,d = ((130,106),(374,427),(436,406),(191,86))
    light=path(*wing(2,a,b,LOW),*gniw(346,b,a,XTOP),
               *wing(556,c,d,XTOP),*gniw(222,d,c,LOW))
    return join(shade,light)
put('x',568,small_x())

# Raise the fork but keep a little swell in the leg. The two curves
# carry the weight past the join before easing into the foot.
def small_k():
    a,b,c,d = ((208,212),(374,420),(456,412),(208,138))
    leg = [(250,234),(322,326),
         (410,268,462,174,518,98),
         (548,58,570,38,612,34),(612,0),(434,0),
         (372,72,324,182,250,234)]
    return join(tall(),foot(76,R=46),
        path(a,*gniw(350,b,a,XTOP),
             *wing(562,c,d,XTOP),d),
        path(*leg))
put('k',610,small_k())

put('z',516,path((46,512),(474,512),(474,484),(206,54),
    (300,54),(390,54,426,78,450,160),
    (480,155),(470,0),(32,0),(32,28),(308,458),
    (222,458),(140,458,110,434,84,362),(55,366)))

# Romans. The thin horizontals are stronger on the capitals.
def capleft(x=90,w=CS,top=CAP,b=0):
    # The bowl or arm of the letter supplies the right edge.
    return path((x-68,b),(x+w,b),(x+w,top),(x-68,top),
        (x-68,top-37),(x-12.92,top-48,x,top-65,x,top-127),
        (x,b+127),(x,b+65,x-12.92,b+48,x-68,b+37))

def capital_B():
    return cut(join(capleft(),
        path(*[(150,0),(342,0),(546,0,676,72,676,204),
             (676,304,588,362,470,373),
             (564,396,616,454,616,532),
             (616,640,508,696,336,696),(150,696)])),
        path(*[(250,398),(290,398),(396,398,454,436,454,515),
             (454,597,396,638,298,638),(250,638)]),
        path(*[(250,61),(272,58,300,57,338,57),
             (444,57,506,104,506,190),
             (506,292,438,340,308,340),(250,340)]))
put('B',704,capital_B())

put('D',754,cut(join(capleft(),
    path((149,696),(340,696),(584,696,720,572,720,370),
         (720,146,562,0,304,0),(149,0))),
    path((250,66),(274,61,306,59,336,59),
         (476,59,546,164,546,336),
         (546,526,454,637,298,637),(250,637))))

def capital_P():
    return cut(join(box(90,51,250,656),capfoot(90,R=88),
        path(*[(20,696),(330,696),(528,696,640,630,640,508),
             (640,364,512,272,326,272),
             (286,272,254,276,224,282),(224,566)],*corner(90))),
        path(*[(250,334),(270,330,296,328,322,328),
             (424,328,474,384,474,480),
             (474,592,410,638,292,638),(250,638)]))
put('P',666,capital_P())

# Splayed beaks over the round stroke, like the two ends of S.
put('C',742,path((38,317),(38,544,204,710,444,710),
    (540,710,612,694,676,664),
    (678,622,686,558,696,506),(658,498),
    (626,594,550,649,434,649),
    (302,649,214,540,214,386),
    (214,196,318,49,478,49),
    (566,49,634,94,684,176),(712,158),(652,38,554,-14,428,-14),
    (186,-14,38,112,38,317)))
put('G',786,path((38,317),(38,544,208,710,454,710),
    (552,710,626,693,690,663),
    (693,616,700,558,710,508),(672,500),
    (638,598,562,649,442,649),
    (304,649,214,540,214,386),
    (214,190,316,48,464,48),
    (506,48,540,60,564,82),(564,196),
    (564,262,548,288,476,298),(476,335),
    (770,335),(770,298),
    (736,291,724,266,724,206),(724,52),
    (636,9,536,-14,420,-14),
    (184,-14,38,112,38,317)))

put('Q',790,join(ink('O'),
    path((322,18),(438,26),
         (534,-74,652,-140,806,-148),(801,-180),
         (620,-206,450,-146,322,18))))

def capital_S():
    return path(*[(40,195),(79,205),
         (124,91,209,39,321,39),
         (406,39,456,80,456,143),
         (456,212,392,249,274,294),
         (128,350,54,409,54,511),
         (54,630,166,710,332,710),
         (407,710,480,695,534,670),
         (538,622,548,566,560,512),(522,503),
         (483,602,413,656,317,656),
         (243,656,191,621,191,569),
         (191,509,257,478,379,432),
         (522,378,586,316,586,206),
         (586,71,471,-14,305,-14),
         (212,-14,129,4,70,32),
         (66,86,54,151,40,195)])
put('S',624,capital_S())

def high_arm(end):
    return path((200,696),(end-14,696),(end+8,534),(end-28,529),
        (end-58,610,end-96,636,end-186,636),(200,636))

def low_arm(end):
    return path((200,0),(end-22,0),(end+6,176),(end-30,181),
        (end-66,88,end-108,60,end-206,60),(200,60))

def mid_arm(end,y):
    return path((200,y),(end-140,y),
        (end-80,y,end-53,y-16,end-41,y-52),
        (end-36,y-68),(end-4,y-68),(end-4,y+124),
        (end-36,y+124),(end-41,y+108),
        (end-53,y+74,end-80,y+58,end-140,y+58),(200,y+58))

put('E',668,join(capleft(),high_arm(606),low_arm(640),mid_arm(534,330)))
put('F',620,join(capleft(),high_arm(596),mid_arm(526,304),capfoot(90,R=88)))
put('L',630,join(capleft(),captop(90,R=78),low_arm(610)))
put('I',340,post(90))
# Earlier-turning, smoothly tapering tail ending just below Q.
put('J',388,join(captop(126,L=82),
    path((126,622),(126,150),(126,-4,78,-108,-42,-156),
         (-34,-193),(152,-172,286,-58,286,138),(286,622))))

put('T',702,join(box(271,69,431,680),capfoot(271,L=88,R=88),
    path((34,696),(668,696),(686,544),(649,539),
         (620,612,584,636,500,636),(202,636),
         (118,636,82,612,53,539),(16,544))))

def narrow_top(x,w=78,reach=70):
    return move(narrow_base(x,w,reach),0,CAP,1,-1)
def narrow_base(x,w=78,reach=70):
    return path((x,184),(x,92,x-14,49,x-reach,37),
                (x-reach,0),(x+w+reach,0),
                (x+w+reach,37),(x+w+16,50,x+w,94,x+w,190))

put('U',756,join(captop(84),narrow_top(590,78),
    path((84,619),(84,264),(84,76,188,-14,372,-14),
         (552,-14,668,80,668,276),(668,600),(590,600),
         (590,268),(590,118,528,51,424,51),
         (300,51,244,126,244,282),(244,619))))
put('N',770,join(narrow_base(104,72),narrow_top(596,72),
    path((22,696),(266,696),(596,200),(596,600),(668,600),
         (668,-10),(624,-10),(176,544),(176,121),(104,121),
         *corner(104,22))))
put('M',986,join(narrow_base(94,72),capfoot(736,R=68,L=66),
    path((20,696),(282,696),(500,174),(708,696),(964,696),
         (964,659),(910,648,896,630,896,562),(896,59),
         (736,59),(736,580),(488,-10),(446,-10),(166,580),(166,105),
         (94,105),*corner(94))))

def cap_a():
    apex_l, apex_r, peak = (343,709),(387,709),(334,536)
    in_r, in_l, bar_b, bar_t = (486,111),(161,108),200,252
    return join(path(*wing(4,(95,123),apex_l,LOW,**CAPW),apex_l,apex_r,
        *gniw(752,(655,120),apex_r,LOW,**CAPW),
        *wing(428,in_r,peak,LOW,**CAPW),peak,
        *gniw(230,in_l,peak,LOW,**CAPW)),
        box(180,bar_b,500,bar_t))
put('A',756,cap_a())

def cap_v():
    fork, right, left = ((424,168),(405,-13),(363,-13))
    return path(*wing(314,(265,579),fork,CTOP,**CAPW),fork,
        *gniw(526,(588,574),fork,CTOP,**CAPW),
        *wing(744,(656,572),right,CTOP,**CAPW),right,left,
        *gniw(3,(91,580),left,CTOP,**CAPW))
put('V',747,cap_v())

def cap_w():
    top = [(368,186),(532,698),(582,698),(756,186)]
    base = [(742,-12),(698,-12),(514,478),(352,-12),(308,-12)]
    return path(*wing(296,(250,577),top[0],CTOP,**CAPW),
        *top,*gniw(816,(877,565),top[-1],CTOP,**CAPW),
        *wing(1032,(945,568),base[0],CTOP,**CAPW),
        *base,*gniw(4,(84,580),base[-1],CTOP,**CAPW))
put('W',1036,cap_w())

def cap_y():
    return join(capfoot(290,L=80,R=80),
        path(*wing(312,(272,593),(424,344),CTOP,**CAPW),(424,344),
             *gniw(506,(556,584),(424,344),CTOP,**CAPW),
             *wing(736,(634,577),(450,262),CTOP,**CAPW),
             (450,262),(450,61),(290,61),(290,250),
             *gniw(2,(102,581),(290,250),CTOP,**CAPW)))
put('Y',738,cap_y())

def cap_k():
    a,b,c,d = ((236,306),(484,601),(568,575),(236,214))
    arm=path(a,*gniw(450,b,a,CTOP,**CAPW),
             *wing(714,c,d,CTOP,**CAPW),d)
    leg=path(*[(294,300),(378,412),
         (494,300,584,180,644,108),
         (684,62,710,46,752,38),(752,0),(554,0),
         (478,84,414,204,294,300)])
    return join(post(90),arm,leg)
put('K',752,cap_k())

def cap_x():
    a,b,c,d = ((296,594),(631,111),(445,103),(120,580))
    shade=path(*wing(334,a,b,CTOP,**CAPW),*gniw(752,b,a,LOW,**CAPW),
               *wing(406,c,d,LOW,**CAPW),*gniw(6,d,c,CTOP,**CAPW))
    a,b,c,d = ((168,137),(530,596),(596,574),(240,123))
    light=path(*wing(6,a,b,LOW,**CAPW),*gniw(480,b,a,CTOP,**CAPW),
               *wing(738,c,d,CTOP,**CAPW),*gniw(266,d,c,LOW,**CAPW))
    return join(shade,light)
put('X',756,cap_x())

put('Z',668,path((58,696),(616,696),(616,664),(226,58),
    (392,58),(514,58,560,92,598,196),(632,190),(612,0),
    (32,0),(32,32),(422,638),(264,638),
    (160,638,126,610,94,514),(60,520)))

# Proportional newspaper figures, on a line just below the capitals.
def nought():
    return cut(path((36,303),(36,524,150,666,312,666),
         (464,666,548,540,548,352),
         (548,130,436,-12,274,-12),(122,-12,36,115,36,303)),
    path((180,364),(180,178,232,40,314,40),
         (378,40,407,134,407,286),(407,478,354,614,268,614),
         (206,614,180,522,180,364)))
put('0',584,nought())

put('1',424,join(foot(146,147,L=86,R=84,h=118,d=45),
    path((146,80),(146,490),(146,520,130,530,94,530),
         (40,530),(40,564),(110,586,190,620,262,666),
         (293,666),(293,80))))

put('2',540,path((30,0),(30,58),
    (212,236,336,354,336,474),
    (336,560,292,610,224,610),
    (182,610,162,588,152,552),
    (142,514,124,490,86,490),
    (52,490,32,512,32,544),
    (32,616,138,666,268,666),
    (406,666,496,594,496,486),
    (496,352,352,250,162,78),(352,78),
    (420,78,446,104,474,182),(506,177),(486,0)))

put('3',534,path((40,548),
                 (40,612,136,666,264,666),
                 (396,666,472,610,472,520),
                 (472,438,402,386,312,364),
                 (426,350,498,300,498,204),
                 (498,72,376,-12,220,-12),
                 (102,-12,26,28,26,88),
                 (26,122,52,144,86,144),
                 (120,144,138,124,152,92),
                 (166,60,188,42,236,42),
                 (312,42,354,104,354,186),
                 (354,280,292,325,184,325),
                 (148,325),(148,375),(176,377),
                 (280,385,332,432,332,506),
                 (332,572,294,613,230,613),
                 (188,613,168,594,158,560),
                 (148,524,130,502,94,502),(60,502,40,520,40,548)))

put('4',568,cut(join(foot(306,144,L=80,R=62),
    path((306,65),(306,166),(20,166),(20,206),(378,664),
         (450,664),(450,228),(548,228),(548,166),(450,166),(450,65))),
    path((102,228),(306,228),(306,498))))

put('5',540,path((64,306),(92,654),
                 (352,654),(416,654,460,660,494,674),(464,580),(158,580),(146,396),
                 (180,406,214,412,252,412),
                 (404,412,504,336,504,214),
                 (504,74,382,-12,226,-12),
                 (106,-12,28,28,28,88),
                 (28,122,54,144,88,144),
                 (122,144,140,124,154,92),
                 (168,60,192,41,238,41),
                 (318,41,364,102,364,186),
                 (364,282,302,340,200,340),
                 (152,340,106,326,64,306)))

def six():
    return cut(path((488,632),(312,588,222,478,200,330),
        (244,378,298,408,366,408),
        (474,408,540,324,540,212),
        (540,84,438,-12,290,-12),
        (126,-12,38,90,38,238),
        (38,452,204,632,482,674)),
        path((180,262),
             (180,132,234,40,316,40),
             (374,40,398,102,398,184),
             (398,284,356,348,290,348),
             (246,348,208,316,180,262)))
put('6',576,six())
put('9',576,move(six(),576,654,-1,-1))

put('7',528,path((44,654),(508,654),(508,602),
    (386,386,314,226,290,0),(138,0),
    (174,206,282,386,396,579),(196,579),
    (126,579,98,550,70,462),(34,467)))

def eight():
    # Keep the written diagonal spine and the lighter opposing curves.
    return cut(path((40,146),
        (40,234,106,296,196,332),
        (106,374,56,426,56,504),
        (56,604,154,666,290,666),
        (422,666,506,606,506,518),
        (506,448,464,394,372,350),
        (476,304,538,250,538,168),
        (538,62,430,-12,276,-12),(130,-12,40,50,40,146)),
        path((170,534),(170,468,236,426,328,382),
             (394,420,424,464,424,516),
             (424,578,372,617,290,617),(222,617,170,584,170,534)),
        path((126,158),(126,82,190,38,280,38),
             (358,38,412,74,412,132),
             (412,198,332,248,228,300),
             (156,258,126,212,126,158)))
put('8',574,eight())

for c in '023456789':
    put(glyphname(c)+'.tab',556,move(ink(c),(556-adv(c))//2))
# A longer foot and flag let the tabular one occupy its allotted space.
put('one.tab',556,join(foot(206,150,L=128,R=128,h=122,d=45),
    path((206,80),(206,492),(206,522,188,530,146,530),
         (78,530),(78,564),(158,586,246,620,322,666),
         (356,666),(356,80))))

# Stops, quotation marks and other punctuation.
stop=oval(56,-12,226,158,.565)

# Keep a generous round drop, but carry the inner cut farther into
# the tail. Narrow the raised forms a little more when turning them.
comma=path(*[(60,-162),(122,-115,155,-65,152,-6),
     (144,-9,137,-11,129,-11),(85,-11,55,20,55,65),
     (55,112,90,151,137,151),(193,151,228,109,228,40),
     (228,-53,166,-136,75,-181)])

put('.',282,stop)
put(',',282,comma)
put(':',304,together(move(stop,11),move(stop,11,324)))
put(';',304,together(move(comma,12),move(stop,11,324)))
put('…',862,together(stop,move(stop,290),move(stop,580)))
put('·',298,move(stop,8,199))
put('•',500,oval(100,143,400,443))
rquote=move(comma,(-2),590,
            .95,.92)
lquote=move(rquote,264,1152,-1,-1)
DOUBLE=218
for c,p in [('‘',lquote),('’',rquote)]:
    put(c,264,p)
    put('“' if c=='‘' else '”',264+DOUBLE,together(p,move(p,DOUBLE)))

tick=(path((105,448),(77,658),(77,696,98,718,131,718),
           (164,718,185,696,185,658),(157,448)))
put("'",262,tick)
put('"',448,together(tick,move(tick,186)))
arrow=path((28,268),(98,352,148,418,182,484),
           (236,452),(180,346,158,302,146,254),
           (158,206,180,162,236,56),(182,24),
           (148,90,98,156,28,238))
put('«',476,together(arrow,move(arrow,196)))
put('»',476,move(ink('«'),476,0,-1,1))

put('!',318,together(move(stop,18),
    path((134,216),(84,610),(76,680,109,712,159,712),
         (209,712,242,680,234,610),(184,216))))
put('?',492,together(move(stop,73),
    path((188,216),(186,250),
         (176,392,300,440,300,552),
         (300,618,272,655,220,655),
         (182,655,162,630,150,588),
         (140,548,122,524,84,524),
         (50,524,28,548,28,582),
         (28,658,126,710,252,710),
         (382,710,460,648,460,554),
         (460,404,240,376,240,248),(240,216))))

for c,o in [('!','¡'),('?','¿')]:
    put(o,adv(c),move(ink(c),adv(c),514,-1,-1))

put('-',356,box(42,229,314,307))
put('–',556,box(30,234,526,302))
put('—',1000,box(34,234,966,302))
put('_',530,box(0,-172,530,-96))
put('|',290,box(106,-210,184,748))
put('/',404,path((14,-155),(302,739),(390,739),(102,-155)))
put(chr(92),404,move(ink('/'),404,0,-1,1))
paren=path((318,766),(344,732),
    (224,606,188,474,188,278),(188,82,224,-46,344,-174),
    (318,-208),(132,-86,62,82,62,278),(62,476,132,646,318,766))
bracket=path((86,-194),(86,754),(320,754),(320,698),
    (204,698),(204,-138),(320,-138),(320,-194))
brace=(path((370,-199),(194,-199,142,-150,142,-18),
    (142,134),(142,216,120,243,38,251),(38,305),
    (120,313,142,340,142,422),(142,574),
    (142,706,194,755,370,755),(370,702),
    (276,696,256,668,256,574),(256,436),
    (256,348,220,303,152,278),
    (220,253,256,208,256,120),(256,-18),
    (256,-112,276,-140,370,-146)))
for left,right,w,p in [('(',')',374,paren),('[',']',356,bracket),('{','}',400,brace)]:
    put(left,w,p)
    put(right,w,move(p,w,0,-1,1))

# Operators
put('−',632,box(50,257,582,347))
put('+',632,join(ink('−'),box(271,36,361,568)))
put('×',632,move(ink('+'),316-.72*(316-302),302-.72*(316+302),.72,.72,-.72,.72))
put('÷',632,together(ink('−'),oval(240,408,392,560),oval(240,44,392,196)))
put('=',632,together(move(ink('−'),0,104),move(ink('−'),0,-104)))
put('<',632,path((54,262),(54,342),(576,588),(576,490),(178,302),(576,114),(576,16)))
put('>',632,move(ink('<'),632,0,-1,1))
put('^',597,path((52,298),(250,714),(346,714),(546,298),
                  (456,298),(298,630),(142,298)))

def wave():
    return path((10,0),(32,92,80,146,148,146),
        (224,146,294,74,354,74),(398,74,430,96,458,144),
        (488,130),(464,34,418,-24,348,-24),
        (270,-24,204,48,142,48),(100,48,70,26,42,-16))
put('~',632,move(wave(),68,242))
put('°',382,cut(oval(40,420,342,722),oval(102,482,280,660)))

spoke=(path((158,546),(138,672),(138,708,156,726,183,726),
            (210,726,228,708,228,672),(208,546)))

def rotate(p,x,y,angle):
    s,c=math.sin(angle),math.cos(angle)
    return move(p,x-c*x+s*y,y-s*x-c*y,c,c,-s,s)
put('*',366,join(*(rotate(spoke,183,552,i*math.pi/3) for i in range(6))))
put('#',612,join(box(34,178,564,250),box(48,406,578,478),
    path((98,-8),(218,662),(300,662),(180,-8)),
    path((312,-8),(432,662),(514,662),(394,-8))))

# The ampersand's lower counter is quite open. The upstroke at the
# right narrows where it passes behind the descending stroke.
def ampersand():
    outer = [(492,58),(428,8,356,-14,262,-14),
             (118,-14,34,58,34,164),
             (34,256,96,320,192,368),
             (148,424,124,474,124,530),
             (124,638,220,710,356,710),
             (472,710,546,652,546,574),
             (546,492,480,436,362,384),
             (418,310,486,236,556,174),
             (592,224,622,286,622,332),
             (622,359,602,371,542,377),(542,414),
             (778,414),(778,377),
             (722,369,704,350,684,290),
             (664,230,636,178,600,134),
             (664,76,724,46,784,38),(780,0),
             (680,-20,574,-8,492,58)]
    upper = [(312,424),(410,476,468,520,468,576),
             (468,632,426,663,362,663),
             (294,663,252,620,252,562),
             (252,512,276,470,312,424)]
    lower = [(234,326),(190,294,170,246,170,194),
             (170,104,230,42,316,42),
             (366,42,408,58,444,90),
             (376,154,294,248,234,326)]
    return cut(path(*outer),path(*upper),path(*lower))
put('&',820,ampersand())

put('$',586,join(move(ink('S'),0,17,.95,.91),
    box(272,-90,315,760)))

put('£',578,path((28,0),(28,46),
    (92,82,124,134,117,212),(111,286),(34,286),(34,337),
    (105,337),(95,380,92,412,92,448),
    (92,580,192,666,344,666),
    (448,666,516,620,516,554),(516,515,490,489,454,489),
    (415,489,402,513,391,549),
    (379,588,364,612,326,612),
    (262,612,234,558,234,474),
    (234,426,240,384,248,337),
    (424,337),(424,286),(256,286),
    (262,204,238,144,184,98),
    (220,100,256,96,300,88),(372,74),
    (446,60,480,94,502,184),(534,180),
    (522,36,464,-14,368,-14),
    (298,-14,226,16,150,16),(106,16,76,11,28,0)))
put('€',604,join(
    path((536,630),(539,592,546,538,556,494),(520,486),
        (492,568,446,609,376,609),
        (284,609,234,506,234,356),
        (234,178,300,50,410,50),
        (474,50,528,88,564,160),(590,142),
        (544,34,466,-12,362,-12),
        (176,-12,78,108,78,314),
        (78,526,198,666,382,666),
        (452,666,496,654,536,630)),
    path((20,360),(20,414),(436,414),(422,360)),
    path((20,236),(20,290),(410,290),(396,236))))
put('¥',696,join(move(ink('Y'),8,0,.92,.94),
    box(112,262,584,316),box(112,146,584,200)))

# These small ovals are nearer the size of the superior zero than
# the lining one. Carry its variation in weight into both signs.
def percent_ring():
    return cut(path((18,505),(18,614,90,688,196,688),
                    (298,688,362,622,362,527),(362,418,290,343,182,343),
                    (80,343,18,408,18,505)),
               path((116,530),(116,452,151,393,203,393),
                    (246,393,264,437,264,501),(264,579,230,638,177,638),
                    (134,638,116,594,116,530)))

def percent():
    o = percent_ring()
    return 904,together(o,move(o,524,-362),
        path((154,-22),(660,678),(742,678),(236,-22)))
put('%',*percent())

def atsign():
    # Modulated stroke weight and calmer proportions matching Exeter's letters.
    main=path((614,486),(726,486),(664,206),
              (648,126,662,108,694,108),
              (760,108,798,200,798,332),
              (798,516,690,638,500,638),
              (268,638,140,466,140,230),
              (140,34,264,-92,470,-92),
              (572,-92,654,-72,732,-34),(760,-90),
              (676,-138,564,-164,456,-164),
              (196,-164,34,-12,34,226),
              (34,506,228,704,500,704),
              (740,704,888,562,888,338),
              (888,148,800,30,666,30),
              (590,30,546,64,540,130),
              (496,64,444,32,384,32),
              (284,32,222,102,222,212),
              (222,374,342,504,486,504),
              (538,504,574,484,594,446))
    return 924,cut(main,
        path((576,386),(560,424,540,440,506,440),
             (432,440,352,336,352,212),
             (352,144,374,108,420,108),
             (466,108,510,150,544,226)))
put('@',*atsign())

put('†',500,join(
    path((226,-160),(204,376),(206,504),(194,622),
         (188,680,206,712,250,712),
         (294,712,312,680,306,622),(294,504),(296,376),(274,-160)),
    path((88,490),(128,490,180,474,250,474),
         (320,474,372,490,412,490),
         (446,490,466,468,466,440),(466,412,446,390,412,390),
         (372,390,320,406,250,406),(180,406,128,390,88,390),
         (54,390,34,412,34,440),(34,468,54,490,88,490))))

def section():
    return cut(path((406,106),
        (450,72,472,28,472,-20),
        (472,-118,382,-182,252,-182),
        (148,-182,66,-142,66,-76),
        (66,-42,88,-18,122,-18),
        (156,-18,172,-40,184,-72),
        (198,-112,220,-128,262,-128),
        (312,-128,348,-100,348,-56),
        (348,52,42,82,42,256),
        (42,312,74,356,130,388),
        (88,420,64,462,64,508),
        (64,604,158,668,290,668),
        (394,668,478,630,478,562),
        (478,528,456,504,422,504),
        (388,504,372,528,360,562),
        (346,602,324,616,282,616),
        (230,616,196,588,196,546),
        (196,440,500,402,500,226),
        (500,176,466,134,406,106)),
        path((350,146),(378,166,392,188,392,214),
             (392,278,282,286,182,340),
             (158,320,146,298,146,270),
             (146,206,246,198,350,146)))
put('§',542,section())

def ring(x,y,r,t):
    return cut(oval(x-r,y-r,x+r,y+r),oval(x-r+t,y-r+t,x+r-t,y+r-t))

# Optically weighted miniature letters inside ©, ® and in ™ with clean breathing room.
put('©',814,together(ring(407,347,372,64),move(stronger(ink('C'),16),194,138,.56,.60)))
put('®',552,together(ring(276,498,242,54),move(stronger(ink('R'),20),159,381,.31,.338)))
put('™',766,together(move(stronger(ink('T'),30),20,396,.415,.430),
                     move(stronger(ink('M'),24),332,396,.42,.430)))

# Related Latin letters. The intertwined bowls use their own joins.
slash_x = bowl_width//2
put('ø',594+bowl_width,join(ink('o'),
    path((58+slash_x,-60),(474+slash_x,574),(536+slash_x,574),(120+slash_x,-60))))
put('Ø',786,join(ink('O'),path((73,-60),(639,756),(711,756),(145,-60))))
put('Ð',766,move(join(ink('D'),box(-6,328,384,390)),8))
put('þ',613+bowl_width,join(tall(78),box(78,-156,224,440),
                foot(78,y=DESC,R=66),right_bowl(False)))
put('Þ',668,join(post(90),
    cut(path((220,578),(318,578),(514,578,632,512,632,388),
             (632,240,506,158,312,158),(220,158)),
        path((250,520),(250,216),(302,216),(412,216,466,270,466,366),
             (466,468,408,520,298,520)))))

def eth():
    return join(cut(path((104,720),(120,756),
        (388,688,560,528,560,284),(560,106,446,-12,284,-12),
        (128,-12,34,84,34,224),(34,384,150,494,296,494),
        (340,494,372,484,400,464),(346,580,250,664,104,720)),
        path(*[(186,268),(186,142,238,45,320,45),
              (384,45,410,122,410,240),(410,296,406,336,398,370),
              (370,408,334,434,282,434),(216,434,186,360,186,268)])),
        path((158,520),(130,562),(428,762),(456,720)))
put('ð',594,eth())

def sharp_s():
    return join(foot(74,R=36),
        path((74,69),(74,486),(74,664,176,759,344,759),
             (464,759,548,700,548,612),
             (548,538,494,484,416,420),
             (540,358,612,286,612,184),
             (612,66,512,-12,380,-12),
             (340,-12,306,-8,276,6),
             (270,54,262,106,252,146),(285,153),
             (306,78,348,43,394,43),
             (438,43,468,80,468,136),
             (468,216,406,282,292,360),(292,410),
             (356,468,394,522,394,596),
             (394,664,366,703,314,703),
             (250,703,220,646,220,512),(220,69)))
put('ß',650,sharp_s())

def ae():
    tip,back=a_tip()
    return cut(path(*tip,
        (362,524,418,494,442,442),
        (488,498,538,524,594,524),
        (735,524,811,430,811,284),*e_bar(289),*sweep(289),(522,-12,452,16,405,76),
        (348,20,280,-12,186,-12),
        (88,-12,28,40,28,128),*a_bowl(),*a_crown(),*back),
        path(*a_eye(),(149,82,192,40,249,40),
             (301,40,341,72,376,121),
             (348,173,342,235,342,325)),
        e_eye(289))
put('æ',845,ae())

def oe():
    # Draw the waist explicitly so that it has two clean cusps.
    return cut(path((34,233),(34,404,150,524,306,524),
         (392,524,454,494,499,434),(548,496,606,524,672,524),
         (814,524,891,430,891,284),*e_bar(369),*sweep(369),
         (598,-12,532,20,487,82),(432,16,362,-12,278,-12),
         (130,-12,34,82,34,233)),
      path(*[(186,286),(186,152,238,45,324,45),
           (385,45,404,126,404,226),
           (404,358,354,467,270,467),(206,467,186,386,186,286)]),
      e_eye(369))
put('œ',925,oe())

def AE():
    top_l, top_r, in_top, in_bot = (456,696),(536,696),(492,639),(177,111)
    bar_b, bar_t = 200,252
    return join(cut(move(ink('E'),400),box(380,560,490,710)),
        path(*wing(2,(112,118),top_l,LOW,**CAPW),top_l,top_r,
             in_top,*gniw(236,in_bot,in_top,LOW,**CAPW)),
        box(220,bar_b,520,bar_t))
put('Æ',1066,AE())
put('Œ',1064,join(cut(move(ink('E'),398),box(390,-2,488,700)),
    cut(path((38,320),(38,544,198,696,438,696),(530,696),(530,0),
             (404,0),(174,0,38,128,38,320)),
        path((214,384),(214,206,300,59,446,59),
             (466,59,474,60,488,64),(488,632),
             (472,635,452,637,430,637),
             (288,637,214,532,214,384)))))

# Accents. Separate heights keep capitals within the line.
acute=path((-82,586),(8,746),(37,797,133,730,96,696),(-50,562))

def hat():
    return path((-158,592),(-22,763),(24,763),(158,592),
        (112,561),(0,658),(-112,561))

def cedilla():
    return path((-16,6),(-38,-80),(-20,-94),
                (30,-82,56,-102,56,-138),(56,-166,36,-184,0,-184),
                (-30,-184,-58,-172,-78,-156),(-94,-182),
                (-66,-212,-24,-228,18,-228),(88,-228,132,-190,132,-130),
                (132,-78,90,-44,18,-50),(34,6))

def accent_ring(x,y,r,tx,ty):
    eye=oval(-r+tx,-r+ty,r-tx,r-ty)
    return cut(oval(x-r,y-r,x+r,y+r),move(eye,x,y,1,1,-.10))

def twodots(x,r):
    return together(oval(-x-r,672-r,-x+r,672+r),oval(x-r,672-r,x+r,672+r))
marks={'ACUTE':acute,'GRAVE':move(acute,0,0,-1,1),'CIRCUMFLEX':hat(),
       'TILDE':move(wave(),-164,615,.66,.83),
       'DIAERESIS':twodots(106,68),
       'RING ABOVE':accent_ring(0,678,106,46,36)}

put('`',342,move(marks['GRAVE'],171))
put('ı',304,idotless)
centers={'a':262,'o':299+bowl_width//2,'u':319,'n':325,'i':153,'e':279,'y':283,'c':288,
         'A':368,'E':330,'I':170,'O':393,'U':376,'N':382,'Y':371,'C':428}

for c in accents:
    base,combining=unicodedata.normalize('NFD',c)
    name=unicodedata.name(combining).removeprefix('COMBINING ').removesuffix(' ACCENT')
    if name=='CEDILLA':
        extra=cedilla()
    else:
        extra=marks[name]
        if base=='i':
            if name=='DIAERESIS':
                extra=twodots(86,62)
            elif name=='CIRCUMFLEX':
                extra=move(extra,0,0,.86,1)
        if base.isupper():
            if name=='RING ABOVE':
                extra=accent_ring(0,836,98,42,33)
            elif name=='DIAERESIS':
                extra=move(extra,0,157)
            else:
                extra=move(extra,0,294,1,.81)
    put(c,adv(base),join(idotless if base=='i' else ink(base),move(extra,centers[base])))

# Keep the existing glyph order through the nonbreaking hyphen.
put('\u00a0',adv(' '),po.Path())
put('\u2009',165,po.Path())
put('\u202f',165,po.Path())
put('\u2011',adv('-'),ink('-'))

# Complete the alphabet using the same landmarks, stems and brackets.
latin.draw_above(marks,centers,dot,accent_ring)
latin.draw_side()
latin.draw_below(cedilla())
latin.barred()
latin.schwas()
latin.eszett(capfoot)
latin.dutch(head,foot,capfoot,captop,dot)
latin.eng(head,foot,arch,narrow_base,narrow_top)
latin.historical(head,foot,wing,gniw)

draw_figures(foot)
signs.punctuation(marks,cedilla,arrow,percent_ring)
signs.operators(wave)
signs.arrows()
signs.currencies(foot,captop,ring)

# Final sidebearings from the text proofs, shared with the accented forms.
def space_letters():
    corrections={}
    def bear(chars,left,right):
        for c in chars:
            corrections[c]=left,right
    bear('abcdefghijklmnopqrstuvwxyzıßðþæœø',2,2)
    bear('oqdøð',1,1)
    bear('b',2,5)
    bear('p',2,4)
    bear('c',1,1)
    bear('u',2,4)
    bear('eæœ',1,-4)
    bear('s',1,0)
    bear('a',2,8)
    bear('k',3,15)
    bear('r',2,10)
    bear('tŧ',2,7)
    bear('f',2,5)
    bear('vwy',8,8)
    bear('x',8,8)
    bear('z',5,5)
    bear('ABCDEFGHIJKLMNOPQRSTUVWXYZÆÐÞŒØŦĿ',4,4)
    bear('AÆ',5,5)
    bear('XWYV',5,6)
    bear('R',4,17)
    bear('S',3,0)
    bear('K',4,19)
    bear('0123456789',3,3)
    bear('8',0,8)
    bear(' \u00a0',0,4)

    for cp,n in list(encoding.items()):
        base=unicodedata.normalize('NFD',chr(cp))[0]
        if base in corrections:
            left,right=corrections[base]
            space(n,left,right)
space_letters()
latin.draw_short_hooks()
put('\u2002',500,po.Path())
put('\u2003',1000,po.Path())
put('\u2007',adv('one.tab'),po.Path())
put('\u2008',adv('.'),po.Path())
put('\u200a',100,po.Path())

def layout():
    lines=['languagesystem DFLT dflt;', 'languagesystem latn dflt;', 'feature ccmp {']
    for c in latin.short_hooks:
        lines.append(f"  sub {glyphname(c)}' [j {glyphname('ĵ')}] by {latin.before_j(c)};")
    lines+=['} ccmp;','feature kern {']
    for (a,b),v in sorted((pairs | context_pairs).items()):
        if v:
            lines.append(f'  pos {glyphname(a)} {glyphname(b)} {v};')
    lines+=['} kern;','feature tnum {']
    for c in '0123456789':
        lines.append('  sub %s by %s.tab;' % (glyphname(c),glyphname(c)))
    lines.append('} tnum;')
    return '\n'.join(lines)

if __name__=='__main__':
    build(layout(),*sys.argv[1:2])
