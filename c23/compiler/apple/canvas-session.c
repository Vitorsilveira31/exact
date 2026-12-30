// apple/src/../canvas/session.rs
#include "apple.h"
#include "../base/host.h"
#include "../core-engine/scroll-input.h"

#if EXACT_APPLE_CANVAS && EXACT_NATIVE
// native.rs:7-16 (the body of native_input_installers! for each name)
static bool canvas_native_input_install(void *raw, void (*install)(struct core_engine_core_engine *)) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    struct unit_slice_result result = {.ok = true};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        result = (struct unit_slice_result){.ok = false, .error = error};
    else
        install(&loaded->engine);
    return session_state_core_engine_core_engine_record(session, result);
}
#endif

#if EXACT_APPLE_CANVAS && EXACT_NATIVE
// session.rs:697-705
bool exact_canvas_install_field_policy(void *raw) {
    return canvas_native_input_install(raw, core_engine_core_engine_install_field_policy);
}
#endif

#if EXACT_APPLE_CANVAS && EXACT_NATIVE
// session.rs:697-705
bool exact_canvas_install_field_submit(void *raw) {
    return canvas_native_input_install(raw, core_engine_core_engine_install_field_submit);
}
#endif

#if EXACT_APPLE_CANVAS && EXACT_NATIVE
// session.rs:697-705
bool exact_canvas_install_gesture_receiver(void *raw) {
    return canvas_native_input_install(raw, core_engine_core_engine_install_gesture_receiver);
}
#endif

#if EXACT_APPLE_CANVAS && EXACT_NATIVE
// session.rs:697-705
bool exact_canvas_install_hover_receiver(void *raw) {
    return canvas_native_input_install(raw, core_engine_core_engine_install_hover_receiver);
}
#endif

#if EXACT_APPLE_CANVAS && EXACT_NATIVE
// session.rs:697-705
bool exact_canvas_install_key_receiver(void *raw) {
    return canvas_native_input_install(raw, core_engine_core_engine_install_key_receiver);
}
#endif
