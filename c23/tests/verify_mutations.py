"""Run the original debug fault cases against a disposable Verify build."""

import os
import shutil
import subprocess


SEEDS = {
    "seeded_url_comparing_the_live_state_to_itself_is_refused": "url-uses-live",
    "seeded_request_without_a_presentation_check_is_refused": "request-skips-presentation",
    "seeded_a_duplicate_delivered_to_another_live_capability_is_refused": "result-redirects-duplicate",
    "seeded_term_obligation_that_omits_render_work_is_refused": "termination-omits-render",
    "seeded_term_obligation_that_drops_a_warning_is_refused": "termination-drops-warning",
    "seeded_skipping_the_due_timer_is_refused": "timer-skips-deadline",
    "seeded_an_unnamed_failure_cannot_mask_a_replayable_witness":
        "request-stops-at-first-failure",
    "app_calls::hourly_seeded_app_call_without_a_presentation_check_is_refused":
        "request-skips-presentation",
    "app_calls::hourly_seeded_app_call_duplicate_sent_to_a_live_call_is_refused":
        "result-redirects-duplicate",
    "app_calls::hourly_app_call_failure_covers_a_release_that_a_later_reply_cancels":
        "call-skips-later-cancelled",
    "typed_failures::seeded_a_different_failure_word_cannot_refute_the_fact":
        "request-wrong-failure-word",
}

HEADER = r"""
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool verify_mutation(const char *name) {
    const char *seed = getenv("EXACT_VERIFY_SEED");
    if (!seed || strcmp(seed, name))
        return false;
    const char *path = getenv("VERIFY_MUTATION_LOG");
    FILE *log = path ? fopen(path, "a") : NULL;
    if (!log || fprintf(log, "%s\n", name) < 0 || fclose(log))
        abort();
    return true;
}
"""


def edit(root, file, old, new):
    path = root / file
    text = path.read_text()
    if text.count(old) != 1:
        raise ValueError(f"expected one mutation site in {file}: {old!r}")
    path.write_text(text.replace(old, new))


def instrument(selection):
    verify = selection / "verify"
    cli = selection / "cli-verify.c"
    cli.write_text('#include "../mutation.h"\n' + cli.read_text())
    urls = verify / "urls-check.c"
    urls.write_text('#include "../../mutation.h"\n' + urls.read_text())
    edit(verify, "urls-check.c", "verify_url_location_equal(&live, &cold)",
         'verify_url_location_equal(&live, verify_mutation("url-uses-live") ? &live : &cold)')
    edit(verify, "walk.c", "if (state->observed.has_deadline) {",
         'if (state->observed.has_deadline && !verify_mutation("timer-skips-deadline")) {')
    edit(selection, "cli-verify-receipt.inc", "struct termination_check check = termination_check_new(plan);",
         'struct termination_check check = verify_mutation("termination-omits-render")\n'
         '        ? termination_check_with_render_bindings(plan, false) : termination_check_new(plan);')
    edit(selection, "cli-verify-receipt.inc", "    struct compile_error_list_bool_compile_error_pair_list_pair grouped =",
         '    if (main && term.warnings.count && verify_mutation("termination-drops-warning"))\n'
         '        term.warnings.count--;\n    struct compile_error_list_bool_compile_error_pair_list_pair grouped =')
    edit(verify, "requests.c", "            if (!verify_requests_unobserved(",
         '            if (verify_mutation("request-skips-presentation")) continue;\n'
         '            if (!verify_requests_unobserved(')
    edit(verify, "call_failures.c", "            if (!verify_failure_read(engine, release_target, &read, &read_error)) {",
         '            if (verify_mutation("request-skips-presentation")) continue;\n'
         '            if (!verify_failure_read(engine, release_target, &read, &read_error)) {')
    edit(verify, "call_failures.c", "&released->calls.cancelled_at_release, ticket",
         'verify_mutation("call-skips-later-cancelled") ? &released->calls.cancelled : '
         '&released->calls.cancelled_at_release, ticket')
    edit(verify, "failure_replay.c", "    verify_failure_candidate_add(checks,",
         '    if (checks->gaps.count && verify_mutation("request-stops-at-first-failure")) return;\n'
         '    verify_failure_candidate_add(checks,')
    edit(verify, "failure-app-call.inc",
         "    struct slice source = verify_failure_fixture_source(candidate, engine, witness, &error);",
         """    struct verify_candidate written = *candidate;
    if (verify_mutation("request-wrong-failure-word")) {
        if (candidate->call)
            written.failure_kind = candidate->failure_kind == API_CALL_FAILURE_KIND_UNAVAILABLE
                ? API_CALL_FAILURE_KIND_BAD_ARGUMENTS : API_CALL_FAILURE_KIND_UNAVAILABLE;
        else
            written.failure_kind = candidate->failure_kind == API_FAILURE_KIND_NETWORK
                ? API_FAILURE_KIND_TIMEOUT : API_FAILURE_KIND_NETWORK;
    }
    struct slice source = verify_failure_fixture_source(&written, engine, witness, &error);""")
    edit(verify, "call_ordering.c",
         '        fault = verify_call_arrive(&fork, ticket, capability, reply, "duplicate");',
         """        struct data_capability duplicate = capability;
        if (rel.calls.held.count && verify_mutation("result-redirects-duplicate")) {
            uint64_t first = rel.calls.held.at[0];
            EACH (other, rel.calls.held)
                if (*other < first) first = *other;
            duplicate = verify_call_find(&rel.calls, first)->capability;
        }
        fault = verify_call_arrive(&fork, ticket, duplicate, reply, "duplicate");""")
    edit(verify, "results.c", "    struct api_reply packet) {",
         "    struct api_reply packet, bool duplicate) {")
    edit(verify, "results.c", "&replayed, ticket, reply);\n        if (fault.kind) {",
         "&replayed, ticket, reply, false);\n        if (fault.kind) {")
    edit(verify, "results.c", "&replayed, ticket, reply);\n        if (fault.kind)\n",
         "&replayed, ticket, reply, true);\n        if (fault.kind)\n")
    edit(verify, "results.c", "older_reply);", "older_reply, false);")
    edit(verify, "results.c", "    struct data_capability capability = request->capability;",
         """    bool redirect = duplicate && released->pending.count
        && verify_mutation("result-redirects-duplicate");
    if (redirect) {
        request = &released->pending.at[0];
        EACH (other, released->pending)
            if (other->ticket < request->ticket) request = other;
    }
    struct data_capability capability = request->capability;""")
    edit(verify, "results.c", 'format("retired reply changed the state for ticket {} ({})", ticket,',
         'format("{} reply changed the state for ticket {} ({})", '
         'redirect ? TEXT("duplicate") : TEXT("retired"), ticket,')


def build(checkout, temporary):
    compiler = checkout / "c23" / "compiler"
    temporary.mkdir(parents=True, exist_ok=True)
    root = temporary / "compiler"
    shutil.copytree(compiler / "selection", root / "selection")
    (temporary / "engine").symlink_to(compiler.parent / "engine")
    for child in compiler.iterdir():
        if child.is_dir() and child.name != "selection":
            (root / child.name).symlink_to(child)
    (root / "mutation.h").write_text(HEADER)
    instrument(root / "selection")
    subprocess.run(["make", "-C", str(compiler), "verify-mutations", "PLATFORM=compiler",
                    "OUT=../build/ported", f"OVERLAY={root}"], check=True)
    return root / "exact-c"


def shadow(harness, binary, root):
    deps = root / "target" / "debug" / "deps"
    deps.mkdir(parents=True)
    staged = deps / harness.name
    try:
        os.link(harness, staged)
    except OSError:
        shutil.copy2(harness, staged)
    (deps.parent / "exact").symlink_to(binary)
    return staged


def run_seeded(harness, binary, label, names, root, checkout, env):
    staged = shadow(harness, binary, root)
    env["TMPDIR"] = str(root)
    env["EXACT_SESSION_TEST_PREBUILT"] = "1"
    if label == "C":
        env["EXACT_TOOLCHAIN_ROOT"] = str(checkout)
    statuses = {}
    for index, name in enumerate(names):
        log = root / f"activation-{index}"
        if label == "C":
            env["VERIFY_MUTATION_LOG"] = str(log)
        command = [str(staged), name, "--exact", "--include-ignored", "--format", "pretty",
                   "--color", "never"]
        result = subprocess.run(command, cwd=checkout / "session" / "verify", env=env,
                                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        passed = not result.returncode and f"test {name} ... ok" in result.stdout.splitlines()
        if label == "C":
            activations = set(log.read_text().splitlines()) if log.exists() else set()
            print(f"{name} | expected seed: {SEEDS[name]} | activated: {sorted(activations)}")
            passed &= activations == {SEEDS[name]}
        statuses[name] = "passed" if passed else "failed"
        if not passed:
            print(f"{label} {name} exit {result.returncode}:\n{result.stdout}")
    return statuses
