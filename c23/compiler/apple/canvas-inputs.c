// apple/canvas/session.rs, shown_native
#include "canvas-session.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW && EXACT_NATIVE && EXACT_CANVAS_FIELD_EVENTS
#include "../base/host.h"
#include "../model/verdict.h"

struct shown_identity *exact_canvas_shown_identity(void *raw) {
    HOST_CALL;
    apple_canvas_base *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return nullptr;
    struct core_drawing *drawing = apple_canvas_enter(session);
    struct shown_identity identity = drawing_shown_identity(drawing);
    apple_canvas_leave(session);
    return hold(BOX(identity));
}

bool exact_canvas_shown_identity_same(const struct shown_identity *first, const struct shown_identity *second) {
    HOST_CALL;
    return shown_identity_equal(*first, *second);
}

void exact_canvas_shown_identity_release(struct shown_identity *identity) {
    HOST_CALL;
    if (identity)
        let_go(identity);
}

static bool input_error(apple_canvas_base *session, struct slice error, bool *queued) {
    *queued = false;
    return session_state_core_engine_core_engine_record(session, (struct unit_slice_result){.error = error});
}

static bool post_input(apple_canvas_base *session, struct scene_target target, struct shown_identity identity,
                       struct shown_input input, bool *queued) {
    // The output flag can overlap a byte of the original input. The caller has copied the payload.
    *queued = false;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return input_error(session, error, queued);
    struct core_drawing *drawing = apple_canvas_enter(session);
    enum verdict verdict = drawing_post_shown(drawing, identity, target.revision, target.generation, input);
    apple_canvas_leave(session);
    switch (verdict) {
    case VERDICT_QUEUED:
        *queued = true;
        return true;
    case VERDICT_WRONG_SESSION:
    case VERDICT_STALE_GENERATION:
        return true;
    default:
        return input_error(session, format("shown input {}; inspect the event record",
                                           session_verdict_debug(verdict)), queued);
    }
}

bool exact_canvas_post_press(void *raw, const struct scene_target *target,
                             const struct shown_identity *identity, bool *queued) {
    HOST_CALL;
    struct api_event event = {.kind = API_EVENT_PRESS, .press = {target->node}};
    return post_input(raw, *target, *identity, shown_input_from_api_event(event), queued);
}

static bool post_text(apple_canvas_base *session, struct scene_target target, struct shown_identity identity,
                      const uint8_t *value, size_t len, bool secure_at_capture, bool *queued) {
    struct slice text, error;
    if (!captured_session_read(value, len, &text, &error))
        return input_error(session, error, queued);
    struct shown_input input = shown_input_text(target.node, slice_copy(text), secure_at_capture);
    return post_input(session, target, identity, input, queued);
}

bool exact_canvas_post_text(void *raw, const struct scene_target *target, const struct shown_identity *identity,
                            const uint8_t *value, size_t len, bool *queued) {
    HOST_CALL;
    return post_text(raw, *target, *identity, value, len, false, queued);
}

bool exact_canvas_post_text_with_capture(void *raw, const struct scene_target *target,
                                         const struct shown_identity *identity, const uint8_t *value,
                                         size_t len, bool secure_at_capture, bool *queued) {
    HOST_CALL;
    return post_text(raw, *target, *identity, value, len, secure_at_capture, queued);
}

bool exact_canvas_post_submit(void *raw, const struct scene_target *target,
                              const struct shown_identity *identity, bool *queued) {
    HOST_CALL;
    struct api_event event = {.kind = API_EVENT_SUBMIT, .submit = {*target}};
    return post_input(raw, *target, *identity, shown_input_from_api_event(event), queued);
}

bool exact_canvas_post_native(void *raw, const struct scene_target *target,
                              const struct shown_identity *identity, uint32_t kind, uint64_t request,
                              const uint8_t *value, size_t len, bool *queued) {
    HOST_CALL;
    apple_canvas_base *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return input_error(session, error, queued);
    struct key_length_check bound = core_engine_core_engine_key_payload_bound(&loaded->engine);
    struct api_event event;
    if (!native_input(*target, kind, request, value, len, bound.call, &event, &error))
        return input_error(session, error, queued);
    return post_input(session, *target, *identity, shown_input_from_api_event(event), queued);
}

bool exact_canvas_run_native(void *raw, bool *ran) {
    HOST_CALL;
    apple_canvas_base *session = raw;
    *ran = false;
    struct loaded_loaded_core_engine_core_engine_callback *loaded;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return input_error(session, error, ran);
    return apple_canvas_run(session, ran);
}
#endif
