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
k('oþpbð','vwy',-15)
k('oþpbð','x',-16)
k('oþpbð','z',-10)
k('oþpbð','f',-14)
k('oþpbð',end,-11)
k(stems,'vwy',-20)
k(stems,'f',-9)
k('ceæœgs','vwy',-6)
k('ceæœs','f',-7)
k('eæœ','z',-4)
k('c',rounds,-9)
k('r',rounds,-28)
k('r','g',-17)
k('r','s',-14)
k('r','vwxy',19)
k('r','t',23)
k('r','i',8)
k('r','nmu',11)
k('r','pr',16)
k('r',end,-73)
k('r',dash,-22)
k('r',quotes,8)
k('t',rounds,-17)
k('t','inmpru',-5)
k('t','vwyxz',-7)
k('k',rounds,-25)
k('k','g',-19)
k('k','s',-12)
k('k','inmpru',-5)
k('k',dash,-24)
k('x',rounds,-26)
k('x','g',-20)
k('x','inmpru',-2)
k('x',dash,-24)
k('z',rounds,-11)
k(ups,rounds,-18)
k(ups,'s',-10)
k(ups,'inmpru',-4)
k(ups,end,-51)
k(ups,dash,-16)
k('vwxy','vwxy',5)
k('g',rounds,-15)
k('g','inmpru',13)
k('g','vwxyz',9)

# The hook of f keeps its own room, so that it is safe before a Regular mark.
# Every letter it can lean over is drawn back under it here.
k('f',rounds,-89)
k('f','gs',-77)
k('f','nmrup',-50)
k('f','vwxyz',-51)
k('f','t',-43)
k('f','fj',-46)
k('f','iı',-49,False)
k('f','l',-17)
k('f','h',-15)
k('f','bkþ',-13)
k('f','ß',-40)
k('f','ìîï',2,False)
k('f','í',-18,False)
k('f',end,-138)
k('f',dash,-44)
k('f',':;',-30)
k('f',opening,-24)
k('f',' ',-41)

# The tails that swing to the left under the letter before.
k('gjy','j',24)
k('q','j',74)
k('g','f',18)
k('([{\\_','y',34)
k('([{','j',88)
k('Q\\_','j',122)
k('Q','y',22)
k(']','j',18)
k('¿','j',48)
k('¡','j',34)
k('ç','j',30)

# A tail on the line and the foot of a capital or a figure.
k('adhilmnutk','BDEFHIKLMNPRÞ£25',13)
k('adhilmnutk','AÆX3',24)

# Straight capitals and curves
k('BOCDQÞ','AÆ',-33)
k('ODQ','TX',-29)
k('ODQ',diag,-38)
k('ODQ','K',-5)
k('ODQ',end,-22)
k('B','TVYWX',-13)
k('P','AÆ',-86)
k('P','J',-40)
k('P','VYWX',-19)
k('P',end,-116)
k('P','aæ',-35)
k('P',rounds,-42)
k('P','gs',-27)
k('P','u',-12)
k('P',dash,-30)
k('R',caps,-29)
k('R','T',-36)
k('R','VYW',-45)
k('R','U',-16)
k('R',rounds,-13)
k('R','uwyv',-12)
k('R','a',-5)
k('S','AÆ',-8)
k('S','TXY',-12)
k('C',caps,-15)
k('G','AÆ',-6)
k('F','AÆ',-62)
k('F','J',-43)
k('F',end,-103)
k('F','aæ',-45)
k('F',rounds+'sg',-34)
k('F','mnrup',-16)
k('F','xyvwz',-12)
k('F',caps,-10)
k('E','vwy',-10)
k('E','x',8)
k('L',caps,-27)
k('L','U',-27)
k('L','TYV',-108)
k('L','W',-88)
k('L','yvw',-38)
k('L','t',-15)
k('L',quotes,-103)
k('L',dash,-25)
k('L',rounds,-7)
k('KX',caps,-46)
k('KX',rounds,-28)
k('KX','uvwy',-31)
k('KX','a',-6)
k('KX',dash,-30)
k('KX','t',-25)
k('KX','AÆXx',13)
k('MRkx','AÆXx',13)
k('a','AÆXx',17)
k('KX','T',4)
k('NU','AÆ',-11)
k('U',end,-20)
k('U','aæ',-10)
k('A','U',-32)
k('A',caps,-45)
k('A',diag,-152)
k('A','Y',-130)
k('A','W',-125)
k('A','T',-107)
k('A','vy',-44)
k('A','w',-38)
k('A',rounds+'u',-10)
k('A','t',-16)
k('A',quotes,-95)
k('A',dash,-24)
k('A','AÆXx',14)
k('T','AÆ',-110)
k('T',caps,-35)
k('T','J',-36)
k('T','aæ',-64)
k('T',rounds,-72)
k('T','gs',-76)
k('T','mnpru',-55)
k('T','vwxyz',-63)
k('T',dash,-61)
k('T',end,-124)
k('T',':;',-40)
k('T','t',-19)
k('T','f',-10)
k('T',tall,6)
k('T','i',-2)
k(diag,'AÆ',-148)
k('Y','AÆ',-132)
k('W','AÆ',-117)
k(diag,caps,-42)
k('Y',caps,-58)
k(diag,'J',-26)
k(diag,'aæ',-51)
k(diag,rounds,-53)
k(diag,'g',-39)
k(diag,'s',-45)
k(diag,'mnpru',-23)
k(diag,'vwxyz',-13)
k(diag,end,-116)
k(diag,':;',-35)
k(diag,dash,-38)
k(diag,tall,10)
k(diag,'t',-13)
k('W','g',-32)
k('W',end,-103)
k('Y',rounds+'aæ',-76)
k('Y','gs',-65)
k('Y','mnpru',-37)
k('Y','vwxyz',-32)
k('Y',dash,-66)
k('Y',end,-126)
k('Z',caps,-12)
k('Z',rounds,-11)
k('Z','uvwy',-20)
k('TVWYFX','TVWY',12)
k('VXWY','XVWY',14)
k('J','AÆ',-15)

# Set the open capitals in words and leave full clearance for accents.
k('T','ií',-24,False)
k('T','oecqœ',-99,False)
k('T','aæ',-89,False)
k('F','ií',-22,False)
k('VYW','ií',-14,False)
k('P','rnm',-10)
k('P','ií',-8,False)
k('P','hl',-6)
k('P','vwy',-7)
k('P',caps,-9)
k('Y',rounds+'aæ',-99,False)
k('KX','i',-4)

# Combinations with ascenders and accents
k('TVWXYF','ìîï',29,False)
k('TVWXYF','àâäãåèêëòôöõùûü',-20,False)
k('T','éóáúñ',-36,False)
k('T','ýÿ',-4,False)
k('VYW','ñýÿ',-17,False)
k('ÎÏ','ÎÏ',23,False)
k('îï','îï',26,False)

# Punctuation
k(opening,'AÆ',-77)
k(opening,'J',-44)
k(opening,caps,-18)
k(opening,rounds+'ag',-24)
k(opening,'s',-16)
k(opening,'vwy',5)
k('oþpb',quotes,-33)
k('aemnhsæœ',quotes,-15)
k('wvy',quotes,6)
k('ODQ',quotes,-16)
k('’','s',-27)
k('’',rounds+'a',-30)
k('’','mnrup',-15)
k('’','t',-7)
k(end,quotes,-63)
k(end,'VYWT',-109)
k(end,'vwy',-54)
k('(','ACGOQ',-14)
k('(',rounds,-14)
k(rounds,')',-10)
k('Q',')}',25)
k('Q','gpþ',23)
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
k('Q','J',82)
k('_','J',68)
k('q','J',56)

# Keep the longer sweeping tail of y clear of Q and g.
k('Q','y',42)
k('g','y',52)

# Proportional figures only
k('1','1',-16)
k('1','7',-21)
k('0','7',-20)
k('7','4',-62)
k('7','0',-17)
k('7','69',-25)
k('7','3',-9)
k('7',end,-76)
k('7',':;',-21)
k('4','1',-10)
k('4','7',-31)
k('9','7',-16)
k('9',end,-36)
k(end,'7',-35)
k('9','4',-18)
k('9','6',-14)
k('7','1',-9)
k('6','7',-10)
k('2','7',-15)
k('3','7',-9)
k('0',end,-12)
k('1','4',-16)
k('1','0689',-14)
k('068','1',-12)

# The swinging tail of y, clear of whatever reaches below the line before it.
k('Q','y',86)
k('Q','ß',27)
k('\\','y',50)
k('_','y',70)
k('g','j',113)
k('g','t',25)
k('t','t',13)

# f again: before capitals and the marks that close.
k('f','ACGOQJÆŒSZX',-40)
k('f','BDEFHIKLMNPRÞ',-20)
k('f','TUVWY¥',-6)
k('f','’”',-26)
k('f','?',-49)
k('f','!',-58)
k('f',')',-28)
k('f',']}',-42)
k('f','\\',-10)
k('f','™°*',-34)

# Leave space for the two ends of the crossing stroke.
k('himnlu','x',15)
k('d','x',9)
k('x','t',11)

# The turned legs of R and K still clear a capital serif. Let lowercase letters
# nest over the tip, keeping the bowl close to a following round.
k('R',rounds,-31)
k('K',rounds,-36)
k('R','aæ',-18)
k('K','aæ',-15)
k('KR','inmpr',-16)
k('KR','sg',-11)
k('R','uvwy',-34)
k('K','uvwy',-42)

k('r',rounds,-38)
k('r','g',-25)
k('r','s',-13)



# Bring lowercase letters comfortably under the trimmed top serifs without
# crowding accents or tall strokes.
k('VW','oecdqœaægs',-75,False)
k('VW','i',-28,False)
k('Y','i',-26,False)
k('VW','mnpru',-36,False)

# The exit at the baseline can lie under a round. The ends of s and x
# meet the same stroke head on.
k(stems,'o',-6)
k(stems,'s',7)
k(stems,'z',5)
k('adhilmnu','g',-5)
k('adhilmnu','AÆX',27)
k('adhilmnu','25£',20)
k('a','x',16)
k('d','x',15)
k('t','o',-23)
k('t','g',-10)
k('t','x',2)
k('ecœæ','g',-9)
k('ecœæ','vwxy',-2)
k('oþbpð','g',-7)
k('oþbpð','inmr',-6)
k('oþbpð','t',-7)
k('g','g',6)
k('g',end,-17)
k('g','J',43)
k('g','_',22)
k('g','%',10)
k('r','j',12)
k('r','aæ',-42)
k('vwy','g',-13)
k('vwy','o',-22)
k('wvy','a',-23)
k('x','o',-32)
k('f','o',-97)
k('f','X',-23)
k('q','y',17)
k('Q','f',42)
k('Q','j',150)
k('j','j',31)
k('X','vwy',-45)
k('Z','vwy',-31)
k('A','X',19)
k('A','o',-19)
k('VYW','bhklþ',16)
k('VYW','éóáú',-50,False)
k('VYW','vwxy',-26,False)
k('Y','mnpru',-51,False)
k('Y','vwyx',-46,False)
k('Y','gs',-78,False)
k('T','d',-91,False)
k('T','j',-24,False)
k('T','ø',-88,False)
k('U','bhkþ',11)
k('F','j',-14)
k('F','vwy',-20)
k('L','vwy',-50)
k('J','oae',-12)
k('¥','bhkþ',30)
k('1','3',-7)
k('6','1',-19)
k('568','7',-18)
k('56','9',-11)
k('7','8',-9)
k('7','2',-7)
k('(','j',108)
k('{','j',101)
k('[','j',96)
k(']','j',61)
k('|','j',40)
k('¡','j',60)
k('¿','j',92)
k('¿','J',17)
k('¿','y',28)
k('¿','_',11)
k(',','j',34)
k(';','j',22)
k(',','y',14)
k('§','j',24)
k('(','y',45)
k('\\','y',67)
k('_','y',84)
k('_','j',147)
k('_','f',39)
k('_','ß',26)
k('ï','™',11,False)

# r2c6: with trimmer teardrops on r and f, close white pockets after r and ease snug f pairs.
if False:
    k('r','oecqœ',-40)
    k('r','d',-44)
    k('r','aæ',-44)
    k('r','g',-27)
    k('r','s',-16)
    k('r','vwxy',4)
    k('r','t',14)
    k('r','i',4)
    k('r','nmu',5)
    k('r','r',14)
    k('r','p',10)
    k('f','iı',-39,False)
    k('f','l',-10)
    k('f','f',-40)
    k('f','g',-67)

# r2c8: even, tighter headline kerning and lowercase pair refinements (extending safely to Latin).
if False:
    k('A','V',-180)
    k('A','W',-152)
    k('A','Y',-152)
    k('A','T',-122)
    k('V','AÆ',-176)
    k('W','AÆ',-144)
    k('Y','AÆ',-154)
    k('T','AÆ',-126)
    k('F','AÆ',-96)
    k('P','AÆ',-118)
    k('L','TYV',-136)
    k('L','W',-114)
    k('R','VYW',-74)
    k('R','T',-56)
    k('ODQ',diag,-56)
    k('BOCDQÞ','AÆ',-48)
    k('VW',caps,-60)
    k('Y',caps,-76)
    k('k','o',-26)
    k(ups,'oa',-27)
    k(ups,'ecdqœæ',-24)
    k('(','f',38)
    k('[','f',34)
    k('{','f',36)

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
ease('ª','ÐĐ⁸',15)
ease('ª',like('vwy'),7)
ease('―','ŧ',10)

# A fraction slash can take the figures of the text, or tuck between a superior and
# an inferior. It runs farther under a 7 and over the slope of a 4.
for i,c in enumerate('0123456789'):
    tune(c,'⁄',(-34,-5,-8,-34,-8,-34,-29,-112,-26,-66)[i])
    tune('⁄',c,(-40,-22,-19,-19,-120,-24,-69,-2,-26,-26)[i])
    tune(superiors[i],'⁄',(-260,-196,-212,-249,-202,-256,-242,-321,-232,-291)[i])
    tune('⁄',inferiors[i],(-306,-282,-275,-278,-379,-274,-340,-249,-292,-290)[i])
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

# The wider nib on the caron needs a little extra room beside letters
# that reach past the shoulder, including the narrow high vowels.
ease('ďľ',high_U+high_V+high_T+high_L+ascenders+'NÑŃŅŇŊJĴZXŹŻŽ',16)
ease('ďľ','ïīĩìîĵjĭí!?)]}ÐĐŁł¥ħ¤№™¯¨`’”*°₦₩₽₺₪',19)
ease('ďľ',superiors+'7¼½¾⅓⅔⅛⅜⅝⅞',20)
ease('ďľ','iįĳ′″≥',14)
ease('ť','X™',10)
ease(high_T,'ĵ',30)
ease('V'+high_W+high_Y,'īĭ',14)
ease('ďľť','īĭ',8)
ease('/','ĭ',10)
ease('Ï','ĥ',22)
ease('ĵ','⅔',10)
ease('ĵ','⅞',8)
ease(like('hmnu',1),'ə',12)
ease('đ','ĵî⅔⅞¼½¾⅓⅛⅜⅝¥'+high_T+superiors,15)
ease('fſ','ïĩīĭ',8)
ease('ſ',ascenders+'™',12)
ease('ï','¹²³⁷⁹⅞',17)
ease('ĩīĭ','¹²³⁷⁹',12)
ease('ŀ','₺',9)
ease('ş',sweep,10)
ease('¶¸',sweep+tails+'JĴ',27)
ease('¦',sweep,40)
ease('ĄąĮįųĘļ',sweep+tails,23)
ease('ĄąĮįųĘļ','JĴ',15)
ease('ĄąĮįų', 'fſ',40)
ease('ĄąĮįų', 'ß',20)
ease('ĄąĮįų', '/₀₁₂₃₅₆',15)
ease('ĄąĮįų','_)',8)

# Marks meeting the tips of the letters or another figure.
ease(like('adhilmnu',1),'¤',24)
ease(like('adhilmnu',1),'‡›',10)
ease(like('gr',1),'⁴⁶⁸',16)
ease(like('g',1),'‰₃₄₅',10)
ease(like('g',1),'JĴ_⁴',9)
ease('_','₈',12)
for digits in (superiors,inferiors):
    ease(digits[4],digits,10)
    ease(digits[:4]+digits[5:],digits[4],10)
    ease(digits[2]+digits[3]+digits[6]+digits[8],digits[3]+digits[5],5)
ease('⁴',like('prvwyxnmtu')+'₺',13)
ease('⁰²³⁵⁶',like('t')+'ħŦ',12)
ease('⁷',high_U+high_V+ascenders+'X',12)
ease('⁷','ï',22)
ease('⁹','ħŦĵ⁷',12)
ease('¼¾','₀₇₉₆',12)
ease('₀₁₂₃₄₅₆₈',sweep,30)
ease('₁₂₄₆₈',tails+'JĴ',23)
ease('₀₄₉',like('A')+'ÆX',13)
ease('₆₈','_',17)
ease('₇','Ł₽',11)
ease('₦₩₴','ÐĐŧ',14)
ease('₫',like('t')+'%_Ŧ‰⁰⁶⅞',14)
ease('₫',sweep,110)
ease('₫',tails+like('A')+'ÆX₀₆₉',24)
ease('₹',ascenders+'ï²',14)

# Leave room for an upright closing mark at the end of a slanted word.
# Within the italic, set the next letter back under the accent.
text = original | sides.keys() | set('‹›―′″¦¶‡‰ªº⁄' + superiors + inferiors)
for accented,amount in [('ď',60), ('ľ',56), ('ť',30), ('đ',15),
                         ('iíìîïĩīĭįjĵ',14)]:
    for l in accented:
        for r in text:
            pairs[l,r]=pairs.get((l,r),0)-amount

# The overhang of the raised figures is greatest before a high stop.
for figures in (superiors,inferiors):
    for i,amount in [(0,29),(5,20),(7,27),(9,18)]:
        ease(figures[i],figures+'⁄',-amount)

# Only the hook changes in the forms before j. Carry over the pairs on their left side
# and set the following j closer than with the full hooks.
context_pairs={(l,before_j(r)):amt for (l,r),amt in pairs.items() if r in short_hooks}
for c,gap in [('ą',67),('į',49),('ų',69)]:
    for j in sweep:
        context_pairs[before_j(c),j]=gap
for l in 'QĄąĮįų_':
    context_pairs[l,before_j('į')]=context_pairs.get((l,before_j('į')),0)+40
context_pairs['Ą',before_j('į')]+=12

# r2c8: open capitals before unaccented lowercase (kept after extend_pairs so accents keep full clearance).
if False:
    k('T','oecqœ',-130,False)
    k('T','aæ',-120,False)
    k('T','gs',-104,False)
    k('T','mnpru',-86,False)
    k('T','vwxyz',-90,False)
    k('T','d',-96,False)
    k('V','oecqœaægs',-110,False)
    k('W','oecqœaægs',-102,False)
    k('V','mnpru',-64,False)
    k('W','mnpru',-58,False)
    k('V','vwxy',-48,False)
    k('W','vwxy',-44,False)
    k('VW','d',-82,False)
    k('Y','oecqœaæ',-136,False)
    k('Y','gs',-112,False)
    k('Y','mnpru',-86,False)
    k('Y','vwx',-74,False)
    k('Y','d',-104,False)
    k('F','aæ',-72,False)
    k('F','oecqœsg',-62,False)
    k('F','d',-42,False)
    k('F','mnrup',-42,False)
    k('F','i',-34,False)
    k('F','vwxyz',-34,False)
    k('P','aæ',-68,False)
    k('P','oecqœ',-64,False)
    k('P','gs',-44,False)
    k('P','u',-24,False)
    ease(like('Y'),'Ə',10)
    ease('Ľ',like('VYT')+'Ŧ',20)
