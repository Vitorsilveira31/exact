"""Optical pair adjustments in design units, before conversion to GPOS."""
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

rounds='ocdeqœ'
ups='vwy'
tall='bhklþ'
caps='CGOQŒ'
diag='VYW'
end='.,…'
quotes='’”'
opening='‘“'
dash='-–—'

# Lowercase
k('oþpb','vwyx',-16)
k('oþpb','z',-9)
k('oþpb','t',-7)
k('oþpb',end,-18)
k('eæœ','x',-11)
k('eæœ','t',-6)
k('c',rounds,-8)
k('c','kvwxy',-5)
k('s','vwy',-6)
k('g','vw',12)
k('g','rnmip',4)
# Keep r snug against following letters now that its teardrop reaches slightly less far.
k('r',rounds,-31)
k('r','aæ',-20)
k('r','s',-12)
k('r','g',-18)
k('r','vwxy',3)
k('r','t',2)
k('r','f',5)
k('r',quotes,3)
k('r',end,-57)
k('r',dash,-20)
k('t',rounds,-10)
k('t','truf',5)
k('t','vwy',11)
k('f',rounds,-21)
k('f','aæ',-15)
k('f','ij',1)
k('f',tall,30)
k('f','f',6)
k('f','vwxy',14)
k('f','t',11)
k('f',opening,7)
k('f',end,-34)
k('f','ìîï',34,False)
k('k',rounds,-25)
k('k','aæ',-9)
k('k','g',-12)
k('k','tf',3)
k('k','xyvw',8)
k('k',dash,-23)
k('x',rounds,-21)
k('x','aæ',-6)
k('x',dash,-17)
k(ups,rounds,-19)
k(ups,'aæ',-20)
k(ups,'g',-10)
k(ups,'s',-12)
k(ups,'z',-5)
k(ups,end,-49)
k('w',end,-43)
k(ups,dash,-17)
k('vwxy','vwxy',17)
k('vwxy','inmrup',4)
k('z',rounds,-10)
k('j','j',16)
k('q','j',100)
k('pþ','j',15)
k('g','j',65)
k('y','j',7)
k('ç','j',27)
k('Q','j',129)
k('([{','j',103)
k(']¿','j',56)
k('¡','j',34)
k('\\','j',114)
k('_','j',135)

# The rounded end of r draws back in a double r, without moving its foot.
k('r','r',2)
k('r','bhlk',-5)
k('t','aæ',6)
k('eæœ','aæ',2)
k('eæœ','vwy',-15)
k('g',rounds,-8)
k('g','aæ',-5)
k('hnmli','t',-5)
k('s','t',-4)
k('a','t',-6)
k('a','vwy',-15)
k('a','g',-4)
k('c','t',-6)
k('nmuhi','vwy',-9)
k('q','y',8)
k('\\','y',17)
k('u','XxÆ',8)
k('vw','t',6)
k('x','ß',6)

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
k('f','UVWYX¥',23)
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

# The f reaches a little further over the capitals and closing marks.
k('f','BDEFHIKLMNPRTÞ',8)
k('f',quotes,15)
k('f',')',31)
k('f','}',3)
k('f','\\',16)
k('f','™',10)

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

# Fit low letters under the side caron. The round letters and u leave
# a little more white beside the foot than n does. Set these before
# extending the pairs so vowels like á and ú keep the same rhythm.
for c,tuck in [('ď',10),('ľ',14)]:
    k(c,'mnpqrsvwxyzıŋ',-tuck)
    k(c,'acdegouæœə',-tuck-10)

# Each new letter inherits the pair on the corresponding face of the
# existing letter. Leave original exceptions (e.g. T/é vs T/e) intact.
def extend_pairs():
    sides = {c:unicodedata.normalize('NFD',c)[0]*2 for c in above+below+beside}
    sides.update({
        'Đ':'DD', 'đ':'dd', 'Ħ':'HH', 'ħ':'hh', 'Ł':'LL', 'ł':'ll',
        'Ŀ':'LL', 'ŀ':'l·', 'Ŧ':'TT', 'ŧ':'tt', 'Ŋ':'NN', 'ŋ':'nn',
        'ĸ':'kk', 'ſ':'ff', 'Ə':'OO', 'ə':'oo', 'ẞ':'HB',
        'Ĳ':'IJ', 'ĳ':'ij', 'µ':'uu', '‐':'--', '‚':',,', '„':',,',
    })
    starts, ends = {}, {}
    for c,(start,end) in sides.items():
        starts[start] = starts.get(start,'') + c
        ends[end] = ends.get(end,'') + c
    for (a,b),value in list(pairs.items()):
        for l in a + ends.get(a,''):
            for r in b + starts.get(b,''):
                pairs[l,r] = value

extend_pairs()


# The sloping cut on the side caron allows close spacing at the x-height.
# Open just the high pairs, especially a second ascender or an upper quote.
def tune(left,right,amount):
    k(left,right,amount,False)

high_U = 'UÙÚÛÜŨŪŬŮŰŲ'
high_W = 'WŴẀẂẄ'
high_Y = 'YÝŸŶỲ'
high_T = 'TŢŤŦȚ'
high_L = 'BDEFHIKLMNPRÈÉÊËÌÍÎÏÑÞĎĐĒĔĖĘĚĤĨĪĬĮİĲĶĹĻĽĿŃŅŇŊŔŖŘ'
ascenders = 'bhklþĥħķĺļľŀ'
for c,offset in [('ď',13),('ľ',7)]:
    tune(c,'āäĕğ',-8)
    tune(c,'ăš',offset)
    tune(c,ascenders+'\\ïĭV'+high_W+high_Y,72+offset)
    tune(c,high_U+'X)ī',64+offset)
    tune(c,high_L+'№¥⁷₪₿',56+offset)
    tune(c,'Ð™}¯Ħĩ²',46+offset)
    tune(c,high_T+']ì¹³łŁ',40+offset)
    tune(c,'JĴ₩¨⅞₦',32+offset)
    tune(c,'’”*⁵⁸⁹',24+offset)
    tune(c,'îĵřZŹŻŽ₽⅔7¼½⅓⅛`¾⁰⅜⅝?',15+offset)
    tune(c,'ijįĳ',16)

# Narrow vowels with wide accents, and the top of the long s.
tune(high_T+'VFX'+high_W+high_Y,'ĩīĭ',22)
tune('f','ĩīĭ',32)
tune('f','№²⁷',14)
tune('ÏĪ','ĥ',26)
tune('Ï','ĨĪ',18)
tune('ĨĪ','Ï',18)
tune('îĵ','ħ',22)
tune('ĵ','î',18)
tune('î','ĵ',16)
tune('ĩīĭ','ïĭ',16)
tune('ï','ĩīĭ',16)
tune('ĩīĭ',high_Y+high_W+'V\\'+ascenders,17)
tune('đ','ħ¥ĩîĵ',18)
tune('¥','ħĩ',20)
tune('ſ',high_L+'№₪₿',34)
tune('ſ',high_W+high_Y+high_T+high_U+'VXĦ¥\\™}Ð]JĴ₩₦',28)
tune('ſ','¯¨⁷²¹³⁹⁸',33)
tune('ſ',ascenders+'ïĩīĭ',58)
tune('ſ','łŁ',16)

# Space the hooks from descending neighbours. For these pairs the last
# stroke below the writing line determines which letters can fit together.
for c,gap in [('Ą',134),('Į',118),('į',126),('ą',114),('Ę',113),('ų',91),
              ('ę',32),('ļ',38),('ţ',76),('ț',21),('ŋ',8),('¶',67),('¸',55)]:
    tune(c,'jĵ',gap)
for c,gap in [('Ą',70),('Į',54),('į',61),('ą',49),('Ę',48),('ų',26)]:
    tune(c,'JĴ',gap)
    tune(c,'_',gap-24)
tune('ţ','JĴ',10)
tune('Ąį','yýÿŷỳ',39)
tune('Į','yýÿŷỳ',24)
tune('ąĘ','yýÿŷỳ',33)
tune('ų','yýÿŷỳ',5)
tune('Ąį','/',30)
tune('Į','/',14)
tune('ąĘ','/',12)
tune('Ąį','gĝğġģ',20)
tune('Į','gĝğġģ',6)
tune('Ąį',')]}',10)

tune('ł','ÐĐ',17)
tune('ŀ','Łłŧ',11)
tune('ďľ','₹₺',10)
tune('vwŵẁẃẅ','ſ',7)
tune('ſ','V¥'+high_W+high_Y+high_U,48)
tune('ſ','⅞',17)
tune('¥','⁷',9)
tune('⁴','vwyýÿŵŷẁẃẅỳ',10)

# Descending figures following a letter or preceding j.
tune('QĄį','₁₂',19)
tune('_','₁₂₃₅',13)
tune('₁₂','_',13)
tune('cçćĉċč','₇',12)
tune('tţťŧț','₉',8)
tune('₁₂₄','jĵ',103)
tune('₁₂₄','JĴ',38)
tune('₀','jĵ',18)
tune('₃₅₆₈','jĵ',46)
tune('₄','XxÆ',10)

# A fraction slash can take lining figures, or tuck between a superior and
# an inferior. Let it run farther under a 7 or over the slope of a 4.
for i,c in enumerate('0123456789'):
    tune(c,'⁄',(-54,-14,-16,-48,-16,-48,-48,-112,-45,-85)[i])
    tune('⁄',c,(-54,-35,-32,-34,-145,-32,-94,-10,-45,-45)[i])
    tune(superiors[i],'⁄',(-268,-200,-208,-249,-206,-249,-247,-314,-244,-290)[i])
    tune('⁄',inferiors[i],(-300,-277,-271,-277,-360,-272,-335,-247,-293,-290)[i])
for figures in (superiors,inferiors):
    tune(figures[7],figures[4],-22)
    tune(figures[0]+figures[1]+figures[6]+figures[9],figures[7],-8)

# Prices and quantities.
tune('₹₽','4',-46)
tune('₹','06',-16)
tune('₽','56',-18)
tune('₺','127',-49)
tune('₺','38',-26)
tune('₩₦','1',-22)
tune('₫','46',-20)
tune('₫','7',9)
tune('17','¢',-36)
tune('7','‰',22)
tune('1','¼½¾⅓⅔⅛⅜⅝',-19)
tune('7','¼½¾⅓⅔⅛⅜⅝⅞',9)

# Only the hook changes in the forms before j. Carry over entry-side pairs
# and set the following j closer than with the full-length hooks.
context_pairs = {(l,before_j(r)):amt for (l,r),amt in pairs.items() if r in short_hooks}
for c,gap in [('ą',42),('į',58),('ų',42)]:
    for j in 'jĵ':
        context_pairs[before_j(c),j] = gap
# The short hook on i also reaches back under its left serif.
for l in 'Q_Ąį':
    context_pairs[l,before_j('į')] = 30
for l in '\\ąĮ':
    context_pairs[l,before_j('į')] = 14
