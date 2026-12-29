"""One font file with every weight between two masters whose sources can be blended.
python3 variable.py regular bold out.ttf        build
python3 variable.py regular bold out.ttf --check   build, then compare it with the fixed weights"""
import json, math, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import blend
from blend import compare, mix, record
from fontTools.cu2qu.cu2qu import curves_to_quadratic
from fontTools.misc.bezierTools import solveQuadratic, splitCubicAtT
from fontTools.pens.ttGlyphPen import TTGlyphPen
NAMES = ((400, "Regular"), (500, "Medium"), (600, "SemiBold"), (700, "Bold")); LO, HI = 400, 700
def outline(p):
    """The finished outline of a glyph as closed contours of lines and cubics, nothing of no length."""
    import pathops as po
    p = po.Path(p); out = []
    if p: p.simplify(clockwise=True)
    for op, pts in p.segments:
        if op == "moveTo": c = [pts[0]]; out.append(c); last = pts[0]
        elif op == "closePath":
            if max(abs(last[0] - c[0][0]), abs(last[1] - c[0][1])) > 1e-6: c.append([c[0]])
        else:
            if op == "qCurveTo": (a, b), (x, y), (e, f) = last, *pts; pts = ((a + 2 * (x - a) / 3, b + 2 * (y - b) / 3), (e + 2 * (x - e) / 3, f + 2 * (y - f) / 3), (e, f))
            if max(max(abs(q[0] - last[0]), abs(q[1] - last[1])) for q in pts) > 1e-6: c.append(list(pts))
            last = pts[-1]
    return out
def master(job):
    """Runs alone in a process: the outlines of one weight, or the font of that weight from outlines made elsewhere."""
    j = json.load(open(job)); b = blend.load(j["src"], replay=j["log"]); d = sys.modules["drawing"].drawings
    if "glyphs" not in j: return json.dump({n: outline(p) for n, (_, p) in d.items()}, open(j["out"], "w"))
    todo = iter(d)
    def ready(_):
        pen = TTGlyphPen(None)
        for c in j["glyphs"][next(todo)]:
            pen.moveTo(tuple(c[0]))
            for s in c[1:]: pen.lineTo(tuple(s[0])) if len(s) == 1 else pen.qCurveTo(*map(tuple, s))
            pen.closePath()
        return pen.glyph()
    b.convert = ready; b.pairs = {(x, y): str(v) for x, y, v in j["kern"]}; b.context_pairs = {}; b.build(b.layout(), j["out"])
def spin(c, k):
    """The same closed contour begun k segments later."""
    s = c[1:]; return [s[k - 1][-1]] + s[k:] + s[:k] if k else c
def far(a, b): return sum(abs(p[0] - q[0]) + abs(p[1] - q[1]) for s, t in zip(a[1:], b[1:]) for p, q in zip(s, t))
def align(first, other):
    """Put the contours of other in the order of first, each begun at the same corner; None if they cannot match."""
    left = list(other); out = []; kind = lambda c: [len(s) for s in c[1:]]
    if len(left) != len(first): return None
    for a in first:
        best = min(((far(a, r), i, r) for i, c in enumerate(left) for k in range(len(c) - 1) if kind(r := spin(c, k)) == kind(a)), key=lambda x: x[0], default=None)
        if best is None: return None
        out.append(best[2]); left.pop(best[1])
    return out
def cubic(p, s): return s if len(s) == 3 else [(p[0] + (s[0][0] - p[0]) * t, p[1] + (s[0][1] - p[1]) * t) for t in (1 / 3, 2 / 3, 1)]
def halves(p, s, f):
    """A segment from p in two pieces, the first with about f of its length."""
    if len(s) == 1: return [[(p[0] + (s[0][0] - p[0]) * f, p[1] + (s[0][1] - p[1]) * f)], s]
    x, y = splitCubicAtT(p, *s, f); return [list(x[1:]), list(y[1:])]
def split(p, s, near):
    """Cut a segment from p where near(point) is least, so that the cut falls beside the corner it has to answer."""
    f = min((i / 20 for i in range(1, 20)), key=lambda f: near(halves(p, s, f)[0][-1])); return halves(p, s, f)
def pieces(p, s, nears):
    """Cut a segment from p once for each near, in order."""
    out = []
    for near in nears: x, s = split(p, s, near); out.append(x); p = x[-1]
    return out + [s]
def match(a, b):
    """Give two closed contours the same segments. Where merged strokes left an extra corner in one of them, cut the other there or add a segment of no length. Returns (cost, a, b)."""
    def unit(c):
        q = [p for s in c for p in (s if isinstance(s[0], (list, tuple)) else [s])]; x, y = min(p[0] for p in q), min(p[1] for p in q); w, h = max(p[0] for p in q) - x or 1, max(p[1] for p in q) - y or 1; return lambda p: ((p[0] - x) / w, (p[1] - y) / h)
    q = [p for s in a[1:] for p in s]; W, H = max(p[0] for p in q) - min(p[0] for p in q) or 1, max(p[1] for p in q) - min(p[1] for p in q) or 1; ua, ub = unit(a), unit(b)
    gap = lambda p, r: math.hypot((ua(p)[0] - ub(r)[0]) * W, (ua(p)[1] - ub(r)[1]) * H); size = lambda p, s: math.dist(p, s[-1]); odd = lambda x, ss: 12 * sum(len(u) != len(v) for u, v in zip(x, ss)); best = (math.inf,)
    for k in range(len(b) - 1):
        r = spin(b, k); A, B = a[1:], r[1:]; pa, pb = [a[0]] + [s[-1] for s in A], [r[0]] + [s[-1] for s in B]; m, n = len(A), len(B); D = {(0, 0): (gap(a[0], r[0]), None)}
        if D[0, 0][0] > min(best[0], 60): continue
        def cut(i, j, n, whose):
            """The pieces of one segment that answer n segments of the other contour, and those segments."""
            if whose == "a": return pieces(pa[i], A[i], [lambda q, r=r: gap(q, r) for r in pb[j + 1:j + n]]), B[j:j + n]
            return pieces(pb[j], B[j], [lambda q, r=r: gap(r, q) for r in pa[i + 1:i + n]]), A[i:i + n]
        def go(i, j, c, how):
            if (i, j) not in D or c < D[i, j][0]: D[i, j] = (c, how)
        for i in range(m + 1):
            for j in range(n + 1):
                if (i, j) not in D: continue
                c = D[i, j][0]
                if i < m and j < n: go(i + 1, j + 1, c + gap(pa[i + 1], pb[j + 1]) + (12 if len(A[i]) != len(B[j]) else 0), "one")
                if j < n: go(i, j + 1, c + 6 + 2 * size(pb[j], B[j]), "more b")
                if i < m: go(i + 1, j, c + 6 + 2 * size(pa[i], A[i]), "more a")
                for N in (2, 3):
                    if i < m and j + N <= n: x, ss = cut(i, j, N, "a"); go(i + 1, j + N, c + 4 * (N - 1) + odd(x, ss) + sum(gap(u[-1], v) for u, v in zip(x, pb[j + 1:])), ("a", N))
                    if i + N <= m and j < n: x, ss = cut(i, j, N, "b"); go(i + N, j + 1, c + 4 * (N - 1) + odd(x, ss) + sum(gap(v, u[-1]) for u, v in zip(x, pa[i + 1:])), ("b", N))
        if D[m, n][0] >= best[0]: continue
        i, j, x, y = m, n, [], []
        while i or j:
            how = D[i, j][1]
            if how == "one": i -= 1; j -= 1; ps = [(A[i], B[j], pa[i], pb[j])]
            elif how == "more b": j -= 1; ps = [([pa[i]] * len(B[j]), B[j], pa[i], pb[j])]
            elif how == "more a": i -= 1; ps = [(A[i], [pb[j]] * len(A[i]), pa[i], pb[j])]
            elif how[0] == "a": i -= 1; j -= how[1]; h, ss = cut(i, j, how[1], "a"); ps = list(zip(h, ss, [pa[i]] + [u[-1] for u in h], pb[j:]))
            else: i -= how[1]; j -= 1; h, ss = cut(i, j, how[1], "b"); ps = list(zip(ss, h, pa[i:], [pb[j]] + [u[-1] for u in h]))
            for u, v, pu, pv in reversed(ps): same = len(u) == len(v); x.append(u if same else cubic(pu, u)); y.append(v if same else cubic(pv, v))
        best = (D[m, n][0], [a[0]] + x[::-1], [r[0]] + y[::-1])
    return best
def way(p, s, end):
    """The direction, in radians, in which a segment from p leaves its start (end = 0) or reaches its end (end = 1)."""
    q = [p, *s][::-1 if end else 1]; o = next((r for r in q[1:] if math.dist(r, q[0]) > .01), q[0])
    return math.atan2(q[0][1] - o[1], q[0][0] - o[0]) if end else math.atan2(o[1] - q[0][1], o[0] - q[0][0])
def turn(a, b): return abs((a - b + math.pi) % (2 * math.pi) - math.pi)
def runs(c):
    """A closed contour as lines and smooth runs of curves, from corner to corner: [(start, segments)], or nothing if it has no corner."""
    S = c[1:]; P = [S[-1][-1]] + [s[-1] for s in S[:-1]]
    corner = [i for i in range(len(S)) if len(S[i]) == 1 or len(S[i - 1]) == 1 or turn(way(P[i - 1], S[i - 1], 1), way(P[i], S[i], 0)) > .35]
    return [(P[i], [S[k % len(S)] for k in range(i, j if j > i else j + len(S))]) for i, j in zip(corner, corner[1:] + corner[:1])]
def one(p, s, t):
    """One cubic in place of s and t, leaving and arriving as they do, and the most by which it strays from them."""
    import numpy as np
    at = lambda c, u: ((1 - u) ** 3)[:, None] * c[0] + (3 * u * (1 - u) ** 2)[:, None] * c[1] + (3 * u * u * (1 - u))[:, None] * c[2] + (u ** 3)[:, None] * c[3]
    c, d = np.array([p, *s], float), np.array([s[-1], *t], float); g = np.linspace(0, 1, 25); O = np.vstack([at(c, g), at(d, g[1:])]); L = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(O, axis=0).T))]); u = L / L[-1]
    a, z = way(p, s, 0), way(s[-1], t, 1); a, z = np.array([math.cos(a), math.sin(a)]), np.array([-math.cos(z), -math.sin(z)]); A, Z = O[0], O[-1]
    for _ in range(12):
        b = [(1 - u) ** 3, 3 * u * (1 - u) ** 2, 3 * u * u * (1 - u), u ** 3]; rest = O - np.outer(b[0] + b[1], A) - np.outer(b[2] + b[3], Z); M = np.column_stack([np.outer(b[1], a).ravel(), np.outer(b[2], z).ravel()]); (m, n), *_ = np.linalg.lstsq(M, rest.ravel(), rcond=None)
        if m <= 0 or n <= 0: return None, math.inf
        q = np.array([A, A + m * a, Z + n * z, Z]); e = at(q, u) - O; v = at(q, np.minimum(u + 1e-4, 1)) - at(q, np.maximum(u - 1e-4, 0)); u = np.clip(u - (e * v).sum(1) / np.maximum((v * v).sum(1), 1e-12) * 2e-4, 0, 1); u[0], u[-1] = 0, 1
    return [tuple(map(float, r)) for r in q[1:]], float(np.hypot(*(at(q, u) - O).T).max())
def slivers(c, short=16):
    """The same contour with each very short piece of a smooth curve taken into the curve beside it, where that moves the outline by less than a unit. Rounded to whole units, such pieces show as ticks."""
    S = [list(map(tuple, s)) for s in c[1:]]; again = True
    while again and len(S) > 3:
        again = False; best = None
        for i in range(len(S)):
            k = (i + 1) % len(S); p, m = S[i - 1][-1], S[i][-1]
            if len(S[i]) != 3 or len(S[k]) != 3 or min(math.dist(p, m), math.dist(m, S[k][-1])) > short or turn(way(p, S[i], 1), way(m, S[k], 0)) > .12: continue
            if turn(way(p, S[i], 0), way(p, S[i], 1)) + turn(way(m, S[k], 0), way(m, S[k], 1)) > 1.7: continue
            r, e = one(p, S[i], S[k])
            if e < 1 and (best is None or e < best[0]): best = (e, i, k, r)
        if best: _, i, k, r = best; S[k] = r; del S[i]; again = True
    return [S[-1][-1]] + S
def bump(pa, sa, ta, pb, sb, tb):
    """How far a joint of two curves stands out, at worst, in the weights between, in units. s ends and t begins at the joint."""
    worst = 0
    for f in (1 / 3, 1 / 2, 2 / 3):
        i, o = ([(1 - f) * (u[k] - v[k]) + f * (x[k] - y[k]) for k in (0, 1)] for u, v, x, y in ((sa[-1], sa[-2], sb[-1], sb[-2]), (ta[0], sa[-1], tb[0], sb[-1]))); worst = max(worst, math.sin(min(math.pi / 2, turn(math.atan2(i[1], i[0]), math.atan2(o[1], o[0])))) * min(math.hypot(*i), math.hypot(*o)))
    return worst
def share(a, b, gap):
    """Give two smooth runs the same joints. Each keeps its own shape exactly: a joint that only one of them has becomes a cut in the other."""
    (pa, A), (pb, B) = a, b; m, n = len(A), len(B); starts = lambda p, S: [p] + [s[-1] for s in S]; PA, PB = starts(pa, A), starts(pb, B); D = {(0, 0): (0, None)}
    def head(P, S, i): return way(P[i], S[i], 1)
    def reach(p, w, P, S, k, g): return 10 + min(g(p, q[0][-1]) + 60 * turn(w, way(q[0][-1], q[1], 0)) for q in (halves(P[k], S[k], x / 10) for x in range(1, 10)))
    def go(k, c, how):
        if k not in D or c < D[k][0]: D[k] = (c, how)
    for i in range(m):       # joints passed so far in each run
        for j in range(n):
            if (i, j) not in D: continue
            c = D[i, j][0]
            if i + 1 < m and j + 1 < n: go((i + 1, j + 1), c + gap(PA[i + 1], PB[j + 1]) + 60 * turn(head(PA, A, i), head(PB, B, j)), "both")
            if i + 1 < m: go((i + 1, j), c + reach(PA[i + 1], head(PA, A, i), PB, B, j, gap), "a")
            if j + 1 < n: go((i, j + 1), c + reach(PB[j + 1], head(PB, B, j), PA, A, i, lambda p, q: gap(q, p)), "b")
    k = (m - 1, n - 1); order = []
    while k != (0, 0): how = D[k][1]; order.append(how); k = (k[0] - (how != "b"), k[1] - (how != "a"))
    x, y = [], []; i = j = 0; p, q, s, t = pa, pb, list(map(tuple, A[0])), list(map(tuple, B[0]))
    for how in order[::-1]:
        if how == "both": x.append(s); y.append(t); i += 1; j += 1; p, q, s, t = s[-1], t[-1], A[i], B[j]; continue
        own, P, S, o, r, u = (A, PA, i, t, q, s) if how == "a" else (B, PB, j, s, p, t); after = own[S + 1]; g = gap if how == "a" else (lambda v, w: gap(w, v))
        cut = min((halves(r, o, f / 50) for f in range(1, 50)), key=lambda h: 6 * bump(None, u, after, None, h[0], h[1]) + .5 * g(u[-1], h[0][-1]))
        if how == "a": x.append(s); y.append(cut[0]); i += 1; p, s, q, t = s[-1], A[i], cut[0][-1], cut[1]
        else: y.append(t); x.append(cut[0]); j += 1; q, t, p, s = t[-1], B[j], cut[0][-1], cut[1]
    return x + [s], y + [t]
def corners(a, b):
    """The same as match(), corner by corner, for contours that have the same corners; None for others."""
    x, y = runs(a), runs(b); kind = lambda r: [len(s[0]) for _, s in r]
    if not x or len(x) != len(y): return None
    def unit(r): q = [p for p, _ in r]; X, Y = min(p[0] for p in q), min(p[1] for p in q); return X, Y, max(p[0] for p in q) - X or 1, max(p[1] for p in q) - Y or 1
    (X, Y, W, H), (U, V, w, h) = unit(x), unit(y); gap = lambda p, q: math.hypot((p[0] - X) - (q[0] - U) * W / w, (p[1] - Y) - (q[1] - V) * H / h)
    turned = [r for k in range(len(y)) if kind(r := y[k:] + y[:k]) == kind(x)]
    if not turned: return None
    y = min(turned, key=lambda r: sum(gap(p[0], q[0]) for p, q in zip(x, r))); far = max(gap(p[0], q[0]) for p, q in zip(x, y)); A, B = [x[0][0]], [y[0][0]]
    if far > .3 * max(W, H): return None
    for r, t in zip(x, y): u, v = share(r, t, gap) if len(r[1][0]) == 3 else (r[1], t[1]); A += u; B += v
    return sum(gap(p[0], q[0]) for p, q in zip(x, y)), A, B
def reconcile(first, other):
    """match() for every contour of a glyph, pairing the contours that agree best; None if their number differs."""
    if len(first) != len(other): return None
    left = list(range(len(other))); x = []; y = []
    for a in first:
        got = [(corners(a, other[i]) or match(a, other[i]), i) for i in left]; mid = lambda c: [sum(s[-1][k] for s in c[1:]) / (len(c) - 1) for k in (0, 1)]
        m, i = min(got, key=lambda g: g[0][0] + math.dist(mid(a), mid(other[g[1]])))
        if len(m) == 1: return None
        x.append(m[1]); y.append(m[2]); left.remove(i)
    return x, y
def turns(curve): return sorted({t for a, b, c, d in zip(*curve) for t in solveQuadratic(d - 3 * c + 3 * b - a, 2 * (a - 2 * b + c), b - a) if .0001 < t < .9999})
def quadratic(cs):
    """The same contour in every weight, turned into quadratics together so that the points agree."""
    rnd = lambda p: tuple(round(v) for v in p); out = [[rnd(c[0])] for c in cs]; last = [c[0] for c in cs]
    for segs in zip(*(c[1:] for c in cs)):
        if len(segs[0]) == 1:
            for o, s in zip(out, segs): o.append([rnd(s[0])])
        else:
            full = [[tuple(l), *map(tuple, s)] for l, s in zip(last, segs)]; ts = [turns(f) for f in full]; most = max(ts, key=len); ts = [t if len(t) == len(most) else most for t in ts]
            for arcs in zip(*(splitCubicAtT(*f, *t) if t else [tuple(f)] for f, t in zip(full, ts))):
                for o, q in zip(out, curves_to_quadratic(arcs, [.55] * len(arcs))): o.append([rnd(p) for p in q[1:]])
        last = [s[-1] for s in segs]
    return out
def bumps(vf, limit=1, bend=8):
    """Characters in which a joint that is smooth in both masters stands out by more than limit units in between, or bends by more than bend degrees more than it does in them."""
    from fontTools.ttLib import TTFont
    from fontTools.varLib.instancer import instantiateVariableFont
    def joints(f, n):
        g = f["glyf"][n]; out = []; first = 0
        for last in g.endPtsOfContours if g.numberOfContours > 0 else []:
            c = [(tuple(g.coordinates[i]), g.flags[i] & 1) for i in range(first, last + 1)]; first = last + 1; q = []
            for (u, on), (v, then) in zip(c, c[1:] + c[:1]): q += [u] if on or then else [u, ((u[0] + v[0]) / 2, (u[1] + v[1]) / 2)]
            out.append(q)
        return out
    fs = [instantiateVariableFont(TTFont(vf), {"wght": w}) for w in (LO, HI, 500, 550, 600)]; names = {n: chr(u) for u, n in fs[0].getBestCmap().items()}; found = {}
    for n in fs[0].getGlyphOrder():
        J = [joints(f, n) for f in fs]
        for cs in zip(*J):
            if len({len(c) for c in cs}) > 1: found[names.get(n, n)] = 99; continue
            def high(c, i):
                p = c[i]; before = next((q for k in range(1, len(c)) if math.dist(q := c[i - k], p) > .1), p); after = next((q for k in range(1, len(c)) if math.dist(q := c[(i + k) % len(c)], p) > .1), p); a = turn(math.atan2(p[1] - before[1], p[0] - before[0]), math.atan2(after[1] - p[1], after[0] - p[0])); return a, math.sin(min(a, math.pi / 2)) * min(math.dist(p, before), math.dist(p, after))
            for i in range(len(cs[0])):
                ends = [high(c, i) for c in cs[:2]]; mid = [max(high(c, i)[k] for c in cs[2:]) for k in (0, 1)]
                if max(e[0] for e in ends) < .35 and (mid[1] > max(e[1] for e in ends) + limit or mid[0] > max(e[0] for e in ends) + math.radians(bend)): v = (round(math.degrees(mid[0])), round(mid[1], 1), tuple(round(z) for z in cs[3][i])); found[names.get(n, n)] = max(found.get(names.get(n, n), v), v)
    return found
def run(tmp, name, **job):
    p = Path(tmp) / f"{name}.json"; p.write_text(json.dumps(job)); r = subprocess.run([sys.executable, __file__, "--master", str(p)], capture_output=True, text=True)
    if r.returncode: sys.exit(f"{name}: {r.stderr[-1500:]}")
def variable(a, b, out):
    from fontTools import varLib
    from fontTools.designspaceLib import AxisDescriptor, DesignSpaceDocument, InstanceDescriptor, SourceDescriptor
    from fontTools.otlLib.builder import buildStatTable
    at = (0, 1); A, B = record(a), record(b); bad = compare(A["log"], B["log"])
    if bad: sys.exit("\n".join(bad))
    logs = [[[x[0], mix(x[1], y[1], t), mix(x[2], y[2], t), x[3]] for x, y in zip(A["log"], B["log"])] for t in at]; ka, kb = ({(x, y): v for x, y, v in m["kern"]} for m in (A, B)); keys = sorted({**ka, **kb})
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(2) as ex:
        T = Path(tmp); list(ex.map(lambda i: run(tmp, f"draw{i}", src=a, log=logs[i], out=str(T / f"o{i}")), range(len(at)))); O = [json.load(open(T / f"o{i}")) for i in range(len(at))]; G = [{} for _ in at]; lost = []
        for n in O[0]:
            for o in O: o[n] = [slivers(c) for c in o[n]]
            other = align(O[0][n], O[1][n]); m = (O[0][n], other) if other is not None else reconcile(O[0][n], O[1][n])
            if m is None: lost.append(n); continue
            for g, cs in zip(G, zip(*map(quadratic, zip(*m))) if m[0] else [[]] * len(at)): g[n] = cs
        if lost: return lost
        list(ex.map(lambda i: run(tmp, f"font{i}", src=a, log=logs[i], out=str(T / f"m{i}.ttf"), glyphs=G[i], kern=[[*k, round(ka.get(k, 0) * (1 - at[i]) + kb.get(k, 0) * at[i])] for k in keys]), range(len(at))))
        ds = DesignSpaceDocument(); ds.addAxis(AxisDescriptor(tag="wght", name="Weight", minimum=LO, default=LO, maximum=HI))
        for i, t in enumerate(at): ds.addSource(SourceDescriptor(path=str(T / f"m{i}.ttf"), name=f"m{i}", location={"Weight": LO + (HI - LO) * t}))
        for w, n in NAMES: ds.addInstance(InstanceDescriptor(familyName="Exeter", styleName=n, postScriptFontName=f"Exeter-{n}", location={"Weight": w}))
        f = varLib.build(ds)[0]
    buildStatTable(f, [dict(tag="wght", name="Weight", values=[dict(value=w, name=n, **({"flags": 2, "linkedValue": 700} if w == 400 else {})) for w, n in NAMES])], elidedFallbackName=2); f["name"].setName("Exeter", 25, 3, 1, 0x409)
    f["head"].created = f["head"].modified = 3870633600; f.recalcTimestamp = False; f.save(out); return []
def differences(a, b, vf):
    """How far the variable font strays from each fixed weight. Glyphs are drawn at one pixel to a unit (1/1000 em) and compared."""
    from fontTools.ttLib import TTFont
    from fontTools.varLib.instancer import instantiateVariableFont
    from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
    import uharfbuzz as hb
    def one(wn):
        w, n = wn; s, i = f"{vf}.{w}.fixed.ttf", f"{vf}.{w}.ttf"; r = subprocess.run([sys.executable, blend.__file__, a, b, str((w - LO) / (HI - LO)), s], capture_output=True, text=True)
        if r.returncode: sys.exit(r.stderr[-800:])
        instantiateVariableFont(TTFont(vf), {"wght": w}).save(i); r = subprocess.run([sys.executable, str(Path(__file__).with_name("check.py")), i], capture_output=True, text=True); x, y = TTFont(s), TTFont(i); wide = max(abs(x["hmtx"][g][0] - y["hmtx"][g][0]) for g in x.getGlyphOrder()); X, Y = (ImageFont.truetype(q, 1000, layout_engine=ImageFont.Layout.BASIC) for q in (s, i)); thick = {}
        for c in x.getBestCmap():
            if chr(c).isspace(): continue
            q = []
            for f in (X, Y): im = Image.new("L", (1500, 1400)); ImageDraw.Draw(im).text((200, 1000), chr(c), font=f, fill=255, anchor="ls"); q.append(im)
            d = ImageChops.difference(*q).point(lambda v: 255 * (v > 127)); k = 0
            while (box := d.getbbox()): k += 1; d = d.crop(box); e = Image.new("L", (d.width + 2, d.height + 2)); e.paste(d, (1, 1)); d = e.filter(ImageFilter.MinFilter(3))
            thick.setdefault(k, []).append(chr(c))
        def adv(path):
            h = hb.Font(hb.Face(hb.Blob.from_file_path(path))); o = {}; cs = "AVTLPYFWabcdefghijklmnopqrstuvwxyz.,’”0147"
            for c in cs:
                for e in cs: u = hb.Buffer(); u.add_str(c + e); u.guess_segment_properties(); hb.shape(h, u); o[c + e] = sum(p.x_advance for p in u.glyph_positions)
            return o
        k, l = adv(s), adv(i); os.unlink(s); os.unlink(i); far = "".join(c for t, cs in thick.items() if t > 1 for c in cs)
        return f"{w} {n}: check.py {'ok' if r.returncode == 0 else r.stdout[-300:]}; edges more than about 2 units apart: {far or 'none'}; widths within {wide}; {len(k)} pairs spaced within {max(abs(k[c] - l[c]) for c in k)}"
    with ThreadPoolExecutor(3) as ex: return list(ex.map(one, NAMES))
if __name__ == "__main__":
    if sys.argv[1] == "--master": master(sys.argv[2]); sys.exit()
    a, b, out = sys.argv[1:4]; bad = variable(a, b, out)
    if bad: sys.exit(f"{len(bad)} glyphs do not match point for point: " + " ".join(bad))
    print("built", out, os.path.getsize(out), "bytes")
    if "--check" in sys.argv: print("joints that stand out between the weights (degrees, units, where at 550):", bumps(out) or "none"); print("\n".join(differences(a, b, out)))
