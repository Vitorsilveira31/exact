"""Optical pair adjustments of the Italic in design units, before conversion to GPOS."""
import unicodedata
from latin import above, below, beside, short_hooks, before_j
from figures import superiors, inferiors

pairs={}
accents='áàâäãåçéèêëíìîïñóòôöõúùûüýÿÁÀÂÄÃÅÇÉÈÊËÍÌÎÏÑÓÒÔÖÕÚÙÛÜÝŸ'
group={}
for c in accents:
    base=unicodedata.normalize('NFD',c)[0]
    group[base]=group.get(base,base)+c
group.update(C='CÇ',O=group['O']+'Ø',o=group['o']+'ø',i=group['i']+'ı')
def k(left,right,value,expand=True):
    for l in left:
        for r in right:
            for a in (group.get(l,l) if expand else l):
                for b in (group.get(r,r) if expand else r):
                    pairs[a,b]=value

rounds='ocdeqœaæð'
ups='vwy'
tall='bhklþ'
stems='adhilmnuk'   # they all leave on the same tail
caps='CGOQŒ'
diag='VYW'
end='.,…'
quotes='’”'
opening='‘“'
dash='-–—'

# Lowercase
k('oþpbð','vwy',-9)
k('oþpbð','x',-10)
k('oþpbð','z',-12)
k('oþpbð','f',-9)
k('oþpbð',end,-14)
k(stems,'vwy',-17)
k(stems,'f',-13)
k('ceæœgs','vwy',-9)
k('ceæœs','f',-9)
k('eæœ','z',-4)
k('c',rounds,-9)
k('r',rounds,-28)
k('r','g',-17)
k('r','s',-14)
k('r','vwxy',14)
k('r','t',14)
k('r','i',2)
k('r','nmu',4)
k('r','pr',6)
k('r',end,-60)
k('r',dash,-22)
k('r',quotes,8)
k('t',rounds,-10)
k('t','inmpru',-8)
k('t','vwyxz',-5)
k('k',rounds,-20)
k('k','g',-9)
k('k','s',-6)
k('k','inmpru',-5)
k('k',dash,-24)
k('x',rounds,-26)
k('x','g',-15)
k('x','inmpru',-8)
k('x',dash,-24)
k('z',rounds,-14)
k(ups,rounds,-7)
k(ups,'s',-6)
k(ups,'inmpru',-4)
k(ups,end,-46)
k(ups,dash,-16)
k('vwxy','vwxy',5)
k('g',rounds,-6)
k('g','inmpru',6)
k('g','vwxyz',4)

# The hook of f keeps its own room, so that it is safe before a Regular mark.
# Every letter it can lean over is drawn back under it here.
k('f',rounds,-72)
k('f','gs',-62)
k('f','nmrup',-50)
k('f','vwxyz',-46)
k('f','t',-34)
k('f','fj',-34)
k('f','iı',-38,False)
k('f','l',-24)
k('f','h',-22)
k('f','bkþ',-20)
k('f','ß',-40)
k('f','ìîï',2,False)
k('f','í',-18,False)
k('f',end,-118)
k('f',dash,-44)
k('f',':;',-30)
k('f',opening,-24)
k('f',' ',-22)

# The tails that swing to the left under the letter before.
k('gjy','j',24)
k('q','j',40)
k('g','f',14)
k('([{\\_','y',34)
k('([{','j',88)
k('Q\\_','j',122)
k('Q','y',22)
k(']','j',18)
k('¿','j',48)
k('¡','j',34)
k('ç','j',30)

# A tail on the line and the foot of a capital or a figure.
k('adhilmnutk','BDEFHIKLMNPRÞ£25',9)
k('adhilmnutk','AÆX3',17)

# Straight capitals and curves
k('BOCDQÞ','AÆ',-24)
k('ODQ','TX',-24)
k('ODQ',diag,-30)
k('ODQ','K',-5)
k('ODQ',end,-22)
k('B','TVYWX',-13)
k('P','AÆ',-76)
k('P','J',-40)
k('P','VYWX',-19)
k('P',end,-104)
k('P','aæ',-35)
k('P',rounds,-31)
k('P','gs',-22)
k('P','u',-12)
k('P',dash,-30)
k('R',caps,-22)
k('R','T',-25)
k('R','VYW',-32)
k('R','U',-16)
k('R',rounds,-13)
k('R','uwyv',-12)
k('R','a',-5)
k('S','AÆ',-8)
k('S','TXY',-12)
k('C',caps,-15)
k('G','AÆ',-6)
k('F','AÆ',-50)
k('F','J',-43)
k('F',end,-92)
k('F','aæ',-45)
k('F',rounds+'sg',-25)
k('F','mnrup',-16)
k('F','xyvwz',-12)
k('F',caps,-10)
k('E','vwy',-10)
k('E','x',8)
k('L',caps,-27)
k('L','U',-27)
k('L','TYV',-91)
k('L','W',-73)
k('L','yvw',-38)
k('L','t',-15)
k('L',quotes,-88)
k('L',dash,-25)
k('L',rounds,-7)
k('KX',caps,-41)
k('KX',rounds,-28)
k('KX','uvwy',-31)
k('KX','a',-6)
k('KX',dash,-30)
k('KX','t',-19)
k('KX','AÆXx',13)
k('MRkx','AÆXx',13)
k('a','AÆXx',10)
k('KX','T',4)
k('NU','AÆ',-11)
k('U',end,-20)
k('U','aæ',-10)
k('A','U',-26)
k('A',caps,-35)
k('A',diag,-128)
k('A','Y',-119)
k('A','W',-101)
k('A','T',-89)
k('A','vy',-33)
k('A','w',-28)
k('A',rounds+'u',-10)
k('A','t',-16)
k('A',quotes,-78)
k('A',dash,-24)
k('A','AÆXx',14)
k('T','AÆ',-89)
k('T',caps,-24)
k('T','J',-36)
k('T','aæ',-64)
k('T',rounds,-72)
k('T','gs',-62)
k('T','mnpru',-42)
k('T','vwxyz',-47)
k('T',dash,-61)
k('T',end,-107)
k('T',':;',-40)
k('T','t',-14)
k('T','f',-10)
k('T',tall,6)
k('T','i',-2)
k(diag,'AÆ',-128)
k('Y','AÆ',-119)
k('W','AÆ',-101)
k(diag,caps,-34)
k('Y',caps,-47)
k(diag,'J',-26)
k(diag,'aæ',-51)
k(diag,rounds,-53)
k(diag,'g',-39)
k(diag,'s',-45)
k(diag,'mnpru',-23)
k(diag,'vwxyz',-13)
k(diag,end,-104)
k(diag,':;',-35)
k(diag,dash,-38)
k(diag,tall,10)
k(diag,'t',-13)
k('W','g',-32)
k('W',end,-93)
k('Y',rounds+'aæ',-76)
k('Y','gs',-65)
k('Y','mnpru',-37)
k('Y','vwxyz',-32)
k('Y',dash,-66)
k('Y',end,-116)
k('Z',caps,-12)
k('Z',rounds,-11)
k('Z','uvwy',-20)
k('TVWYFX','TVWY',12)
k('VXWY','XVWY',14)
k('J','AÆ',-15)

# Set the open capitals in words and leave full clearance for accents.
k('T','ií',-17,False)
k('T','oecqœ',-81,False)
k('T','aæ',-72,False)
k('F','ií',-16,False)
k('VYW','ií',-14,False)
k('P','rnm',-10)
k('P','ií',-8,False)
k('P','hl',-6)
k('P','vwy',-7)
k('P',caps,-9)
k('Y',rounds+'aæ',-84,False)
k('KX','i',-4)

# Combinations with ascenders and accents
k('TVWXYF','ìîï',29,False)
k('TVWXYF','àâäãåèêëòôöõùûü',-10,False)
k('T','éóáúñ',-14,False)
k('T','ýÿ',-4,False)
k('VYW','ñýÿ',-8,False)
k('ÎÏ','ÎÏ',23,False)
k('îï','îï',26,False)

# Punctuation
k(opening,'AÆ',-67)
k(opening,'J',-44)
k(opening,caps,-18)
k(opening,rounds+'ag',-24)
k(opening,'s',-16)
k(opening,'vwy',5)
k('oþpb',quotes,-25)
k('aemnhsæœ',quotes,-11)
k('wvy',quotes,6)
k('ODQ',quotes,-16)
k('’','s',-22)
k('’',rounds+'a',-30)
k('’','mnrup',-15)
k('’','t',-7)
k(end,quotes,-63)
k(end,'VYWT',-92)
k(end,'vwy',-44)
k('(','ACGOQ',-14)
k('(',rounds,-14)
k(rounds,')',-10)
k('Q',')}',25)
k('Q','gpþ',20)
k('Q','/',35)
k('Q','_',60)
k('_','g)/y',24)
k('\\(','_',29)
k('/','\\',16)
k('\\','/',16)
k('U','ï',9)
k('t','XÆ',9)
k('¥','™',10)
k('î','T',10)
k('ï','UVWYbhklþ¥',22,False)
k('ï','ÙÚÛÜÝŸ',22,False)
k('ŸÝ','ï',30,False)
k('¥','¥ïUVYW',22)
k('VYW','¥',14)


# Keep the earlier-turning tail of J clear of descending marks.
k('(','J',44)
k('\\','J',52)
k('[{','J',36)
k('Q','J',72)
k('_','J',68)
k('q','J',44)

# Keep the longer sweeping tail of y clear of Q and g.
k('Q','y',42)
k('g','y',18)

# Proportional figures only
k('1','1',-10)
k('1','7',-14)
k('0','7',-20)
k('7','4',-44)
k('7','0',-17)
k('7','69',-15)
k('7','3',-9)
k('7',end,-68)
k('7',':;',-21)
k('4','1',-10)
k('4','7',-24)
k('9','7',-16)
k('9',end,-30)
k(end,'7',-35)
k('9','4',-13)
k('9','6',-14)
k('7','1',-9)
k('6','7',-10)
k('2','7',-15)
k('3','7',-9)
k('0',end,-12)
k('1','4',-10)
k('1','0689',-7)
k('068','1',-6)

# The swinging tail of y, clear of whatever reaches below the line before it.
k('Q','y',62)
k('Q','ß',22)
k('\\','y',50)
k('_','y',70)
k('g','j',76)
k('g','t',14)
k('t','t',13)

# f again: before capitals and the marks that close.
k('f','ACGOQJÆŒSZX',-40)
k('f','BDEFHIKLMNPRÞ',-20)
k('f','TUVWY¥',-6)
k('f','’”',-22)
k('f','?',-46)
k('f','!',-52)
k('f',')',-28)
k('f',']}',-42)
k('f','\\',-10)
k('f','™°*',-34)

# Leave space for the two ends of the crossing stroke.
k('himnlu','x',15)
k('d','x',9)
k('x','t',9)

# The turned legs of R and K still clear a capital serif. Let lowercase letters
# nest over the tip, keeping the bowl close to a following round.
k('R',rounds,-27)
k('K',rounds,-39)
k('R','aæ',-17)
k('K','aæ',-15)
k('KR','inmpr',-16)
k('KR','sg',-11)
k('R','uvwy',-26)
k('K','uvwy',-42)

k('r',rounds,-33)
k('r','g',-20)
k('r','s',-16)



# Bring lowercase letters comfortably under the trimmed top serifs without
# crowding accents or tall strokes.
k('VW','oecdqœaægs',-60,False)
k('VW','i',-20,False)
k('Y','i',-18,False)
k('VW','mnpru',-28,False)

# Letters that lean out over their right side carry room of their own, so that
# they never strike a Regular bracket, quotation mark or question mark, which no
# kerning can reach. Between two Italic characters the room is taken back whole.
room={}
for letters,amount in [('VWY',38),('U',30),('HIMXT',24),('NFJK',16),('7',24),('f',22)]:
    for l in letters:
        for c in group.get(l,l):
            room[c]=amount


# ------------------------------------------------------------ the added characters
# Each new letter inherits the pair on the corresponding face of the letter it is made
# of. Pairs between the original characters are never touched.
original=frozenset(map(chr,range(32,127)))|set(accents)|set(
    '‘’“”«»–—…•·¡¿§†©®™°×÷−€£¥æœßðþøÆŒØÐÞı\u00a0\u2009\u202f\u2011')
sides={c:unicodedata.normalize('NFD',c)[0]*2 for c in above+below+beside}
sides.update({
    'Đ':'DD', 'đ':'dd', 'Ħ':'HH', 'ħ':'hh', 'Ł':'LL', 'ł':'ll',
    'Ŀ':'LL', 'ŀ':'l·', 'Ŧ':'TT', 'ŧ':'tt', 'Ŋ':'NN', 'ŋ':'nq',
    'ĸ':'nk', 'ſ':'ff', 'Ə':'OO', 'ə':'oo', 'ẞ':'HB',
    'Ĳ':'IJ', 'ĳ':'ij', 'µ':'pu', '‐':'--', '‚':',,', '„':',,',
})
def extend_pairs():
    starts,ends={},{}
    for c,(start,end) in sides.items():
        starts[start]=starts.get(start,'')+c
        ends[end]=ends.get(end,'')+c
    for (a,b),value in list(pairs.items()):
        for l in a+ends.get(a,''):
            for r in b+starts.get(b,''):
                pairs[l,r]=value
extend_pairs()

def tune(left,right,amount):
    """Set pairs in which at least one character is new."""
    for l in left:
        for r in right:
            if l not in original or r not in original:
                pairs[l,r]=amount

def ease(left,right,amount):
    """Open (or close) such pairs from the value they have inherited."""
    for l in left:
        for r in right:
            if l not in original or r not in original:
                pairs[l,r]=pairs.get((l,r),0)+amount

def like(chars,side=0):
    """These letters with all their accented and barred forms, by the left or right face."""
    return chars+''.join(c for b in chars for c in group.get(b,b)[1:])+''.join(
        c for c,s in sides.items() if s[side] in chars)

# Letters that lean out over their right side keep the room of their base.
for c,(start,end) in sides.items():
    if end in room:
        room[c]=room[end]
# The side caron and the wide marks on narrow letters reach farther than their base.
room.update({'ď':70,'ľ':70,'ť':52,'ĺ':34,'ĩ':28,'ĭ':26,'ī':18,'ř':20,'ĵ':20,'đ':20,
             '⁷':36,'⁵':22,'⁶':14,'⁹':16,'²':14,'³':14,'′':16,'″':16})

# Room for the side caron. Round letters and u leave a little more white beside the
# foot than the others do; whatever stands tall has to wait until the mark is over.
high_U,high_W,high_Y,high_T=(like(c) for c in 'UWYT')
high_V='V'+high_W+high_Y+'\\'
stands='BDEFHIKLMPRÞ'
high_L=like(stands)+'ĦẞĲ₿'
ascenders=like('bhklþ')
for c,least in [('ď',0),('ľ',-3)]:
    ease(c,'eèéêëēĕėęěcçćĉċčoòóôõöøōŏőœəuùúûüũūŭůűų',-9)
    ease(c,'nmprvwyzńņňŋŕŗřŵŷźżžẁẃẅỳıĸµ',-6)
    ease(c,high_L+'NÑŃŅŇŊ',46+least)
    ease(c,ascenders,48+least)
    ease(c,high_U+high_V+'ïĭ)№',60+least)
    ease(c,'ìīĩ⁷™¯',48+least)
    ease(c,high_T+'X]}ÐĐŁł¥¹²³¨',42+least)
    ease(c,'JĴ⅞₪',34+least)
    ease(c,'’”*⁵⁸⁹₦₩¤⅔',24+least)
    ease(c,'ZŹŻŽ7`⁰₀₆₽½¼¾⅓⅛⅜⅝?îĵŧſ',12+least)
ease('ť','aàáâäãåāăąæcçćĉċčdďđeèéêëēĕėęěoòóôõöøōŏőœəqgĝğġģ',-6)
ease('ť','ïĭ',30)
ease('ť',high_U+'\\ì№⁷',20)
ease('ť',high_V+ascenders+'ī)',16)

# Wide marks on the narrow vowels, beside a hook or a high arm.
ease('fſ','ĩīĭ',30)
ease(high_T+'FPX'+high_V,'ĩīĭ',14)
ease('ĩīĭĵ','ĩīĭïîĵ'+ascenders,14)
ease('ïî','ĩīĭĵ',14)
ease('Ïï','ĥħ',16)
ease('ĵî','ħ'+high_T+'¤',14)
ease('ĵ','ħ¤',14)
ease('ſ','X',20)
ease('ſ',high_U+high_V+high_L+'’”)]}',10)
ease('¥',ascenders+'⁷',12)
ease('đ','ħ¤',14)
ease('ŀ','ŁłŧĐ',20)
ease('ł','vwyŵŷẁẃẅỳýÿÐĐ',18)
ease('ł','prŕŗř',6)
ease('ř','iíìîïįjĵbhklķļľĺłþ',6)
ease('î','đħ',8)
ease('F'+high_T,'ħ',8)
ease('ŮŰŪŬŨŲ','bhkķþ',6)
ease(like('KkXx',1),'ə',10)

# Hooks below the line, and the letters whose last stroke comes back under them.
sweep='jĵ'
tails='yýÿŷỳ'
for c,j,y in [('Ą',144,116),('ą',133,90),('Į',127,67),('į',132,89),('ų',137,94),('Ę',102,52),
              ('ę',49,8),('ļ',65,20),('ţ',93,38),('ț',50,0),('ķ',14,0),('ŗ',14,0),('¶',66,0),('¸',62,0)]:
    ease(c,sweep,j)
    ease(c,tails,y)
for c,wide in [('Ą',82),('ą',71),('į',70),('ų',75),('Į',65),('Ę',40),('ţ',31)]:
    ease(c,'JĴ',wide)
    ease(c,'_',wide-26)
ease('ĄąįųĮ','/',30)
ease('ĄąįųĮ','fſgĝğġģß)]}',14)
ease('Ąų','gĝğġģ',8)
ease('ąų','f',8)
ease('ş','jĵ',14)
ease(like('g',1),'JĴ_Ħŧ',12)

# Low figures under a tail, over a hook, and before a descender.
ease(like('adhilmnu',1)+'kķĸ','₀₆₉',34)
ease(like('adhilmnu',1)+'kķĸ','₅₪№ə',8)
ease('Q_ĄąĮįų','₁₂₃₅',20)
ease('₁₂₄','_',12)
for c,j,y in [('₀',30,0),('₁',102,41),('₂',91,30),('₃',42,0),('₄',94,33),('₅',41,0),('₆',49,0),('₈',56,0)]:
    ease(c,sweep,j)
    ease(c,tails,y)
ease('₁₂₄','JĴ',38)
ease('₄','₄',8)
ease('⁴','tţťț⁴',8)
ease('ª','¹²³⁵₦₩€₴₺ÐĐ',20)
ease('ªº','prŕŗřµŧə',8)

# A fraction slash can take the figures of the text, or tuck between a superior and
# an inferior. It runs farther under a 7 and over the slope of a 4.
for i,c in enumerate('0123456789'):
    tune(c,'⁄',(-22,-4,-6,-26,-6,-25,-22,-100,-17,-48)[i])
    tune('⁄',c,(-23,-17,-13,-14,-106,-20,-58,-1,-20,-18)[i])
    tune(superiors[i],'⁄',(-234,-174,-195,-232,-180,-240,-227,-300,-211,-267)[i])
    tune('⁄',inferiors[i],(-261,-245,-238,-243,-317,-240,-293,-218,-256,-253)[i])
for figures in (superiors,inferiors):
    ease(figures[7],figures[4],-20)
    ease(figures[0]+figures[1]+figures[6]+figures[9],figures[7],-8)

# Prices and quantities.
tune('₹','4',-74)
tune('₹','06',-14)
tune('₽','4',-32)
tune('₽','56',-10)
tune('₺','127',-34)
tune('₺','389',-10)
tune('₩','1',-22)
tune('₫','4',-24)
tune('₫','235',10)
tune('17','¢',-38)
tune('7','‰',8)
tune('1','¼½¾⅓⅔⅛⅜⅝',-8)
tune('7','¼½¾⅓⅔⅛⅜⅝⅞',4)

# Only the hook changes in the forms before j. Carry over the pairs on their left side
# and set the following j closer than with the full hooks.
context_pairs={(l,before_j(r)):amt for (l,r),amt in pairs.items() if r in short_hooks}
for c,gap in [('ą',50),('į',52),('ų',50)]:
    for j in sweep:
        context_pairs[before_j(c),j]=gap
for l in 'QĄąĮįų_':
    context_pairs[l,before_j('į')]=context_pairs.get((l,before_j('į')),0)+20
