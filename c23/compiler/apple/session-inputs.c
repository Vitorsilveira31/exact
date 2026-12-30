// apple/inputs/entries.rs and apple/inputs/captured.rs
#include "session-product.h"
#include "../base/host.h"
#include "../api/scroll-input.h"
#include "../core-engine/scroll-input.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "canvas-session.h"
#endif
#include <math.h>

typedef struct session_state_core_engine_core_engine input_session;
typedef struct loaded_loaded_core_engine_core_engine_callback input_loader;

static struct core_engine_core_engine *input_engine(input_session *session) {
    input_loader *loaded;
    struct slice error = {};
    return session_state_core_engine_core_engine_engine(session, &loaded, &error) ? &loaded->engine : nullptr;
}

static bool input_refused(input_session *session, struct slice error) {
    return session_state_core_engine_core_engine_record(session, (struct unit_slice_result){.error = error});
}

static bool input_accepted(input_session *session) {
    return session_state_core_engine_core_engine_record(session, (struct unit_slice_result){.ok = true});
}

static enum verdict run_next([[maybe_unused]] void *context, input_loader *loaded) {
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    input_session *session = context;
    if (session->canvas.some) {
        struct core_drawing *drawing = apple_canvas_enter(session);
        enum verdict verdict = drawing_run(drawing);
        apple_canvas_leave(session);
        return verdict;
    }
#endif
    return loaded_loaded_core_engine_core_engine_callback_run(loaded);
}

// Each wake or shown event gets a separate turn. Settle only turns the engine recorded.
static bool drain(input_session *session, bool *ran, struct slice *error) {
    for (;;) {
        struct verdict_bool_pair step = {};
        TRY(session_state_core_engine_core_engine_run_recorded(session, run_next, session, &step, error));
        *ran |= step.second;
        switch (step.first) {
        case VERDICT_IDLE:
            return true;
        case VERDICT_ACCEPTED:
        case VERDICT_DROPPED:
        case VERDICT_WRONG_SESSION:
        case VERDICT_STALE_GENERATION:
        case VERDICT_OWNER_GONE:
            break;
        default:
            *error = format("turn {}; inspect the engine record", session_verdict_debug(step.first));
            return false;
        }
    }
}

static bool observe(input_session *session, struct scene_observation_u8_list_pair observation,
                    bool drain_queue) {
    if (drain_queue) {
        bool ran = false;
        struct slice error = {};
        if (!drain(session, &ran, &error))
            return input_refused(session, error);
    }
    struct api_event event = {.kind = API_EVENT_OBSERVED, .observed = {observation.first, observation.second}};
    if (!session_state_core_engine_core_engine_post(session, event))
        return false;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    if (session->canvas.some)
        return apple_canvas_run(session, nullptr);
#endif
    return session_state_core_engine_core_engine_run(session);
}

bool exact_session_scrolled(void *raw, uint64_t session, uint32_t generation,
                            const struct scene_target *target, double offset, double maximum, bool completed) {
    HOST_CALL;
#if !EXACT_APPLE_CANVAS
    if (!isfinite(offset) || !isfinite(maximum) || maximum < 0.)
        return input_refused(raw, TEXT("report a finite scroll offset and a finite, nonnegative maximum"));
#endif
    return observe(raw, api_scroll_observation(session, generation, *target, offset, maximum, completed), false);
}

bool exact_clock_shown_scrolled(void *raw, uint64_t session, uint32_t generation,
                                const struct scene_target *target, double offset, double maximum,
                                bool completed) {
    HOST_CALL;
    return observe(raw, api_scroll_observation(session, generation, *target, offset, maximum, completed), true);
}

bool exact_session_scroll_quiet(void *raw, uint32_t node, double *low, double *high) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (!engine)
        return false;
    struct f64_f64_pair_option bounds = core_engine_core_engine_scroll_quiet_interval(engine, node);
    if (!bounds.some)
        return false;
    *low = bounds.value.first;
    *high = bounds.value.second;
    return true;
}

void exact_session_scroll_interactive(void *raw, bool active) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (engine)
        core_engine_core_engine_set_scroll_interactive(engine, active);
}

void exact_session_take_renewed(void *raw, void *context, void (*emit)(void *, uint32_t)) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (engine) {
        struct u32_list renewed = core_engine_core_engine_take_renewed_views(engine);
        EACH (id, renewed)
            emit(context, *id);
    }
}

bool exact_clock_shown_scroll_quiet(void *raw, uint32_t node, double *low, double *high) {
    return exact_session_scroll_quiet(raw, node, low, high);
}

void exact_clock_shown_scroll_interactive(void *raw, bool active) {
    exact_session_scroll_interactive(raw, active);
}

void exact_clock_shown_take_renewed(void *raw, void *context, void (*emit)(void *, uint32_t)) {
    exact_session_take_renewed(raw, context, emit);
}

#if EXACT_NATIVE
bool exact_clock_shown_placed(void *raw, uint64_t session, uint32_t generation,
                              const struct scene_target *target, uint32_t sequence, uint32_t epoch,
                              uint32_t run, double applied, double offset, bool cancelled) {
    HOST_CALL;
    struct u32_x3 placement = {{sequence, epoch, run}};
    return observe(raw, api_placement_observation(session, generation, *target, placement, applied,
                                                   offset, cancelled), true);
}

void exact_clock_shown_place_lists(void *raw, double pixel) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (engine)
        core_engine_core_engine_set_list_placement(engine, true, pixel);
}

bool exact_clock_shown_list_coast(void *raw, uint32_t node, double *low, double *high) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (!engine)
        return false;
    struct f64_f64_pair_option bounds = core_engine_core_engine_scroll_coast_interval(engine, node);
    if (!bounds.some)
        return false;
    *low = bounds.value.first;
    *high = bounds.value.second;
    return true;
}
#endif

// A deadline must survive the host's conversion to DispatchTime nanoseconds
// and back to milliseconds without firing before the requested engine time.
static double host_deadline(double at, double base) {
    if (!base)
        return at;
    double when = at + base;
    if (!isfinite(when))
        return when;
    for (int i = 0; i < 8; i++) {
        if (when - base < at) {
            when = nextafter(when, INFINITY);
            continue;
        }
        double ns = ceil(when * 1000000.);
        if (!isfinite(ns) || ns / 1000000. - base >= at)
            break;
        when = fmax((ns + 1.) / 1000000., nextafter(when, INFINITY));
    }
    return when;
}

static void project_deadline(input_session *session, struct deadline d, double now, double *at,
                             double *leeway) {
    double base = session_state_core_engine_core_engine_uptime_at_zero(session);
    double wait = fmax(d.at_ms - (now - base), 0.);
    *at = host_deadline(d.at_ms, base);
    *leeway = fmax(d.tolerance_ms, wait / 10.);
}

struct input_clock {
    double (*read)(void);
    double base;
};

static double read_clock(void *context) {
    struct input_clock *clock = context;
    return clock->read() - clock->base;
}

bool exact_session_live_clock(void *raw, double (*now)(void)) {
    HOST_CALL;
    input_loader *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        return input_refused(raw, error);
    struct input_clock *clock = BOX((struct input_clock){.read = now});
    double floor = core_engine_core_engine_now_ms(&loaded->engine);
    if (!session_state_core_engine_core_engine_resolve_uptime_anchor(raw, read_clock, clock, floor,
                                                                    &clock->base, &error))
        return input_refused(raw, error);
    enum verdict verdict = core_engine_core_engine_live_clock(&loaded->engine, read_clock, clock);
    if (verdict != VERDICT_ACCEPTED)
        return input_refused(raw, format("live clock {}; select a live clock when building the session",
                                         session_verdict_debug(verdict)));
    session_state_core_engine_core_engine_commit_uptime_anchor(raw, clock->base);
    return input_accepted(raw);
}

bool exact_session_deadline(void *raw, double now, double *at, double *leeway) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (!engine)
        return false;
    struct deadline_option deadline = core_engine_core_engine_deadline(engine);
    if (!deadline.some)
        return false;
    project_deadline(raw, deadline.value, now, at, leeway);
    return true;
}

bool exact_session_wake(void *raw, double now) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (!engine)
        return true;
    struct deadline_option deadline = core_engine_core_engine_deadline(engine);
    if (!deadline.some)
        return true;
    double base = session_state_core_engine_core_engine_uptime_at_zero(raw);
    double elapsed = fmax(now - base - deadline.value.now_ms, 0.);
    struct api_event event = {.kind = API_EVENT_CLOCK, .clock.by_ms = {true, elapsed}};
    return session_state_core_engine_core_engine_post(raw, event)
           && session_state_core_engine_core_engine_run(raw);
}

bool exact_clock_shown_live_clock(void *raw, double (*now)(void)) {
    return exact_session_live_clock(raw, now);
}

bool exact_clock_shown_present_frames(void *raw, double interval) {
    HOST_CALL;
    input_loader *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        return input_refused(raw, error);
    enum verdict verdict = core_engine_core_engine_present_frames(&loaded->engine, interval);
    if (verdict != VERDICT_ACCEPTED)
        return input_refused(raw, format("frame interval {} ms {}", interval, session_verdict_debug(verdict)));
    return input_accepted(raw);
}

bool exact_clock_shown_deadline(void *raw, double now, double *at, double *leeway,
                                struct armed_deadline **arm) {
    HOST_CALL;
    *arm = nullptr;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (!engine)
        return false;
    struct armed_deadline_option issued = core_engine_core_engine_armed_deadline(engine);
    if (!issued.some)
        return false;
    project_deadline(raw, issued.value.time, now, at, leeway);
    *arm = hold(BOX(issued.value));
    return true;
}

bool exact_clock_shown_wake(void *raw, const struct armed_deadline *arm, double now, bool *ran) {
    HOST_CALL;
    *ran = false;
    struct slice error = {};
    if (!drain(raw, ran, &error))
        return input_refused(raw, error);
    input_loader *loaded;
    if (!session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        return input_refused(raw, error);
    double elapsed = now - session_state_core_engine_core_engine_uptime_at_zero(raw);
    enum verdict verdict = core_engine_core_engine_post_deadline(&loaded->engine, *arm, elapsed);
    if (verdict == VERDICT_QUEUED) {
        struct verdict_bool_pair step = {};
        if (!session_state_core_engine_core_engine_run_recorded(raw, run_next, raw, &step, &error))
            return input_refused(raw, error);
        *ran |= step.second;
        verdict = step.first;
    }
    switch (verdict) {
    case VERDICT_ACCEPTED:
        return input_accepted(raw);
    case VERDICT_WRONG_SESSION:
    case VERDICT_STALE_GENERATION:
    case VERDICT_OWNER_GONE:
        return true;
    default:
        return input_refused(raw, format("wake {}; inspect the clock input and queue",
                                         session_verdict_debug(verdict)));
    }
}

#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW && EXACT_CANVAS_SEEK
// The drawing engine forwards clock operations to Core. Running a turn also updates the drawing.
bool exact_canvas_present_frames(void *raw, double interval) {
    return exact_clock_shown_present_frames(raw, interval);
}

bool exact_canvas_deadline(void *raw, double now, double *at, double *leeway, struct armed_deadline **token) {
    struct armed_deadline *arm;
    if (!exact_clock_shown_deadline(raw, now, at, leeway, &arm))
        return false;
    *token = arm;
    return true;
}

bool exact_canvas_wake(void *raw, const struct armed_deadline *arm, double now, bool *ran) {
    return exact_clock_shown_wake(raw, arm, now, ran);
}
#endif

bool exact_armed_deadline_same(const struct armed_deadline *a, const struct armed_deadline *b) {
    HOST_CALL;
    return construction_equal(a->construction, b->construction) && a->owner == b->owner;
}

void exact_armed_deadline_release(struct armed_deadline *arm) {
    HOST_CALL;
    if (arm)
        let_go(arm);
}

struct shown_identity *exact_clock_shown_shown_identity(void *raw) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    return engine ? hold(BOX(core_engine_core_engine_shown_identity(engine))) : nullptr;
}

void exact_shown_identity_release(struct shown_identity *identity) {
    HOST_CALL;
    if (identity)
        let_go(identity);
}

bool exact_clock_shown_field_edit_queued(void *raw, uint32_t node, uint32_t generation) {
    HOST_CALL;
    return session_state_core_engine_core_engine_field_edit_queued(raw, (struct scene_target){0, node, generation});
}

static bool post_shown(input_session *session, const struct scene_target *target,
                       const struct shown_identity *identity, struct shown_input input, bool *queued) {
    *queued = false;
    input_loader *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return input_refused(session, error);
    enum verdict verdict = core_engine_core_engine_post_shown(
        &loaded->engine, *identity, target->revision, target->generation, input);
    switch (verdict) {
    case VERDICT_QUEUED:
        *queued = true;
        return input_accepted(session);
    case VERDICT_WRONG_SESSION:
    case VERDICT_STALE_GENERATION:
        return true;
    default:
        return input_refused(session, format("post shown {}; check the displayed target and queue",
                                             session_verdict_debug(verdict)));
    }
}

bool exact_clock_shown_run_shown(void *raw, bool *ran) {
    HOST_CALL;
    *ran = false;
    struct verdict_bool_pair step;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_run_recorded(raw, run_next, raw, &step, &error))
        return input_refused(raw, error);
    if (step.first == VERDICT_DROPPED || step.first == VERDICT_WRONG_SESSION
        || step.first == VERDICT_STALE_GENERATION)
        return true;
    *ran = step.second;
    if (step.first == VERDICT_ACCEPTED || step.first == VERDICT_IDLE)
        return input_accepted(raw);
    input_loader *loaded;
    if (session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        error = core_engine_core_engine_turn_error(&loaded->engine, step.first);
    return input_refused(raw, error);
}

bool exact_clock_shown_press(void *raw, const struct scene_target *target,
                             const struct shown_identity *identity, bool *queued) {
    HOST_CALL;
    struct api_event event = {.kind = API_EVENT_PRESS, .press = {target->node}};
    return post_shown(raw, target, identity, shown_input_from_api_event(event), queued);
}

bool exact_clock_shown_text(void *raw, const struct scene_target *target,
                            const struct shown_identity *identity, const uint8_t *bytes, size_t len,
                            bool *queued) {
    HOST_CALL;
    *queued = false;
    struct slice text, error;
    if (!captured_session_read(bytes, len, &text, &error))
        return input_refused(raw, error);
    struct api_event event = {.kind = API_EVENT_TEXT, .text = {target->node, slice_copy(text)}};
    return post_shown(raw, target, identity, shown_input_from_api_event(event), queued);
}

#if EXACT_NATIVE
bool exact_clock_shown_text_with_capture(void *raw, const struct scene_target *target,
                                         const struct shown_identity *identity, const uint8_t *bytes,
                                         size_t len, bool secure_at_capture, bool *queued) {
    HOST_CALL;
    *queued = false;
    struct slice text, error;
    if (!captured_session_read(bytes, len, &text, &error))
        return input_refused(raw, error);
    struct shown_input input = shown_input_text(target->node, slice_copy(text), secure_at_capture);
    return post_shown(raw, target, identity, input, queued);
}

static bool complete_field(input_session *session, const struct scene_target *target,
                           const struct shown_identity *shown, uint32_t generation, uint32_t interaction,
                           uint32_t offset, const uint8_t *bytes, size_t len, bool secure, bool *queued) {
    *queued = false;
    input_loader *loaded;
    struct slice text, error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return input_refused(session, error);
    struct shown_identity current = core_engine_core_engine_shown_identity(&loaded->engine);
    if (current.construction.session != shown->construction.session)
        return input_refused(session, TEXT("field completion WrongSession; use the issuing session"));
    if (!shown_identity_equal(current, *shown))
        return input_refused(session, TEXT("field completion StaleGeneration; use the issuing construction"));
    if (!captured_session_read(bytes, len, &text, &error))
        return input_refused(session, error);
    if (offset > text.length || !slice_is_boundary(text, offset))
        return input_refused(session,
                             TEXT("field completion offset must separate the starting and settled UTF-8 values"));
    struct scene_observation record = {
        .session = shown->construction.session,
        .revision = target->revision,
        .generation = generation,
        .node = target->node,
        .node_generation = target->generation,
        .interaction = interaction,
        .kind = SCENE_OBSERVED_VALUE,
        .phase = SCENE_PHASE_COMPLETED,
        .value_offset = offset,
        .value_count = text.length - offset,
    };
    struct u8_list value = {.at = (uint8_t *)text.at, .count = text.length};
    struct shown_input input = shown_input_observation(record, u8_list_clone(value), secure);
    enum verdict verdict = core_engine_core_engine_post_observation(&loaded->engine, input);
    if (verdict != VERDICT_QUEUED)
        return input_refused(session, format("post field completion {}; check the field and input queue",
                                              session_verdict_debug(verdict)));
    *queued = true;
    return input_accepted(session);
}

bool exact_clock_shown_field_completed(void *raw, const struct scene_target *target,
                                       const struct shown_identity *shown, uint32_t generation,
                                       uint32_t interaction, uint32_t offset, const uint8_t *bytes,
                                       size_t len, bool secure, bool *queued) {
    HOST_CALL;
    return complete_field(raw, target, shown, generation, interaction, offset, bytes, len, secure, queued);
}

bool exact_clock_shown_field_completed_with_cursor(void *raw, const struct scene_target *target,
                                                   const struct shown_identity *shown, uint32_t generation,
                                                   uint32_t interaction, uint32_t offset, const uint8_t *bytes,
                                                   size_t len, bool secure, bool *queued, size_t *cursor) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    uint64_t from = engine ? core_engine_core_engine_next_turn_index(engine) : 0;
    bool accepted = complete_field(raw, target, shown, generation, interaction, offset, bytes, len, secure, queued);
    if (*queued) {
        session_state_core_engine_core_engine_read_turns(raw);
        *cursor = (size_t)from;
    }
    return accepted;
}

bool exact_clock_shown_field_verdict(void *raw, uint32_t interaction, size_t *cursor, bool *accepted) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (!engine)
        return false;
    // Read only the cause and verdict. Exporting a turn would encode the field's written values.
    const struct turn_log *log = &engine->log;
    uint64_t first = turn_log_forgotten(log);
    for (uint64_t i = *cursor > first ? *cursor - first : 0; i < log->turns.count; i++) {
        const struct api_turn *turn = &log->turns.at[i];
        *cursor = (size_t)turn->index + 1;
        if (turn->cause.kind != API_CAUSE_EVENT || turn->cause.event.kind != API_EVENT_OBSERVED)
            continue;
        const struct scene_observation *record = &turn->cause.event.observed.record;
        if (record->interaction != interaction || record->kind != SCENE_OBSERVED_VALUE
            || record->phase != SCENE_PHASE_COMPLETED)
            continue;
        *accepted = turn->verdict == VERDICT_ACCEPTED;
        session_state_core_engine_core_engine_finish_reading_turns(raw);
        return true;
    }
    return false;
}

bool exact_clock_shown_acknowledge_dialogs(void *raw, const struct acknowledgement *shown, void *context,
                                           void (*receive)(void *, uint32_t, uint32_t, uint32_t, uint32_t,
                                                           uint32_t)) {
    HOST_CALL;
    input_loader *loaded;
    struct unit_slice_result result = {};
    if (session_state_core_engine_core_engine_engine(raw, &loaded, &result.error)) {
        struct dialog_command_list commands = {};
        enum verdict verdict;
        if (core_engine_core_engine_acknowledge_dialogs(&loaded->engine, *shown, &commands, &verdict))
            result.ok = captured_session_deliver_dialog_commands(commands, context, receive, &result.error);
        else
            result.error = format("dialog acknowledgement {}; acknowledge the applied revision",
                                  session_verdict_debug(verdict));
    }
    return session_state_core_engine_core_engine_record_acknowledgement(raw, result);
}

void exact_clock_shown_set_presented_dialogs(void *raw, const uint32_t *nodes, size_t count) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (engine && count <= UINT32_MAX)
        core_engine_core_engine_set_presented_dialogs(
            engine, (struct u32_list){.at = (uint32_t *)nodes, .count = (uint32_t)count});
}

#if !EXACT_CORE_PRODUCT || EXACT_SHEET_RETURN
void *exact_clock_shown_list_anchor(void *raw, const struct scene_target *target) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    if (!engine)
        return nullptr;
    struct list_anchor_option anchor = core_engine_core_engine_list_anchor(engine, *target);
    return anchor.some ? hold(BOX(anchor.value)) : nullptr;
}

void exact_clock_shown_release_anchor(void *anchor) {
    HOST_CALL;
    if (anchor)
        let_go(anchor);
}

bool exact_clock_shown_resolve_anchor(void *raw, const void *anchor, struct scene_target *target,
                                      double *top, bool *heading, bool *pending) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    struct list_destination_option found = {};
    if (engine)
        found = core_engine_core_engine_resolve_list_anchor(engine, anchor);
    *pending = found.some && found.value.kind == LIST_DESTINATION_PENDING;
    *heading = found.some && found.value.kind == LIST_DESTINATION_HEADING;
    if (!found.some || *pending)
        return false;
    if (found.value.kind == LIST_DESTINATION_REVEAL) {
        *target = found.value.reveal.first;
        *top = found.value.reveal.second;
    } else {
        *target = *heading ? found.value.heading : found.value.control;
        *top = NAN;
    }
    return true;
}
#endif

// apple/src/native.rs. A stale interaction is consumed without queuing an event.
bool exact_clock_shown_native(void *raw, const struct scene_target *target,
                              const struct shown_identity *identity, uint32_t kind, uint64_t request,
                              const uint8_t *value, size_t len, bool *queued) {
    HOST_CALL;
    *queued = false;
    input_loader *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        return input_refused(raw, error);
    struct key_length_check bound = core_engine_core_engine_key_payload_bound(&loaded->engine);
    struct api_event input = {};
    if (!native_input(*target, kind, request, value, len, bound.call, &input, &error))
        return input_refused(raw, error);
    enum verdict verdict = core_engine_core_engine_post_shown(
        &loaded->engine, *identity, target->revision, target->generation, shown_input_from_api_event(input));
    switch (verdict) {
    case VERDICT_QUEUED:
        *queued = true;
        return true;
    case VERDICT_WRONG_SESSION:
    case VERDICT_STALE_GENERATION:
        return true;
    default:
        return input_refused(raw, format("native input {}; inspect the event record",
                                         session_verdict_debug(verdict)));
    }
}

bool exact_shown_identity_same(const struct shown_identity *first, const struct shown_identity *second) {
    HOST_CALL;
    return shown_identity_equal(*first, *second);
}

bool exact_clock_shown_alert_target(void *raw, const struct scene_target *target) {
    HOST_CALL;
    struct core_engine_core_engine *engine = input_engine(raw);
    return engine && core_engine_core_engine_live_alert_target(engine, *target);
}

bool exact_clock_shown_submit(void *raw, const struct scene_target *target,
                              const struct shown_identity *identity, bool *queued) {
    HOST_CALL;
    struct api_event event = {.kind = API_EVENT_SUBMIT, .submit = {*target}};
    return post_shown(raw, target, identity, shown_input_from_api_event(event), queued);
}

static bool install_receiver(input_session *session, void (*install)(struct core_engine_core_engine *)) {
    HOST_CALL;
    input_loader *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return input_refused(session, error);
    install(&loaded->engine);
    return input_accepted(session);
}

bool exact_clock_shown_install_field_policy(void *raw) {
    return install_receiver(raw, core_engine_core_engine_install_field_policy);
}

bool exact_clock_shown_install_field_submit(void *raw) {
    return install_receiver(raw, core_engine_core_engine_install_field_submit);
}

bool exact_clock_shown_install_key_receiver(void *raw) {
    return install_receiver(raw, core_engine_core_engine_install_key_receiver);
}

bool exact_clock_shown_install_hover_receiver(void *raw) {
    return install_receiver(raw, core_engine_core_engine_install_hover_receiver);
}

bool exact_clock_shown_install_gesture_receiver(void *raw) {
    return install_receiver(raw, core_engine_core_engine_install_gesture_receiver);
}
#endif

#if EXACT_CANVAS_IMAGES
bool exact_clock_shown_image_sizes(void *raw, const struct natural_image_size *records, size_t count,
                                   const uint8_t *arena, size_t len) {
    HOST_CALL;
    if (!count)
        return true;
    struct image_size_list decoded = {};
    struct slice error = {};
    input_loader *loaded;
    if (!image_sizes_decode_image_sizes(records, count, arena, len, &decoded, &error)
        || !session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        return input_refused(raw, error);
    enum verdict verdict = core_engine_core_engine_image_sizes(&loaded->engine, decoded);
    switch (verdict) {
    case VERDICT_ACCEPTED:
        (void)core_engine_core_engine_run(&loaded->engine);
        return true;
    case VERDICT_IDLE:
    case VERDICT_DROPPED:
    case VERDICT_WRONG_SESSION:
    case VERDICT_STALE_GENERATION:
        return true;
    default:
        return input_refused(raw, format("image sizes {}; report the shown source",
                                         session_verdict_debug(verdict)));
    }
}
#endif
