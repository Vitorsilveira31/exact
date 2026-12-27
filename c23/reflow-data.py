"""Optional regeneration of Reflow's prose and compact advances, using fontTools."""
from pathlib import Path
import json
import re
from fontTools.ttLib import TTFont

here = Path(__file__).resolve().parent
src = here.parent / "apps/reflow"
data = src / "data/src"
header = "// Generated from apps/reflow by reflow-data.py. See that app for the source and license.\n"
prose = (data / "prose.rs").read_text()
with (here / "reflow-prose.h").open("w") as out:
    out.write(header)
    for name, value in re.findall(r"pub const (\w+): .+? = (.*?);$", prose, re.M | re.S):
        if value.startswith("["):
            strings = json.loads(value.rstrip()[:-1].rstrip().removesuffix(",") + "]")
            out.write(f"static const char *const rf_{name}[] = {{\n")
            for string in strings:
                out.write("    " + json.dumps(string, ensure_ascii=False) + ",\n")
            out.write("};\n")
        else:
            out.write(f"static const char rf_{name}[] =\n")
            text = json.loads(value)
            for i in range(0, len(text), 90):
                out.write("    " + json.dumps(text[i:i + 90], ensure_ascii=False) + "\n")
            out.write(";\n")
    dragon = (data / "dragon.rs").read_text()
    for name in ("BODY", "BELLY"):
        pairs = dragon.split("const " + name + ":")[1].split("= [")[1].split("];")[0]
        out.write(f"static const short rf_{name}[][2] = {{\n")
        for x, y in re.findall(r"\((\d+)\.0, (\d+)\.0\)", pairs):
            out.write(f"    {{{x},{y}}},\n")
        out.write("};\n")

# Pair adjustments in lookup order. Only keep glyphs used by the example.
charset = "".join(chr(i) for i in range(32,127)) + "·’“”"
with (here / "reflow-font.h").open("w") as out:
    out.write(header)
    out.write("typedef struct { unsigned short upem, advance[99]; short kern[99][99]; } RfFace;\n")
    for i, name in enumerate(("Regular", "Italic", "Bold")):
        font = TTFont(src / f"assets/ExposureSansOriginal03-{name}.ttf")
        cmap = font.getBestCmap()
        glyphs = [cmap[ord(c)] for c in charset]
        widths = [str(font["hmtx"][g][0]) for g in glyphs]
        table = font["GPOS"].table
        ids = {n for f in table.FeatureList.FeatureRecord if f.FeatureTag == "kern"
               for n in f.Feature.LookupListIndex}
        kern = {}
        for n in sorted(ids):
            lookup = table.LookupList.Lookup[n]
            if lookup.LookupType != 2:
                continue
            for sub in lookup.SubTable:
                for a, g in enumerate(glyphs):
                    if g not in sub.Coverage.glyphs:
                        continue
                    if sub.Format == 1:
                        pairs = sub.PairSet[sub.Coverage.glyphs.index(g)].PairValueRecord
                        pairs = {p.SecondGlyph: p.Value1 for p in pairs}
                    for b, h in enumerate(glyphs):
                        if sub.Format == 1:
                            adj = pairs.get(h)
                        else:
                            row = sub.Class1Record[sub.ClassDef1.classDefs.get(g, 0)]
                            adj = row.Class2Record[sub.ClassDef2.classDefs.get(h, 0)].Value1
                        value = getattr(adj, "XAdvance", 0)
                        if value:
                            kern.setdefault((a,b), value)
        out.write(f"static const RfFace rf_{name} = {{{font['head'].unitsPerEm}, {{\n")
        for j in range(0,len(widths),16):
            out.write("    " + ", ".join(widths[j:j+16]) + ",\n")
        out.write("}, {\n")
        entries = [f"[{a}][{b}]={v}," for (a,b),v in sorted(kern.items())]
        for j in range(0,len(entries),6):
            out.write("    " + " ".join(entries[j:j+6]) + "\n")
        out.write("}};\n")
