"""Run with python3 web/tests/image_alternatives.py MAIN_EXACT CANDIDATE_EXACT."""

import json
import os
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from html.parser import HTMLParser
from pathlib import Path
from tempfile import TemporaryDirectory
from textwrap import indent

ROOT = Path(__file__).resolve().parents[2]
FIXTURES = ROOT / "apps/web-fixture"
STAR = 'image "symbol:star"'
SAVE = 'button aria-label="Save"'
ICON = 'component Icon(name: string):\n  view:\n    image name'


def page(body, state="", extra=""):
    return f"component App:\n{state}  view:\n{indent(body, '    ')}\n{extra}".rstrip() + "\n"


def inside(parent, body):
    return parent + ":\n" + indent(body, "  ")


def matrix():
    contexts = {
        "bare": "",
        "named": SAVE,
        "text": "button",
        "link": 'link href="https://example.com/" aria-label="Save"',
        "unnamed": "button",
        "group": 'row role="group" aria-label="Save"',
    }
    sources = {
        "file": 'image "/image.svg"',
        "symbol": STAR,
        "concat": 'image ("symbol:" + "star")',
        "choice": 'image (on ? "symbol:star" : "symbol:add")',
        "mixed": 'image (on ? "symbol:star" : "/image.svg")',
        "symbols": "image name",
        "rows": "image name",
        "prop": 'Icon(name="symbol:star")',
        "state": "image source",
    }
    for kind, image in sources.items():
        state = ""
        if kind in ("choice", "mixed"):
            state = "  state on = false\n"
        if kind == "state":
            state = '  state source = "/image.svg"\n'
        for context, control in contexts.items():
            body = 'text "Save"\n' + image if context == "text" else image
            if control:
                body = inside(control, body)
            if kind in ("symbols", "rows"):
                second = "symbol:add" if kind == "symbols" else "/image.svg"
                loop = f'for name in ["symbol:star", "{second}"] key=name'
                body = inside("column", inside(loop, body))
            yield kind, context, page(body, state, ICON if kind == "prop" else "")


class Images(HTMLParser):
    """Read the published markup independently of the compiler's source analysis."""

    def __init__(self, html):
        super().__init__()
        self.controls = []
        self.images = []
        self.feed(html)

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag in ("button", "a"):
            self.controls.append([attrs.get("aria-label", "")])
        if tag in ("svg", "img"):
            self.images.append((tag, attrs, self.controls[-1] if self.controls else []))

    def handle_data(self, data):
        if self.controls:
            self.controls[-1].append(data)

    def handle_endtag(self, tag):
        if tag in ("button", "a"):
            self.controls.pop()

    def decorative(self):
        return all(tag == "svg" and attrs.get("aria-hidden") == "true" and "".join(name).strip()
                   for tag, attrs, name in self.images)

    def unnamed(self):
        return any(attrs.get("aria-hidden") != "true"
                   and (tag == "img" or attrs.get("role") == "img")
                   and not {"alt", "aria-label", "aria-labelledby"}.intersection(attrs)
                   for tag, attrs, _ in self.images)


def fixture(app, source, name):
    (app / "app.json").write_text('{"name":"Images","app":{"id":"com.example.images","name":"Images"}}')
    (app / "app.contract").write_text(source)
    if name == "file":
        (app / "assets").mkdir()
        (app / "assets/image.svg").write_bytes((FIXTURES / "nodes/image.svg").read_bytes())
    if name in ("imported", "slotboth"):
        image = STAR if name == "slotboth" else 'image "/image.svg"'
        (app / "picture.contract").write_text(page(image).replace("App:", "Picture:"))


def run(exact, app, target, out, reason=None):
    args = ["--static-web", "build", ".", "--out", out] if target == "build" else [
        "check", target, "app.contract"]
    result = subprocess.run([exact, *args, "--json"], cwd=app, capture_output=True,
                            env={**os.environ, "EXACT_ROOT": str(ROOT)})
    if result.returncode not in (0, 1, 2):
        raise RuntimeError((args, result.stdout, result.stderr))
    if target == "build":
        published = (out / "index.html").exists() if not result.returncode else out.exists()
        if published != (result.returncode == 0):
            raise RuntimeError(f"Unexpected publication for {app}")
    if result.returncode and reason:
        findings = json.loads(result.stdout)["findings"]
        if not any(reason in f["message"] for f in findings):
            raise RuntimeError((target, (app / "app.contract").read_text(), findings))
    return result.returncode


def files(out):
    return {p.relative_to(out): p.read_bytes() for p in out.rglob("*") if p.is_file()}


def compare(app, binaries, kind, context):
    outcomes = []
    sites = []
    for index, exact in enumerate(binaries):
        site = app / str(index)
        reason = "no name" if context == "unnamed" else "no text alternative"
        check = run(exact, app, "web", site, reason)
        build = run(exact, app, "build", site, reason)
        if check != build or build == 2:
            return f"check {check}, build {build} on {exact}"
        outcomes.append(build)
        sites.append(site)
    before, after = outcomes
    if before:
        # V11 stops an unnamed button before either publisher can emit an image.
        return "already refused" if context == "unnamed" and after else "unexpected main refusal"
    images = Images((sites[0] / "index.html").read_text())
    if len(images.images) != (2 if kind in ("symbols", "rows") else 1):
        return "unexpected image count"
    if images.decorative():
        if after or files(sites[0]) != files(sites[1]):
            return "hidden symbol refused or publication changed"
        return "accepted on both"
    if not after or not images.unnamed():
        return "missing or unjustified refusal"
    return "refused here"


def examples():
    def main(body):
        return page(inside("main", body))

    def changing(body, container="main", label="Named"):
        state = ('  state name = ""\n  action change:\n'
                 f'    name = (name == "" ? "{label}" : "")\n')
        return page(inside(container, body + '\nbutton "Change" press=change'), state)

    button = """component App:
  state done = false
  action save:
    done = true
  view:
    main:
      button press=save buttonStyle="bordered-prominent" aria-label="Save":
        image "symbol:checkmark" alt=""
"""
    named = button.replace(' alt=""', '')
    style = 'buttonStyle="bordered-prominent"'
    live = changing('image "/image.svg" alt=name\nimage "symbol:star" alt=name')
    file = 'image (name == "" ? "/day.svg" : "/night.svg") alt=name'
    symbol = 'image (name == "" ? "symbol:add" : "symbol:star") alt=name'
    both = changing(file + "\n" + symbol, "column", "Blue")
    use = 'use Picture from "./picture.contract"\n'
    rows = (FIXTURES / "list-default/app.contract").read_text().replace(
        "text row.id height=40", "image row.id height=40", 1)
    decorated = STAR + ' alt=""'
    return {
        "repro": main('h1 "Images"\nimage "/image.svg" width=80 height=40\nimage "symbol:add" width=24'),
        "named": named,
        "textbtn": named.replace(' aria-label="Save"', '').rstrip() + '\n        text "Save"\n',
        "decorbtn": button,
        "unnamed": named.replace(' aria-label="Save"', ''),
        "custombtn": named.replace(style, 'appearance="none"'),
        "url": main('image "https://example.com/sunset.jpg"'),
        "bound": changing('image (name == "" ? "/a.svg" : "/b.svg")'),
        "imported": use + main("Picture()\nPicture()"),
        "list": main('list:\n  for id in [1, 2] key=id:\n    image "/image.svg"'),
        "markdown": main("\n".join(f'text "{s}" markup="markdown"' for s in (
            "![](/image.svg)", "![Sky](/image.svg)", "Before ![](/image.svg) after", "![]()"))),
        "bg": main('column background-image="url(/image.svg)" width=100 height=50'),
        "poster": main('video src="/movie.mp4" poster="/poster.png"'),
        "avatar": main('avatar "/image.svg"'),
        "live": live,
        "static": main('image "/image.svg" alt=""\nimage "symbol:star" alt=""\n'
                       'image "/image.svg" alt="Red sky"\nimage "symbol:home" alt="Home"'),
        "focus": main('image "/image.svg" alt="" tabindex=0\nimage "symbol:star" alt="" tabindex=0'),
        "role": main('image "symbol:star" alt="" role="img"\nimage "symbol:star" alt="" aria-hidden=false'),
        "refs": main('image "/image.svg" aria-labelledby="absent"\nimage "symbol:star" aria-labelledby="absent"'),
        "emptyref": main('text "" id="caption"\nimage "/image.svg" aria-labelledby="caption"\n'
                         'image "symbol:star" aria-labelledby="caption"'),
        "white": main('image "symbol:star" alt="   "\nimage "/image.svg" aria-label="   "'),
        "aria": main('image "/image.svg" aria-hidden=true\nimage "symbol:star" aria-label="Star"\n'
                     'text "Sky" id="caption"\nimage "/sky.svg" aria-labelledby="caption"'),
        "liveList": changing('list:\n  for id in [1, 2] key=id:\n    row:\n'
                             '      image "/image.svg" alt=name\n      image "symbol:star" alt=name'),
        "none": changing("text name"),
        "quotedhidden": main(STAR + ' aria-hidden="true"'),
        "conditional": changing('if name != "":\n  image "/image.svg"'),
        "inline": main('p:\n  text "A"\n  image "symbol:star"'),
        "file": main('image "assets/image.svg"'),
        "original": """component App:
  state label = "Sunrise"
  action change:
    label = (label == "" ? "Sunset" : "")
  view:
    main:
      image "/image.svg" alt=""
      image "symbol:add" alt=""
      image "/image.svg" alt=label
      image "symbol:star" aria-label="Favorite"
      image "symbol:close" aria-hidden=true
      image "symbol:home" alt=label
      button "Change" press=change
""",
        "listbad": rows,
        "listgood": rows.replace("image row.id", "image row.id alt=row.id"),
        "bound2": page("image url", '  state url = "/image.svg"\n'),
        "listlit": page('column:\n  for keyId in [1, 2] key=keyId:\n    image "symbol:star"'),
        "emptyaltrole": page(decorated + ' role="img"'),
        "emptyaltfocus": page('image "/image.svg" alt="" tabindex=0'),
        "simplenamed": page(inside(SAVE, STAR)),
        "textnamed": page(inside("button", STAR + '\ntext "Save"')),
        "simpledecor": page(inside(SAVE, decorated)),
        "simpleunnamed": page(inside("button", STAR)),
        "simpleimage": page(STAR),
        "emptystring": page(STAR + ' aria-label=""'),
        "svgimage": page('svg width=40 height=40:\n  image href="/a.svg"'),
        "imagefill": page('svg width=40 height=40:\n  rect x=0 y=0 width=40 height=40 fill="url(/image.svg)"'),
        "gradient": page('column background-image="linear-gradient(red, blue)" width=100 height=50'),
        "namedfile": page('button appearance="none" aria-label="Save":\n  image "/image.svg"'),
        "livebound": both,
        "ariaemptytext": page('column:\n  text "" id="title"\n  image "symbol:add" aria-labelledby="title"'),
        "slotboth": use + page('column:\n  button appearance="none" aria-label="Save":\n    Picture()\n  Picture()'),
        "dynsym": changing(symbol, "column", "Blue"),
        "dynfile": changing(file, "column", "Blue"),
        "dynrole": live.replace('star" alt=name', 'star" alt=name role="img"'),
        "dynsingle": both.replace(symbol, STAR + " alt=name"),
        "dupe": live.replace("alt=name", 'alt=name aria-label="Star"'),
        "litblank": live.replace("alt=name", 'alt=" "'),
        "buttonS": named.replace(style + " ", ""),
        "style": page(inside(f'button {style} aria-label="Save"', decorated)),
        "explicit": page(inside('button appearance="auto" aria-label="Save"', decorated)),
    }


def additional():
    constructed = 'image ("symbol:" + "star")'
    return {
        "minimal": page(inside(SAVE, constructed)),
        "minliteral": page(inside(SAVE, STAR)),
        "minnone": page(inside('button appearance="none" aria-label="Save"', constructed)),
        "mintext": page(inside("button", 'text "Save"\n' + constructed)),
        "minmixed": page(inside(SAVE, 'image ("symbol:" + "st" + "ar")')),
        "minsymbol": page(inside(SAVE, 'image ("sym" + "bol:star")')),
        "role-none": page('image "/a.svg" role="none"'),
        "mincomponent": page(inside(SAVE, 'Icon(name="symbol:star")'), extra=ICON),
        "minlist": page('column:\n  for name in ["symbol:star", "symbol:add"] key=name:\n'
                        '    button aria-label="Save":\n      image name'),
        "minlistprefix": page('column:\n  for name in ["star", "add"] key=name:\n'
                              '    button aria-label="Save":\n      image ("symbol:" + name)'),
        "file-hidden": page('image "/a.svg" aria-hidden=true'),
        "file-alt": page('image "/a.svg" alt="Sky"'),
        "file-hidden-alt": page('image "/a.svg" alt="" aria-hidden=true'),
        "symbol-hidden-alt": page('image "symbol:star" alt="" aria-hidden=true'),
        "whitesingle": page('image "/a.svg" alt="   "'),
        "rolesingle": page('image "/a.svg" alt="" role="img"'),
    }


def expected(name):
    unchanged = {"decorbtn", "unnamed", "list", "bg", "avatar", "refs", "liveList",
                 "simpleunnamed", "svgimage", "imagefill", "style", "explicit"}
    bindings = {"live", "original", "livebound", "dynsym", "dynfile", "dynrole", "dynsingle"}
    invalid = {"repro", "url", "bound", "imported", "focus", "role", "white", "conditional",
               "inline", "file", "listbad", "bound2", "listlit", "emptyaltrole", "emptyaltfocus",
               "simpleimage", "namedfile", "slotboth", "litblank", "role-none", "whitesingle",
               "rolesingle"}
    web = (int(name in unchanged or name in bindings), int(name in unchanged or name in invalid))
    yield "web", web
    if name not in {"style", "explicit"}:
        yield "build", web
    if name in {"repro", "named", "textbtn", "decorbtn", "unnamed", "url", "bound", "imported",
                "list", "simplenamed", "textnamed", "simpledecor", "simpleimage", "style", "explicit"}:
        refused = name in {"decorbtn", "unnamed", "style", "explicit"}
        for target in ("ios", "macos", "android"):
            yield target, (int(refused),) * 2
        linux = name not in {"url", "simplenamed", "textnamed", "simpledecor", "simpleimage"}
        yield "linux", (int(linux),) * 2
        if name not in {"style", "explicit"}:
            yield "desktop", (2, 2)


def main(base, candidate):
    binaries = (Path(base).resolve(), Path(candidate).resolve())

    def exercise(case):
        kind, context, source = case
        with TemporaryDirectory() as temp:
            app = Path(temp)
            fixture(app, source, kind)
            if context:
                return compare(app, binaries, kind, context)
            errors = []
            for target, want in expected(kind):
                got = tuple(run(exact, app, target, app / str(i)) for i, exact in enumerate(binaries))
                if got != want:
                    errors.append(f"{target} expected {want}, got {got}")
            if kind in extra and (app / "1").exists() and files(app / "0") != files(app / "1"):
                errors.append("publication changed")
            return ", ".join(errors)

    generated = list(matrix())
    examples_by_name = examples()
    extra = additional()
    cases = generated + [(k, "", s) for k, s in {**examples_by_name, **extra}.items()]
    counts = Counter()
    failures = Counter()
    with ThreadPoolExecutor(max_workers=4) as workers:
        for (name, context, _), outcome in zip(cases, workers.map(exercise, cases)):
            if outcome in ("accepted on both", "refused here", "already refused"):
                counts[outcome] += 1
            elif outcome:
                failures[outcome if context else "examples"] += 1
                print(name, context, outcome, flush=True)
    commands = sum(len(list(expected(k))) for k in examples_by_name)
    print(f"{len(generated)} pages, {counts['accepted on both']} accepted on both, "
          f"{counts['refused here']} refused here, {counts['already refused']} refused by both")
    print(f"{failures['hidden symbol refused or publication changed']} hidden-symbol violations, "
          f"{failures['missing or unjustified refusal']} refusal violations")
    print(f"{len(examples_by_name)} example pages with {commands} command pairs, "
          f"{len(extra)} additional pages, {sum(failures.values())} total violations")
    return int(bool(failures))


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
