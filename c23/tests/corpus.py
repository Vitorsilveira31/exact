"""Replay selected Exact 3 semantics fixtures directly, including their assertions.

The normal check only needs the C compiler. Pass --rust /path/to/exact to
also run the shared cases with an existing Exact 3 CLI.
"""

import argparse
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import tempfile


C23 = Path(__file__).resolve().parent.parent
CORPUS = C23.parent / "semantics/corpus"

# Every case and assertion from each file runs. Keep the selection explicit
# so losing a fixture or its tests fails the check.
SHARED = {
    "actions": "else-if if-else input-change last-write-wins let params record-param set-mode/app swap",
    "actions/calls": "chain child-same inject record record-locals sequence shadow",
    "components": ("action-prop-curried child-derive-nonfinite curried-capture "
                   "deep-derive derive-fn derive-view-shadow fill-state-when fn-binders init-order nested nonfinite-prop-action "
                   "own-state prop-event-time prop-guarded prop-sharing prop-sharing-forwarded "
                   "prop-sharing-refused props provide-inject provide-view-shadow slot-bindings state-fn value-prop-fn tab-eligibility tab-list tab-order tab-panel-in-list "
                   "tab-panels tab-rows tail-call view-syntax-names"),
    "derives": "chain types",
    "edge": "action-body-now handler-arg-now timer-fractional tostring-shortest-tie typed-controls",
    "logic": "bool-equality bool-ops compare-numbers compare-strings short-circuit",
    "fns": "basic in-actions records-options",
    "lists": "construct flat literals positions",
    "format": "date-iso date-key format-day format-decimal number-compact number-styled time-date to-fixed",
    "localized": "texts",
    "localized-formats": "formats",
    "localized-formats-at": "formats",
    "numbers": ("arith ceil-round compare-special fmod-extreme magnitudes modulo negzero nonfinite "
                "print-stress random-draws sin-branch sin-cos-sum"),
    "options": "compare match-expr match-stmt match-view",
    "persist": "records",
    "properties": "settle",
    "records": "build-copy equality length-field nested-equality option-fields",
    "routes": "fragment location-values tabs verbs",
    "timers": ("after after-and-every change derive-now derive-now-idle every frame-and-after "
               "gated-after gated-every gated-frame now timer-reads-derive two-timers view-now"),
    "typescript": "lowercase methods operators uppercase",
    "views": "delete-row-components delete-rows each-empty labelled-controls nested-regions testid-dynamic when-else",
    "text": ("calendar-add calendar-diff combining compare concat controls controls-raw encode length parse-number replace-all search "
             "slice template-escapes templates tostring trim"),
}

# The differential corpus can inspect the result of a refused boot or
# event. The sidecar command stops there. Its text query also omits SVG
# tspan content, and several timing cases need browser scheduling.
# Run every script in C and select complete scripts for Rust below.
INLINE = {
    "": "counter",
    "actions": "commands play-sound refused-taps send-midi",
    "actions/calls": "trap",
    "components": "hidden-resets-state",
    "derives": "root-derive-nonfinite",
    "edge": ("argument-nonfinite date-invalid disabled-button input-attrs radio-own-value "
             "row-key-clock row-key-signed-zero row-keys-before-init row-refusal-keeps-siblings "
             "select-option-whitespace select-unknown-option tap-child-of-button time-bounds "
             "timer-fire-limit timer-refused-midway"),
    "lists": "range",
    "numbers": "floor-max-min print refuse-boot refuse-derive refuse-nonfinite",
    "persist": "settings",
    "properties": "value-refusals",
    "routes": "binding-trap params",
    "timers": ("after-refused change-before-press change-refused frame reconnect refused-fire-keeps-time "
               "remove-before-press rename-before-press timer-and-tap wait-frame wait-frame-every "
               "wait-idle wait-idle-order wait-same-time wait-scrollend wait-split-seeks wait-update"),
    "trace": "tasks",
    "views": "button-without-press press-on-child text-positional",
}

# The upstream differential runner supplies undeclared sources from a seeded
# generator. The normal Rust CLI and C23 hosts have no such source.
ORACLE = {
    "actions": "refused-atomic",
    "components": "device-facts",
    "derives": "reads-mutation",
    "edge": ("body-reads-clock-derive boot-refused-with-source key-infinity key-nan open-list-slot "
             "row-init-nonfinite timer-writes-row-slot"),
    "lists": "at-index equality fn-over-lists index-callbacks join map-filter nested sort-by",
    "mutations": ("queue-then queue-timer-sends queue-two-sends refused-send send then "
                  "then-chain then-refused then-timer-race timer-send two-sends"),
    "options": "first-match",
    "properties": "land",
    "records": "observation-paths",
    "resources": ("current each gate gate-status-count-first gate-status-more-first module module-unanswered "
                  "nonfinite-args pending-failed resource-in-rows"),
    "routes": ("entry-negative-id entry-fragment-negative-id entry-shared-files-negative-id "
               "forged refused-continuation"),
    "rows": "each-basic keyed-reorder row-slot-write-nonfinite row-state",
    "shell": "boot-answer refused-answer",
    "text": "join-single",
    "timers": "timer-rows",
    "trace": "queue",
}

# A refused step ends that Rust test. Other tests in the same file still
# run in fresh sessions. Select them by name so reordering or inserting a
# refusal cannot change which assertions run. The two mutation cases make
# no requests, even though other scripts in those files need test sources.
ALSO_SHARED = {
    "actions/commands": {"commands in order"},
    "actions/send-midi": {"MIDI commands are commands, in order"},
    "edge/date-invalid": {"valid date"},
    "edge/input-attrs": {"plain"},
    "edge/radio-own-value": {"its own value", "on without a value"},
    "edge/row-refusal-keeps-siblings": {"a retiring list does not validate the keys it would have had"},
    "edge/select-option-whitespace": {"a padded label", "tabs and newlines", "an inner run", "a nonbreaking space stays"},
    "edge/tap-child-of-button": {"tap the button"},
    "edge/timer-fire-limit": {"exactly the limit"},
    "lists/range": {"counts from zero"},
    "mutations/send": {"idle"},
    "numbers/floor-max-min": {"values", "negative and integer"},
    "numbers/print": {"boot prints", "shrink by ten"},
    "persist/settings": {"the store follows the state"},
    "properties/land": {"data with nothing armed"},
    "routes/params": {"a leading BOM is path parameter data"},
    "timers/frame": {"sixty a second"},
    "timers/reconnect": {"a fraction rounds up and never fires early",
                         "a delay that has passed runs at the soonest",
                         "reopening the gate resets the deadline"},
}


# Scripts without a single authored expectation test execution only. Keep
# them out of the assertion totals even when we check extra values below.
SCRIPTS = {
    "actions": "match-first scroll-into-view",
    "actions/calls": "prop-row",
    "components": "fill-per-row fill-twice slot-in-rows",
    "edge": ("input-handler-not-change key-signed-zero range-input-text resource-arg-signed-zero "
             "resource-chain row-action-root-write"),
    "format": "now-formatted",
    "mutations": "refresh send-in-branch",
    "properties": "suggest-frame suggest-parameter suggest-stays suggest-then suggest-whole",
    "resources": "primitive record-args select-outside",
    "rows": ("bool-keys duplicate-keys filter-toggle-keys input-in-rows mutation-rows-reset "
             "nested-each outer-slot-from-inner-row row-in-component-in-row row-init-chain "
             "string-keys-dup when-in-row"),
    "shell": "assigned-send queue",
    "timers": "input-budget",
}


def check_selection():
    # The row deletion check below verifies a known failure separately.
    seen = {"views/delete-row-contexts"}
    for group in (SHARED, INLINE, ORACLE, SCRIPTS):
        for folder, names in group.items():
            for stem in names.split():
                key = (Path(folder) / stem).as_posix()
                if key in seen:
                    raise SystemExit(f"{key} is listed twice")
                seen.add(key)
    for path in CORPUS.rglob("*.contract"):
        if path.name.endswith(".test.contract"):
            continue
        key = path.relative_to(CORPUS).with_suffix("").as_posix()
        if key not in seen and re.search(rb"^test ", path.read_bytes(), re.MULTILINE):
            raise SystemExit(f"Missing inline fixture {key}")


def run(command, directory, fixture):
    result = subprocess.run(command, cwd=directory, capture_output=True, text=True)
    if result.returncode:
        raise SystemExit(f"{fixture} failed in {command[0]}\n{result.stdout}{result.stderr}")
    return result.stdout


def check_rust(rust, directory, fixture, body, script, count):
    # Keep catalogs, mode declarations and grants local to one application.
    with tempfile.TemporaryDirectory(dir=directory) as tmp:
        sidecar = Path(tmp)
        for adjacent in (fixture.with_name("app.json"), fixture.with_suffix(".forma")):
            if adjacent.is_file():
                shutil.copyfile(adjacent, sidecar / adjacent.name)
        strings = fixture.with_name("strings")
        if strings.is_dir():
            shutil.copytree(strings, sidecar / "strings")
        manifest = sidecar / "app.json"
        if "copyText(" in body and not manifest.is_file():
            # Hostless dispatch records this command without a system clipboard.
            config = {"app": {"id": "dev.exact.fixture", "name": "Fixture"}, "grants": ["clipboard.write"]}
            manifest.write_text(json.dumps(config), encoding="utf-8")
        (sidecar / "app.contract").write_text(body, encoding="utf-8")
        (sidecar / "app.test.contract").write_text(script, encoding="utf-8")
        report = json.loads(run([rust, "test", "app.test.contract", "--json"], sidecar, fixture))
    cases = report["result"]["tests"]
    if report["verdict"] != "pass" or len(cases) != count:
        raise SystemExit(f"{fixture} expected {count} passing Rust tests\n{report}")
    for case in cases:
        # Tests can pass on a provider's Unavailable response, even when the
        # seeded C runner answered that request with data.
        if case["failures"] or case.get("unknown") or case["carrier_asks"]:
            raise SystemExit(f"{fixture} expected a passing test without source requests\n{case}")


def selected_scripts(fixture, script, selected):
    headers = {f'test "{name}":' for name in selected}
    parts = re.split(r"(?m)(?=^test )", script)
    taken = [part for part in parts if part.partition("\n")[0] in headers]
    names = [part.partition("\n")[0] for part in taken]
    if sorted(names) != sorted(headers) or any("\n  expect " not in part for part in taken):
        raise SystemExit(f"Check the names and assertions of the shared tests in {fixture}")
    return "".join(taken)


def check_group(group, directory, compiler, cc, rust=None):
    files = tests = assertions = 0
    shared_files = shared_tests = shared_assertions = 0
    for folder, names in group.items():
        for stem in names.split():
            fixture = CORPUS / folder / f"{stem}.contract"
            source = fixture.read_bytes().decode("utf-8")
            starts = list(re.finditer(r"^test ", source, re.MULTILINE))
            expects = len(re.findall(r"^  expect ", source, re.MULTILINE))
            if not starts or (expects == 0) != (group is SCRIPTS):
                raise SystemExit(f"Wrong test selection for {fixture} with {expects} assertions")
            flags = ["--test-oracle"] if group is ORACLE or group is SCRIPTS else []
            header = run([compiler, *flags, fixture], directory, fixture)
            (directory / "app.h").write_text(header, encoding="utf-8")
            app = directory / "check"
            run([*cc, "-DEX_TEST", "-I", directory, C23 / "exact.c", C23 / "headless.c",
                 "-o", app, "-lm"], directory, fixture)
            result = run([app], directory, fixture)
            if result.strip() != f"{len(starts)} tests, 0 failures":
                raise SystemExit(f"{fixture} reported an unexpected test count\n{result}")
            selected = ALSO_SHARED.get(fixture.relative_to(CORPUS).with_suffix("").as_posix())
            if group is SHARED or selected:
                split = starts[0].start()
                script = source[split:]
                count = len(starts)
                if selected:
                    script = selected_scripts(fixture, script, selected)
                    count = len(selected)
                if rust:
                    check_rust(rust, directory, fixture, source[:split], script, count)
                shared_files += 1
                shared_tests += count
                shared_assertions += len(re.findall(r"^  expect ", script, re.MULTILINE))
            files += 1
            tests += len(starts)
            assertions += expects
    label = "C23 + Rust" if rust and group is SHARED else "C23"
    scope = ("shared" if group is SHARED else "seeded test sources" if group is ORACLE
             else "execution only" if group is SCRIPTS else "other inline")
    print(f"{label} ({scope}) {files} programs, {tests} tests, {assertions} assertions", flush=True)
    return shared_files, shared_tests, shared_assertions


def check_source_values(directory, compiler, cc):
    # Keep these source values separate from authored expectations.
    # Cases already in ORACLE count only once.
    extra = ("resources/primitive", "resources/record-args", "edge/resource-chain", "edge/resource-arg-signed-zero",
             "mutations/send-in-branch", "rows/bool-keys", "rows/input-in-rows")
    cases = (*extra, "components/device-facts", "routes/forged", "mutations/queue-two-sends", "rows/keyed-reorder", "resources/each", "resources/resource-in-rows")
    for name in cases:
        fixture = CORPUS / f"{name}.contract"
        header = run([compiler, "--test-oracle", fixture], directory, fixture)
        (directory / "app.h").write_text(header, encoding="utf-8")
        app = directory / "check"
        run([*cc, "-DEX_TEST", "-I", directory, C23 / "exact.c", C23 / "tests/oracle.c",
             "-o", app, "-lm"], directory, fixture)
        run([app, fixture.stem], directory, fixture)
    print(f"C23 (source values from Rust) {len(cases)} programs checked, {len(extra)} additional", flush=True)


def check_input_delivery(directory, compiler, cc, rust):
    # The original script performs the three edits but has no assertions.
    # Append independent observations in the temporary directory only.
    fixture = CORPUS / "edge/input-handler-not-change.contract"
    body, script = fixture.read_text(encoding="utf-8").split("\ntest ", 1)
    script = 'test ' + script + '\n  expect state q == "c"\n  expect state changes == 1\n'
    with tempfile.TemporaryDirectory(dir=directory) as tmp:
        work = Path(tmp)
        checked = work / "with-checks.contract"
        checked.write_text(body + "\n" + script, encoding="utf-8")
        header = run([compiler, checked], work, fixture)
        (work / "app.h").write_text(header, encoding="utf-8")
        app = work / "check"
        run([*cc, "-DEX_TEST", "-I", work, C23 / "exact.c", C23 / "headless.c",
             "-o", app, "-lm"], work, fixture)
        if run([app], work, fixture).strip() != "1 tests, 0 failures":
            raise SystemExit("expected one C23 input delivery check")
        if rust:
            (work / "app.contract").write_text(body + "\n", encoding="utf-8")
            (work / "app.test.contract").write_text(script, encoding="utf-8")
            result = run([rust, "test", "app.test.contract"], work, fixture)
            if "1 tests, 0 failed" not in result.splitlines():
                raise SystemExit("expected one Rust input delivery check")
    print("Input and change handlers checked separately", flush=True)


def check_deletes(directory, compiler, cc, rust):
    fixture = CORPUS / "views/delete-rows.contract"
    app = directory / "check"
    header = directory / "app.h"
    header.write_text(run([compiler, fixture], directory, fixture), encoding="utf-8")
    run([*cc, "-I", directory, C23 / "exact.c", C23 / "tests/delete-rows.c",
         "-o", app, "-lm"], directory, fixture)
    run([app], directory, fixture)

    # The last test in delete-row-contexts predates card deletion. Neither
    # engine omits all three buttons. Check current behavior separately,
    # without counting this as a pass of the original fixture.
    fixture = CORPUS / "views/delete-row-contexts.contract"
    original = fixture.read_bytes().decode("utf-8")
    source = original.split("\ntest ", 1)[0] + "\n"
    # Verify the unchanged negative result as well. A changed diagnostic,
    # a crash, an extra failure or a newly passing script all require review.
    names = ["outside-delete", "optout-delete", "ungrouped-delete"]
    lines = [f'  expect tree missing "{name}"' for name in names]
    expected = [original.splitlines().index(line) + 1 for line in lines]
    header.write_text(run([compiler, fixture], directory, fixture), encoding="utf-8")
    run([*cc, "-DEX_TEST", "-I", directory, C23 / "exact.c", C23 / "headless.c",
         "-o", app, "-lm"], directory, fixture)
    result = subprocess.run([app], cwd=directory, capture_output=True, text=True)
    failures = [f"failed at line {line}" for line in expected]
    if (result.returncode != 1 or result.stderr.splitlines() != failures
            or result.stdout.strip() != "5 tests, 3 failures"):
        raise SystemExit(f"Unexpected deletion results in C23\n{result.stdout}{result.stderr}")
    if rust:
        (directory / "app.contract").write_text(source, encoding="utf-8")
        (directory / "app.test.contract").write_text(original[len(source):], encoding="utf-8")
        result = subprocess.run([rust, "test", "app.test.contract"], cwd=directory,
                                capture_output=True, text=True)
        report = result.stdout + result.stderr
        if (result.returncode != 1 or "5 tests, 1 failed" not in report.splitlines()
                or report.count("error[verify.false]") != len(names)
                or re.findall(r'expected tree to omit "([^"]+)"', report) != names):
            raise SystemExit(f"Unexpected deletion results in Rust\n{report}")
    print("Known failure in delete-row-contexts: 3 unexpected buttons, excluded from passes", flush=True)
    case = (C23 / "tests/delete-cards.test.contract").read_text(encoding="utf-8")
    program = directory / "cards.contract"
    program.write_text(source + case, encoding="utf-8")
    header.write_text(run([compiler, program], directory, fixture), encoding="utf-8")
    run([*cc, "-DEX_TEST", "-I", directory, C23 / "exact.c", C23 / "headless.c",
         "-o", app, "-lm"], directory, fixture)
    if run([app], directory, fixture).strip() != "1 tests, 0 failures":
        raise SystemExit("expected one C23 card deletion test")
    if rust:
        (directory / "app.contract").write_text(source, encoding="utf-8")
        (directory / "app.test.contract").write_text(case, encoding="utf-8")
        report = run([rust, "test", "app.test.contract"], directory, fixture)
        if "1 tests, 0 failed" not in report.splitlines():
            raise SystemExit("expected one Rust card deletion test")
    print("C23 row lock and generated card actions checked separately", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiler", type=Path)
    parser.add_argument("--rust", type=Path, help="existing Exact 3 CLI")
    args = parser.parse_args()
    check_selection()
    cc = shlex.split(os.environ.get("HOSTCC", "cc"))
    cc.extend(shlex.split(os.environ.get("CFLAGS", "-std=c23 -Wall -Wextra -O0")))
    with tempfile.TemporaryDirectory() as tmp:
        compiler = args.compiler.resolve()
        rust = args.rust.resolve() if args.rust else None
        totals = [check_group(group, Path(tmp), compiler, cc, rust) for group in (SHARED, INLINE, ORACLE)]
        files, tests, assertions = map(sum, zip(*totals))
        if files - totals[0][0] != len(ALSO_SHARED):
            raise SystemExit("A partially shared fixture is missing from the corpus selection")
        if rust:
            print(f"C23 + Rust (all shared tests above) {files} programs, {tests} tests, "
                  f"{assertions} assertions", flush=True)
        check_group(SCRIPTS, Path(tmp), compiler, cc)
        check_source_values(Path(tmp), compiler, cc)
        check_input_delivery(Path(tmp), compiler, cc, rust)
        check_deletes(Path(tmp), compiler, cc, rust)


if __name__ == "__main__":
    main()
