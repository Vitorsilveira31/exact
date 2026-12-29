"""Compare two builds of exact and contract on the same files from the repository root.

Run python3 contract/cli/tests/overflow/compare.py MAIN_BIN_DIR [CANDIDATE_BIN_DIR].
Use cargo build --locked -p exact-cli -p contract -p exact-web-bake on each revision.
Keep the main binaries separately. No second checkout is needed.
"""
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations
from pathlib import Path
from tempfile import TemporaryDirectory
from textwrap import indent
import json
import os
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
TARGETS = "ios macos android linux windows web".split()
COLUMNS = {
    "apps/stocktake": 17, "apps/navigation-forms": 17,
    "apps/web-fixture/delivery-mount": 18,
    "web/tests/commit-windows/delivery": 10, "web/tests/commit-windows/drawing": 6,
    "web/tests/commit-windows/handoff": 4, "web/tests/commit-windows/interaction": 21,
    "web/tests/commit-windows/popover": 23, "web/tests/commit-windows/scalar-delivery": 10,
}


def inspector(work):
    # Use Cargo's paths for both flat and hierarchical build directories.
    args = ["cargo", "build", "--locked", "--message-format=json",
            "-p", "exact-windows", "-p", "exact-plan", "-p", "exact-kernel-style"]
    paths = set()
    libs = {}
    for line in subprocess.check_output(args, text=True).splitlines():
        row = json.loads(line)
        for name in row.get("filenames", []):
            path = Path(name)
            if path.suffix in (".rlib", ".dylib", ".so", ".dll"):
                paths.add(path.parent)
                libs[row["target"]["name"]] = name
    args = ["rustc", "--edition=2021", HERE / "inspect.rs", "-o", work / "inspect"]
    for path in sorted(paths):
        args.extend(["-L", f"dependency={path}"])
    for lib in ["exact_windows", "exact_plan", "exact_kernel_style"]:
        args.extend(["--extern", f"{lib}={libs[lib]}"])
    subprocess.run(args, check=True)


def generated():
    attrs = {
        "reverse": 'flex-direction="row-reverse"',
        "gradient": 'background-image="linear-gradient(#ff0000, #0000ff)"',
        "role": 'role="group"', "transform": 'scale=0.95 translate="3px 2px"',
        "ratio": 'aspect-ratio="3 / 2"', "safe": '-exact-safe-area-ignore="top"',
        "selection": 'user-select="text"', "outline": 'outline="none"',
    }
    children = {
        "inside": 'list listStyle="none" flex=1 min-width=0 height=40:\n  view height=80',
        "position": 'view position="relative" top=(tall ? "50%" : "25%") height=90',
        "size": 'view width="50%" height="100%"',
        "title": 'head title="Gallery"', "sticky": 'view position="sticky" top=0 height=10',
        "nested": 'scroll height=28:\n  view height=80',
    }
    features = [*attrs, *children, "beside", "keyed"]
    for count in (1, 2):
        for pair in combinations(features, count):
            for axis in ("x", "y", "both"):
                overflow = "overflow" if axis == "both" else "overflow-" + axis
                props = [attrs[k] for k in pair if k in attrs]
                props.append('min-width=120' if "keyed" in pair else 'width=120')
                props.append('height=(tall ? 80 : 40)' if "position" in pair else 'height=40')
                props.append(f'{overflow}="auto"')
                body = [children[k] for k in pair if k in children] + ["view width=80 height=90"]
                tag = "row" if "inside" in pair or "reverse" in pair else (
                    "view" if set(pair) & {"position", "beside", "keyed"} else "column"
                )
                box = tag + " " + " ".join(props) + ":\n" + indent("\n".join(body), "  ")
                if "keyed" in pair:
                    box = ('list listStyle="none" height=40:\n  for i in range(3) key=i:\n'
                           + indent(box, "    "))
                if "beside" in pair:
                    box = "row width=240:\n" + indent(children["inside"] + "\n" + box, "  ")
                elif "keyed" in pair:
                    box = "row:\n" + indent(box, "  ")
                state = "  state tall = false\n" if "position" in pair else ""
                yield "-".join([axis, *pair]), f"component App:\n{state}  view:\n{indent(box, '    ')}\n"


def corpus(work):
    def stage(name, text):
        path = work / name / "app.contract"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        shutil.copyfile(HERE / "manifest.json", path.with_suffix(".json"))
        return path

    cases = {}
    for block in (HERE / "examples.txt").read_text().split("--- ")[1:]:
        name, source = block.split("\n", 1)
        assert name not in cases
        cases[name] = stage(name, source)
    for name, source in generated():
        cases["generated/" + name] = stage("generated/" + name, source)
    # Include standalone fixtures as well as the entry points of imported components.
    pattern = r"(^|[[:space:](,])overflow(-x|-y|X|Y)?[[:space:]]*="
    files = subprocess.check_output(["git", "grep", "-lE", pattern, "--", "*.contract"], text=True)
    for f in files.splitlines():
        path = Path(f)
        entry = next((p / "app.contract" for p in path.parents if (p / "app.contract").is_file()), None)
        if entry:
            cases[str(entry.parent)] = entry
        if path != entry:
            cases[f] = stage(f, path.read_text())
    # These fixtures need the same generated inputs as their browser tests.
    for key, env, suite, test in [
        ("web/tests/caltrain-home", "EXACT_CALTRAIN_SITE", "caltrain-home",
         "home_publication_and_runner_trace"),
        ("web/tests/commit-windows/drawing", "EXACT_COMMIT_WINDOWS_DRAWING",
         "commit-window-drawing", "publish_commit_window_drawing"),
    ]:
        if env not in os.environ:
            os.environ[env] = str(work / suite)
            subprocess.run(["cargo", "test", "--locked", "-p", "exact-static-web",
                            "--test", "all", f"{suite.replace('-', '_')}::{test}",
                            "--", "--ignored"], check=True)
        app = Path(os.environ[env]) / "app/app.contract"
        assert app.read_bytes() == cases[key].read_bytes()
        cases[key] = app
    for name, path in cases.items():
        if not path.with_suffix(".json").exists():
            cases[name] = stage(name, path.read_text())
    return cases


def run(args, tools):
    env = dict(os.environ, EXACT_WEB_BAKE=str(tools / "exact-web-bake"))
    result = subprocess.run(args, capture_output=True, text=True, env=env)
    if result.returncode < 0:
        raise RuntimeError((args, result.returncode, result.stderr))
    return result


def measure(work, tools, name, path):
    findings = {}
    kinds = {}
    for target in TARGETS:
        if target != "windows":
            result = run([tools / "exact", "check", target, path, "--json"], tools)
            errors = [d for d in json.loads(result.stdout)["findings"] if d["severity"] == "error"]
            assert bool(result.returncode) == bool(errors), (path, target, result)
            findings[target] = errors
        if target == "windows" or (target in ("ios", "android") and
                                   (name in COLUMNS or name in ("minimal", "repro")
                                    or name.startswith("generated/"))):
            output = work / "plans" / name / (target + ".plan")
            output.parent.mkdir(parents=True, exist_ok=True)
            build = run([tools / "contract", "build", path, "--target", target, "-o", output], tools)
            if build.returncode:
                if target == "windows":
                    findings[target] = (build.stderr or build.stdout).strip()
                    assert findings[target]
                continue
            args = [work / "inspect", output]
            if target == "windows":
                findings[target] = subprocess.check_output([*args, "windows"], text=True).strip()
            else:
                kinds[target] = subprocess.check_output(args, text=True)
    return findings, kinds


def compare(work, base, head):
    os.environ.setdefault("EXACT_WEB_BAKE", str(head / "exact-web-bake"))
    cases = corpus(work)
    assert COLUMNS.keys() <= cases.keys()
    inspector(work)
    failed = []
    both = 0
    refused = 0
    counts = {platform: [0, 0] for platform in ["ios", "android"]}

    def pair(item):
        name, path = item
        return name, *(measure(work, tools, name, path) for tools in (base, head))

    # Start the largest app first so the short cases run alongside it.
    ordered = sorted(cases.items(), key=lambda item: item[0] != "docs/site")
    with ThreadPoolExecutor(4) as pool:
        for name, (before, old), (after, new) in pool.map(pair, ordered):
            for target in TARGETS:
                if before[target] != after[target]:
                    failed.append((name, target, before[target], after[target]))
                elif before[target]:
                    refused += 1
                else:
                    both += 1
            for target, values in counts.items():
                if name in COLUMNS or name in ("minimal", "repro"):
                    ids = [COLUMNS[name]] if name in COLUMNS else ([1] if name == "minimal" else [1, 4])
                    for i in ids:
                        if old.get(target, "")[i:i+1] != "V" or new.get(target, "")[i:i+1] != "S":
                            failed.append((name, target, "expected View to become ScrollView", i))
                if name.startswith("generated/") and target in old:
                    changes = [(a, b) for a, b in zip(old[target], new[target]) if a != b]
                    assert len(old[target]) == len(new[target]) and changes in ([], [("V", "S")])
                    changed = len(changes)
                    values[changed] += 1
    print(f"{len(cases)} sources × {len(TARGETS)} targets = {len(cases) * len(TARGETS)} comparisons")
    print(f"{both} accepted on both, {refused} refused on both with the same finding")
    for target, (kept, promoted) in counts.items():
        print(f"{target} generated boxes: {promoted} scroll views, {kept} kept the original view")
        assert promoted > 0 and kept > 0 and kept + promoted >= 300
    for issue in failed:
        print(*issue)
    if failed:
        raise SystemExit(f"{len(failed)} differences")
    print("The reported column, horizontal row and all nine in-tree columns scroll on both targets.")


if __name__ == "__main__":
    os.environ.setdefault("CARGO_BUILD_JOBS", "6")
    with TemporaryDirectory(dir="target") as folder:
        compare(Path(folder).resolve(), Path(sys.argv[1]).resolve(),
                Path(sys.argv[2] if len(sys.argv) > 2 else "target/debug").resolve())
