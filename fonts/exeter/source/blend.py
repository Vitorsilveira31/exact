"""Weights between two masters whose sources make the same drawing calls with different numbers.
python3 blend.py regular bold --check
python3 blend.py regular bold 0.5 half.ttf [Semibold 600]"""
import importlib, json, os, subprocess, sys
CALLS = ("path", "oval", "box", "move", "stronger", "put", "space")
num = lambda x: isinstance(x, (int, float)) and not isinstance(x, bool)
def numbers(x):
    """Arguments with outlines left out, so that only numbers and their arrangement remain."""
    return x if num(x) or x is None or isinstance(x, (bool, str)) else [numbers(i) for i in x] if isinstance(x, (list, tuple)) else "outline"
def shape(x): return [shape(i) for i in x] if isinstance(x, list) else "n" if num(x) else x
def mix(a, b, t): return [mix(i, j, t) for i, j in zip(a, b)] if isinstance(a, list) else a + (b - a) * t if num(a) else a
def refill(old, new): return type(old)(refill(i, j) for i, j in zip(old, new)) if isinstance(old, (list, tuple)) else new if num(old) else old
def load(src, log=None, replay=None):
    """Import a source folder with its drawing tools recorded, or fed from a recording."""
    sys.path.insert(0, src); d = importlib.import_module("drawing"); n = [0]; depth = [0]
    def wrap(nm, f):
        def g(*a, **k):
            if depth[0]: return f(*a, **k)
            if replay is None: log.append([nm, numbers(a), numbers([k[i] for i in sorted(k)]), sorted(k)])
            else:
                e = replay[n[0]]; n[0] += 1; assert e[0] == nm, (e[0], nm); a = refill(a, e[1]); k = dict(zip(sorted(k), refill([k[i] for i in sorted(k)], e[2])))
            depth[0] += 1
            try: return f(*a, **k)
            finally: depth[0] -= 1
        return g
    for nm in CALLS: setattr(d, nm, wrap(nm, getattr(d, nm)))
    return importlib.import_module("build")
def record(src):
    r = subprocess.run([sys.executable, __file__, "--dump", src], capture_output=True, text=True)
    if r.returncode: sys.exit(f"{src} does not build:\n{r.stderr[-1500:]}")
    return json.loads(r.stdout.splitlines()[-1])
def compare(A, B):
    bad = [] if len(A) == len(B) else [f"{len(A)} drawing calls in the first, {len(B)} in the second"]
    for i, (a, b) in enumerate(zip(A, B)):
        if a[0] != b[0] or a[3] != b[3] or shape(a[1]) != shape(b[1]) or shape(a[2]) != shape(b[2]):
            g = next((x[1][0] for x in A[i:] if x[0] in ("put", "space")), "?"); bad.append(f"call {i}, in or before the glyph {g!r}: {a[0]} with {len(a[1])} parts, against {b[0]} with {len(b[1])}, or lines and curves in another order")
            if a[0] != b[0] or len(bad) > 12: break
    return bad
if __name__ == "__main__":
    a = sys.argv[1:]
    if a[0] == "--dump": log = []; b = load(a[1], log); print(); print(json.dumps({"log": log, "kern": [[*k, v] for k, v in {**b.pairs, **b.context_pairs}.items()]})); sys.exit()
    A, B = record(a[0]), record(a[1]); bad = compare(A["log"], B["log"])
    if bad: print("\n".join(bad)); sys.exit(1)
    if a[2] == "--check": print("ok: every letter can be blended"); sys.exit()
    t = float(a[2]); b = load(a[0], replay=[[x[0], mix(x[1], y[1], t), mix(x[2], y[2], t), x[3]] for x, y in zip(A["log"], B["log"])])
    ka, kb = ({(x, y): v for x, y, v in m["kern"]} for m in (A, B)); b.pairs = {k: v for k in {**ka, **kb} if (v := round(ka.get(k, 0) * (1 - t) + kb.get(k, 0) * t))}; b.context_pairs = {}
    b.build(b.layout(), a[3])
    if len(a) > 5:
        from fontTools.ttLib import TTFont
        f = TTFont(a[3]); w, st = a[4], f["name"].getBestSubFamilyName(); it = "Italic" in st; f["OS/2"].usWeightClass = int(a[5]); nm = f["name"]; s = "Italic" if it else "Regular"
        for i, v in ((1, f"Exeter {w}"), (2, s), (3, f"1.000;Exeter-{w}{'Italic' * it}"), (4, f"Exeter {w}{' Italic' * it}"), (6, f"Exeter-{w}{'Italic' * it}"), (16, "Exeter"), (17, f"{w}{' Italic' * it}")):
            for p, e, l in ((1, 0, 0), (3, 1, 0x409)): nm.setName(v, i, p, e, l)
        f.save(a[3])
