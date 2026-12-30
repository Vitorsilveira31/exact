// apple/src/native.rs
#include "../base/host.h"
#include "session-product.h"

#if EXACT_NATIVE
// native.rs:21-44
bool native_input(struct scene_target target, uint32_t kind, uint64_t request, const uint8_t *value,
                  size_t len, bool (*key_bound)(enum native_event, size_t, struct slice *error),
                  struct api_event *out, struct slice *error) {
    struct native_event_option event = native_event_of(kind);
    if (!event.some) {
        *error = TEXT("unknown native event; regenerate the scene table");
        return false;
    }
    if (key_bound && !key_bound(event.value, len, error))
        return false;
    struct slice text = {};
    if (len && !apple_read(value, len, &text, error))
        return false;
    *out = (struct api_event){
        .kind = API_EVENT_NATIVE,
        .native = {.target = target, .kind = event.value, .request = request, .value = slice_copy(text)}};
    return true;
}
#endif

#if EXACT_NATIVE && !EXACT_CANVAS_FIELD_EVENTS
// native.rs:50-74
bool exact_session_native(void *raw, const struct scene_target *target, uint32_t kind, uint64_t request,
                          const uint8_t *value, size_t len) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *s = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(s, &loaded, &error);
    if (ok) {
        struct key_length_check bound = core_engine_core_engine_key_payload_bound(&loaded->engine);
        struct api_event input = {};
        ok = native_input(*target, kind, request, value, len, bound.call, &input, &error);
        if (ok) {
            enum verdict verdict = loaded_loaded_core_engine_core_engine_callback_post(loaded, input);
            if (verdict != VERDICT_QUEUED) {
                ok = false;
                error = format("native input {}; inspect the event record", session_verdict_debug(verdict));
            }
        }
    }
    struct unit_slice_result result = {.ok = ok};
    if (!ok)
        result.error = error;
    return session_state_core_engine_core_engine_record(s, result);
}
#endif

#if EXACT_NATIVE
// native.rs:144-146
bool exact_session_native_decision(void *raw, struct native_decision *out) {
    HOST_CALL;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(raw, &loaded, &error))
        return false;
    *out = core_engine_core_engine_native_decision(&loaded->engine);
    return true;
}
#endif
