"""Line drawing, blocks and a few terminal marks, made from the font's own cell so that neighbours always meet.
build.py calls extend(in, out). It only adds characters and never changes one that is there."""
import math, re, sys, unicodedata as U
from fontTools.ttLib import TTFont
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.cu2quPen import Cu2QuPen
import pathops
TOP, BOT, OX, OY = 960, -250, 8, 20                    # the cell, and how far lines run past it to hide seams
def box(f, c):
    gs = f.getGlyphSet(); p = BoundsPen(gs); gs[f.getBestCmap()[ord(c)]].draw(p); return p.bounds
def rect(p, x0, y0, x1, y1):
    if x1 <= x0 or y1 <= y0: return
    p.moveTo((x0, y0)); p.lineTo((x0, y1)); p.lineTo((x1, y1)); p.lineTo((x1, y0)); p.closePath()
def poly(p, *pts):
    p.moveTo(pts[0]); [p.lineTo(q) for q in pts[1:]]; p.closePath()
def disc(p, x, y, r, back=False):
    k = .5523 * r; q = [((x, y+r), (x+k, y+r), (x+r, y+k), (x+r, y)), ((x+r, y), (x+r, y-k), (x+k, y-r), (x, y-r)), ((x, y-r), (x-k, y-r), (x-r, y-k), (x-r, y)), ((x-r, y), (x-r, y+k), (x-k, y+r), (x, y+r))]
    if back: q = [tuple(reversed(s)) for s in reversed(q)]
    p.moveTo(q[0][0]); [p.curveTo(*s[1:]) for s in q]; p.closePath()
class Boxes:
    def __init__(s, f):
        s.f = f; s.W = f["hmtx"]["n"][0] if "n" in f["hmtx"].metrics else f["hmtx"][f.getBestCmap()[110]][0]
        h = box(f, "-"); s.cx = s.W / 2; s.cy = round((h[1] + h[3]) / 2); bar = h[3] - h[1]
        s.t = {"L": round(bar * .82), "H": round(bar * 1.75), "D": round(bar * .72)}; s.gap = round(bar * 1.0)   # double lines sit gap either side of the middle
        s.xh = box(f, "x")[3]; s.bar = bar
    def arms(s, name):
        """'BOX DRAWINGS DOWN LIGHT AND RIGHT HEAVY' -> {'D': 'L', 'R': 'H'}"""
        name = name.replace("BOX DRAWINGS ", ""); W = {"LIGHT": "L", "HEAVY": "H", "SINGLE": "L", "DOUBLE": "D"}; out = {}; last = None
        for part in name.split(" AND "):
            w = [W[x] for x in part.split() if x in W]; last = w[0] if w else last
            for x in part.split():
                for a in {"LEFT": "L", "RIGHT": "R", "UP": "U", "DOWN": "D", "HORIZONTAL": "LR", "VERTICAL": "UD"}.get(x, ""): out[a] = last
        return out
    def half(s, w): return s.t[w] / 2 if w != "D" else s.t["D"] / 2
    def lines(s, p, a):
        cx, cy = s.cx, s.cy; end = {"L": -OX, "R": s.W + OX, "U": TOP + OY, "D": BOT - OY}
        for d, w in a.items():
            flat = d in "LR"; sgn = 1 if d in "RU" else -1; c, m = (cx, cy) if flat else (cy, cx)       # c along the arm, m across it
            sides = "UD" if flat else "RL"; opp = {"L": "R", "R": "L", "U": "D", "D": "U"}[d]; t = s.t[w]
            off = lambda q: s.gap if a.get(q) == "D" else 0
            for k in ((1, -1) if w == "D" else (0,)):
                near, far = (sides[0], sides[1]) if k >= 0 else (sides[1], sides[0]); n, r = a.get(near), a.get(far)
                if w == "D":
                    if n: st = off(near) - s.half(n)                               # an inside corner
                    elif opp in a: st = 0
                    elif r: st = -off(far) - s.half(r)                             # the outside of a corner
                    else: st = 0
                elif opp in a: st = 0
                elif n and r: st = max(off(near) - s.half(n), off(far) - s.half(r)) if "D" in (n, r) else -max(s.half(n), s.half(r))
                elif n or r: q = near if n else far; st = -off(q) - s.half(a[q])
                else: st = 0
                b = sorted((c + sgn * st, end[d])); y = m + k * s.gap
                rect(p, b[0], y - t / 2, b[1], y + t / 2) if flat else rect(p, y - t / 2, b[0], y + t / 2, b[1])
    def dashes(s, p, n, w, flat):
        t = s.t[w]; lo, hi = (0, s.W) if flat else (BOT, TOP); step = (hi - lo) / n; g = step * (.34 if n > 2 else .28)
        for i in range(n):
            a, b = lo + i * step + g / 2, lo + (i + 1) * step - g / 2
            rect(p, a, s.cy - t / 2, b, s.cy + t / 2) if flat else rect(p, s.cx - t / 2, a, s.cx + t / 2, b)
    def arc(s, p, v, h):
        """A rounded corner: the vertical arm goes v (U or D), the horizontal one h (L or R)."""
        t = s.t["L"] / 2; sx = 1 if h == "R" else -1; sy = 1 if v == "U" else -1; r = s.W / 2 * .92; k = .5523; cx, cy = s.cx, s.cy
        X = lambda x: cx + sx * x; Y = lambda y: cy + sy * y; ex = s.W / 2 + OX; ey = (TOP - cy + OY) if v == "U" else (cy - BOT + OY); o, i = r + t, r - t
        # centre of the turn is (r, r) from the crossing; o is the outer radius, i the inner
        p.moveTo((X(-t), Y(ey))); p.lineTo((X(-t), Y(r))); p.curveTo((X(-t), Y(r - k * o)), (X(r - k * o), Y(-t)), (X(r), Y(-t))); p.lineTo((X(ex), Y(-t))); p.lineTo((X(ex), Y(t)))
        p.lineTo((X(r), Y(t))); p.curveTo((X(r - k * i), Y(t)), (X(t), Y(r - k * i)), (X(t), Y(r))); p.lineTo((X(t), Y(ey))); p.closePath()
    def diagonal(s, p, up):
        t = s.t["L"]; w, h = s.W, TOP - BOT; d = t / 2 * math.hypot(w, h) / h; e = OX
        a = [(-e, BOT - e * h / w), (w + e, TOP + e * h / w)] if up else [(-e, TOP + e * h / w), (w + e, BOT - e * h / w)]
        poly(p, (a[0][0] - d, a[0][1]), (a[0][0] + d, a[0][1]), (a[1][0] + d, a[1][1]), (a[1][0] - d, a[1][1]))
    def block(s, p, c):
        w, h = s.W, TOP - BOT; n = c - 0x2580; Y = lambda q: BOT + h * q
        e = OX / 2
        if c == 0x2580: rect(p, -e, Y(.5), w + e, TOP)
        elif c <= 0x2588: rect(p, -e, BOT, w + e, Y(n / 8))
        elif c <= 0x258f: rect(p, 0, BOT, w * (0x2590 - c) / 8, TOP)
        elif c == 0x2590: rect(p, w / 2, BOT, w, TOP)
        elif c <= 0x2593:
            nx, ny = 4, 8; a, b = w / nx, h / ny
            for i in range(nx * 2):
                for j in range(ny * 2):
                    on = {0x2591: i % 2 == 0 and j % 2 == 0, 0x2592: (i + j) % 2 == 0, 0x2593: not (i % 2 and j % 2)}[c]
                    if on: rect(p, i * a / 2, BOT + j * b / 2, (i + 1) * a / 2, BOT + (j + 1) * b / 2)
        elif c == 0x2594: rect(p, 0, Y(7 / 8), w, TOP)
        elif c == 0x2595: rect(p, w * 7 / 8, BOT, w, TOP)
        else:
            q = U.name(chr(c)).replace("QUADRANT ", "")
            for part in q.split(" AND "):
                for a, r in {"UPPER LEFT": (0, .5, .5, 1), "UPPER RIGHT": (.5, .5, 1, 1), "LOWER LEFT": (0, 0, .5, .5), "LOWER RIGHT": (.5, 0, 1, .5)}.items():
                    if part == a: rect(p, w * r[0], Y(r[1]), w * r[2], Y(r[3]))
    def mark(s, p, ch):
        """Dots, squares and pointers for status lines and trees, sized to sit with the lowercase."""
        cx, cy, t = s.cx, s.cy, s.bar * .9; r = min(s.W * .40, 240)
        if ch == "●": disc(p, cx, cy, r)
        elif ch == "○": disc(p, cx, cy, r); disc(p, cx, cy, r - t, True)
        elif ch == "◉": disc(p, cx, cy, r); disc(p, cx, cy, r - t * .8, True); disc(p, cx, cy, r - t * 1.7)
        elif ch in "■□▪▫":
            q = r * .92 if ch in "■□" else r * .5; rect(p, cx - q, cy - q, cx + q, cy + q)
            if ch in "□▫": q -= t if ch == "□" else t * .62; poly(p, (cx - q, cy - q), (cx + q, cy - q), (cx + q, cy + q), (cx - q, cy + q))
        elif ch in "◆◇":
            q = r * 1.12; poly(p, (cx - q, cy), (cx, cy + q), (cx + q, cy), (cx, cy - q))
            if ch == "◇": q -= t * 1.414; poly(p, (cx - q, cy), (cx, cy - q), (cx + q, cy), (cx, cy + q))
        elif ch in "▲△▼▽▶▷◀◁":
            q = r * 1.08; T = [(-q, -q * .84), (0, q * .96), (q, -q * .84)]; k = t * 1.0
            def put(T, rev=False):
                turn = {"▲": lambda x, y: (x, y), "△": lambda x, y: (x, y), "▼": lambda x, y: (-x, -y), "▽": lambda x, y: (-x, -y), "▶": lambda x, y: (y, -x), "▷": lambda x, y: (y, -x), "◀": lambda x, y: (-y, x), "◁": lambda x, y: (-y, x)}[ch]
                v = [turn(*z) for z in T]; v = [(cx + x, cy + y) for x, y in v]; poly(p, *(v[::-1] if rev else v))
            put(T)
            if ch in "△▽▷◁":                                                     # the same triangle, moved in by one stroke
                (ax, ay), (bx, by), (dx, dy) = T; half = math.atan2(bx - ax, by - ay); low = ay + k; tip = by - k / math.sin(half); wid = (tip - low) * math.tan(half); put([(-wid, low), (0, tip), (wid, low)], True)
        elif ch in "❯❮":
            q, z, m = s.W * .17, s.xh * .52, t * 1.25; g = 1 if ch == "❯" else -1; v = [(-q - m / 2, z), (-q + m / 2, z), (q + m / 2, 0), (-q + m / 2, -z), (-q - m / 2, -z), (q - m / 2, 0)]
            v = [(cx + g * x, cy + y) for x, y in v]; poly(p, *(v if g > 0 else v[::-1]))
        elif ch == "⎿": rect(p, cx - s.t["L"] / 2, s.cy - s.t["L"] / 2, cx + s.t["L"] / 2, TOP + OY); rect(p, cx - s.t["L"] / 2, s.cy - s.t["L"] / 2, s.W + OX, s.cy + s.t["L"] / 2)
    def glyph(s, c):
        ch = chr(c); path = pathops.Path(); p = path.getPen(); n = U.name(ch)
        if 0x2500 <= c < 0x2580:
            m = re.search(r"(LIGHT|HEAVY) (DOUBLE|TRIPLE|QUADRUPLE) DASH (HORIZONTAL|VERTICAL)", n)
            if m: s.dashes(p, {"DOUBLE": 2, "TRIPLE": 3, "QUADRUPLE": 4}[m[2]], m[1][0], m[3][0] == "H")
            elif " ARC " in n: s.arc(p, "D" if "DOWN" in n else "U", "R" if "RIGHT" in n else "L")
            elif "DIAGONAL" in n:
                if "CROSS" in n or "UPPER RIGHT TO LOWER LEFT" in n: s.diagonal(p, True)
                if "CROSS" in n or "UPPER LEFT TO LOWER RIGHT" in n: s.diagonal(p, False)
            else: s.lines(p, s.arms(n))
            path.simplify(fix_winding=True, clockwise=True)
        elif 0x2580 <= c < 0x25a0: s.block(p, c); path.simplify(fix_winding=True, clockwise=True)
        else: s.mark(p, ch); path.simplify(fix_winding=True, clockwise=True) if ch not in "○□▫◇△▽▷◁◉" else None
        return path
MARKS = "●○◉■□▪▫◆◇▲△▼▽▶▷◀◁❯❮⎿"
def extend(src, out):
    f = TTFont(src); b = Boxes(f); cm = f.getBestCmap(); todo = [c for c in [*range(0x2500, 0x25a0), *map(ord, MARKS)] if c not in cm]
    order = f.getGlyphOrder(); made = {}
    for c in todo:
        t = TTGlyphPen(None); b.glyph(c).draw(Cu2QuPen(t, .6, reverse_direction=False)); made[c] = t.glyph(); made[c].recalcBounds(None) if hasattr(made[c], "recalcBounds") else None
    for c, g in made.items():
        n = f"uni{c:04X}"; order.append(n); f["glyf"].glyphs[n] = g; g.recalcBounds(f["glyf"]); f["hmtx"].metrics[n] = (b.W, getattr(g, "xMin", 0))
    f.setGlyphOrder(order); f["glyf"].glyphOrder = order
    for t in f["cmap"].tables:
        if t.isUnicode(): t.cmap.update({c: f"uni{c:04X}" for c in todo})
    f["maxp"].numGlyphs = len(order); f.save(out); return len(todo)
if __name__ == "__main__": print("added", extend(sys.argv[1], sys.argv[2]))
