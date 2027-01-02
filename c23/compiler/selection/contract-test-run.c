// session/src/test_driver.rs. No device or delivery thread participates in a test.
#include "contract-test-streams.h"
#include "contract-test-record.h"
#include "contract-test-collection.h"
#include "contract-test-calls.h"
#include "script-module.h"
#include "assets.h"
#include "../base/file.h"
#include "../core-engine/development-state.h"
#include "../core-engine/development-views.h"
#include "../core-engine/development-viewport.h"
#include "../core-plan/admit.h"
#include "../core-engine/data/events.h"
#include "../core-link/core-link.h"
#include "../model/verdict.h"

static bool pump(struct contract_test *t, struct slice *error) {
    // Limit recursive requests, including those made by an event callback.
    for (uint32_t turns = 0; turns < 65536; turns++) {
#if EXACT_ENGINE_DEVELOPMENT
        // A fixture reply could overwrite the command before a presenter sees it.
        struct slice_option command = dev_unpresented_command(t->engine);
        if (command.some) {
            t->result->unknown = format(
                "line {} requested `{}`. Run this interaction with a native presenter.",
                t->active->line, command.value);
            return false;
        }
#endif
        struct api_work_data_capability_list work = core_engine_core_engine_take_work(t->engine);
        bool changed = false;
        if (!t->burst)
            TRY(contract_test_collection_pump(t, &changed, error));
        TRY(contract_test_fetch_pump(t, work, &changed, error));
        TRY(contract_test_call_pump(t, &changed, error));
        if (t->burst)
            return true;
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

bool contract_test_data_turn(struct contract_test *t, struct slice *error) {
    t->before_data = false;
    return pump(t, error);
}

static struct slice declared_slot(struct slice target) {
    struct slice name, suffix;
    return slice_split_once(target, TEXT("#"), &name, &suffix) ? name : target;
}

static void record_held_sends(struct contract_test *t) {
    if (!t->report || !t->held_sends.count)
        return;
    struct json counts = json_object();
    EACH (reply, t->held_sends) {
        if (!core_engine_core_engine_accepts_reply(t->engine, &reply->work.capability))
            continue;
        struct slice slot = declared_slot(reply->work.target);
        struct json *count = json_get(&counts, slot);
        if (count)
            count->whole++;
        else
            json_set(&counts, slot, json_u64(1));
    }
    if (counts.object.count)
        json_set(&t->result->held_sends, format("{}", t->active->line), counts);
}

static bool clock_settle(struct contract_test *t, struct slice *error) {
    for (uint32_t round = 0; round <= 16; round++) {
        TRY(contract_test_data_turn(t, error));
        struct deadline_option next = core_engine_core_engine_deadline(t->engine);
        double at = contract_test_stream_due(t, next.some ? next.value.at_ms : INFINITY);
        if (!isfinite(at) || at > t->now + 1.0) {
            record_held_sends(t);
            return true;
        }
        if (round == 16) {
            *error = TEXT("After 16 rounds of `clock settle`, work is still due within 1 ms. Use `clock +N` to advance explicitly.");
            return false;
        }
        TRY(contract_test_advance(t, fmax(0.0, at - t->now), error));
    }
    return true;
}

static bool clock_to(struct contract_test *t, double at, struct slice *error) {
    TRY(post(t, (struct api_event){.kind = API_EVENT_CLOCK, .clock.by_ms = {true, at - t->now}},
             error));
    t->now = at;
    return pump(t, error);
}

// Fixed slices keep the journal replayable. Stream events land at the end of a slice.
static bool contract_test_advance_real(struct contract_test *t, double by, struct slice *error) {
    const double longest_ms = 86400000.0;
    const double slice_ms = 50.0;
    if (by > longest_ms) {
        *error = format("the test's real wait of {} ms is over {} ms", by, (uint64_t)longest_ms);
        return false;
    }
    int64_t started = clock_monotonic();
    double passed = 0.0;
    do {
        double slice = fmin(slice_ms, by - passed);
        int64_t due = (int64_t)((passed + slice) * 1000000.0) - (clock_monotonic() - started);
        if (due > 0)
            pause_for(due);
        TRY(contract_test_data_turn(t, error));
        TRY(clock_to(t, t->now + slice, error));
        contract_test_observe_refusals(t);
        passed += slice;
    } while (passed < by);
    return true;
}

static bool clock_step(struct contract_test *t, struct slice arg, struct slice *error) {
    if (slice_starts(arg, TEXT("until ")))
        return contract_test_until(t, arg, error);
    if (slice_is(arg, "settle"))
        return clock_settle(t, error);
    if (slice_is(arg, "data"))
        return contract_test_data_turn(t, error);
    struct slice milliseconds;
    double by;
    bool real = slice_strip_suffix(arg, TEXT(" real"), &milliseconds);
    if (!real)
        milliseconds = arg;
    if (!slice_strip_prefix(milliseconds, TEXT("+"), &milliseconds)
        || slice_starts(milliseconds, TEXT("+")) || slice_starts(milliseconds, TEXT("-"))
        || !slice_f64(milliseconds, &by) || !isfinite(t->now + by)) {
        *error = format("Unsupported test clock step {:?}", arg);
        return false;
    }
    if (real)
        return contract_test_advance_real(t, by, error);
    return contract_test_advance(t, by, error);
}

bool contract_test_advance(struct contract_test *t, double by, struct slice *error) {
    double end = t->now + by;
    if (!isfinite(end)) {
        *error = TEXT("the test clock overflowed");
        return false;
    }
    TRY(contract_test_data_turn(t, error));
    do {
        TRY(clock_to(t, contract_test_stream_due(t, end), error));
    } while (t->now < end);
    return true;
}

static bool unsupported(const struct test_steps_step *step, struct slice *error) {
    *error = format("the hostless test cannot run {}",
                    TEST_STEPS_STEP_KINDS.at[step->kind]);
    return false;
}

static bool emit_failure(struct contract_test *t, const struct test_steps_step *step,
                         struct slice why) {
    PUSH(&t->result->assertions, {test_steps_step_span(step), why});
    return true;
}

static struct contract_test_held_emit *held_emit(struct contract_test *t, struct slice name) {
    EACH (held, t->held_emits)
        if (slice_equal(held->name, name))
            return held;
    return nullptr;
}

static bool emit_deliver(struct contract_test *t, const struct test_steps_step *step,
                         struct api_event event, bool sent, bool refused, struct slice *error) {
    enum verdict verdict = sent ? core_engine_core_engine_post(t->engine, event) : VERDICT_DROPPED;
    if (verdict == VERDICT_QUEUED)
        verdict = core_engine_core_engine_run(t->engine);
    if (verdict == VERDICT_ACCEPTED) {
        if (refused)
            return emit_failure(t, step,
                                TEXT("expected the view event to be refused or dropped, but the app took it"));
        return true;
    }
    if (verdict == VERDICT_DROPPED || verdict == VERDICT_COMMIT_REFUSED) {
        if (refused)
            return true;
        struct slice why = verdict == VERDICT_DROPPED
                               ? TEXT("the view event was dropped, because its mount is gone, disabled or inert. Add `expect refusal` if the test expects that.")
                               : TEXT("the view event was refused");
        return emit_failure(t, step, why);
    }
    *error = format("could not deliver the view event (verdict {})", (unsigned)verdict);
    return false;
}

static bool emit_step(struct contract_test *t, const struct test_steps_step *step,
                      struct slice *error) {
#if !EXACT_CORE_PRODUCT
    struct api_question question = {
        .kind = API_QUESTION_FIND,
        .find = {.test_id = step->emit.target},
    };
    struct answered answer;
    enum verdict refusal;
    if (!core_engine_core_engine_sync(t->engine, question, &answer, &refusal)
        || answer.kind != ANSWERED_NODE)
        return emit_failure(t, step, format("could not read the test witness {:?}", step->emit.target));
    if (!answer.node.some)
        return emit_failure(t, step,
                            format("the Contract test found no view {:?}", step->emit.target));

    uint32_t generation;
    if (!dev_view_mount(t->engine, answer.node.value, step->emit.event, &generation, error)) {
        struct slice why = *error;
        *error = (struct slice){};
        return emit_failure(t, step, why);
    }
    contract_test_fetch_input(t);
    t->before_data = false;
    struct api_event event = {
        .kind = API_EVENT_VIEW,
        .view = {.node = answer.node.value,
                 .generation = generation,
                 .event = step->emit.event,
                 .payload = step->emit.payload},
    };
    if (step->emit.held.some) {
        struct contract_test_held_emit *prior = held_emit(t, step->emit.held.value);
        struct contract_test_held_emit value = {
            .name = step->emit.held.value,
            .event = event,
            .active = true,
        };
        if (prior)
            *prior = value;
        else
            PUSH(&t->held_emits, value);
        if (prior)
            return emit_failure(
                t, step,
                format("`{}` already holds an event. Release it first.", step->emit.held.value));
        return true;
    }
    return emit_deliver(t, step, event, true, step->emit.refused, error);
#else
    return unsupported(step, error);
#endif
}

static bool release_emit_step(struct contract_test *t, const struct test_steps_step *step,
                              struct slice *error) {
#if !EXACT_CORE_PRODUCT
    struct slice name = step->release_emit.name;
    for (uint32_t i = 0; i < t->held_emits.count; i++) {
        struct contract_test_held_emit held = t->held_emits.at[i];
        if (!slice_equal(held.name, name))
            continue;
        REMOVE(&t->held_emits, i, 1);
        return emit_deliver(t, step, held.event, held.active, step->release_emit.refused, error);
    }
    return emit_failure(
        t, step,
        format("`{}` holds no event. Add `defer emit … as {}` before this step.", name, name));
#else
    return unsupported(step, error);
#endif
}

bool contract_test_send_reply(struct contract_test *t, struct test_send_reply answer, bool releasing,
                              struct slice *error) {
    const struct api_work_data_capability *work = &answer.work;
    if (!core_engine_core_engine_accepts_reply(t->engine, &work->capability))
        return true;
    uint64_t ticket = work->capability.info.ticket;
    if (slice_set_has(t->deferred_sends, declared_slot(work->target))) {
        EACH (held, t->held_sends)
            if (held->work.capability.info.ticket == ticket)
                return true;
        PUSH(&t->held_sends, answer);
        return true;
    }
    contract_test_retire_actor_reply(t, &answer);
    uint32_t first = t->engine->log.turns.count;
    enum verdict result = core_engine_core_engine_deliver(t->engine, &work->capability, answer.reply);
    contract_test_observe_delivery(t, work->target, result, answer.arranged);
    if (!verdict_delivered(result) && result != VERDICT_DELAYED) {
        *error = releasing ? format("Could not release the reply to request {} ({})", ticket,
                                    session_verdict_debug(result))
                           : format("the door refused the test reply: {}", session_verdict_debug(result));
        return false;
    }
    if (answer.reply.kind == API_REPLY_CALLED)
        contract_test_called(t, first, ticket, &answer.reply, answer.failure);
    else
        contract_test_response(t, first, ticket, &answer.reply, answer.failure);
    return true;
}

static bool send_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    bool defer = step->kind == TEST_STEPS_STEP_DEFER_SEND;
    struct slice slot = defer ? step->defer_send.slot : step->release_send.slot;
    bool found = false;
    EACH (mutation, t->plan->mutations)
        if (slice_equal(declared_slot(plan_str(t->plan, mutation->name)), slot)) {
            found = true;
            break;
        }
    if (!found) {
        *error = format("No component has a mutation `{}`. In `send saved = save()`, the name is `saved`.", slot);
        return false;
    }
    if (defer) {
        if (slice_set_add(&t->deferred_sends, slot))
            return true;
        *error = format("Already deferring `{}`. Use `release send {}` first.", slot, slot);
        return false;
    }
    if (!slice_set_remove(&t->deferred_sends, slot)) {
        *error = format("No deferral for `{}`. Use `defer send {}` before the send.", slot, slot);
        return false;
    }
    struct test_send_replies ready = TAKE(&t->held_sends);
    EACH (reply, ready) {
        if (slice_equal(declared_slot(reply->work.target), slot))
            TRY(contract_test_send_reply(t, *reply, true, error));
        else
            PUSH(&t->held_sends, *reply);
    }
    return true;
}

static bool burst(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    contract_test_fetch_input(t);
    t->before_data = true;
    t->burst = true;
    const struct syntax_span *outer = t->active;
    EACH (input, step->burst.steps) {
        t->active = BOX(test_steps_step_span(input));
        if (!slice_in(TEST_STEPS_STEP_KINDS.at[input->kind], "Tap", "TapRefusal", "Type",
                      "TypeRefusal", "Key", "Clipboard"))
            return unsupported(input, error);
        TRY(contract_test_tree(t, input, error));
        TRY(pump(t, error));
    }
    t->active = outer;
    t->before_data = false;
    t->burst = false;
    return true;
}

static bool run_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    switch (step->kind) {
    case TEST_STEPS_STEP_BURST:
        return burst(t, step, error);
    case TEST_STEPS_STEP_EMIT:
        return emit_step(t, step, error);
    case TEST_STEPS_STEP_RELEASE_EMIT:
        return release_emit_step(t, step, error);
    case TEST_STEPS_STEP_DEFER_SEND:
    case TEST_STEPS_STEP_RELEASE_SEND:
        return send_step(t, step, error);
    case TEST_STEPS_STEP_ANSWER_CALL:
    case TEST_STEPS_STEP_FAIL_CALL:
    case TEST_STEPS_STEP_DEFER_CALL:
    case TEST_STEPS_STEP_RELEASE_CALL:
        return contract_test_call_step(t, step, error);
    case TEST_STEPS_STEP_ANSWER_EVENTS:
        contract_test_stream_arm(t, step);
        return true;
    case TEST_STEPS_STEP_ANSWER_FETCH:
    case TEST_STEPS_STEP_FAIL_FETCH:
    case TEST_STEPS_STEP_DEFER_FETCH:
    case TEST_STEPS_STEP_RELEASE_FETCH:
    case TEST_STEPS_STEP_PASS_FETCH:
    case TEST_STEPS_STEP_EXPECT_FETCH:
    case TEST_STEPS_STEP_EXPECT_REQUEST:
    case TEST_STEPS_STEP_EXPECT_NO_REQUESTS:
        return contract_test_fetch_step(t, step, error);
    case TEST_STEPS_STEP_EXPECT_NO_FAILURES:
        contract_test_observe_refusals(t);
        EACH (failure, t->pending_failures)
            emit_failure(t, step, format("expected no failures, but {}", *failure));
        t->pending_failures.count = 0;
        t->result->unusable.count = 0;
        return true;
    case TEST_STEPS_STEP_EXPECT_REFUSAL:
        contract_test_observe_refusals(t);
        if (!slice_set_remove(&t->refused_sends, step->expect_refusal.target))
            return emit_failure(t, step, format("expected a new refused send for {:?}",
                                                step->expect_refusal.target));
        return true;
    case TEST_STEPS_STEP_RESIZE:
    case TEST_STEPS_STEP_ROTATE:
    case TEST_STEPS_STEP_FOLD:
    case TEST_STEPS_STEP_KEYBOARD_HEIGHT:
    case TEST_STEPS_STEP_PREFER:
        return contract_test_viewport_step(t, step, error);
    case TEST_STEPS_STEP_CLOCK:
        return clock_step(t, step->clock.arg, error);
    case TEST_STEPS_STEP_BACK:
    case TEST_STEPS_STEP_SCROLL:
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
    case TEST_STEPS_STEP_DRAG:
        contract_test_fetch_input(t);
        t->before_data = false;
        return contract_test_drag(t, step, error);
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
    case TEST_STEPS_STEP_EXPECT_NO_FAILURES:
    case TEST_STEPS_STEP_EXPECT_REFUSAL:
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
        t->deferred_sends = (struct slice_set){};
        t->held_sends.count = 0;
        EACH (held, t->held_emits)
            held->active = false;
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
            if ((step->kind == TEST_STEPS_STEP_DRAG || step->kind == TEST_STEPS_STEP_SCROLL)
                && !error->length && result->assertions.count)
                return true;
            if (result->unknown.length)
                return true;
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
    return ok || result->unknown.length;
}
