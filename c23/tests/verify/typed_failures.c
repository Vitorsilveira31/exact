// session/verify/tests/support/typed_failures.rs
#include "typed_failures.h"

#include "session_verify_tests_cli_support.h"
#include "session_verify_tests_support_program.h"
#include "tests_apps_call_data_src_lib.h"

#include "../../compiler/selection/verify/api/lib.h"
#include "../../compiler/selection/verify/served.h"
#include "../../compiler/syntax/syntax.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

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
                                   struct slice seed, Document *document,
                                   const Json **envelope, int *exit_code) {
    int output[2] = {-1, -1};
    if (pipe(output) != 0)
        return false;
    pid_t child = fork();
    if (child < 0) {
        close(output[0]);
        close(output[1]);
        return false;
    }
    if (child == 0) {
        close(output[0]);
        int nullfd = open("/dev/null", O_WRONLY);
        if (nullfd >= 0) {
            (void)dup2(nullfd, STDERR_FILENO);
            if (nullfd != STDERR_FILENO)
                close(nullfd);
        }
        (void)dup2(output[1], STDOUT_FILENO);
        close(output[1]);
        if (chdir(slice_c(app)) != 0)
            _exit(126);
        if (seed.length)
            (void)setenv("EXACT_VERIFY_SEED", slice_c(seed), 1);
        char *exe = slice_c(binary);
        char *verb = slice_c(command);
        char *arg = slice_c(argument);
        char *arg2 = slice_c(argument2);
        char *const with_two_args[] = {
            exe, verb, arg, arg2, (char *)"--json", nullptr};
        char *const with_arg[] = {exe, verb, arg, (char *)"--json", nullptr};
        char *const without_arg[] = {exe, verb, (char *)"--json", nullptr};
        execv(exe, argument2.length ? with_two_args
                                    : argument.length ? with_arg : without_arg);
        _exit(127);
    }

    close(output[1]);
    char bytes[JSON_BYTES];
    size_t count = 0;
    bool fits = true;
    for (;;) {
        char chunk[2048];
        ssize_t got = read(output[0], chunk, sizeof chunk);
        if (got == 0)
            break;
        if (got < 0) {
            fits = false;
            break;
        }
        size_t available = sizeof bytes - 1 - count;
        size_t copy = (size_t)got < available ? (size_t)got : available;
        if (copy)
            memcpy(bytes + count, chunk, copy);
        count += copy;
        if (copy != (size_t)got)
            fits = false;
    }
    close(output[0]);
    int status = 0;
    if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || !fits)
        return false;
    bytes[count] = '\0';
    *exit_code = WEXITSTATUS(status);
    struct slice stdout_text = {(const char *)bytes, (uint32_t)count};
    struct slice status_text = format("{}", *exit_code);
    struct slice error = {};
    *envelope = verify_session_verify_tests_support_program_envelope(
        document, stdout_text, status_text, (struct slice){}, &error);
    const Json *reported = json_member(*envelope, "exit_code");
    return reported && reported->kind == J_NUMBER
           && reported->number == *exit_code;
}

static bool typed_failures_json_inputs(const Json *value, struct slice_list *out) {
    if (!value || value->kind != J_ARRAY)
        return false;
    for (const Json *item = value->first; item; item = item->next) {
        if (item->kind != J_STRING)
            return false;
        PUSH(out, slice_of(item->text));
    }
    return true;
}

static bool typed_failures_json_string(const Json *value, struct slice *out) {
    if (!value || value->kind != J_STRING)
        return false;
    *out = slice_of(value->text);
    return true;
}

static bool typed_failures_json_arrays_equal(const Json *left, const Json *right) {
    if (!left || !right || left->kind != J_ARRAY || right->kind != J_ARRAY
        || left->count != right->count)
        return false;
    const Json *a = left->first;
    const Json *b = right->first;
    while (a && b) {
        if (a->kind != J_STRING || b->kind != J_STRING
            || !equal(a->text, b->text))
            return false;
        a = a->next;
        b = b->next;
    }
    return !a && !b;
}

static bool typed_failures_counterexample(struct slice binary,
                                          struct session_verify_tests_cli_app *app,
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
    Document document = {};
    const Json *tested = nullptr;
    int exit_code = -1;
    if (!typed_failures_process(executable, app->path, TEXT("test"),
                                TEXT("failure.test.contract"), (struct slice){},
                                (struct slice){},
                                &document, &tested, &exit_code))
        return false;
    if (exit_code != 1)
        return false;
    const Json *result = json_member(tested, "result");
    const Json *tests = json_member(result, "tests");
    const Json *row = json_item(tests, 0);
    const Json *failures = json_member(row, "failures");
    const Json *injected = json_member(row, "injected");
    if (!row || json_count(failures) != 1
        || !equal(json_text(json_item(failures, 0)), "expected tree to have \"failure\"")
        || json_count(injected) != 1)
        return false;
    struct slice_list expected_inputs = {};
    struct slice expected_checkpoint = {};
    if (!typed_failures_json_inputs(json_member(counterexample, "inputs"),
                                    &expected_inputs)
        || !typed_failures_json_string(json_member(counterexample, "checkpoint"),
                                       &expected_checkpoint))
        return false;
    struct slice_list replay_inputs = {};
    if (!typed_failures_json_inputs(json_member(row, "inputs"), &replay_inputs))
        return false;
    struct slice replay_checkpoint = {};
    if (!typed_failures_json_string(json_member(row, "checkpoint"), &replay_checkpoint))
        return false;
    struct verify_api_replayed replayed = {
        .inputs = expected_inputs,
        .checkpoint = expected_checkpoint,
    };
    struct slice replay_error = {};
    if (!verify_api_replayed_with_test(&replayed, script->string, replay_inputs,
                                       replay_checkpoint, &replay_error))
        return false;
    const Json *reply = json_member(json_item(injected, 0), "reply");
    const Json *typed = nullptr;
    if (slice_is(family, "call")) {
        typed = json_member(json_member(json_member(reply, "Called"), "Err"), "kind");
        if (json_num(json_member(row, "carrier_asks")) != 0)
            return false;
    } else {
        typed = json_member(json_member(reply, "Failed"), "kind");
    }
    return typed && equal(json_text(typed), slice_c(kind));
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
    Document rejected_document = {};
    const Json *rejected = nullptr;
    int rejected_status = -1;
    if (ok)
        ok = typed_failures_process(binary, app.path, TEXT("test"),
                                    TEXT("failure.test.contract"), (struct slice){},
                                    (struct slice){}, &rejected_document, &rejected,
                                    &rejected_status);
    const Json *findings = json_member(rejected, "findings");
    const Json *finding = json_item(findings, 0);
    const Json *message = json_member(finding, "message");
    ok = ok && json_member(rejected, "result") == nullptr
         && slice_contains(slice_of(json_text(message)),
                           TEXT("fail call names undeclared app source \"loa\""));

    static const char answered[] =
        "test \"real carrier\"\n"
        "  at \"/\"\n"
        "  expect text \"status\" == \"Loaded\"\n";
    if (ok)
        ok = typed_failures_write(path_join(app.path, TEXT("failure.test.contract")),
                                  slice_of(answered));
    Document answered_document = {};
    const Json *tested = nullptr;
    int tested_status = -1;
    if (ok)
        ok = typed_failures_process(binary, app.path, TEXT("test"),
                                    TEXT("failure.test.contract"), (struct slice){},
                                    (struct slice){}, &answered_document, &tested,
                                    &tested_status);
    const Json *tests = json_member(json_member(tested, "result"), "tests");
    const Json *row = json_item(tests, 0);
    ok = ok && tested_status == 0 && json_num(json_member(row, "carrier_asks")) == 1
         && json_count(json_member(row, "injected")) == 0;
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
    Document document = {};
    const Json *receipt = nullptr;
    int exit_code = -1;
    bool ok = typed_failures_process(binary, app.path, TEXT("verify"),
                                      TEXT("--depth"), TEXT("0"),
                                      TEXT("request-wrong-failure-word"), &document,
                                      &receipt, &exit_code);
    const Json *properties = json_member(json_member(receipt, "result"), "properties");
    const Json *claim = nullptr;
    for (int i = 0; i < json_count(properties); i++) {
        const Json *candidate = json_item(properties, i);
        if (equal(json_text(json_member(candidate, "fact")), "requests"))
            claim = candidate;
    }
    const Json *counterexample = json_member(claim, "counterexample");
    ok = ok && session_verify_tests_cli_is(json_member(claim, "verdict"), TEXT("unknown"))
         && session_verify_tests_cli_contains(
             json_member(claim, "obligation"),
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

    Document test_document = {};
    const Json *tested = nullptr;
    int test_status = -1;
    if (ok)
        ok = typed_failures_process(binary, app.path, TEXT("test"), (struct slice){},
                                    (struct slice){}, (struct slice){}, &test_document,
                                    &tested, &test_status);
    const Json *rows = json_member(json_member(tested, "result"), "tests");
    const Json *thrown = json_item(rows, 0);
    const Json *injected = json_item(rows, 1);
    const Json *retry = json_item(rows, 2);
    const Json *injected_list = json_member(injected, "injected");
    const Json *reply = json_member(json_item(injected_list, 0), "reply");
    const Json *err = json_member(json_member(reply, "Called"), "Err");
    const Json *source_code = json_member(err, "source_code");
    ok = ok && test_status == 0 && json_count(rows) == 3
         && json_num(json_member(thrown, "carrier_asks")) == 1
         && json_num(json_member(injected, "carrier_asks")) == 0
         && json_num(json_member(retry, "carrier_asks")) == 1
         && equal(json_text(source_code), "card_declined");

    struct slice_list first_inputs = {}, second_inputs = {};
    struct slice first_checkpoint = {}, second_checkpoint = {};
    ok = ok && typed_failures_json_inputs(json_member(thrown, "inputs"), &first_inputs)
         && typed_failures_json_inputs(json_member(injected, "inputs"), &second_inputs)
         && typed_failures_json_string(json_member(thrown, "checkpoint"), &first_checkpoint)
         && typed_failures_json_string(json_member(injected, "checkpoint"), &second_checkpoint);
    struct verify_api_replayed replayed = {};
    struct slice replay_error = {};
    ok = ok && verify_api_replayed_observed(&first_inputs, first_checkpoint,
                                            second_inputs, second_checkpoint,
                                            second_checkpoint, &replayed, &replay_error);
    Document verify_document = {};
    const Json *verified = nullptr;
    int verify_status = -1;
    if (ok)
        ok = typed_failures_process(binary, app.path, TEXT("verify"), TEXT("--depth"),
                                    TEXT("0"), (struct slice){}, &verify_document,
                                    &verified, &verify_status);
    const Json *properties = json_member(json_member(verified, "result"), "properties");
    ok = ok && verify_status == 0 && json_count(properties) >= 3;
    for (int i = 0; ok && i < 3; i++) {
        const Json *property = json_item(properties, i);
        const Json *walk = json_member(json_member(property, "evidence"), "walk");
        ok = equal(json_text(json_member(property, "verdict")), "held")
             && typed_failures_json_arrays_equal(json_member(walk, "fixed"),
                                                 json_member(json_item(rows, i), "inputs"));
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
                binary, &app, family,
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
