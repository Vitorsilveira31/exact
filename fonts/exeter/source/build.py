"""python3 build.py [folder]   - writes the eight fixed fonts and the two variable ones to the folder above, or to the one named.
regular/, italic/, bold/ and bold_italic/ draw the letters. blend.py makes Medium and SemiBold from them, and variable.py the variable fonts."""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from fontTools.otlLib.builder import buildStatTable
from fontTools.ttLib import TTFont, newTable
from fontTools.ttLib.tables.ttProgram import Program
K = Path(__file__).resolve().parent; WEIGHTS = {400: "Regular", 500: "Medium", 600: "SemiBold", 700: "Bold"}
RIGHTS = "Copyright 2026 The Exeter Project Authors (https://github.com/expo/exact)"
LICENCE = "This Font Software is licensed under the SIL Open Font License, Version 1.1. This license is available with a FAQ at: https://openfontlicense.org"
def style(w, it): return " ".join(x for x in (WEIGHTS[w] if w != 400 or not it else "", "Italic" if it else "") if x)
def run(*c):
    r = subprocess.run([sys.executable, *map(str, c)], capture_output=True, text=True, env={**os.environ, "PYTHONPATH": os.pathsep.join([str(K), *sys.path[1:]]), "PYTHONDONTWRITEBYTECODE": "1"})
    if r.returncode: sys.exit(f"{c}: {(r.stdout + r.stderr)[-900:]}")
def finish(path, w, it):
    """Names and settings. Outlines, widths, spacing and features stay as they are."""
    f = TTFont(path); st = style(w, it); ps = "Exeter-" + st.replace(" ", ""); own = w in (400, 700); o = f["OS/2"]; h = f["head"]; n = f["name"]; n.names = []
    names = {0: RIGHTS, 1: "Exeter" if own else f"Exeter {WEIGHTS[w]}", 2: st if own else "Italic" if it else "Regular", 3: f"1.000;NONE;{ps}", 4: f"Exeter {st}", 5: "Version 1.000", 6: ps, 13: LICENCE, 14: "https://openfontlicense.org"}
    if not own: names |= {16: "Exeter", 17: st}
    for i, s in names.items(): n.setName(s, i, 3, 1, 0x409); n.setName(s, i, 1, 0, 0)
    o.usWeightClass = w; o.achVendID = "NONE"; o.fsSelection = 1 << 7 | (it * 1) | ((w == 700) << 5) | ((not it and w != 700) << 6); h.macStyle = (w == 700) | it << 1; o.recalcCodePageRanges(f); cm = f.getBestCmap()
    if 0x1B0 not in cm: o.ulCodePageRange1 &= ~(1 << 8)   # a dong sign alone does not make a font Vietnamese
    f["gasp"] = g = newTable("gasp"); g.version = 1; g.gaspRange = {65535: 10}; f["prep"] = p = newTable("prep"); p.program = Program(); p.program.fromAssembly(["PUSHW[]", "511", "SCANCTRL[]", "PUSHB[]", "4", "SCANTYPE[]"])
    if "fvar" in f:
        f["fvar"].axes[0].axisNameID = n.addMultilingualName({"en": "Weight"}, minNameID=255)
        for i in f["fvar"].instances: s = style(round(i.coordinates["wght"]), it); i.subfamilyNameID = 2 if s == st else n.addMultilingualName({"en": s}, minNameID=255); i.postscriptNameID = 0xFFFF
        buildStatTable(f, [dict(tag="wght", name="Weight", values=[dict(value=v, name=s, **({"flags": 2, "linkedValue": 700} if v == 400 else {})) for v, s in WEIGHTS.items()]), dict(tag="ital", name="Italic", values=[dict(value=1, name="Italic") if it else dict(value=0, name="Roman", flags=2, linkedValue=1)])], elidedFallbackName=2)
    h.created = h.modified = 3870633600; f.recalcTimestamp = False; f.save(path)
def main(out=K.parent):
    out = Path(out); out.mkdir(parents=True, exist_ok=True); ends = {0: (K / "regular", K / "bold"), 1: (K / "italic", K / "bold_italic")}
    def fixed(job):
        w, it = job; p = out / f"Exeter-{style(w, it).replace(' ', '')}.ttf"; a, b = ends[it]
        if w in (400, 700): run((a if w == 400 else b) / "build.py", p)
        else: run(K / "blend.py", a, b, str((w - 400) / 300), p)
        finish(p, w, it); print(p.name)
    def variable(it): p = out / f"Exeter-Variable{'Italic' * it}.ttf"; run(K / "variable.py", *ends[it], p); finish(p, 400, it); print(p.name)
    with ThreadPoolExecutor(3) as ex: jobs = [ex.submit(variable, it) for it in (0, 1)] + [ex.submit(fixed, (w, it)) for w in WEIGHTS for it in (0, 1)]; [j.result() for j in jobs]
if __name__ == "__main__": main(*sys.argv[1:2])
