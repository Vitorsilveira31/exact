// session/verify/tests/support/typed_failures.rs
#include "typed_failures.h"

#include "session_verify_tests_cli_support.h"
#include "session_verify_tests_support_program.h"
#include "tests_apps_call_data_src_lib.h"

#include "../../compiler/selection/verify/api/lib.h"
#include "../../compiler/selection/verify/served.h"
#include "../../compiler/syntax/syntax.h"

#include "../../compiler/base/file.h"

#include <stdio.h>
#include <stdlib.h>

static const struct json *typed_failures_field(const struct json *value, const char *key) {
    return value ? json_get(value, slice_of(key)) : nullptr;
}

static const struct json *typed_failures_item(const struct json *value, size_t index) {
    return value ? json_at(value, index) : nullptr;
}

static uint32_t typed_failures_count(const struct json *value) {
    return value && value->kind == JSON_ARRAY ? value->array.count : 0;
}

static bool typed_failures_is_number(const struct json *value, uint64_t expected) {
    return value && value->kind == JSON_UNSIGNED && value->whole == expected;
}

static bool typed_failures_is_string(const struct json *value, struct slice expected) {
    return value && value->kind == JSON_STRING && slice_equal(value->string, expected);
}

static bool typed_failures_parse(struct slice source, struct test_steps_step *step) {
    struct ast_file file = {};
    struct syntax_error error = {};
    if (!parser_parse(source, &file, &error) || file.tests.count != 1
        || file.tests.at[0].steps.count != 1)
        return false;
    *step = file.tests.at[0].steps.at[0];
    return true;
}

static bool typed_failures_fetch_kinds(void) {
    static const struct {
        const char *word;
        enum fetch_failure kind;
    } cases[] = {
        {"timeout", FETCH_FAILURE_TIMEOUT},
        {"refused", FETCH_FAILURE_REFUSED},
        {"status", FETCH_FAILURE_STATUS},
        {"decode", FETCH_FAILURE_DECODE},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct slice source = format("test \"typed fetch\"\n  fail fetch "
                                     "\"https://fixture.example/item\" as {} times 1\n",
                                     slice_of(cases[i].word));
        struct test_steps_step step = {};
        if (!typed_failures_parse(source, &step)
            || step.kind != TEST_STEPS_STEP_FAIL_FETCH
            || !slice_is(step.fail_fetch.prefix, "https://fixture.example/item")
            || !step.fail_fetch.kind.some || step.fail_fetch.kind.value != cases[i].kind
            || !step.fail_fetch.times.some || step.fail_fetch.times.value != 1)
            return false;
    }
    return true;
}

static bool typed_failures_call_kinds(void) {
    static const struct {
        const char *word;
        enum call_failure_kind kind;
    } cases[] = {
        {"unknown-source", CALL_FAILURE_KIND_UNKNOWN_SOURCE},
        {"bad-arguments", CALL_FAILURE_KIND_BAD_ARGUMENTS},
        {"unavailable", CALL_FAILURE_KIND_UNAVAILABLE},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct slice source =
            format("test \"typed call\"\n  fail call \"load\" as {} times 1\n",
                   slice_of(cases[i].word));
        struct test_steps_step step = {};
        if (!typed_failures_parse(source, &step)
            || step.kind != TEST_STEPS_STEP_FAIL_CALL
            || !slice_is(step.fail_call.source, "load")
            || step.fail_call.kind.kind != CALL_FAILURE_KIND
            || step.fail_call.kind.kind_ != cases[i].kind || step.fail_call.times != 1)
            return false;
    }
    return true;
}

static bool typed_failures_reject_unknown_kinds(void) {
    static const struct slice sources[] = {
        TEXT("test \"bad fetch\"\n  fail fetch \"/item\" as unknown times 1\n"),
        TEXT("test \"bad call\"\n  fail call \"load\" as unknown times 1\n"),
    };
    for (uint32_t i = 0; i < sizeof sources / sizeof sources[0]; i++) {
        struct ast_file file = {};
        struct syntax_error error = {};
        if (parser_parse(sources[i], &file, &error)
            || !slice_is(error.id, "syntax-expected-step"))
            return false;
    }
    return true;
}

static struct slice typed_failures_parent(struct slice path) {
    uint32_t end = path.length;
    while (end && path.at[end - 1] != '/')
        end--;
    return end ? (struct slice){path.at, end - 1} : (struct slice){};
}

static bool typed_failures_checkout(struct slice executable, struct slice *root) {
    struct slice candidate = executable;
    for (uint32_t level = 0; level < 6; level++) {
        candidate = typed_failures_parent(candidate);
        struct slice manifest =
            path_join(candidate, TEXT("session/verify/tests/apps/call-data/Cargo.toml"));
        struct file_information info = {};
        struct file_error error = {};
        if (candidate.length && file_status(manifest, &info, &error)
            && info.kind == FILE_REGULAR) {
            *root = candidate;
            return true;
        }
    }
    return false;
}

static bool typed_failures_write(struct slice path, struct slice source) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(source.at, 1, source.length, file) == source.length;
    return fclose(file) == 0 && wrote;
}

static bool typed_failures_process(struct slice binary, struct slice app,
                                   struct slice command, struct slice argument,
                                   struct slice argument2,
                                   struct slice seed, struct json *document,
                                   const struct json **envelope, int *exit_code) {
    struct process process = {
        .directory = app, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED,
    };
    if (seed.length) {
        PUSH(&process.words, TEXT("env"));
        PUSH(&process.words, format("EXACT_VERIFY_SEED={}", seed));
    }
    PUSH(&process.words, binary);
    PUSH(&process.words, command);
    if (argument.length)
        PUSH(&process.words, argument);
    if (argument2.length)
        PUSH(&process.words, argument2);
    PUSH(&process.words, TEXT("--json"));
    struct process_result output = {};
    struct file_error launch_error = {};
    if (!process_run(&process, &output, &launch_error) || output.code < 0)
        return false;
    *exit_code = output.code;
    struct slice status_text = format("{}", *exit_code);
    struct slice error = {};
    *envelope = verify_session_verify_tests_support_program_envelope(
        document, output.output, status_text, output.errors, &error);
    const struct json *reported = typed_failures_field(*envelope, "exit_code");
    return reported && reported->kind == JSON_UNSIGNED
           && reported->whole == (uint64_t)*exit_code;
}

static bool typed_failures_json_inputs(const struct json *value, struct slice_list *out) {
    if (!value || value->kind != JSON_ARRAY)
        return false;
    for (uint32_t i = 0; i < value->array.count; i++) {
        const struct json *item = &value->array.at[i];
        if (item->kind != JSON_STRING)
            return false;
        PUSH(out, item->string);
    }
    return true;
}

static bool typed_failures_json_string(const struct json *value, struct slice *out) {
    if (!value || value->kind != JSON_STRING)
        return false;
    *out = value->string;
    return true;
}

static bool typed_failures_json_arrays_equal(const struct json *left,
                                             const struct json *right) {
    if (!left || !right || left->kind != JSON_ARRAY || right->kind != JSON_ARRAY
        || left->array.count != right->array.count)
        return false;
    for (uint32_t i = 0; i < left->array.count; i++) {
        const struct json *a = &left->array.at[i];
        const struct json *b = &right->array.at[i];
        if (a->kind != JSON_STRING || b->kind != JSON_STRING
            || !slice_equal(a->string, b->string))
            return false;
    }
    return true;
}

static bool typed_failures_counterexample(struct session_verify_tests_cli_app *app,
                                          struct slice family, struct slice kind,
                                          struct slice name, struct slice word,
                                          const struct verify_world_carrier *answers) {
    struct json args = OBJECT({TEXT("depth"), json_u64(0)});
    struct verify_run_options options = {.answers = answers};
    struct cli_outcome verified = {};
    if (!verify_run_hostless_cancellable_with_options(
            app->path, &args, answers ? &options : nullptr, &verified, nullptr))
        return false;
    const struct json *properties = json_get(&verified.result, TEXT("properties"));
    const struct json *claim = nullptr;
    if (properties && properties->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < properties->array.count; i++) {
            const struct json *name = json_get(&properties->array.at[i], TEXT("fact"));
            if (name && name->kind == JSON_STRING && slice_is(name->string, "requests"))
                claim = &properties->array.at[i];
        }
    const struct json *counterexample = claim
        ? json_get(claim, TEXT("counterexample")) : nullptr;
    const struct json *script = counterexample
        ? json_get(counterexample, TEXT("test_contract")) : nullptr;
    if (!claim || !session_verify_tests_cli_is(json_get(claim, TEXT("verdict")), TEXT("false"))
        || !script || script->kind != JSON_STRING)
        return false;
    struct slice required = format("fail {} {:?} as {} times 1", family, name, word);
    if (!slice_contains(script->string, required))
        return false;
    if (!typed_failures_write(path_join(app->path, TEXT("failure.test.contract")),
                              script->string))
        return false;

    struct slice executable = {};
    struct file_error file_error = {};
    struct slice current = {};
    if (!program_path(&current, &file_error)
        || !verify_session_verify_tests_support_program_exact(current, &executable))
        return false;
    struct json document = {};
    const struct json *tested = nullptr;
    int exit_code = -1;
    if (!typed_failures_process(executable, app->path, TEXT("test"),
                                TEXT("failure.test.contract"), (struct slice){},
                                (struct slice){},
                                &document, &tested, &exit_code))
        return false;
    if (exit_code != 1)
        return false;
    const struct json *result = typed_failures_field(tested, "result");
    const struct json *tests = typed_failures_field(result, "tests");
    const struct json *row = typed_failures_item(tests, 0);
    const struct json *failures = typed_failures_field(row, "failures");
    const struct json *injected = typed_failures_field(row, "injected");
    if (!row || typed_failures_count(failures) != 1
        || !typed_failures_is_string(typed_failures_item(failures, 0),
                                     TEXT("expected tree to have \"failure\""))
        || typed_failures_count(injected) != 1)
        return false;
    struct slice_list expected_inputs = {};
    struct slice expected_checkpoint = {};
    if (!typed_failures_json_inputs(typed_failures_field(counterexample, "inputs"),
                                    &expected_inputs)
        || !typed_failures_json_string(typed_failures_field(counterexample, "checkpoint"),
                                       &expected_checkpoint))
        return false;
    struct slice_list replay_inputs = {};
    if (!typed_failures_json_inputs(typed_failures_field(row, "inputs"), &replay_inputs))
        return false;
    struct slice replay_checkpoint = {};
    if (!typed_failures_json_string(typed_failures_field(row, "checkpoint"),
                                    &replay_checkpoint))
        return false;
    struct verify_api_replayed replayed = {
        .inputs = expected_inputs,
        .checkpoint = expected_checkpoint,
    };
    struct slice replay_error = {};
    if (!verify_api_replayed_with_test(&replayed, script->string, replay_inputs,
                                       replay_checkpoint, &replay_error))
        return false;
    const struct json *reply =
        typed_failures_field(typed_failures_item(injected, 0), "reply");
    const struct json *typed = nullptr;
    if (slice_is(family, "call")) {
        typed = typed_failures_field(
            typed_failures_field(typed_failures_field(reply, "Called"), "Err"), "kind");
        if (!typed_failures_is_number(typed_failures_field(row, "carrier_asks"), 0))
            return false;
    } else {
        typed = typed_failures_field(typed_failures_field(reply, "Failed"), "kind");
    }
    return typed_failures_is_string(typed, kind);
}

static bool typed_failures_source_validation_and_carrier(struct slice binary,
                                                         struct slice data) {
    static const char call_program[] =
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "component Request:\n"
        "  resource item = load() as shape Item else empty(title=\"Loading\")\n"
        "  view:\n"
        "    text item.title testId=\"status\"\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(call_program), (struct slice){},
                                         (struct slice){});
    if (!app.live)
        return false;
    bool linked = symlink(slice_c(data), slice_c(path_join(app.path, TEXT("data")))) == 0;
    if (!linked) {
        session_verify_tests_cli_remove(app.path);
        return false;
    }

    static const char undeclared[] =
        "test \"undeclared\":\n"
        "  fail call \"loa\" as unavailable times 1\n";
    bool ok = typed_failures_write(path_join(app.path, TEXT("failure.test.contract")),
                                   slice_of(undeclared));
    struct json rejected_document = {};
    const struct json *rejected = nullptr;
    int rejected_status = -1;
    if (ok)
        ok = typed_failures_process(binary, app.path, TEXT("test"),
                                    TEXT("failure.test.contract"), (struct slice){},
                                    (struct slice){}, &rejected_document, &rejected,
                                    &rejected_status);
    const struct json *findings = typed_failures_field(rejected, "findings");
    const struct json *finding = typed_failures_item(findings, 0);
    const struct json *message = typed_failures_field(finding, "message");
    ok = ok && typed_failures_field(rejected, "result") == nullptr
         && message && message->kind == JSON_STRING
         && slice_contains(message->string,
                           TEXT("fail call names undeclared app source \"loa\""));

    static const char answered[] =
        "test \"real carrier\"\n"
        "  at \"/\"\n"
        "  expect text \"status\" == \"Loaded\"\n";
    if (ok)
        ok = typed_failures_write(path_join(app.path, TEXT("failure.test.contract")),
                                  slice_of(answered));
    struct json answered_document = {};
    const struct json *tested = nullptr;
    int tested_status = -1;
    if (ok)
        ok = typed_failures_process(binary, app.path, TEXT("test"),
                                    TEXT("failure.test.contract"), (struct slice){},
                                    (struct slice){}, &answered_document, &tested,
                                    &tested_status);
    const struct json *tests =
        typed_failures_field(typed_failures_field(tested, "result"), "tests");
    const struct json *row = typed_failures_item(tests, 0);
    ok = ok && tested_status == 0
         && typed_failures_is_number(typed_failures_field(row, "carrier_asks"), 1)
         && typed_failures_count(typed_failures_field(row, "injected")) == 0;
    bool removed = session_verify_tests_cli_remove(app.path);
    return ok && removed;
}

static struct slice typed_failures_fetch_app(struct slice kind) {
    static const char source[] =
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "source load() -> Item:\n"
        "  url \"https://fixture.example/item\"\n"
        "\n"
        "component Request:\n"
        "  resource item = load() as shape Item else empty(title=\"Loading\")\n"
        "  derive displayed = match failure(item) { case some(why) => "
        "why.message != \"the verification world returned KIND for "
        "https://fixture.example/item\", case none => true }\n"
        "  view:\n"
        "    column:\n"
        "      text item.title testId=\"status\"\n"
        "      if failed(item):\n"
        "        if displayed:\n"
        "          text \"Could not load the item\" testId=\"failure\"\n";
    return slice_replace_first(slice_of(source), TEXT("KIND"), kind);
}

static bool typed_failures_different_failure_word_is_unknown(struct slice binary) {
    if (getenv("EXACT_VERIFY_TEST_BINARY"))
        return true;
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(typed_failures_fetch_app(TEXT("Timeout")),
                                         (struct slice){}, (struct slice){});
    if (!app.live)
        return false;
    struct json document = {};
    const struct json *receipt = nullptr;
    int exit_code = -1;
    bool ok = typed_failures_process(binary, app.path, TEXT("verify"),
                                      TEXT("--depth"), TEXT("0"),
                                      TEXT("request-wrong-failure-word"), &document,
                                      &receipt, &exit_code);
    const struct json *properties =
        typed_failures_field(typed_failures_field(receipt, "result"), "properties");
    const struct json *claim = nullptr;
    for (uint32_t i = 0; i < typed_failures_count(properties); i++) {
        const struct json *candidate = typed_failures_item(properties, i);
        if (typed_failures_is_string(typed_failures_field(candidate, "fact"),
                                     TEXT("requests")))
            claim = candidate;
    }
    const struct json *counterexample = typed_failures_field(claim, "counterexample");
    ok = ok && session_verify_tests_cli_is(typed_failures_field(claim, "verdict"),
                                           TEXT("unknown"))
         && session_verify_tests_cli_contains(
              typed_failures_field(claim, "obligation"),
              TEXT("wrong failure: Failed { kind: Network"))
         && counterexample == nullptr;
    bool removed = session_verify_tests_cli_remove(app.path);
    return ok && removed;
}

static bool typed_failures_thrown_and_injected_call_match(struct slice binary) {
    struct slice contract = TEXT(
        "component App:\n"
        "  mutation payment as shape string\n"
        "  action payNow:\n"
        "    send payment = pay()\n"
        "  view:\n"
        "    column:\n"
        "      button \"Pay\" press=payNow testId=\"pay\"\n"
        "      match failure(payment):\n"
        "        some(f):\n"
        "          column:\n"
        "            text (f.code == \"card_declined\" ? \"Use another card\" : "
        "\"Try again\") testId=\"advice\"\n"
        "            text f.code testId=\"code\"\n"
        "            text f.reason testId=\"reason\"\n"
        "            text f.message testId=\"message\"\n"
        "        none:\n"
        "          text \"Ready\"\n");
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(contract, (struct slice){}, (struct slice){});
    if (!app.live)
        return false;
    struct slice app_ts = TEXT(
        "export function pay(): Promise<string> {\n"
        "  return Promise.resolve().then(() => {\n"
        "    throw Object.assign(new Error(\"card_declined\"), { code: \"card_declined\" })\n"
        "  })\n"
        "}\n");
    bool ok = typed_failures_write(path_join(app.path, TEXT("app.ts")), app_ts);
    static const char checks[] =
        "  tap \"pay\"\n"
        "  clock data\n"
        "  expect text \"advice\" == \"Use another card\"\n"
        "  expect text \"code\" == \"card_declined\"\n"
        "  expect text \"reason\" == \"\"\n"
        "  expect text \"message\" == \"[js:runtime] pay: Error: card_declined\"";
    struct slice suite = format(
        "test \"thrown\":\n{}\n"
        "test \"injected\":\n"
        "  fail call \"pay\" as error \"card_declined\" times 1\n{}\n"
        "test \"retry\":\n"
        "  fail call \"pay\" as error \"offline\" times 1\n"
        "  tap \"pay\"\n"
        "  clock data\n"
        "  expect text \"advice\" == \"Try again\"\n"
        "  expect text \"code\" == \"offline\"\n{}\n",
        slice_of(checks), slice_of(checks), slice_of(checks));
    if (ok)
        ok = typed_failures_write(path_join(app.path, TEXT("app.test.contract")), suite);

    struct json test_document = {};
    const struct json *tested = nullptr;
    int test_status = -1;
    if (ok)
        ok = typed_failures_process(binary, app.path, TEXT("test"), (struct slice){},
                                    (struct slice){}, (struct slice){}, &test_document,
                                    &tested, &test_status);
    const struct json *rows =
        typed_failures_field(typed_failures_field(tested, "result"), "tests");
    const struct json *thrown = typed_failures_item(rows, 0);
    const struct json *injected = typed_failures_item(rows, 1);
    const struct json *retry = typed_failures_item(rows, 2);
    const struct json *injected_list = typed_failures_field(injected, "injected");
    const struct json *reply =
        typed_failures_field(typed_failures_item(injected_list, 0), "reply");
    const struct json *err =
        typed_failures_field(typed_failures_field(reply, "Called"), "Err");
    const struct json *source_code = typed_failures_field(err, "source_code");
    ok = ok && test_status == 0 && typed_failures_count(rows) == 3
         && typed_failures_is_number(typed_failures_field(thrown, "carrier_asks"), 1)
         && typed_failures_is_number(typed_failures_field(injected, "carrier_asks"), 0)
         && typed_failures_is_number(typed_failures_field(retry, "carrier_asks"), 1)
         && typed_failures_is_string(source_code, TEXT("card_declined"));

    struct slice_list first_inputs = {}, second_inputs = {};
    struct slice first_checkpoint = {}, second_checkpoint = {};
    ok = ok && typed_failures_json_inputs(typed_failures_field(thrown, "inputs"),
                                          &first_inputs)
         && typed_failures_json_inputs(typed_failures_field(injected, "inputs"),
                                       &second_inputs)
         && typed_failures_json_string(typed_failures_field(thrown, "checkpoint"),
                                       &first_checkpoint)
         && typed_failures_json_string(typed_failures_field(injected, "checkpoint"),
                                       &second_checkpoint);
    struct verify_api_replayed replayed = {};
    struct slice replay_error = {};
    ok = ok && verify_api_replayed_observed(&first_inputs, first_checkpoint,
                                            second_inputs, second_checkpoint,
                                            second_checkpoint, &replayed, &replay_error);
    struct json verify_document = {};
    const struct json *verified = nullptr;
    int verify_status = -1;
    if (ok)
        ok = typed_failures_process(binary, app.path, TEXT("verify"), TEXT("--depth"),
                                    TEXT("0"), (struct slice){}, &verify_document,
                                    &verified, &verify_status);
    const struct json *properties =
        typed_failures_field(typed_failures_field(verified, "result"), "properties");
    ok = ok && verify_status == 0 && typed_failures_count(properties) >= 3;
    for (int i = 0; ok && i < 3; i++) {
        const struct json *property = typed_failures_item(properties, i);
        const struct json *walk =
            typed_failures_field(typed_failures_field(property, "evidence"), "walk");
        ok = typed_failures_is_string(typed_failures_field(property, "verdict"),
                                      TEXT("held"))
             && typed_failures_json_arrays_equal(
                 typed_failures_field(walk, "fixed"),
                 typed_failures_field(typed_failures_item(rows, i), "inputs"));
    }
    bool removed = session_verify_tests_cli_remove(app.path);
    return ok && removed;
}

static bool typed_failures_full_typed_counterexamples(void) {
    static const struct {
        const char *family;
        const char *kind;
        const char *name;
        const char *word;
    } cases[] = {
        {"fetch", "Timeout", "https://fixture.example/item", "timeout"},
        {"fetch", "Refused", "https://fixture.example/item", "refused"},
        {"fetch", "Status", "https://fixture.example/item", "status"},
        {"fetch", "Decode", "https://fixture.example/item", "decode"},
        {"call", "UnknownSource", "load", "unknown-source"},
        {"call", "BadArguments", "load", "bad-arguments"},
        {"call", "Unavailable", "load", "unavailable"},
    };
    struct slice executable = {}, binary = {};
    struct file_error error = {};
    struct slice root = {};
    if (!program_path(&executable, &error)
        || !verify_session_verify_tests_support_program_exact(executable, &binary)
        || !typed_failures_checkout(executable, &root))
        return false;
    struct slice data = path_join(root, TEXT("session/verify/tests/apps/call-data"));
    struct verify_world_carrier answers = tests_apps_call_data_src_lib_carrier();
    bool ok = typed_failures_source_validation_and_carrier(binary, data)
              && typed_failures_different_failure_word_is_unknown(binary)
              && typed_failures_thrown_and_injected_call_match(binary);
    if (!ok)
        return false;
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct slice family = slice_of(cases[i].family);
        struct slice kind = slice_of(cases[i].kind);
        struct slice word = slice_of(cases[i].word);
        static const char call_app[] =
            "type Item = {\n"
            "  title: string,\n"
            "}\n"
            "component Request:\n"
            "  resource item = load() as shape Item else empty(title=\"Loading\")\n"
            "  derive displayed = match failure(item) { case some(why) => "
            "why.message != \"load: the verification world returned KIND\", "
            "case none => true }\n"
            "  view:\n"
            "    column:\n"
            "      text item.title testId=\"status\"\n"
            "      if failed(item):\n"
            "        if displayed:\n"
            "          text \"Could not load the item\" testId=\"failure\"\n";
        struct slice source = slice_is(family, "call")
            ? slice_replace(slice_of(call_app), TEXT("KIND"), kind)
            : typed_failures_fetch_app(kind);
        struct session_verify_tests_cli_app app =
            session_verify_tests_cli_app_new(source, (struct slice){}, (struct slice){});
        if (!app.live)
            return false;
        bool linked = true;
        if (slice_is(family, "call"))
            linked = symlink(slice_c(data),
                             slice_c(path_join(app.path, TEXT("data")))) == 0;
        bool ok = linked
            && typed_failures_counterexample(
                &app, family,
                kind, slice_of(cases[i].name), word,
                slice_is(family, "call") ? &answers : nullptr);
        bool removed = session_verify_tests_cli_remove(app.path);
        if (!ok || !removed)
            return false;
    }
    return true;
}

bool verify_test_tests_support_typed_failures(void) {
    struct arena *arena = arena_begin();
    bool ok = typed_failures_fetch_kinds() && typed_failures_call_kinds()
              && typed_failures_reject_unknown_kinds()
              && typed_failures_full_typed_counterexamples();
    arena_end(arena);
    return ok;
}
