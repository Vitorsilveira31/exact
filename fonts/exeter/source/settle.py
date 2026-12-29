"""Finish a leaned outline.

Leaning moves the leftmost and rightmost place of every round away from the
point drawn there. The short arcs left between the two would show as small
flats once rounded to whole units. Here the points move back to the extremes
and the curve between them is drawn again, to within a unit or two. Nothing is
designed here: it reads a finished outline and calls none of the drawing tools,
so the calls that draw the letters stay the same in every weight."""
import math
import pathops as po
from fontTools.misc.bezierTools import solveQuadratic, splitCubicAtT

SMALL,LARGE=2.4,.007     # how far a redrawn curve may leave the drawn one: units, and share of its length

def at(c,t):
    s=1-t
    return tuple(s*s*s*a+3*s*s*t*b+3*s*t*t*d+t*t*t*e for a,b,d,e in zip(*c))

def way(c,t):
    """Unit direction of a cubic."""
    s=1-t
    v=tuple(3*s*s*(b-a)+6*s*t*(d-b)+3*t*t*(e-d) for a,b,d,e in zip(*c))
    if math.hypot(*v)<1e-6:
        v=(c[3][0]-c[0][0],c[3][1]-c[0][1])
    return unit(v)

def unit(v):
    n=math.hypot(*v) or 1
    return v[0]/n,v[1]/n

def turn(a,b):
    return abs(math.degrees(math.atan2(a[0]*b[1]-a[1]*b[0],a[0]*b[0]+a[1]*b[1])))

def contours(p):
    """Lists of lines (two points) and cubics (four)."""
    out=[]
    for op,pts in p.segments:
        if op=='moveTo':
            now=[]
            start=last=pts[0]
        elif op=='lineTo':
            if math.dist(last,pts[0])>.05:
                now.append((last,pts[0]))
            last=pts[0]
        elif op=='curveTo':
            now.append((last,)+tuple(pts))
            last=pts[-1]
        elif op=='qCurveTo':
            q,e=pts
            now.append((last,tuple(a+2*(b-a)/3 for a,b in zip(last,q)),
                        tuple(a+2*(b-a)/3 for a,b in zip(e,q)),e))
            last=e
        elif op=='closePath':
            if math.dist(last,start)>.05:
                now.append((last,start))
            out.append(now)
    return out

def square(v):
    """Snap a direction that is as good as level or upright."""
    x,y=v
    if abs(y)<.012: return (math.copysign(1,x),0)
    if abs(x)<.012: return (0,math.copysign(1,y))
    return v

def fit(points,a,b):
    """The cubic through these points that leaves along a and arrives along b."""
    p,q=points[0],points[-1]
    d=[0]
    for m,n in zip(points,points[1:]):
        d.append(d[-1]+math.dist(m,n))
    if d[-1]<1e-6:
        return None,0
    ts=[v/d[-1] for v in d]
    for _ in range(12):
        c11=c12=c22=x1=x2=0
        for t,o in zip(ts,points):
            s=1-t
            b0,b1,b2,b3=s*s*s,3*s*s*t,3*s*t*t,t*t*t
            r=[o[i]-p[i]*(b0+b1)-q[i]*(b2+b3) for i in (0,1)]
            u=(a[0]*b1,a[1]*b1)
            v=(-b[0]*b2,-b[1]*b2)
            c11+=u[0]*u[0]+u[1]*u[1]
            c12+=u[0]*v[0]+u[1]*v[1]
            c22+=v[0]*v[0]+v[1]*v[1]
            x1+=u[0]*r[0]+u[1]*r[1]
            x2+=v[0]*r[0]+v[1]*r[1]
        det=c11*c22-c12*c12
        if abs(det)<1e-9:
            return None,99
        m,n=(x1*c22-x2*c12)/det,(c11*x2-c12*x1)/det
        if m<=0 or n<=0:
            return None,99
        c=(p,(p[0]+a[0]*m,p[1]+a[1]*m),(q[0]-b[0]*n,q[1]-b[1]*n),q)
        new=[]
        for t,o in zip(ts,points):
            e=at(c,t)
            s=1-t
            v=[3*s*s*(k1-k0)+6*s*t*(k2-k1)+3*t*t*(k3-k2) for k0,k1,k2,k3 in zip(*c)]
            w=v[0]*v[0]+v[1]*v[1]
            new.append(min(1,max(0,t-((e[0]-o[0])*v[0]+(e[1]-o[1])*v[1])/w)) if w else t)
        ts=[0]+new[1:-1]+[1]
    return c,max(math.dist(at(c,t),o) for t,o in zip(ts,points))

def extremes(c):
    ts=set()
    for a,b,d,e in zip(*c):
        ts.update(t for t in solveQuadratic(e-3*d+3*b-a,2*(a-2*b+d),b-a) if .002<t<.998)
    return sorted(ts)

def redraw(run,before,after,closed):
    """One smooth run of cubics, drawn again with its points at the extremes."""
    marks=[]                      # position in the run, whether an extreme
    for i,c in enumerate(run):
        if i or closed:
            v=way(c,0)
            marks.append((i,square(v)!=v or 0 in v))
        marks+=[(i+t,True) for t in extremes(c)]
    if closed:
        first=next((m for m,e in marks if e),0)
        i,t=int(first),first-int(first)
        if t:
            l,r=splitCubicAtT(*run[i],t)
            run=[r]+run[i+1:]+run[:i]+[l]
        else:
            run=run[i:]+run[:i]
        return redraw(run,None,None,False)
    end=len(run)
    keep=[0,end]+[m for m,e in marks if e]
    spare=[m for m,e in marks if not e]
    def pick(u):
        i=min(int(u),end-1)
        return i,u-i
    def heading(u,side):
        i,t=pick(u)
        if side<0 and t==0 and i:
            i,t=i-1,1
        return square(way(run[i],t))
    def span(u,v,extra):
        n=max(10,int((v-u)*20))
        points=[at(run[pick(u+(v-u)*k/n)[0]],pick(u+(v-u)*k/n)[1]) for k in range(n+1)]
        size=sum(map(math.dist,points,points[1:]))
        if size<8:            # a sliver beside a join
            return [(points[0],points[-1])]
        c,err=fit(points,
                  before if u==0 and before else heading(u,1),
                  after if v==end and after else heading(v,-1))
        if err<SMALL+LARGE*size:
            return [c] if c else []
        inside=[m for m in extra if u+1e-6<m<v-1e-6]
        if inside:
            m=inside[len(inside)//2]
            return span(u,m,extra)+span(m,v,extra)
        if v-u>.05:
            m=(u+v)/2
            return span(u,m,extra)+span(m,v,extra)
        return [c] if c else []
    keep=sorted(set(keep))
    out=[]
    for u,v in zip(keep,keep[1:]):
        out+=span(u,v,spare)
    return out

def settle(p):
    p=po.Path(p)
    p.simplify(clockwise=True)
    new=po.Path()
    for c in contours(p):
        n=len(c)
        def corner(i):            # between piece i-1 and piece i
            a,b=c[i-1],c[i]
            if len(a)==2 or len(b)==2:
                return True
            return turn(way(a,1),way(b,0))>5
        starts=[i for i in range(n) if corner(i)]
        if not starts:
            pieces=redraw(c,None,None,True)
        else:
            c=c[starts[0]:]+c[:starts[0]]
            pieces=[]
            i=0
            while i<n:
                if len(c[i])==2:
                    pieces.append(c[i])
                    i+=1
                    continue
                j=i+1
                while j<n and not corner(j):
                    j+=1
                run=c[i:j]
                a,b=c[i-1],c[j%n]
                line=lambda s: unit((s[1][0]-s[0][0],s[1][1]-s[0][1]))
                before=line(a) if len(a)==2 and turn(line(a),way(run[0],0))<5 else None
                after=line(b) if len(b)==2 and turn(line(b),way(run[-1],1))<5 else None
                pieces+=redraw(run,before,after,False)
                i=j
        new.moveTo(*pieces[0][0])
        for s in pieces:
            if len(s)==2:
                new.lineTo(*s[1])
            else:
                new.cubicTo(*s[1],*s[2],*s[3])
        new.close()
    return new
