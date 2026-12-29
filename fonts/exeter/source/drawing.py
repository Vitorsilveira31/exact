"""Drawing tools for Exeter. Every number that shapes a letter passes through path, oval, box, move, stronger, put or
space, so the weights between Regular and Bold can be made by blending those numbers."""
import pathops as po
from fontTools.agl import UV2AGL
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.misc.bezierTools import solveQuadratic, splitCubicAtT
from fontTools.cu2qu.cu2qu import curve_to_quadratic

drawings = {}
encoding = {}

def glyphname(c):
    if len(c) != 1:
        return c
    return UV2AGL.get(ord(c), 'uni%04X' % ord(c))

def put(c, width, outline):
    name = glyphname(c)
    drawings[name] = (round(width), outline)
    if len(c) == 1:
        encoding[ord(c)] = name
    return outline

def ink(c):
    return drawings[glyphname(c)][1]

def adv(c):
    return drawings[glyphname(c)][0]

def path(*points):
    """One closed contour. A pair is a line endpoint, a sextet a cubic."""
    p = po.Path()
    p.moveTo(*points[0])
    for a in points[1:]:
        if len(a)==2:
            p.lineTo(*a)
        else:
            p.cubicTo(*a)
    p.close()
    return p

def together(*parts):
    p = po.Path()
    for s in parts:
        if s is not None:
            p.addPath(s)
    return p

def join(*parts):
    p = parts[0]
    for q in parts[1:]:
        if q is not None:
            p = po.op(p,q,po.PathOp.UNION)
    return p

def cut(p,*parts):
    for q in parts:
        p = po.op(p,q,po.PathOp.DIFFERENCE)
    return p

def move(p, x=0, y=0, sx=1, sy=1, xy=0, yx=0):
    return p.transform(sx, yx, xy, sy, x, y)

def box(l,b,r,t):
    return path((l,b),(l,t),(r,t),(r,b))

def oval(l,b,r,t, k=.554):
    x,y=(l+r)/2,(b+t)/2
    a,d=(x-l)*k,(y-b)*k
    return path((l,y),(l,y+d,x-a,t,x,t),(x+a,t,r,y+d,r,y),
                (r,y-d,x+a,b,x,b),(x-a,b,l,y-d,l,y))

def extremal(curve):
    ts = set()
    for a,b,c,d in zip(*curve):
        ts.update(t for t in solveQuadratic(d-3*c+3*b-a,2*(a-2*b+c),b-a)
                  if .0001<t<.9999)
    return splitCubicAtT(*curve, *sorted(ts)) if ts else [curve]

def rounded(pt):
    return tuple(round(v) for v in pt)

def convert(p):
    pen = TTGlyphPen(None)
    p = po.Path(p)
    if p:
        p.simplify(clockwise=True)
    for op, pts in p.segments:
        if op=='moveTo':
            last=pts[0]
            pen.moveTo(rounded(last))
        elif op=='lineTo':
            if rounded(last)!=rounded(pts[0]):
                pen.lineTo(rounded(pts[0]))
            last=pts[0]
        elif op in ('curveTo','qCurveTo'):
            if op=='qCurveTo':   # the path operations reduce a cubic that is nearly a parabola
                (a,b),(c,d),(e,f)=last,*pts
                pts=((a+2*(c-a)/3,b+2*(d-b)/3),(e+2*(c-e)/3,f+2*(d-f)/3),(e,f))
            for arc in extremal((last,)+pts):
                q = list(map(rounded,curve_to_quadratic(arc, .55)))
                if q[0]!=q[-1]:
                    if len(q)==3 and q[1] in (q[0],q[2]):
                        pen.lineTo(q[-1])
                    else:
                        pen.qCurveTo(*q[1:])
            last=pts[-1]
        elif op=='closePath':
            pen.closePath()
        else:
            raise ValueError(op)
    return pen.glyph()

def stronger(p,by):
    edge=po.Path(p)
    edge.stroke(by,po.LineCap.BUTT_CAP,po.LineJoin.MITER_JOIN,4)
    return join(p,edge)

def space(n, left, right):
    """Add white at the sides of a finished glyph."""
    w,p = drawings[n]
    drawings[n] = (round(w+left+right),move(p,left))
