// session/verify/src/failure_replay.rs through the Contract test driver.
#include "failure-app-call.h"
#include "../contract-test.h"
#include "../contract-test-record.h"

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

static struct slice_option
verify_failure_app_call_observed_test_id(struct core_engine_core_engine *engine,
                                         const struct verify_input *input,
                                         uint32_t *next_turn) {
    struct api_turn_list turns = core_engine_core_engine_turns(engine, 0);
    for (uint32_t i = *next_turn; i < turns.count; i++) {
        const struct api_turn *turn = &turns.at[i];
        if (turn->cause.kind != API_CAUSE_EVENT)
            continue;
        const struct api_event *event = &turn->cause.event;
        bool matches = input->kind == VINPUT_PRESS
                           ? event->kind == API_EVENT_PRESS
                                 && event->press.node == input->node
                       : input->kind == VINPUT_SCROLL
                           ? event->kind == API_EVENT_SCROLL
                                 && event->scroll.node == input->node
                           : false;
        if (!matches)
            continue;
        *next_turn = i + 1;
        if (!engine->inspect.dev)
            return (struct slice_option){};
        const struct development_detail *detail =
            u64_development_detail_map_get(engine->inspect.dev->details, turn->index);
        return detail && detail->target.some && detail->target.value.length
                   ? detail->target
                   : (struct slice_option){};
    }
    return (struct slice_option){};
}

static struct slice verify_failure_app_call_input_line(const struct verify_input *input,
                                                       struct core_engine_core_engine *engine,
                                                       uint32_t *next_turn,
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
    case VINPUT_SCROLL: {
        struct slice_option test_id =
            verify_failure_app_call_observed_test_id(engine, input, next_turn);
        if (!test_id.some) {
            *error = format("the replay did not observe a testId for walk node {}",
                            (uint64_t)input->node);
            return (struct slice){};
        }
        return input->kind == VINPUT_PRESS
                   ? format("tap {}", json_print(json_text(test_id.value)))
                   : format("scroll {}", json_print(json_text(test_id.value)));
    }
    }
    *error = TEXT("the failure fixture cannot represent this walk input");
    return (struct slice){};
}

static struct slice verify_failure_fixture_source(const struct verify_candidate *candidate,
                                                   struct core_engine_core_engine *engine,
                                                   struct slice witness, struct slice *error) {
    if (!candidate->path.count) {
        *error = TEXT("the failure candidate has no triggering input");
        return (struct slice){};
    }
    if (candidate->call && !slice_is(candidate->work.method, "call")) {
        *error = TEXT("the app-call candidate does not retain call work");
        return (struct slice){};
    }
    if (candidate->failure_kind < 0 || candidate->failure_kind >= (candidate->call ? 3 : 5)) {
        *error = TEXT("the candidate has an unknown failure kind");
        return (struct slice){};
    }

    struct slice_list steps = {};
    uint32_t next_turn = 0;
    EACH (input, candidate->path) {
        struct slice line = verify_failure_app_call_input_line(input, engine, &next_turn, error);
        if (!line.length)
            return (struct slice){};
        PUSH(&steps, line);
    }
    struct slice trigger = *LAST(steps);
    steps.count--;

    struct builder source = {};
    put(&source, TEXT("test \"the failed request is presented\"\n  before data\n"));
    EACH (step, steps)
        put_format(&source, "  {}\n", *step);

    if (steps.count == 1)
        put(&source, TEXT("  clock settle\n"));

    put_format(&source, "  fail {} {}", candidate->call ? TEXT("call") : TEXT("fetch"),
               json_print(json_text(candidate->work.url)));
    if (candidate->call)
        put_format(&source, " as {}", verify_failure_app_call_word(candidate->failure_kind));
    else if (candidate->failure_kind != API_FAILURE_KIND_NETWORK)
        put_format(&source, " as {}", slice_ascii_lower(slice_of(verify_failure_name(candidate->failure_kind))));
    put_format(&source, " times 1\n  {}\n", trigger);
    if (candidate->call)
        put(&source, TEXT("  clock data\n"));
    put(&source, TEXT("  expect tree has "));
    put(&source, json_print(json_text(witness)));
    put_byte(&source, '\n');
    return built(&source);
}

static struct verify_failure_replay_result
verify_failure_app_call_unknown(struct slice why) {
    return (struct verify_failure_replay_result){.status = VERIFY_FAILURE_REPLAY_UNKNOWN,
                                                  .why = why};
}

static struct slice verify_failure_injection_error(const struct json *injected,
                                                   const struct verify_candidate *candidate) {
    struct api_reply expected = candidate->call
        ? verify_call_failure_reply(candidate->failure_kind, candidate->work.url)
        : verify_failure_reply(candidate->failure_kind, candidate->work.url);
    struct json reply = json_member(injected, TEXT("reply"));
    if (!json_equal(reply, session_json_reply(&expected))) {
        struct api_reply actual = {};
        struct slice error = {};
        if (!session_json_reply_read(&reply, &actual, &error))
            return error;
        struct slice kind = {};
        if (actual.kind == API_REPLY_FAILED)
            kind = slice_of(verify_failure_name(actual.failed.kind));
        else if (actual.kind == API_REPLY_CALLED && !actual.called.ok)
            kind = slice_of(verify_call_failure_name(actual.called.error.kind));
        struct slice detail = kind.length ? contract_test_failure_debug(&actual, kind) : json_print(reply);
        return format("the test delivered the wrong failure: {}", detail);
    }
    uint64_t ticket = 0;
    if (!cli_session_member_u64(injected, TEXT("ticket"), &ticket) || ticket != candidate->work.ticket)
        return TEXT("the fixture failed a different release");
    return (struct slice){};
}

static struct verify_failure_replay_result
verify_failure_fixture(struct verify_app *app,
                                const struct verify_candidate *candidate,
                                struct core_engine_core_engine *engine,
                                struct slice witness) {
    struct slice error = {};
    struct slice source = verify_failure_fixture_source(candidate, engine, witness, &error);
    if (!source.length)
        return verify_failure_app_call_unknown(error);

    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse(source, &file, &syntax))
        return verify_failure_app_call_unknown(
            format("the generated failure test did not parse: [{}] {}",
                   syntax.id, syntax.message));
    if (file.tests.count != 1)
        return verify_failure_app_call_unknown(
            format("the generated failure test parsed {} tests", file.tests.count));
    struct test_decl *test = &file.tests.at[0];
    if (!contract_test_check_calls(app->plan, test->steps, &error))
        return verify_failure_app_call_unknown(
            format("the failure fixture was not admitted: {}", error));
    if (app->plan->module_events.count)
        return verify_failure_app_call_unknown(
            TEXT("the private fixture adapter does not reconstruct the app's selected event streams"));

    struct api_work_data_capability hit = {};
    struct contract_test_result outcome = {.report = true, .withhold_http = true, .injected_work = &hit};
    struct syntax_span span = {};
    if (!contract_test_run(app->plan, app->map, app->collection, (struct slice){}, &file, test,
                           &outcome, &span, &error))
        return verify_failure_app_call_unknown(
            format("the authored failure fixture did not run: {}", error));
    if (outcome.unknown.length)
        return verify_failure_app_call_unknown(outcome.unknown);
    if (outcome.failures.count)
        return verify_failure_app_call_unknown(
            format("the failure fixture did not settle cleanly: {}",
                   outcome.failures.at[0].second));
    if (outcome.injected.count != 1)
        return verify_failure_app_call_unknown(
            format("expected one injected failure, got {}", outcome.injected.count));
    error = verify_failure_injection_error(&outcome.injected.at[0], candidate);
    if (error.length)
        return verify_failure_app_call_unknown(error);
    struct verify_work work = {.target = hit.target, .method = hit.method, .url = hit.url,
                               .headers = hit.headers, .body_bytes = hit.body, .forced = hit.forced};
    if (hit.capability.info.ticket != candidate->work.ticket || !verify_same_request(&work, &candidate->work))
        return verify_failure_app_call_unknown(TEXT("the fixture failed a different release"));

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
        .test_contract = source,
        .inputs = inputs,
        .screen = OBJECT({TEXT("witness"), json_text(witness)},
                         {TEXT("present"), json_bool(false)}),
        .record = json_array(record),
    };
}
