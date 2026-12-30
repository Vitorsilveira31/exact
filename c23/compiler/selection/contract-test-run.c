// session/src/test_driver.rs. No device or delivery thread participates in a test.
#include "contract-test-streams.h"
#include "contract-test-record.h"
#include "contract-test-collection.h"
#include "contract-test-calls.h"
#include "assets.h"
#include "../core-engine/development-state.h"
#include "../core-plan/admit.h"
#include "../core-engine/data/events.h"
#include "../core-link/core-link.h"

static bool pump(struct contract_test *t, struct slice *error) {
    // Limit recursive requests, including those made by an event callback.
    for (uint32_t turns = 0; turns < 65536; turns++) {
        struct api_work_data_capability_list work = core_engine_core_engine_take_work(t->engine);
        bool changed = false;
        TRY(contract_test_collection_pump(t, &changed, error));
        TRY(contract_test_fetch_pump(t, work, &changed, error));
        TRY(contract_test_call_pump(t, &changed, error));
        TRY(contract_test_stream_turn(t, &changed, error));
        if (!changed)
            return true;
    }
    *error = TEXT("The test's requests did not settle");
    return false;
}

static bool post(struct contract_test *t, struct api_event event, struct slice *error) {
    enum verdict verdict = core_engine_core_engine_post(t->engine, event);
    if (verdict == VERDICT_QUEUED)
        verdict = core_engine_core_engine_run(t->engine);
    if (verdict == VERDICT_ACCEPTED)
        return true;
    *error = format("The engine refused this input (verdict {})", (unsigned)verdict);
    return false;
}

static bool clock_step(struct contract_test *t, struct slice arg, struct slice *error) {
    if (slice_is(arg, "data")) {
        t->before_data = false;
        return pump(t, error);
    }
    struct slice milliseconds;
    double by;
    if (!slice_strip_prefix(arg, TEXT("+"), &milliseconds) || slice_starts(milliseconds, TEXT("+"))
        || slice_starts(milliseconds, TEXT("-")) || !slice_f64(milliseconds, &by) || !isfinite(t->now + by)) {
        *error = format("Unsupported test clock step {:?}", arg);
        return false;
    }
    double end = t->now + by;
    t->before_data = false;
    TRY(pump(t, error));
    do {
        double at = contract_test_stream_due(t, end);
        TRY(post(t, (struct api_event){.kind = API_EVENT_CLOCK, .clock.by_ms = {true, at - t->now}},
                 error));
        t->now = at;
        TRY(pump(t, error));
    } while (t->now < end);
    return true;
}

static bool unsupported(const struct test_steps_step *step, struct slice *error) {
    *error = format("the hostless test cannot run {}",
                    TEST_STEPS_STEP_KINDS.at[step->kind]);
    return false;
}

static bool run_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    switch (step->kind) {
    case TEST_STEPS_STEP_ANSWER_CALL:
    case TEST_STEPS_STEP_FAIL_CALL:
    case TEST_STEPS_STEP_DEFER_CALL:
    case TEST_STEPS_STEP_RELEASE_CALL:
        return contract_test_call_step(t, step, error);
    case TEST_STEPS_STEP_ANSWER_EVENTS:
        return contract_test_stream_arm(t, step, error);
    case TEST_STEPS_STEP_ANSWER_FETCH:
    case TEST_STEPS_STEP_FAIL_FETCH:
    case TEST_STEPS_STEP_DEFER_FETCH:
    case TEST_STEPS_STEP_RELEASE_FETCH:
    case TEST_STEPS_STEP_PASS_FETCH:
    case TEST_STEPS_STEP_EXPECT_FETCH:
    case TEST_STEPS_STEP_EXPECT_REQUEST:
    case TEST_STEPS_STEP_EXPECT_NO_REQUESTS:
        return contract_test_fetch_step(t, step, error);
    case TEST_STEPS_STEP_RESIZE:
    case TEST_STEPS_STEP_ROTATE:
    case TEST_STEPS_STEP_FOLD:
    case TEST_STEPS_STEP_KEYBOARD_HEIGHT:
    case TEST_STEPS_STEP_PREFER:
        return contract_test_viewport_step(t, step, error);
    case TEST_STEPS_STEP_CLOCK:
        return clock_step(t, step->clock.arg, error);
    case TEST_STEPS_STEP_BACK:
    case TEST_STEPS_STEP_TAP:
    case TEST_STEPS_STEP_TAP_REFUSAL:
    case TEST_STEPS_STEP_TYPE:
    case TEST_STEPS_STEP_TYPE_REFUSAL:
    case TEST_STEPS_STEP_KEY:
    case TEST_STEPS_STEP_CLIPBOARD:
        contract_test_fetch_input(t);
        t->before_data = false;
        if (step->kind == TEST_STEPS_STEP_BACK)
            return post(t, (struct api_event){.kind = API_EVENT_BACK}, error);
        return contract_test_tree(t, step, error);
    case TEST_STEPS_STEP_EXPECT_STATE:
    case TEST_STEPS_STEP_EXPECT_SENT:
        return contract_test_state(t, step, error);
    case TEST_STEPS_STEP_REMEMBER_LAYOUT:
    case TEST_STEPS_STEP_EXPECT_LAYOUT:
        return contract_test_layout(t, step, error);
    case TEST_STEPS_STEP_EXPECT_WAKELOCK: {
        struct answered answer;
        enum verdict refusal;
        struct api_question q = {.kind = API_QUESTION_WAKELOCK};
        if (!core_engine_core_engine_sync(t->engine, q, &answer, &refusal) || answer.kind != ANSWERED_WAKELOCK) {
            *error = TEXT("the session did not answer its wake result");
            return false;
        }
        if (answer.wakelock.held == step->expect_wakelock.held)
            return true;
        *error = answer.wakelock.held ? TEXT("expected wakelock released, the session has it held")
                                      : TEXT("expected wakelock held, the session has it released");
        return false;
    }
    case TEST_STEPS_STEP_EXPECT_TREE:
    case TEST_STEPS_STEP_EXPECT_NAME:
    case TEST_STEPS_STEP_EXPECT_TEXT:
    case TEST_STEPS_STEP_EXPECT_FOCUSED:
    case TEST_STEPS_STEP_EXPECT_DISABLED:
        return contract_test_tree(t, step, error);
    default:
        return unsupported(step, error);
    }
}

static struct test_steps_step_list inherited(const struct ast_file *file, struct test_steps_step_list own) {
    struct test_steps_step_list steps = {};
    EACH (shared, file->launch) {
        bool overridden = false;
        EACH (step, own)
            overridden |= steps_same_launch(step, shared);
        if (!overridden)
            PUSH(&steps, *shared);
    }
    EACH (step, own)
        PUSH(&steps, *step);
    return steps;
}

static bool assertion(const struct test_steps_step *step) {
    switch (step->kind) {
    case TEST_STEPS_STEP_EXPECT_STATE:
    case TEST_STEPS_STEP_EXPECT_SENT:
    case TEST_STEPS_STEP_EXPECT_LAYOUT:
    case TEST_STEPS_STEP_EXPECT_WAKELOCK:
    case TEST_STEPS_STEP_EXPECT_TREE:
    case TEST_STEPS_STEP_EXPECT_TEXT:
    case TEST_STEPS_STEP_EXPECT_DISABLED:
    case TEST_STEPS_STEP_EXPECT_FOCUSED:
    case TEST_STEPS_STEP_EXPECT_NAME:
    case TEST_STEPS_STEP_EXPECT_FETCH:
    case TEST_STEPS_STEP_EXPECT_REQUEST:
    case TEST_STEPS_STEP_EXPECT_NO_REQUESTS:
        return true;
    default:
        return false;
    }
}

MAP(test_environment, struct slice, const struct test_steps_step *, slice_order);

static struct slice environment_key(const struct test_steps_step *step) {
    if (step->kind == TEST_STEPS_STEP_ANSWER_CALL && slice_is(step->answer_call.source, "exactActivities"))
        return step->answer_call.source;
    if (step->kind == TEST_STEPS_STEP_PREFER && !slice_in(step->prefer.name, "safe-area", "hinge"))
        return step->prefer.name;
    return (struct slice){};
}

struct test_boot {
    struct plan *plan;
    struct source_map *map;
    struct slice streams, url;
    struct root_settings *settings;
    struct test_steps_step_list launch;
    struct test_environment environment;
};

static bool start_test(struct contract_test *t, const struct test_boot *boot, struct contract_test_result *result,
                       struct syntax_span *span, struct slice *error) {
    struct syntax_span opening = *span;
    bool reload = t->engine != nullptr;
    if (reload) {
        if (t->collection)
            t->collection->ticket = 0;
        contract_test_record(t, result);
        contract_test_call_reload(t);
        contract_test_fetch_reload(t);
        contract_test_stream_reload(t);
        t->now = 0;
        t->before_data = false;
    }
    t->engine = NEW(struct core_engine_core_engine);
    struct api_viewport viewport = {390, 844, 17};
    struct styled_platform platform = {.measure = contract_test_measure, .measure_field = contract_test_measure,
        .measure_bare_field = contract_test_measure, .measure_single_line_field = contract_test_measure};
    struct host_inputs host = {viewport, BOX(platform), METRICS_COLUMN_NEUTRAL};
    struct core_plan_links links = {};
    struct unlaid_list unlaid = {};
    TRY(contract_test_layout_prepare(t, &links, &unlaid, error));
    if (links.style_column.some)
        host.column = links.style_column.value;
    TRY(core_engine_core_engine_product_with((struct plan_input){.plan = boot->plan}, 1, host, links,
                                              boot_admitted_new, nullptr, t->engine, error));
    struct dev_state dev = dev_state_new(nullptr, viewport);
    dev.map = boot->map;
    TRY(dev_install_state(t->engine, &dev, true, unlaid, error));
    core_engine_core_engine_declare_event_streams(t->engine, boot->streams);
    if (boot->settings)
        core_engine_core_engine_set_root_settings(t->engine, boot->settings);
    if (!reload) {
        EACH (step, boot->launch) {
            *span = test_steps_step_span(step);
            switch (step->kind) {
            case TEST_STEPS_STEP_BEFORE_DATA:
                t->before_data = true;
                break;
            case TEST_STEPS_STEP_AT:
                opening = *span;
                break;
            case TEST_STEPS_STEP_STORED:
            case TEST_STEPS_STEP_SIZE:
                break;
            case TEST_STEPS_STEP_ANSWER_CALL:
                if (!environment_key(step).length)
                    TRY(contract_test_call_step(t, step, error));
                break;
            case TEST_STEPS_STEP_PREFER:
                break;
            default:
                TRY(run_step(t, step, error));
                break;
            }
        }
    }
    TRY(contract_test_viewport_launch(t, boot->launch, error));
    EACH (entry, boot->environment) {
        *span = test_steps_step_span(entry->value);
        TRY(contract_test_preference_step(t, entry->value, error));
    }
    *span = opening;
    struct slice opened;
    struct model_refusal refusal;
    if (!core_engine_core_engine_open(t->engine, boot->url, &opened, &refusal)) {
        *error = model_refusal_text(&refusal);
        return false;
    }
    if (t->collection)
        TRY(pump(t, error));
    TRY(contract_test_collection_open(t, error));
    return pump(t, error);
}

static bool run_steps(struct contract_test *t, struct test_boot *boot, struct test_steps_step_list steps,
                      struct contract_test_result *result, struct syntax_span *span, struct slice *error) {
    TRY(start_test(t, boot, result, span, error));
    EACH (step, steps) {
        *span = test_steps_step_span(step);
        if (step->kind == TEST_STEPS_STEP_RELOAD) {
            TRY(start_test(t, boot, result, span, error));
            continue;
        }
        struct slice key = environment_key(step);
        if (key.length) {
            TRY(contract_test_preference_step(t, step, error));
            test_environment_put(&boot->environment, key, step);
        } else if (!run_step(t, step, error)) {
            if (t->unknown) {
                result->unknown = format("line {}: {}", span->line, *error);
                return true;
            }
            if (!assertion(step))
                return false;
            PUSH(&result->assertions, {*span, *error});
            *error = (struct slice){};
        }
        TRY(pump(t, error));
    }
    TRY(contract_test_stream_finish(t, error));
    return contract_test_fetch_finish(t, error);
}

bool contract_test_run(struct plan *plan, struct source_map *map, const struct compiled_collection *source,
                       struct slice streams, const struct ast_file *file,
                       const struct test_decl *test, struct contract_test_result *result,
                       struct syntax_span *span, struct slice *error) {
    *span = test->span;
    struct test_steps_step_list_test_steps_step_list_pair parts = test_steps_step_split_launch(test->steps);
    struct test_steps_step_list launch = inherited(file, parts.first);
    struct test_boot boot = {.plan = plan, .map = map, .streams = streams, .url = TEXT("/"), .launch = launch};
    bool settings = false;
    EACH (step, launch) {
        if (step->kind == TEST_STEPS_STEP_AT)
            boot.url = step->at.location;
        settings |= step->kind == TEST_STEPS_STEP_STORED;
        struct slice key = environment_key(step);
        if (key.length)
            test_environment_put(&boot.environment, key, step);
    }
    EACH (step, parts.second)
        settings |= step->kind == TEST_STEPS_STEP_RELOAD;
    if (settings && !source)
        boot.settings = contract_test_settings();
    EACH (step, launch) {
        if (step->kind == TEST_STEPS_STEP_STORED) {
            *span = test_steps_step_span(step);
            if (source) {
                *error = format("{}:{}: stored {} is unsupported for collection apps",
                                span->line, span->col, step->stored.name);
                return false;
            }
            TRY(contract_test_stored(boot.settings, plan, step, error));
        }
    }
    *span = test->span;
    struct test_collection *collection = nullptr;
    if (source)
        TRY(contract_test_collection_prepare(source, &collection, &boot.plan, error));
    struct contract_test t = {.plan = boot.plan, .map = map, .report = result->report, .result = result,
                              .active = span, .collection = collection};
    bool ok = run_steps(&t, &boot, parts.second, result, span, error);
    contract_test_call_finish(&t);
    contract_test_record(&t, result);
    return ok;
}
