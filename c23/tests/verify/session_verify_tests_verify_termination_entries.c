// session/verify/tests/verify.rs: widget and activity termination inputs stay source-mapped.
#include "session_verify_tests_verify_termination_entries.h"

#include "../../compiler/base/file.h"
#include "../../compiler/plan-analysis/activity.h"
#include "../../compiler/selection/verify/served.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static bool session_verify_tests_verify_termination_write(struct slice path, struct slice text) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(text.at, 1, text.length, file) == text.length;
    return fclose(file) == 0 && wrote;
}

static bool session_verify_tests_verify_termination_case(const char *kind,
                                                          struct slice source,
                                                          struct slice manifest,
                                                          struct slice input,
                                                          struct slice mutation_from,
                                                          struct slice mutation_to,
                                                          struct slice second_from,
                                                          struct slice second_to) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format(
        "{}/exact-verify-entry-{}-XXXXXX", slice_of(tmp), slice_of(kind));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    struct slice app = slice_of(root);
    struct slice contract = path_join(app, TEXT("app.contract"));
    struct slice app_json = path_join(app, TEXT("app.json"));
    bool prepared = session_verify_tests_verify_termination_write(contract, source)
                    && session_verify_tests_verify_termination_write(app_json, manifest);
    struct json args = json_object();
    struct cli_outcome observed = {}, repaired = {};
    bool ran = prepared && verify_run_hostless(app, &args, &observed);
    struct json original_claims = json_member(&observed.result, TEXT("claims"));
    struct json original = json_null();
    uint32_t original_count = 0;
    if (original_claims.kind == JSON_ARRAY)
        EACH (claim, original_claims.array) {
            struct json fact = json_member(claim, TEXT("fact"));
            if (fact.kind == JSON_STRING && slice_is(fact.string, "termination")) {
                original = *claim;
                original_count++;
            }
        }
    struct json verdict = json_member(&original, TEXT("verdict"));
    struct json obligation = json_member(&original, TEXT("obligation"));
    bool open = original_count == 1 && verdict.kind == JSON_STRING
                && slice_is(verdict.string, "unknown")
                && obligation.kind == JSON_STRING
                && slice_contains(obligation.string, slice_of(kind))
                && slice_contains(obligation.string, input)
                && slice_contains(obligation.string, TEXT("app.contract:"));

    struct slice capped = slice_replace(source, mutation_from, mutation_to);
    if (second_from.length)
        capped = slice_replace(capped, second_from, second_to);
    bool mutated = !slice_equal(capped, source)
                   && session_verify_tests_verify_termination_write(contract, capped);
    bool repaired_run = mutated && verify_run_hostless(app, &args, &repaired);
    struct json claims = json_member(&repaired.result, TEXT("claims"));
    struct json fixed = json_null();
    uint32_t fixed_count = 0;
    if (claims.kind == JSON_ARRAY)
        EACH (claim, claims.array) {
            struct json fact = json_member(claim, TEXT("fact"));
            if (fact.kind == JSON_STRING && slice_is(fact.string, "termination")) {
                fixed = *claim;
                fixed_count++;
            }
        }
    struct json fixed_verdict = json_member(&fixed, TEXT("verdict"));
    struct json detail = json_member(&fixed, TEXT("detail"));
    bool closed = fixed_count == 1 && fixed_verdict.kind == JSON_STRING
                  && slice_is(fixed_verdict.string, "held")
                  && detail.kind == JSON_STRING
                  && slice_contains(detail.string, format("1 {}", slice_of(kind)));

    bool removed = unlink(slice_c(contract)) == 0 && unlink(slice_c(app_json)) == 0
                   && rmdir(root) == 0;
    bool ok = ran && open && repaired_run && closed && removed;
    if (!ok)
        print_error(format("verify termination entry {}: {} / {}\n", slice_of(kind),
                           json_print(original), json_print(fixed)));
    return ok;
}

static bool activity_envelope_cases(void) {
    struct slice source, why = {};
    struct file_error io = {};
    struct json fixture = {};
    if (!file_read_text(TEXT("contract/tests/reference/host/apple/tests/ExactKitTests/"
                             "SnapshotFixtures/activity-envelope.json"), &source, &io)
        || !json_parse(source, &fixture, &why))
        return false;
    struct json attributes = json_member(&fixture, TEXT("attributes"));
    struct json cases = json_member(&fixture, TEXT("cases"));
    struct json kind = json_member(&attributes, TEXT("kind"));
    struct json generation = json_member(&attributes, TEXT("generation"));
    struct json shape = json_member(&attributes, TEXT("shape"));
    if (cases.kind != JSON_ARRAY || !cases.array.count
        || kind.kind != JSON_STRING || generation.kind != JSON_STRING || shape.kind != JSON_STRING)
        return false;
    EACH (item, cases.array) {
        const struct json *state = json_get(item, TEXT("state"));
        uint64_t expected;
        struct json budget = json_member(item, TEXT("budget"));
        if (!state || !json_is_u64(&budget, &expected))
            return false;
        uint64_t actual = activity_payload_bytes(kind.string, generation.string, shape.string, state);
        if (actual != expected) {
            print_error(format("{}: activity preview uses {} bytes, expected {}\n",
                               json_print(json_member(item, TEXT("name"))), actual, expected));
            return false;
        }
    }
    return true;
}

bool verify_test_session_verify_tests_verify_termination_entries(void) {
    struct u8_list widget_source = {}, widget_manifest = {}, activity_source = {};
    struct file_error error = {};
    bool read = file_read(TEXT("contract/cli/tests/fixtures/termination/widget.txt"),
                          &widget_source, &error)
                && file_read(TEXT("contract/cli/tests/fixtures/termination/widget.json"),
                             &widget_manifest, &error)
                && file_read(TEXT("contract/cli/tests/fixtures/termination/activity.txt"),
                             &activity_source, &error);
    if (!read)
        return false;
    struct slice activity_manifest = TEXT(
        "{\"app\":{\"id\":\"example.bounds\",\"name\":\"Bounds\"},"
        "\"live_activities\":[{\"kind\":\"bounds\",\"component\":\"Activity\","
        "\"state\":\"State\",\"preview\":{\"items\":[1,2]},\"push\":true}]}");
    bool widget = session_verify_tests_verify_termination_case(
        "widget", text_of_bytes(widget_source), text_of_bytes(widget_manifest),
        TEXT("snapshot_configuration"), TEXT("range(65535)"), TEXT("range(min(65535, 1))"),
        TEXT("mode.split"), TEXT("mode.slice(0, 1).split"));
    bool activity = session_verify_tests_verify_termination_case(
        "activity", text_of_bytes(activity_source), activity_manifest, TEXT("snapshot_state"),
        TEXT("items.join"), TEXT("items.slice(0, 1).join"), (struct slice){}, (struct slice){});
    return widget && activity && activity_envelope_cases();
}
