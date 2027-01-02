// session/verify/src/authored_tests.rs
// Include after cli-verify.c for its private verify_app and verify_prepare.
#include "../../compiler/selection/verify/authored.h"
#include "../../compiler/selection/contract-test-request.h"
#include "../../compiler/base/file.h"
#include "../../compiler/base/socket.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

struct session_verify_src_authored_tests_fixture {
    struct verify_app prepared;
    struct ast_file file;
    struct slice root;
    struct slice streams;
    bool present;
};

static bool session_verify_src_authored_tests_write(struct slice path, struct slice text) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(text.at, 1, text.length, file) == text.length;
    return fclose(file) == 0 && wrote;
}

static struct slice session_verify_src_authored_tests_temp(void) {
    const char *temporary = getenv("TMPDIR");
    if (!temporary || !temporary[0])
        temporary = "/tmp";
    struct slice pattern =
        format("{}/exact-authored-tests-XXXXXX", slice_of(temporary));
    char *root = mkdtemp((char *)pattern.at);
    return root ? slice_of(root) : (struct slice){};
}

static bool session_verify_src_authored_tests_copy(struct slice source, struct slice target) {
    struct stat info = {};
    if (stat(slice_c(source), &info) != 0)
        return false;
    if (!S_ISDIR(info.st_mode)) {
        struct slice text = {};
        struct file_error error = {};
        return file_read_text(source, &text, &error)
               && session_verify_src_authored_tests_write(target, text);
    }
    if (mkdir(slice_c(target), 0700) != 0)
        return false;
    DIR *directory = opendir(slice_c(source));
    if (!directory)
        return false;
    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(directory))) {
        struct slice name = slice_of(entry->d_name);
        if (slice_is(name, ".") || slice_is(name, ".."))
            continue;
        ok = session_verify_src_authored_tests_copy(
                 path_join(source, name), path_join(target, name))
             && ok;
    }
    return closedir(directory) == 0 && ok;
}

static bool session_verify_src_authored_tests_copy_contents(struct slice source,
                                                            struct slice target) {
    DIR *directory = opendir(slice_c(source));
    if (!directory)
        return false;
    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(directory))) {
        struct slice name = slice_of(entry->d_name);
        if (slice_is(name, ".") || slice_is(name, ".."))
            continue;
        ok = session_verify_src_authored_tests_copy(
                 path_join(source, name), path_join(target, name))
             && ok;
    }
    return closedir(directory) == 0 && ok;
}

static bool session_verify_src_authored_tests_remove(struct slice path) {
    DIR *directory = opendir(slice_c(path));
    if (!directory)
        return unlink(slice_c(path)) == 0 || rmdir(slice_c(path)) == 0;
    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(directory))) {
        struct slice name = slice_of(entry->d_name);
        if (slice_is(name, ".") || slice_is(name, ".."))
            continue;
        ok = session_verify_src_authored_tests_remove(path_join(path, name)) && ok;
    }
    ok = closedir(directory) == 0 && ok;
    return rmdir(slice_c(path)) == 0 && ok;
}

static bool session_verify_src_authored_tests_load(
    struct session_verify_src_authored_tests_fixture *fixture) {
    struct slice error = {};
    if (!verify_prepare(fixture->root, nullptr, false, &fixture->prepared, &error))
        return false;
    return verify_authored_read(fixture->prepared.app, fixture->prepared.plan,
                                fixture->prepared.map, &fixture->file,
                                &fixture->streams, &fixture->present, &error)
           && fixture->present;
}

static bool session_verify_src_authored_tests_fixture(
    struct slice app_source, struct slice test_source,
    struct session_verify_src_authored_tests_fixture *fixture) {
    fixture->root = session_verify_src_authored_tests_temp();
    if (!fixture->root.length)
        return false;
    if (!session_verify_src_authored_tests_write(
            path_join(fixture->root, TEXT("app.contract")), app_source)
        || !session_verify_src_authored_tests_write(
            path_join(fixture->root, TEXT("app.test.contract")), test_source))
        goto failed;
    if (!session_verify_src_authored_tests_load(fixture))
        goto failed;
    return true;

failed:
    session_verify_src_authored_tests_remove(fixture->root);
    return false;
}

static bool session_verify_src_authored_tests_fixture_copy(
    struct slice source, struct session_verify_src_authored_tests_fixture *fixture) {
    fixture->root = session_verify_src_authored_tests_temp();
    if (!fixture->root.length)
        return false;
    if (session_verify_src_authored_tests_copy_contents(source, fixture->root)
        && session_verify_src_authored_tests_load(fixture))
        return true;
    session_verify_src_authored_tests_remove(fixture->root);
    return false;
}

static bool session_verify_src_authored_tests_fixture_copy_with_tests(
    struct slice source, struct slice test_source,
    struct session_verify_src_authored_tests_fixture *fixture) {
    fixture->root = session_verify_src_authored_tests_temp();
    if (!fixture->root.length)
        return false;
    if (session_verify_src_authored_tests_copy_contents(source, fixture->root)
        && session_verify_src_authored_tests_write(
            path_join(fixture->root, TEXT("app.test.contract")), test_source)
        && session_verify_src_authored_tests_load(fixture))
        return true;
    session_verify_src_authored_tests_remove(fixture->root);
    return false;
}
static struct json session_verify_src_authored_tests_claim(
    struct session_verify_src_authored_tests_fixture *fixture, uint32_t index) {
    if (index >= fixture->file.tests.count)
        return json_null();
    return verify_authored_check(&fixture->file.tests.at[index], false,
                                 fixture->prepared.plan, fixture->prepared.map,
                                 fixture->prepared.collection, fixture->streams,
                                  &fixture->file);
}

static bool session_verify_src_authored_tests_run(
    struct session_verify_src_authored_tests_fixture *fixture, uint32_t index,
    struct contract_test_result *result) {
    if (index >= fixture->file.tests.count)
        return false;
    struct syntax_span span = {};
    struct slice error = {};
    *result = (struct contract_test_result){.report = true};
    return contract_test_run(
        fixture->prepared.plan, fixture->prepared.map, fixture->prepared.collection,
        fixture->streams, &fixture->file, &fixture->file.tests.at[index],
        result, &span, &error);
}

static void session_verify_src_authored_tests_fixture_drop(
    const struct session_verify_src_authored_tests_fixture *fixture) {
    session_verify_src_authored_tests_remove(fixture->root);
}

static bool session_verify_src_authored_tests_burst_key_needs_handler(void) {
    struct contract_test_result recorded = {};
    PUSH(&recorded.inputs, TEXT("key list \"j\""));
    PUSH(&recorded.handler_actions, (struct slice){});
    PUSH(&recorded.skipped_actions, false);
    struct slice missing = authored_missing_handler(&recorded);
    if (!slice_contains(missing, TEXT("key list"))
        || !slice_contains(missing, TEXT("did not run its input handler")))
        return false;

    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("component App:\n"
                 "  view:\n"
                 "    text \"List\" testId=\"list\"\n"),
            TEXT("test \"key without handler\":\n"
                 "  type \"list\" key \"j\"\n"
                 "  expect no requests\n"),
            &fixture))
        return false;
    struct json claim = session_verify_src_authored_tests_claim(&fixture, 0);
    struct json obligation = json_member(&claim, TEXT("obligation"));
    bool ok = slice_is(json_member(&claim, TEXT("verdict")).string, "unknown")
              && obligation.kind == JSON_STRING
              && slice_is(obligation.string,
                          "Key \"j\" needs a focused control with a keydown handler. Check the focus of \"list\".");
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_burst_replays_stale_focus(void) {
    struct slice source =
        path_join(root_checkout(), TEXT("session/tests/fixtures/burst"));
    struct session_verify_src_authored_tests_fixture fixture = {};
    fixture.root = session_verify_src_authored_tests_temp();
    if (!fixture.root.length)
        return false;
    bool loaded = session_verify_src_authored_tests_copy_contents(source, fixture.root);
    struct slice app_path = path_join(fixture.root, TEXT("app.contract"));
    struct slice app = {};
    struct file_error file_error = {};
    loaded = loaded && file_read_text(app_path, &app, &file_error);
    struct slice rewritten = slice_replace_first(app, TEXT("&& current"), TEXT("&& copied"));
    static const struct slice test_source = TEXT(
        "test \"stale\":\n"
        "  burst\n"
        "    type \"search\" key \"Escape\"\n"
        "    type \"list\" key \"j\"\n"
        "  expect no requests\n"
        "  expect state copied == true\n"
        "  expect state selected == 1\n");
    loaded = loaded && slice_contains(app, TEXT("&& current"))
             && session_verify_src_authored_tests_write(app_path, rewritten)
             && session_verify_src_authored_tests_write(
                 path_join(fixture.root, TEXT("app.ts")),
                 TEXT("export function leave(): boolean { return true; }\n"))
             && session_verify_src_authored_tests_write(
                 path_join(fixture.root, TEXT("app.test.contract")), test_source)
             && session_verify_src_authored_tests_load(&fixture);
    struct contract_test_result observed = {};
    bool ran = loaded && session_verify_src_authored_tests_run(&fixture, 0, &observed);
    struct json claim = loaded ? session_verify_src_authored_tests_claim(&fixture, 0) : json_null();
    bool ok = ran && fixture.file.tests.count == 1 && observed.assertions.count == 1
              && slice_contains(observed.assertions.at[0].second, TEXT("selected"))
              && slice_is(json_member(&claim, TEXT("verdict")).string, "false");
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_emit_from_original_fixture(void) {
    struct slice source =
        path_join(root_checkout(), TEXT("session/tests/fixtures/handwriting"));
    struct session_verify_src_authored_tests_fixture fixture = {};
    fixture.root = session_verify_src_authored_tests_temp();
    if (!fixture.root.length)
        return false;
    bool copied = session_verify_src_authored_tests_copy_contents(source, fixture.root);
    struct slice app_path = path_join(fixture.root, TEXT("app.contract"));
    struct slice app = {};
    struct file_error file_error = {};
    copied = copied && file_read_text(app_path, &app, &file_error);
    struct slice rewritten =
        slice_replace_first(app, TEXT("testId=\"pad\""), TEXT("testId=`pad-${request}`"));
    static const struct slice test_source =
        TEXT("test \"computed view ID\":\n"
             "  emit \"pad\" strokes with 3\n"
             "  expect no requests\n");
    copied = copied && slice_contains(app, TEXT("testId=\"pad\""))
             && session_verify_src_authored_tests_write(app_path, rewritten)
             && session_verify_src_authored_tests_write(
                 path_join(fixture.root, TEXT("app.test.contract")), test_source)
             && session_verify_src_authored_tests_load(&fixture);
    struct contract_test_result observed = {};
    bool ran = copied && session_verify_src_authored_tests_run(&fixture, 0, &observed);
    struct json claim = copied ? session_verify_src_authored_tests_claim(&fixture, 0) : json_null();
    bool ok = ran && fixture.file.tests.count == 1 && observed.assertions.count == 1
              && slice_contains(observed.assertions.at[0].second, TEXT("no view"))
              && slice_is(json_member(&claim, TEXT("verdict")).string, "false");
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_deferred_emit_fixture(void) {
    struct slice source =
        path_join(root_checkout(), TEXT("session/tests/fixtures/handwriting"));
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture_copy(source, &fixture))
        return false;
    bool ok = fixture.file.tests.count == 2;
    for (uint32_t i = 0; ok && i < fixture.file.tests.count; i++) {
        struct contract_test_result observed = {};
        ok = session_verify_src_authored_tests_run(&fixture, i, &observed)
             && observed.assertions.count == 0;
    }
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_deferred_emit_reload(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    struct slice source =
        path_join(root_checkout(), TEXT("session/tests/fixtures/handwriting"));
    static const struct slice test_source =
        TEXT("test \"reload invalidates the held mount\":\n"
             "  defer emit \"pad\" recognized with { \"request\": 1, \"text\": \"A\" } as stale\n"
             "  reload\n"
             "  release emit stale expect refusal\n"
             "  emit \"pad\" recognized with { \"request\": 1, \"text\": \"A\" }\n"
             "  expect state answers == 1\n"
             "  expect no failures\n");
    if (!session_verify_src_authored_tests_fixture_copy_with_tests(
            source, test_source, &fixture))
        return false;
    struct contract_test_result observed = {};
    bool ok = fixture.file.tests.count == 1
              && session_verify_src_authored_tests_run(&fixture, 0, &observed)
              && observed.assertions.count == 0;
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_unavailable_targets_are_false(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("component App:\n"
                 "  state visible = true\n"
                 "  action hide(e: PointerEvent):\n"
                 "    visible = false\n"
                 "  view:\n"
                 "    column:\n"
                 "      view testId=\"disabled\" disabled=true pointerdown=hide\n"
                 "      text \"Hidden\" testId=\"hidden\" display=\"none\"\n"
                 "      if visible:\n"
                 "        view testId=\"retired\" pointerdown=hide\n"),
            TEXT("test \"disabled\":\n"
                 "  tap \"disabled\" drag 0 -80\n"
                 "test \"retired\":\n"
                 "  tap \"retired\" drag 0 -80\n"
                 "test \"hidden\":\n"
                 "  scroll \"hidden\"\n"
                 "test \"missing\":\n"
                 "  scroll \"missing\"\n"),
            &fixture))
        return false;
    bool ok = fixture.file.tests.count == 4;
    for (uint32_t i = 0; ok && i < fixture.file.tests.count; i++) {
        struct json claim = session_verify_src_authored_tests_claim(&fixture, i);
        ok = slice_is(json_member(&claim, TEXT("verdict")).string, "false");
        if (!ok)
            fprintf(stderr, "unavailable target %u: %s\n", i, slice_c(json_print(claim)));
    }
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_wired_control_refusals(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("component App:\n"
                 "  state level = 40\n"
                 "  state color = \"red\"\n"
                 "  action adjust(value: number):\n"
                 "    level = value\n"
                 "  action choose(value: string):\n"
                 "    color = value\n"
                 "  view:\n"
                 "    column:\n"
                 "      input type=\"range\" value=level step=5 input=adjust "
                 "aria-label=\"Volume\" testId=\"volume\"\n"
                 "      input type=\"radio\" value=\"red\" checked=(color == \"red\") "
                 "change=choose aria-label=\"Red\" testId=\"red\"\n"
                 "      input type=\"range\" value=level aria-label=\"Unwired\" testId=\"unwired\"\n"
                 "      input aria-label=\"Title\" testId=\"title\"\n"),
            TEXT("test \"unchanged\":\n"
                 "  type \"volume\" \"42\"\n"
                 "  tap \"red\"\n"
                 "  type \"volume\" \"loud\" expect refusal\n"
                 "  expect no requests\n"
                 "test \"unwired\":\n"
                 "  type \"unwired\" \"loud\" expect refusal\n"
                 "  expect no requests\n"
                 "test \"focus only\":\n"
                 "  tap \"title\"\n"
                 "  expect no requests\n"),
            &fixture))
        return false;
    bool ok = fixture.file.tests.count == 3;
    struct json repeated = session_verify_src_authored_tests_claim(&fixture, 0);
    struct json unwired = session_verify_src_authored_tests_claim(&fixture, 1);
    struct json focus = session_verify_src_authored_tests_claim(&fixture, 2);
    ok = ok && slice_is(json_member(&repeated, TEXT("verdict")).string, "held")
         && slice_is(json_member(&unwired, TEXT("verdict")).string, "unknown")
         && slice_is(json_member(&focus, TEXT("verdict")).string, "unknown")
         && slice_contains(json_member(&focus, TEXT("obligation")).string,
                           TEXT("press title did not run its input handler"));
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_touch_reads_character(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("component App:\n"
                 "  state start = 0\n"
                 "  action inspect(e: PointerEvent):\n"
                 "    if e.isPrimary:\n"
                 "      start = e.characterRange?.start ?? -1\n"
                 "  view:\n"
                 "    text \"生\" testId=\"word\" pointerdown=inspect\n"),
            TEXT("test \"touch\":\n"
                 "  tap \"word\" drag 0 -80\n"
                 "  expect state start == -1\n"),
            &fixture))
        return false;
    struct json claim = session_verify_src_authored_tests_claim(&fixture, 0);
    bool ok = slice_is(json_member(&claim, TEXT("verdict")).string, "held");
    if (!ok)
        fprintf(stderr, "touch character: %s\n", slice_c(json_print(claim)));
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool authored_rust_fixture(struct slice source, struct slice anchor, struct slice *value) {
    struct slice ignored, tail;
    return slice_split_once(source, anchor, &ignored, &tail)
           && slice_split_once(tail, TEXT("r#\""), &ignored, &tail)
           && slice_split_once(tail, TEXT("\"#"), value, &ignored);
}

static bool authored_stream_fixture(struct slice app, struct slice manifest, struct slice tests,
                                    struct session_verify_src_authored_tests_fixture *fixture) {
    fixture->root = session_verify_src_authored_tests_temp();
    if (!fixture->root.length
        || !session_verify_src_authored_tests_write(path_join(fixture->root, TEXT("app.contract")), app)
        || !session_verify_src_authored_tests_write(path_join(fixture->root, TEXT("app.json")), manifest)
        || !session_verify_src_authored_tests_write(path_join(fixture->root, TEXT("app.test.contract")), tests)
        || !session_verify_src_authored_tests_load(fixture)) {
        if (fixture->root.length)
            session_verify_src_authored_tests_remove(fixture->root);
        return false;
    }
    return true;
}

static bool authored_http_streams(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/stream_tests.rs"));
    struct slice source;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io))
        return false;

    static const struct {
        const char *function;
        uint32_t count;
        bool reconnect;
    } cases[] = {
        {"fn chat_events_follow_the_subscription_clock_and_retire_with_the_reader(", 8, false},
        {"fn a_stream_follows_its_arguments_and_shows_no_event_of_the_earlier_ones(", 4, false},
        {"fn a_dropped_connection_opens_again_after_a_growing_delay(", 5, true},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct slice ignored, body, app, manifest, tests;
        if (!slice_split_once(source, slice_of(cases[i].function), &ignored, &body)
            || !authored_rust_fixture(body, TEXT("app.join(\"app.json\")"), &manifest)
            || !authored_rust_fixture(body, TEXT("run("), &tests))
            return false;
        if (cases[i].reconnect) {
            struct slice refusing;
            if (!authored_rust_fixture(source, TEXT("const REFUSING: &str = "), &refusing))
                return false;
            app = slice_replace_first(refusing, TEXT("  state seen"),
                                      TEXT("  state opens = 0\n  state seen"));
            app = slice_replace_first(app, TEXT("  action received"),
                                      TEXT("  action opened:\n    opens = opens + 1\n  action received"));
        } else if (!authored_rust_fixture(body, TEXT("app.join(\"app.contract\")"), &app)) {
            return false;
        }
        struct session_verify_src_authored_tests_fixture fixture = {};
        if (!authored_stream_fixture(app, manifest, tests, &fixture))
            return false;
        bool ok = fixture.file.tests.count == cases[i].count;
        for (uint32_t test = 0; ok && test < fixture.file.tests.count; test++) {
            struct contract_test_result row = {};
            ok = session_verify_src_authored_tests_run(&fixture, test, &row)
                 && !row.unknown.length && row.inputs.count && !row.failures.count
                 && !row.assertions.count;
            if (!ok)
                print_error(format("stream original {:?}: {} failures, {} assertions, {}\n",
                                   fixture.file.tests.at[test].name, row.failures.count,
                                   row.assertions.count, row.unknown));
        }
        bool removed = session_verify_src_authored_tests_remove(fixture.root);
        if (!removed || !ok)
            return false;
        if (i == 0) {
            struct slice unknown;
            if (!authored_rust_fixture(body, tests, &unknown))
                return false;
            struct slice checks = format("{}\ntest \"unused next schedule\":\n  clock +1\n"
                                         "  answer events \"message\" with []\n", unknown);
            if (!authored_stream_fixture(app, manifest, checks, &fixture))
                return false;
            struct contract_test_result row = {};
            ok = session_verify_src_authored_tests_run(&fixture, 0, &row)
                 && !row.unknown.length && !row.assertions.count && row.failures.count == 1
                 && slice_contains(row.failures.at[0].second, TEXT("No stream resource named \"typo\""))
                 && slice_list_has(row.inputs, TEXT("clock +1"))
                 && session_verify_src_authored_tests_run(&fixture, 1, &row)
                 && !row.unknown.length && !row.failures.count && !row.assertions.count;
            if (!session_verify_src_authored_tests_remove(fixture.root) || !ok)
                return false;
        }
    }
    return true;
}

static bool authored_script_manifest(struct session_verify_src_authored_tests_fixture *fixture,
                                     struct slice app, struct slice script, struct slice grants,
                                     struct slice tests, struct slice manifest) {
    fixture->root = session_verify_src_authored_tests_temp();
    struct slice module = grants.length
        ? format("export const grants = {};\n{}", json_print(json_text(grants)), script)
        : script;
    return fixture->root.length
           && (!manifest.length || session_verify_src_authored_tests_write(path_join(fixture->root, TEXT("app.json")), manifest))
           && session_verify_src_authored_tests_write(path_join(fixture->root, TEXT("app.contract")), app)
           && session_verify_src_authored_tests_write(path_join(fixture->root, TEXT("app.ts")), module)
           && session_verify_src_authored_tests_write(path_join(fixture->root, TEXT("app.test.contract")), tests)
           && session_verify_src_authored_tests_load(fixture);
}

#include "tests_script_actor.c"

static bool authored_script_fixture(struct session_verify_src_authored_tests_fixture *fixture,
                                    struct slice app, struct slice script, struct slice grants, struct slice tests) {
    return authored_script_manifest(fixture, app, script, grants, tests, (struct slice){});
}

static bool authored_script_load(struct session_verify_src_authored_tests_fixture *fixture,
                                 struct slice app, struct slice script, struct slice tests) {
    return authored_script_fixture(fixture, app, script, TEXT("net.fetch https://api.example.test"), tests);
}

static bool authored_script_url(struct slice app) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    struct contract_test_result row = {};
    bool ok = authored_script_load(&fixture, app,
            TEXT("import { fetch } from 'exact:http';\n"
                 "export function load(kind: string): string { return fetch('https://API.example.test:443'); }\n"),
            TEXT("test \"canonical URL\":\n"
                 "  answer fetch \"https://api.example.test/\" with 200 \"root\"\n"
                 "  tap \"text\"\n"
                 "  expect request GET \"https://api.example.test/\"\n"
                 "  expect state reply == \"root\"\n"))
        && session_verify_src_authored_tests_run(&fixture, 0, &row)
        && !row.unknown.length && !row.failures.count && !row.assertions.count && row.injected.count == 1;
    return fixture.root.length && session_verify_src_authored_tests_remove(fixture.root) && ok;
}

static bool session_verify_src_authored_tests_script_http(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/script_http_tests.rs"));
    struct slice source, app, script, requests, errors, missing, refused;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("const APP:"), &app)
        || !authored_rust_fixture(source, TEXT("const SCRIPT:"), &script)
        || !authored_rust_fixture(source, TEXT("fn a_fixture_answers_a_request_from_a_script("), &requests)
        || !authored_rust_fixture(source, TEXT("fn a_caught_request_does_not_excuse_a_later_failure("), &errors)
        || !authored_rust_fixture(source, TEXT("fn a_missing_request_names_only_a_failure_that_still_stands("), &missing)
        || !authored_rust_fixture(source, TEXT("fn a_request_without_a_reply_or_a_grant_fails_the_test("), &refused))
        return false;
    struct session_verify_src_authored_tests_fixture fixture = {};
    static const struct {
        uint32_t calls, replies;
        const char *failure, *detail;
    } expected[] = {
        {1, 1, nullptr, nullptr}, {1, 1, nullptr, nullptr},
        {1, 1, nullptr, nullptr}, {1, 2, nullptr, nullptr},
        {1, 2, "send reply failed", "a later bug"}, {1, 2, "send reply failed", "a later bug"},
        {1, 2, nullptr, nullptr}, {1, 1, nullptr, nullptr},
        {1, 0, "got 0", "The last failed app call"}, {1, 0, "expected 1, got 0", nullptr},
        {2, 1, "expected 2, got 1", nullptr}, {2, 1, "got 1", "The last failed app call"},
        {1, 0, "No reply for GET https://api.example.test/item. Add `answer fetch` or `fail fetch`.", nullptr},
        {1, 0, "got 0", "capability denied"}, {1, 1, "`as decode`", nullptr},
    };
    struct slice tests = format("{}\n{}\n{}\n{}", requests, errors, missing, refused);
    bool ok = authored_script_load(&fixture, app, script, tests)
              && fixture.file.tests.count == sizeof expected / sizeof expected[0];
    for (uint32_t i = 0; ok && i < fixture.file.tests.count; i++) {
        struct contract_test_result row = {};
        ok = session_verify_src_authored_tests_run(&fixture, i, &row)
             && !row.unknown.length && row.carrier_asks == expected[i].calls
             && row.injected.count == expected[i].replies
             && row.failures.count + row.assertions.count == (expected[i].failure != nullptr);
        if (ok && expected[i].failure) {
            struct slice failure = row.failures.count ? row.failures.at[0].second : row.assertions.at[0].second;
            ok = slice_contains(failure, slice_of(expected[i].failure));
            if (expected[i].detail)
                ok &= row.assertions.count == 1 && slice_contains(failure, slice_of(expected[i].detail));
            else
                ok &= !slice_contains(failure, TEXT("The last failed app call"));
            if (!ok)
                print_error(format("unexpected failure: {}\n", failure));
        }
        if (ok && row.injected.count > 1) {
            struct json ticket = json_member(&row.injected.at[0], TEXT("ticket"));
            ok = ticket.kind == JSON_UNSIGNED
                 && json_equal(ticket, json_member(&row.injected.at[1], TEXT("ticket")));
        }
        if (!ok)
            print_error(format("script HTTP {:?}: {} replies, {} failures, {} assertions, {}\n",
                               fixture.file.tests.at[i].name, row.injected.count, row.failures.count,
                               row.assertions.count, row.unknown));
    }
    return fixture.root.length && session_verify_src_authored_tests_remove(fixture.root)
           && ok && authored_script_url(app);
}

static bool authored_global_fetch(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/script_http_tests.rs"));
    struct slice source, app, script, test;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("const APP:"), &app)
        || !authored_rust_fixture(source, TEXT("fn the_absent_global_names_the_import("), &script)
        || !authored_rust_fixture(source, script, &test))
        return false;
    struct session_verify_src_authored_tests_fixture fixture = {};
    struct contract_test_result row = {};
    bool ok = authored_script_fixture(&fixture, app, script, (struct slice){}, test)
              && session_verify_src_authored_tests_run(&fixture, 0, &row)
              && !row.unknown.length && row.carrier_asks == 1 && !row.injected.count
              && !row.failures.count && row.assertions.count == 3;
    EACH (failure, row.assertions)
        ok &= slice_contains(failure->second, TEXT("fetch is not defined"))
              && slice_contains(failure->second, TEXT("import { fetch } from \"exact:http\""));
    return fixture.root.length && session_verify_src_authored_tests_remove(fixture.root) && ok;
}

static bool authored_send_order(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/defer_send_tests.rs"));
    struct slice source, app, test;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("fn seeded_release_preserves_send_order_and_cancellation("), &app)
        || !authored_rust_fixture(source, app, &test))
        return false;
    static const struct {
        const char *mode, *last;
        uint32_t held;
    } cases[] = {{"parallel", "B", 2}, {"queue", "C", 1}, {"", "B", 1}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct slice mode = slice_of(cases[i].mode);
        struct slice steps = format("{}  expect state result == \"{}\"\n", test, slice_of(cases[i].last));
        struct session_verify_src_authored_tests_fixture fixture = {};
        if (!session_verify_src_authored_tests_fixture(slice_replace(app, TEXT("parallel"), mode), steps, &fixture))
            return false;
        struct contract_test_result row = {};
        struct json counts = OBJECT({TEXT("7"), OBJECT({TEXT("result"), json_u64(cases[i].held)})});
        struct slice_list inputs = TEXTS(TEXT("open /"), TEXT("press send"), TEXT("press send"));
        if (mode.length)
            PUSH(&inputs, TEXT("deliver 1 called"));
        PUSH(&inputs, TEXT("deliver 2 called"));
        bool ok = session_verify_src_authored_tests_run(&fixture, 0, &row)
                  && !row.unknown.length && !row.failures.count && !row.assertions.count
                  && json_equal(row.held_sends, counts) && slice_list_equal(row.inputs, inputs)
                  && row.injected.count == 2
                  && json_equal(json_member(&row.injected.at[0], TEXT("ticket")), json_u64(1))
                  && json_equal(json_member(&row.injected.at[1], TEXT("ticket")), json_u64(2));
        if (!session_verify_src_authored_tests_remove(fixture.root) || !ok)
            return false;
    }
    return true;
}

static bool authored_burst_replies(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/burst_tests.rs"));
    struct slice source, app, tests;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("fn burst_keeps_startup_replies_and_counts_a_request_from_the_first_input("), &app)
        || !authored_rust_fixture(source, app, &tests))
        return false;
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(app, tests, &fixture))
        return false;
    bool ok = fixture.file.tests.count == 3;
    for (uint32_t i = 0; ok && i < fixture.file.tests.count; i++) {
        struct contract_test_result row = {};
        ok = session_verify_src_authored_tests_run(&fixture, i, &row)
             && !row.unknown.length && row.inputs.count && !row.failures.count && !row.assertions.count;
        if (!ok)
            print_error(format("burst {:?}: {} failures, {} assertions, {}\n",
                               fixture.file.tests.at[i].name, row.failures.count, row.assertions.count, row.unknown));
    }
    return session_verify_src_authored_tests_remove(fixture.root) && ok;
}

static bool session_verify_src_authored_tests_script_http_deferrals(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/script_http_tests.rs"));
    struct slice source, app, script, sends, fetches, before_data, chain;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("const APP:"), &app)
        || !authored_rust_fixture(source, TEXT("const SCRIPT:"), &script)
        || !authored_rust_fixture(source, TEXT("fn a_held_reply_lands_once_unless_its_call_is_cancelled("), &sends)
        || !authored_rust_fixture(source, TEXT("fn a_deferral_holds_the_reply_to_a_request_from_a_script("), &fetches)
        || !authored_rust_fixture(source, TEXT("fn a_deferral_takes_a_reply_that_before_data_held("), &before_data)
        || !authored_rust_fixture(source, TEXT("fn a_deferral_counts_the_reply_that_the_last_step_holds("), &chain))
        return false;

    struct session_verify_src_authored_tests_fixture fixture = {};
    struct slice tests = format("{}\n{}\n{}", sends, fetches, before_data);
    bool loaded = authored_script_load(&fixture, app, script, tests)
                  && fixture.file.tests.count == 18;
    static const struct {
        const char *name;
        const char *refusal;
    } expected[] = {
        {"held nothing", "held no reply"},
        {"held only a cancelled request", "held no reply"},
        {"too few", "found 1 pending"},
    };
    bool ok = loaded;
    for (uint32_t i = 0; ok && i < fixture.file.tests.count; i++) {
        const struct test_decl *test = &fixture.file.tests.at[i];
        const char *reason = nullptr;
        for (uint32_t j = 0; j < sizeof expected / sizeof expected[0]; j++)
            if (slice_is(test->name, expected[j].name))
                reason = expected[j].refusal;
        struct contract_test_result row = {.report = true};
        struct syntax_span span = {};
        struct slice error = {};
        bool ran = contract_test_run(fixture.prepared.plan, fixture.prepared.map, fixture.prepared.collection,
                                     fixture.streams, &fixture.file, test, &row, &span, &error);
        uint32_t failures = row.failures.count + row.assertions.count + !ran;
        struct slice why = !ran ? error : row.failures.count ? row.failures.at[0].second
                          : row.assertions.count ? row.assertions.at[0].second : row.unknown;
        ok = !row.unknown.length && row.inputs.count && row.carrier_asks
             && (reason ? failures == 1 && slice_contains(why, slice_of(reason)) : failures == 0);
        if (!ok)
            print_error(format("script deferral {:?}: {} failures: {}\n", test->name, failures, why));
    }
    if (!fixture.root.length || !session_verify_src_authored_tests_remove(fixture.root) || !ok)
        return false;

    struct slice chained_app = slice_replace_first(app, TEXT("  action land:"),
                                                    TEXT("  mutation next as shape string\n  action land:"));
    chained_app = slice_replace_first(chained_app, TEXT("landed = landed + 1"),
                                      TEXT("landed = landed + 1\n    send next = load(\"two\")"));
    struct session_verify_src_authored_tests_fixture chained = {};
    bool chain_loaded = authored_script_load(&chained, chained_app, script, format("{}\n", chain))
                        && chained.file.tests.count == 1;
    struct contract_test_result row = {};
    bool ran = chain_loaded && session_verify_src_authored_tests_run(&chained, 0, &row)
               && !row.unknown.length && row.inputs.count && row.carrier_asks == 2 && row.injected.count == 2
               && row.failures.count == 0 && row.assertions.count == 0;
    return chained.root.length && session_verify_src_authored_tests_remove(chained.root) && ran;
}

static bool session_verify_src_authored_tests_request_from_notes_tap(void) {
    static const char test_source[] =
        "test \"exact request\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"quoted \\\"value\\\"\"\n"
        "  tap \"save\"\n"
        "  expect request PATCH \"https://notes.example/notes/1\" "
        "{\"title\":\"quoted \\\"value\\\"\",\"id\":\"1\"}\n"
        "test \"wrong method\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"quoted \\\"value\\\"\"\n"
        "  tap \"save\"\n"
        "  expect request POST \"https://notes.example/notes/1\" "
        "{\"id\":\"1\",\"title\":\"quoted \\\"value\\\"\"}\n"
        "test \"wrong URL\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"quoted \\\"value\\\"\"\n"
        "  tap \"save\"\n"
        "  expect request PATCH \"https://notes.example/notes/2\" "
        "{\"id\":\"1\",\"title\":\"quoted \\\"value\\\"\"}\n"
        "test \"wrong body\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"quoted \\\"value\\\"\"\n"
        "  tap \"save\"\n"
        "  expect request PATCH \"https://notes.example/notes/1\" "
        "{\"id\":\"1\",\"title\":\"wrong\"}\n"
        "test \"request count\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"quoted \\\"value\\\"\"\n"
        "  tap \"save\"\n"
        "  expect no requests\n";
    struct session_verify_src_authored_tests_fixture fixture = {};
    struct slice app = path_join(root_checkout(), TEXT("apps/notes"));
    if (!session_verify_src_authored_tests_fixture_copy_with_tests(
            app, slice_of(test_source), &fixture))
        return false;
    bool ok = fixture.file.tests.count == 5;
    static const char *const verdicts[] = {"held", "false", "false", "false", "false"};
    for (uint32_t i = 0; ok && i < sizeof verdicts / sizeof verdicts[0]; i++) {
        struct contract_test_result observed = {};
        ok = session_verify_src_authored_tests_run(&fixture, i, &observed)
             && observed.inputs.count >= 3;
        if (!ok)
            break;
        struct json claim = session_verify_src_authored_tests_claim(&fixture, i);
        ok = slice_is(json_member(&claim, TEXT("verdict")).string, verdicts[i]);
        ok = ok && (i == 0 ? observed.assertions.count == 0
                           : observed.assertions.count > 0);
    }
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_request_body_from_engine(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("type Payload = { n: number, title: string }\n"
                 "source save(n: number, title: string) -> Payload:\n"
                 "  url \"https://api.example/save\"\n"
                 "  method \"PATCH\"\n"
                 "  body json\n"
                 "component App:\n"
                 "  mutation saved as shape Payload\n"
                 "  action save:\n"
                 "    send saved = save(1, \"quoted \\\"value\\\"\")\n"
                 "  view:\n"
                 "    button(\"Save\", press=save, testId=\"save\")\n"),
            TEXT("test \"decimal equivalent\":\n"
                 "  tap \"save\"\n"
                 "  expect request PATCH \"https://api.example/save\" "
                 "{\"title\":\"quoted \\\"value\\\"\",\"n\":1.000000000000000000000}\n"
                 "test \"decimal differs\":\n"
                 "  tap \"save\"\n"
                 "  expect request PATCH \"https://api.example/save\" "
                 "{\"title\":\"quoted \\\"value\\\"\",\"n\":1.00000000000000000001}\n"),
            &fixture))
        return false;
    struct contract_test_result observed = {};
    bool ran = session_verify_src_authored_tests_run(&fixture, 0, &observed);
    struct json equivalent = session_verify_src_authored_tests_claim(&fixture, 0);
    struct json different = session_verify_src_authored_tests_claim(&fixture, 1);
    bool ok = ran && observed.assertions.count == 0 && fixture.file.tests.count == 2
              && slice_is(json_member(&equivalent, TEXT("verdict")).string, "held")
              && slice_is(json_member(&different, TEXT("verdict")).string, "false");
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_request_count_from_engine(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("type Payload = { n: number, title: string }\n"
                 "source save(n: number, title: string) -> Payload:\n"
                 "  url \"https://api.example/save\"\n"
                 "  method \"PATCH\"\n"
                 "  body json\n"
                 "component App:\n"
                 "  mutation first as shape Payload\n"
                 "  mutation second as shape Payload\n"
                 "  action save:\n"
                 "    send first = save(1, \"first\")\n"
                 "    send second = save(2, \"second\")\n"
                 "  view:\n"
                 "    button(\"Save\", press=save, testId=\"save\")\n"),
            TEXT("test \"two requests\":\n"
                 "  tap \"save\"\n"
                 "  expect request PATCH \"https://api.example/save\" "
                 "{\"n\":1,\"title\":\"first\"}\n"),
            &fixture))
        return false;
    struct contract_test_result observed = {};
    bool ran = session_verify_src_authored_tests_run(&fixture, 0, &observed);
    struct json claim = session_verify_src_authored_tests_claim(&fixture, 0);
    bool ok = ran && observed.assertions.count == 1
              && slice_is(json_member(&claim, TEXT("verdict")).string, "false");
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_launch_get_body_forms(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("type Item = { title: string }\n"
                 "source load() -> Item:\n"
                 "  url \"https://api.example/items\"\n"
                 "component App:\n"
                 "  resource item = load() as shape Item else empty(title=\"\")\n"
                 "  view:\n"
                 "    text item.title testId=\"title\"\n"),
            TEXT("test \"bodiless\":\n"
                 "  expect request GET \"https://api.example/items\"\n"
                 "test \"null\":\n"
                 "  expect request GET \"https://api.example/items\" null\n"),
            &fixture))
        return false;
    struct contract_test_result launch = {};
    bool ran = session_verify_src_authored_tests_run(&fixture, 0, &launch);
    struct json bodiless = session_verify_src_authored_tests_claim(&fixture, 0);
    struct json null = session_verify_src_authored_tests_claim(&fixture, 1);
    bool ok = ran && launch.assertions.count == 0 && fixture.file.tests.count == 2
              && slice_is(json_member(&bodiless, TEXT("verdict")).string, "held")
              && slice_is(json_member(&null, TEXT("verdict")).string, "held");
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_voice_fixture_records_mapped_tap(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    struct slice source = path_join(root_checkout(), TEXT("session/tests/fixtures/voice"));
    if (!session_verify_src_authored_tests_fixture_copy(source, &fixture))
        return false;
    struct json claim = session_verify_src_authored_tests_claim(&fixture, 0);
    bool ok = fixture.file.tests.count > 0
              && slice_is(json_member(&claim, TEXT("verdict")).string, "held");
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_deferred_reply_fixtures(void) {
    struct slice root = path_join(root_checkout(), TEXT("session/tests/fixtures"));
    static const struct slice cases[] = {TEXT("late-replies"), TEXT("held-calls")};
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct session_verify_src_authored_tests_fixture fixture = {};
        if (!session_verify_src_authored_tests_fixture_copy(
                path_join(root, cases[i]), &fixture))
            return false;
        bool ok = fixture.file.tests.count > 0;
        if (slice_is(cases[i], "late-replies")) {
            struct contract_test_result row = {};
            ok = session_verify_src_authored_tests_run(&fixture, 0, &row)
                 && !row.unknown.length && !row.failures.count && !row.assertions.count
                 && row.injected.count == 3;
            for (uint32_t j = 0; ok && j < row.injected.count; j++)
                ok = json_equal(json_member(&row.injected.at[j], TEXT("ticket")), json_u64(j + 1));
        }
        for (uint32_t j = 0; ok && j < fixture.file.tests.count; j++) {
            struct slice name = fixture.file.tests.at[j].name;
            struct json claim = session_verify_src_authored_tests_claim(&fixture, j);
            struct slice expected =
                slice_starts(name, TEXT("fails at "))
                    ? (slice_starts(name, i == 0 ? TEXT("fails at 28:")
                                                  : TEXT("fails at 17:"))
                           ? TEXT("false")
                           : TEXT("unknown"))
                    : TEXT("held");
            struct json verdict = json_member(&claim, TEXT("verdict"));
            ok = verdict.kind == JSON_STRING && slice_equal(verdict.string, expected);
            if (slice_is(name, "fails at 138: a deferral held nothing before a reload")) {
                struct json why = json_member(&claim, TEXT("obligation"));
                ok = ok && why.kind == JSON_STRING && slice_contains(why.string, TEXT("line 138:"))
                     && slice_contains(why.string, TEXT("held no reply"));
            }
            if (!ok)
                fprintf(stderr, "deferred reply fixture %s test %s: expected %s, got %s\n",
                        slice_c(cases[i]), slice_c(name), slice_c(expected),
                        slice_c(json_print(claim)));
        }
        session_verify_src_authored_tests_fixture_drop(&fixture);
        if (!ok)
            return false;
    }
    return true;
}

static bool session_verify_src_authored_tests_timer_native_edit_is_unknown(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("component App:\n"
                 "  action replace:\n"
                 "    setRangeText(\"draft\", \"New\")\n"
                 "  task change when true:\n"
                 "    after(20, replace)\n"
                 "  view:\n"
                 "    input aria-label=\"Draft\" id=\"draft\" testId=\"draft\"\n"),
            TEXT("test \"replace\"\n"
                 "  clock +20\n"
                 "  expect tree has \"draft\"\n"),
            &fixture))
        return false;
    struct json claim = session_verify_src_authored_tests_claim(&fixture, 0);
    struct json obligation = json_member(&claim, TEXT("obligation"));
    bool ok = slice_is(json_member(&claim, TEXT("verdict")).string, "unknown")
              && obligation.kind == JSON_STRING
              && slice_contains(obligation.string, TEXT("line 2"))
              && slice_contains(obligation.string, TEXT("setRangeText"));
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_later_unmodeled_input_keeps_failure(void) {
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(
            TEXT("component App:\n"
                 "  view:\n"
                 "    text \"Open\" testId=\"status\"\n"),
            TEXT("test \"closed\":\n"
                 "  fail fetch \"https://a.test/more\" as timeout times 1\n"
                 "  expect text \"status\" == \"Closed\"\n"
                 "  tap \"status\" drag 0 50\n"
                 "test \"open\":\n"
                 "  fail fetch \"https://a.test/more\" as timeout times 1\n"
                 "  expect text \"status\" == \"Open\"\n"
                 "  tap \"status\" drag 0 50\n"),
            &fixture))
        return false;
    if (fixture.file.tests.count != 2) {
        session_verify_src_authored_tests_fixture_drop(&fixture);
        return false;
    }
    struct json closed = session_verify_src_authored_tests_claim(&fixture, 0);
    struct json open = session_verify_src_authored_tests_claim(&fixture, 1);
    struct slice closed_text = json_print(closed);
    struct json open_obligation = json_member(&open, TEXT("obligation"));
    bool ok = slice_is(json_member(&closed, TEXT("verdict")).string, "false")
              && slice_contains(closed_text, TEXT("Closed"))
              && slice_contains(closed_text, TEXT("drag"))
              && slice_is(json_member(&open, TEXT("verdict")).string, "unknown")
              && open_obligation.kind == JSON_STRING
              && slice_contains(open_obligation.string, TEXT("drag"));
    if (!ok)
        fprintf(stderr, "later unmodeled input: closed=%s open=%s\n",
                slice_c(closed_text), slice_c(json_print(open)));
    session_verify_src_authored_tests_fixture_drop(&fixture);
    return ok;
}

static bool session_verify_src_authored_tests_parse(struct slice source,
                                                    struct ast_file *file,
                                                    struct syntax_error *error) {
    *file = (struct ast_file){};
    *error = (struct syntax_error){};
    return parser_parse(source, file, error);
}

static bool session_verify_src_authored_tests_request_assertions(void) {
    static const char source[] =
        "test \"request\"\n"
        "  before data\n"
        "  tap \"send\"\n"
        "  expect request PATCH \"/1\" "
        "{\"n\":9007199254740993,\"d\":1.00000000000000000001,\"s\":\"quoted \\\"value\\\"\"}\n";
    struct ast_file file;
    struct syntax_error error;
    if (!session_verify_src_authored_tests_parse(slice_of(source), &file, &error)
        || file.tests.count != 1 || file.tests.at[0].steps.count != 3)
        return false;

    const struct test_steps_step *step = &file.tests.at[0].steps.at[2];
    return step->kind == TEST_STEPS_STEP_EXPECT_REQUEST
           && slice_is(step->expect_request.method, "PATCH")
           && slice_is(step->expect_request.url, "/1")
           && step->expect_request.body.some
           && slice_is(step->expect_request.body.value,
                       "{\"n\":9007199254740993,\"d\":1.00000000000000000001,"
                       "\"s\":\"quoted \\\"value\\\"\"}");
}

static bool session_verify_src_authored_tests_request_body_semantics(void) {
    struct json expected = {};
    struct json equivalent = {};
    struct json different = {};
    struct slice error = {};
    bool unsupported = false;
    if (!contract_test_request_body(
            TEXT("{\"id\":1,\"title\":\"\",\"n\":9007199254740993,"
                 "\"d\":1.00000000000000000001}"),
            &expected, &unsupported, &error))
        return false;
    unsupported = false;
    if (!contract_test_request_body(
            TEXT("{\"d\":100000000000000000001e-20,\"n\":9007199254740993.0,"
                 "\"title\":\"\",\"id\":1}"),
            &equivalent, &unsupported, &error)
        || !json_equal(expected, equivalent))
        return false;
    unsupported = false;
    if (!contract_test_request_body(
            TEXT("{\"id\":1,\"title\":\"\",\"n\":9007199254740992,"
                 "\"d\":1.00000000000000000001}"),
            &different, &unsupported, &error)
        || json_equal(expected, different))
        return false;
    unsupported = false;
    error = (struct slice){};
    return !contract_test_request_body(
               TEXT("{\"title\":\"wrong\",\"\\u0074itle\":\"\"}"),
               &different, &unsupported, &error)
           && slice_contains(error, TEXT("duplicate JSON member"));
}

static bool session_verify_src_authored_tests_enter_key_forms(void) {
    static const char *const suffixes[] = {"", " down", " up", " for 20"};
    for (uint32_t i = 0; i < sizeof suffixes / sizeof suffixes[0]; i++) {
        struct slice source = format(
            "test \"submit\":\n"
            "  before data\n"
            "  type \"search title\" key \"Enter\"{}\n"
            "  expect no requests\n",
            slice_of(suffixes[i]));
        struct ast_file file;
        struct syntax_error error;
        if (!session_verify_src_authored_tests_parse(source, &file, &error)
            || file.tests.count != 1 || file.tests.at[0].steps.count != 3)
            return false;
        const struct test_steps_step *key = &file.tests.at[0].steps.at[1];
        if (key->kind != TEST_STEPS_STEP_KEY
            || !slice_is(key->key.target, "search title")
            || !slice_is(key->key.key, "Enter")
            || (key->key.phase.some || key->key.duration.some) != (i != 0)
            || (contract_test_host_requirement(&file.tests.at[0],
                                               &(struct syntax_span){})
                .length == 0)
                   != (i == 0))
            return false;
    }
    return true;
}

static bool session_verify_src_authored_tests_bodiless_and_null(void) {
    static const char source[] =
        "test \"empty\"\n"
        "  expect request GET \"https://api.example/items\"\n"
        "test \"null\"\n"
        "  expect request GET \"https://api.example/items\" null\n";
    struct ast_file file;
    struct syntax_error error;
    if (!session_verify_src_authored_tests_parse(slice_of(source), &file, &error)
        || file.tests.count != 2 || file.tests.at[0].steps.count != 1
        || file.tests.at[1].steps.count != 1)
        return false;
    const struct test_steps_step *empty = &file.tests.at[0].steps.at[0];
    const struct test_steps_step *null = &file.tests.at[1].steps.at[0];
    struct json parsed_null = {};
    struct slice error_text = {};
    bool unsupported = false;
    bool null_parsed = contract_test_request_body(null->expect_request.body.value,
                                                  &parsed_null, &unsupported, &error_text);
    return empty->kind == TEST_STEPS_STEP_EXPECT_REQUEST
           && !empty->expect_request.body.some
           && null->kind == TEST_STEPS_STEP_EXPECT_REQUEST
           && null->expect_request.body.some
           && slice_is(null->expect_request.body.value, "null")
           && null_parsed && parsed_null.kind == JSON_NULL;
}

static bool session_verify_src_authored_tests_missing_method_is_refused(void) {
    for (uint32_t i = 0; i < 2; i++) {
        struct slice source = i == 0
                                  ? TEXT("test \"missing\"\n  request\n")
                                  : TEXT("test \"missing\"\n  expect request 1\n");
        struct ast_file file;
        struct syntax_error error;
        if (session_verify_src_authored_tests_parse(source, &file, &error)
            || !slice_is(error.id, "syntax-expected-step")
            || !slice_contains(error.message,
                               TEXT("GET, POST, PUT, PATCH or DELETE")))
            return false;
    }
    return true;
}

static bool session_verify_src_authored_tests_supplied_answers_are_unknown(void) {
    static const char source[] = "test \"answer\"";
    struct ast_file file;
    struct syntax_error error;
    if (!session_verify_src_authored_tests_parse(slice_of(source), &file, &error)
        || file.tests.count != 1)
        return false;
    struct json claim =
        verify_authored_check(&file.tests.at[0], true, nullptr, nullptr, nullptr,
                              (struct slice){}, &file);
    return slice_is(json_member(&claim, TEXT("verdict")).string, "unknown")
           && slice_is(json_member(&claim, TEXT("obligation")).string,
                       "the walk's supplied app answers cannot start a fresh test session");
}

static bool authored_real_clock(void) {
    struct slice root = path_join(root_checkout(), TEXT("session/src"));
    struct slice source, card, pulse, checks;
    struct file_error io = {};
    if (!file_read_text(path_join(root, TEXT("test_driver_tests.rs")), &source, &io)
        || !authored_rust_fixture(source, TEXT("const CARD:"), &card)
        || !file_read_text(path_join(root, TEXT("test_driver_tests/expect_no_failures_tests.rs")), &source, &io)
        || !authored_rust_fixture(source, TEXT("fn a_failed_reply_survives_a_success_in_the_same_clock_step("), &pulse)
        || !authored_rust_fixture(source, pulse, &checks))
        return false;
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(slice_replace(card, TEXT("  action save:"), pulse),
                                                    checks, &fixture))
        return false;
    struct contract_test_result row = {};
    struct slice_list inputs = TEXTS(TEXT("open /"), TEXT("deliver 1 response 200"), TEXT("clock +50"),
                                    TEXT("deliver 2 response 200"), TEXT("clock +50"), TEXT("deliver 3 response 200"));
    int64_t started = clock_monotonic();
    bool ok = session_verify_src_authored_tests_run(&fixture, 0, &row)
              && clock_monotonic() - started >= 100000000
              && !row.unknown.length && !row.failures.count && row.assertions.count == 1
              && slice_starts(row.assertions.at[0].second, TEXT("expected no failures, but resource shown failed: "))
              && slice_list_equal(row.inputs, inputs);
    return session_verify_src_authored_tests_remove(fixture.root) && ok;
}

static bool authored_clock_until(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/clock_until_tests.rs"));
    struct slice source, app, current, settled;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("const TICKS:"), &app)
        || !authored_rust_fixture(source, TEXT("fn clock_until_checks_the_current_value_without_moving_time("), &current)
        || !authored_rust_fixture(source, TEXT("fn a_state_wait_reads_the_settled_value_after_a_batch_of_ticks("),
                                  &settled))
        return false;
    struct slice checks = format("{}\n{}\n"
                                "test \"missing row\":\n  clock until state rows.0.title == null within 1\n"
                                "test \"bad field\":\n  clock until state rows.0.bad == null within 1\n"
                                "test \"bad index\":\n  clock until state rows.bad == null within 1\n"
                                "test \"empty list\":\n  clock until state rows == null within 1\n"
                                "test \"real time limit\":\n  clock +86400001 real\n",
                                current, settled);
    app = format("type Row = {{ title: string }}\n{}",
                 slice_replace(app, TEXT("  state ready"), TEXT("  state rows: Row[] = []\n  state ready")));
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!session_verify_src_authored_tests_fixture(app, checks, &fixture))
        return false;
    static const struct slice expected[] = {
        TEXT(""),
        TEXT("clock until state ticks == 1 within 1: not within the bound; last seen: 2"),
        TEXT("clock until state rows.0.title == null within 1: not within the bound; last seen: index 0 outside list of length 0"),
        TEXT("clock until state rows.0.bad == null within 1: unknown field \"bad\""),
        TEXT("clock until state rows.bad == null within 1: invalid list index \"bad\": use a position or `length`"),
        TEXT("clock until state rows == null within 1: not within the bound; last seen: []"),
        TEXT("the test's real wait of 86400001 ms is over 86400000 ms"),
    };
    bool ok = fixture.file.tests.count == sizeof expected / sizeof expected[0];
    for (uint32_t i = 0; ok && i < fixture.file.tests.count; i++) {
        struct slice error = {};
        struct syntax_span span = {};
        struct contract_test_result row = {.report = true};
        bool ran = contract_test_run(fixture.prepared.plan, fixture.prepared.map, fixture.prepared.collection,
                                     fixture.streams, &fixture.file, &fixture.file.tests.at[i], &row, &span, &error);
        ok = ran == !expected[i].length && slice_equal(error, expected[i]) && !row.unknown.length
             && !row.failures.count && !row.assertions.count && row.inputs.count;
        if (!ok)
            print_error(format("clock test {:?}: {}\n", fixture.file.tests.at[i].name, error));
    }
    return session_verify_src_authored_tests_remove(fixture.root) && ok;
}

static bool authored_stream_callback_refusals(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/stream_tests.rs"));
    struct slice source, app, manifest, callbacks, checks;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("const REFUSING:"), &app)
        || !authored_rust_fixture(source, TEXT("fn refusing_app("), &manifest)
        || !authored_rust_fixture(source, TEXT("fn a_refusing_callback_fails_the_stream_and_the_test_goes_on("),
                                  &callbacks)
        || !authored_rust_fixture(source, callbacks, &checks))
        return false;
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!authored_stream_fixture(app, manifest, checks, &fixture))
        return false;
    static const uint32_t failures[] = {1, 1, 2, 1, 0};
    bool ok = fixture.file.tests.count == sizeof failures / sizeof failures[0];
    for (uint32_t i = 0; ok && i < fixture.file.tests.count; i++) {
        struct contract_test_result row = {};
        ok = session_verify_src_authored_tests_run(&fixture, i, &row)
             && !row.unknown.length && !row.failures.count && row.assertions.count == failures[i]
             && slice_list_has(row.inputs, i ? TEXT("deliver 1 stream error") : TEXT("deliver 1 stream close"));
        EACH (failure, row.assertions)
            ok &= i == 3
                ? slice_is(failure->second, "expected no failures, but resource message failed: Invalid stream event")
                : slice_contains(failure->second, TEXT("turn "))
                  && slice_contains(failure->second, TEXT("NonFiniteValue"));
        if (!ok)
            print_error(format("stream test {:?}: {} assertions, {} failures\n",
                               fixture.file.tests.at[i].name, row.assertions.count, row.failures.count));
    }
    return session_verify_src_authored_tests_remove(fixture.root) && ok;
}

static bool authored_meter(struct slice app, struct slice manifest, struct slice tests,
                           uint32_t passing, bool shared) {
    struct session_verify_src_authored_tests_fixture fixture = {.root = session_verify_src_authored_tests_temp()};
    if (!fixture.root.length)
        return false;
    struct slice meter = path_join(fixture.root, TEXT("modules/meter"));
    bool ok = directory_make_all(path_join(meter, TEXT("apple")), nullptr)
              && session_verify_src_authored_tests_write(path_join(fixture.root, TEXT("app.json")), manifest)
              && session_verify_src_authored_tests_write(path_join(fixture.root, TEXT("app.contract")), app)
              && session_verify_src_authored_tests_write(path_join(fixture.root, TEXT("app.test.contract")), tests)
              && session_verify_src_authored_tests_write(path_join(meter, TEXT("module.contract")),
                  TEXT("module:\n  stream samples(sensor: string): number latest-value\n"))
              && session_verify_src_authored_tests_write(path_join(meter, TEXT("apple/Meter.swift")), TEXT("struct Meter {}"))
              && session_verify_src_authored_tests_load(&fixture)
              && fixture.file.tests.count == passing + (shared ? 3 : 1);
    for (uint32_t i = 0; ok && i < fixture.file.tests.count; i++) {
        struct contract_test_result row = {};
        ok = session_verify_src_authored_tests_run(&fixture, i, &row) && !row.unknown.length;
        if (i < passing) {
            ok &= !row.failures.count && !row.assertions.count;
        } else if (!shared) {
            ok &= !row.failures.count && row.assertions.count == 1
                  && slice_contains(row.assertions.at[0].second, TEXT("`expect sent samples times == N`"));
        } else if (i < passing + 2) {
            ok &= row.failures.count == 1 && !row.assertions.count
                  && slice_contains(row.failures.at[0].second, TEXT("\"page\" and \"all\" read one call of `samples`"));
        } else {
            ok &= !row.failures.count && row.assertions.count == 2
                  && slice_contains(row.assertions.at[0].second, TEXT("resource page failed: Invalid stream value"))
                  && slice_contains(row.assertions.at[1].second, TEXT("resource all failed: Invalid stream value"));
        }
        if (!ok)
            print_error(format("meter test {:?}: {} failures, {} assertions\n",
                               fixture.file.tests.at[i].name, row.failures.count, row.assertions.count));
    }
    return session_verify_src_authored_tests_remove(fixture.root) && ok;
}

static bool authored_local_streams(void) {
    struct slice root = path_join(root_checkout(), TEXT("session/src/test_driver_tests"));
    struct slice source, app, manifest, readings, argument, both, changes, conflict, joined, invalid;
    struct file_error io = {};
    if (!file_read_text(path_join(root, TEXT("stream_tests.rs")), &source, &io)
        || !authored_rust_fixture(source, TEXT("fn meter("), &manifest)
        || !authored_rust_fixture(source, TEXT("fn a_local_module_stream_uses_the_same_schedule_and_its_own_type("), &app)
        || !authored_rust_fixture(source, app, &readings)
        || !authored_rust_fixture(source, readings, &argument)
        || !authored_meter(app, manifest, format("{}\n{}", readings, argument), 2, false))
        return false;
    if (!file_read_text(path_join(root, TEXT("shared_stream_tests.rs")), &source, &io)
        || !authored_rust_fixture(source, TEXT("const TWO_READERS:"), &app)
        || !authored_rust_fixture(source, TEXT("fn one_answer_reaches_a_list_and_its_count_in_one_turn("), &both)
        || !authored_rust_fixture(source, both, &changes)
        || !authored_rust_fixture(source, TEXT("fn different_events_for_one_call_name_both_resources("), &conflict)
        || !authored_rust_fixture(source, conflict, &joined)
        || !authored_rust_fixture(source, TEXT("fn a_bad_value_fails_every_reader_of_the_call("), &invalid))
        return false;
    struct slice tests = slice_join(TEXTS(slice_replace(both, TEXT("{name}"), TEXT("page")),
                                          slice_replace(both, TEXT("{name}"), TEXT("all")),
                                          changes, conflict, joined, invalid), TEXT("\n"));
    return authored_meter(app, manifest, tests, 7, true);
}

static bool authored_script_listener(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/script_http_tests.rs"));
    struct slice source, app, script;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("const APP:"), &app)
        || !authored_rust_fixture(source, TEXT("const SCRIPT:"), &script))
        return false;

    struct ip_address loopback;
    struct file_error error = {};
    socket_descriptor listener = SOCKET_NONE;
    if (!ip_address_parse(TEXT("127.0.0.1"), &loopback)
        || !tcp_listen(socket_address_new(loopback, 0), &listener, &error))
        return false;
    struct socket_address bound = {};
    if (!socket_local_address(listener, &bound, &error)
        || !socket_nonblocking(listener, true, &error)) {
        socket_close(listener);
        return false;
    }
    struct slice port = format("{}", bound.port);
    const char *hosts[] = {"127.0.0.1", "localhost", "speaker.local"};
    bool ok = true;
    for (uint32_t i = 0; ok && i < sizeof hosts / sizeof hosts[0]; i++) {
        struct slice url = format("http://{}:{}/", slice_of(hosts[i]), port);
        struct slice changed_script = slice_replace(script, TEXT("https://api.example.test/"), url);
        struct slice grants = format(
            "net.fetch http://{}:{}\nnet.fetch local-network development\n"
            "net.fetch http://127.0.0.1:{}\nnet.fetch http://[::1]:{}",
            slice_of(hosts[i]), port, port, port);
        struct slice tests = format(
            "test \"answered\":\n"
            "  answer fetch \"{}\" with 200 \"ok\"\n"
            "  tap \"text\"\n"
            "  expect state reply == \"ok\"\n"
            "test \"unmatched\":\n"
            "  tap \"text\"\n",
            url);
        struct session_verify_src_authored_tests_fixture fixture = {};
        if (!authored_script_fixture(&fixture, app, changed_script, grants, tests)) {
            ok = false;
            if (fixture.root.length)
                session_verify_src_authored_tests_fixture_drop(&fixture);
            continue;
        }
        struct contract_test_result answered = {}, unmatched = {};
        bool ran = fixture.file.tests.count == 2
                   && session_verify_src_authored_tests_run(&fixture, 0, &answered)
                   && session_verify_src_authored_tests_run(&fixture, 1, &unmatched);
        struct slice missing = unmatched.failures.count
                                   ? unmatched.failures.at[0].second
                                   : (struct slice){};
        ok = ran && !answered.unknown.length && !answered.failures.count
             && !answered.assertions.count && answered.carrier_asks == 1
             && answered.injected.count == 1 && !unmatched.unknown.length
             && unmatched.failures.count == 1 && !unmatched.assertions.count
             && unmatched.carrier_asks == 1 && unmatched.injected.count == 0
             && slice_equal(missing, format(
                    "No reply for GET {}item. Add `answer fetch` or `fail fetch`.", url));
        session_verify_src_authored_tests_fixture_drop(&fixture);
    }
    socket_descriptor accepted = SOCKET_NONE;
    struct socket_address peer;
    error = (struct file_error){};
    bool reached = tcp_accept(listener, &accepted, &peer, &error);
    if (reached)
        socket_close(accepted);
    ok = ok && !reached && error.kind == FILE_WOULD_BLOCK;
    socket_close(listener);
    return ok;
}

static bool authored_script_upload(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/script_http_tests.rs"));
    struct slice source, app, script, upload, tests;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("const APP:"), &app)
        || !authored_rust_fixture(source, TEXT("const SCRIPT:"), &script)
        || !authored_rust_fixture(source, TEXT("fn a_file_upload_says_where_it_can_be_tested()"), &upload)
        || !authored_rust_fixture(source, upload, &tests))
        return false;
    struct slice changed_script = slice_replace(script, TEXT("return await fetch(url);"), upload);
    struct slice grants = TEXT("net.fetch https://api.example.test\nfs.read app:/tmp");
    struct session_verify_src_authored_tests_fixture fixture = {};
    bool loaded = authored_script_fixture(&fixture, app, changed_script, grants, tests);
    struct contract_test_result row = {};
    bool ran = loaded && fixture.file.tests.count == 1
               && session_verify_src_authored_tests_run(&fixture, 0, &row);
    bool ok = ran && !row.unknown.length && row.carrier_asks == 1 && !row.injected.count
              && !row.failures.count && row.assertions.count == 1
              && slice_contains(row.assertions.at[0].second, TEXT("exactBodyFrom: app:/tmp/a:"))
              && slice_contains(row.assertions.at[0].second, TEXT("no app files to send"));
    return fixture.root.length && session_verify_src_authored_tests_remove(fixture.root) && ok;
}

bool verify_test_session_verify_src_authored_tests(void) {
    bool ok = true;
#define RUN_AUTHORED_CASE(test) \
    do { \
        if (!(test)()) { \
            fprintf(stderr, "authored test failed: %s\n", #test); \
            ok = false; \
        } \
    } while (0)
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_timer_native_edit_is_unknown);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_enter_key_forms);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_request_assertions);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_request_body_semantics);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_bodiless_and_null);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_missing_method_is_refused);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_burst_key_needs_handler);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_burst_replays_stale_focus);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_emit_from_original_fixture);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_deferred_emit_fixture);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_deferred_emit_reload);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_unavailable_targets_are_false);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_wired_control_refusals);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_touch_reads_character);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_request_from_notes_tap);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_request_body_from_engine);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_request_count_from_engine);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_script_http);
    RUN_AUTHORED_CASE(authored_script_actor);
    RUN_AUTHORED_CASE(authored_script_listener);
    RUN_AUTHORED_CASE(authored_script_upload);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_script_http_deferrals);
    RUN_AUTHORED_CASE(authored_http_streams);
    RUN_AUTHORED_CASE(authored_burst_replies);
    RUN_AUTHORED_CASE(authored_send_order);
    RUN_AUTHORED_CASE(authored_global_fetch);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_launch_get_body_forms);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_voice_fixture_records_mapped_tap);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_deferred_reply_fixtures);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_later_unmodeled_input_keeps_failure);
    RUN_AUTHORED_CASE(session_verify_src_authored_tests_supplied_answers_are_unknown);
    RUN_AUTHORED_CASE(authored_stream_callback_refusals);
    RUN_AUTHORED_CASE(authored_local_streams);
    RUN_AUTHORED_CASE(authored_clock_until);
    RUN_AUTHORED_CASE(authored_real_clock);
#undef RUN_AUTHORED_CASE
    return ok;
}
