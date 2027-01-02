// session/verify/src/failure_replay.rs through the Contract test driver.
#include "failure-app-call.h"
#include "../contract-test.h"

static struct slice verify_failure_app_call_word(int kind) {
    switch (kind) {
    case API_CALL_FAILURE_KIND_UNKNOWN_SOURCE:
        return TEXT("unknown-source");
    case API_CALL_FAILURE_KIND_BAD_ARGUMENTS:
        return TEXT("bad-arguments");
    case API_CALL_FAILURE_KIND_UNAVAILABLE:
        return TEXT("unavailable");
    }
    return (struct slice){};
}

static struct slice verify_failure_app_call_input_line(const struct verify_input *input,
                                                       struct slice *error) {
    switch (input->kind) {
    case VINPUT_OPEN:
        return format("at {}", json_print(json_text(input->url)));
    case VINPUT_BACK:
        return TEXT("back");
    case VINPUT_TIMER:
        if (!isfinite(input->by_ms) || input->by_ms < 0) {
            *error = TEXT("the authored failure test needs a finite nonnegative clock step");
            return (struct slice){};
        }
        return format("clock +{}", json_print(json_f64(input->by_ms)));
    case VINPUT_PRESS:
        *error = format("Contract needs a named test step for `press node {}`",
                        (uint64_t)input->node);
        return (struct slice){};
    case VINPUT_SCROLL:
        *error = format("Contract needs a named test step for `scroll node {} to its end`",
                        (uint64_t)input->node);
        return (struct slice){};
    }
    *error = TEXT("the failure fixture cannot represent this walk input");
    return (struct slice){};
}

static struct slice verify_failure_app_call_source(const struct verify_candidate *candidate,
                                                   struct slice witness, struct slice *error) {
    if (!candidate->path.count) {
        *error = TEXT("the failure candidate has no triggering input");
        return (struct slice){};
    }
    if (!slice_is(candidate->work.method, "call")) {
        *error = TEXT("the app-call candidate does not retain call work");
        return (struct slice){};
    }
    struct slice fail_word = verify_failure_app_call_word(candidate->failure_kind);
    if (!fail_word.length) {
        *error = TEXT("the candidate has an unknown app-call failure kind");
        return (struct slice){};
    }

    struct slice_list steps = {};
    EACH (input, candidate->path) {
        struct slice line = verify_failure_app_call_input_line(input, error);
        if (!line.length)
            return (struct slice){};
        PUSH(&steps, line);
    }
    struct slice trigger = *LAST(steps);
    steps.count--;

    struct builder source = {};
    put(&source, TEXT("test \"the failed app call is presented\"\n  before data\n"));
    EACH (step, steps)
        put_format(&source, "  {}\n", *step);

    if (steps.count == 1) {
        *error = TEXT("the C hostless test runner does not implement the Rust `clock settle` step");
        return (struct slice){};
    }

    put_format(&source, "  fail call {} as {} times 1\n  {}\n",
               json_print(json_text(candidate->work.url)), fail_word, trigger);
    put(&source, TEXT("  clock data\n  expect tree has "));
    put(&source, json_print(json_text(witness)));
    put_byte(&source, '\n');
    return built(&source);
}

static struct verify_failure_replay_result
verify_failure_app_call_unknown(struct slice why) {
    return (struct verify_failure_replay_result){.status = VERIFY_FAILURE_REPLAY_UNKNOWN,
                                                  .why = why};
}

static bool verify_failure_app_call_injection_matches(const struct json *injected,
                                                      const struct verify_candidate *candidate,
                                                      struct slice expected_kind) {
    uint64_t ticket = 0;
    const struct json *wire_ticket = json_get(injected, TEXT("ticket"));
    const struct json *reply = json_get(injected, TEXT("reply"));
    const struct json *called = reply ? json_get(reply, TEXT("Called")) : nullptr;
    const struct json *failure = called ? json_get(called, TEXT("Err")) : nullptr;
    const struct json *kind = failure ? json_get(failure, TEXT("kind")) : nullptr;
    const struct json *message = failure ? json_get(failure, TEXT("message")) : nullptr;
    return wire_ticket && wire_ticket->kind == JSON_UNSIGNED
           && (ticket = wire_ticket->whole) == candidate->work.ticket
           && kind && kind->kind == JSON_STRING && slice_equal(kind->string, expected_kind)
           && message && message->kind == JSON_STRING
           && slice_equal(message->string,
                          format("{}: the verification world returned {}", candidate->work.url,
                                 expected_kind));
}

static struct verify_failure_replay_result
verify_failure_app_call_fixture(struct verify_app *app,
                                const struct verify_candidate *candidate,
                                struct slice witness) {
    struct slice error = {};
    struct slice source = verify_failure_app_call_source(candidate, witness, &error);
    if (!source.length)
        return verify_failure_app_call_unknown(error);

    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse(source, &file, &syntax))
        return verify_failure_app_call_unknown(
            format("the generated app-call failure test did not parse: [{}] {}",
                   syntax.id, syntax.message));
    if (file.tests.count != 1)
        return verify_failure_app_call_unknown(
            format("the generated app-call failure test parsed {} tests", file.tests.count));
    struct test_decl *test = &file.tests.at[0];
    if (!contract_test_check_calls(app->plan, test->steps, &error))
        return verify_failure_app_call_unknown(
            format("the app-call fixture was not admitted: {}", error));
    if (app->plan->module_events.count)
        return verify_failure_app_call_unknown(
            TEXT("the private fixture adapter does not reconstruct the app's selected event streams"));

    struct contract_test_result outcome = {.report = true};
    struct syntax_span span = {};
    if (!contract_test_run(app->plan, app->map, app->collection, (struct slice){}, &file, test,
                           &outcome, &span, &error))
        return verify_failure_app_call_unknown(
            format("the authored app-call failure fixture did not run: {}", error));
    if (outcome.unknown.length)
        return verify_failure_app_call_unknown(outcome.unknown);
    if (outcome.failures.count)
        return verify_failure_app_call_unknown(
            format("the app-call fixture did not settle cleanly: {}",
                   outcome.failures.at[0].second));
    if (outcome.injected.count != 1
        || !verify_failure_app_call_injection_matches(&outcome.injected.at[0], candidate,
                                                      verify_failure_app_call_word(
                                                          candidate->failure_kind)))
        return verify_failure_app_call_unknown(
            TEXT("the fixture did not inject exactly the candidate call failure and ticket"));

    struct slice expected_assertion =
        format("expected tree to have {:?}", witness);
    if (outcome.assertions.count != 1
        || !slice_equal(outcome.assertions.at[0].second, expected_assertion))
        return verify_failure_app_call_unknown(
            TEXT("the fixture did not reproduce the absent named failure witness"));
    if (!outcome.checkpoint.length)
        return verify_failure_app_call_unknown(
            TEXT("the authored fixture did not expose its final checkpoint"));
    if (!outcome.inputs.count)
        return verify_failure_app_call_unknown(
            TEXT("the authored fixture did not record its inputs"));

    struct json_list record = {};
    struct slice_list inputs = {};
    EACH (input, outcome.inputs)
    {
        PUSH(&record, json_text(*input));
        PUSH(&inputs, *input);
    }
    return (struct verify_failure_replay_result){
        .status = VERIFY_FAILURE_REPLAYED,
        .checkpoint = outcome.checkpoint,
        .inputs = inputs,
        .screen = OBJECT({TEXT("witness"), json_text(witness)},
                         {TEXT("present"), json_bool(false)}),
        .record = json_array(record),
    };
}
