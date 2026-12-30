// apple/src/page.rs
#include "apple.h"
#include "../base/host.h"

#if EXACT_PAGE
// page.rs:10-28
int32_t exact_session_window_visibility(void *raw, bool focused, bool hidden) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(session, &loaded, &error);
    bool value = false;
    if (ok) {
        struct action_fault_u32_event_error_trap fault = {};
        ok = core_engine_core_engine_set_window_visibility(&loaded->engine, focused, hidden, &value, &fault);
        if (ok)
            value = value && core_engine_core_engine_is_open(&loaded->engine);
        else
            error = TEXT("window visibility refused");
    }
    bool changed = ok && value;
    struct unit_slice_result outcome = {.ok = ok};
    if (!ok)
        outcome.error = error;
    bool kept = session_state_core_engine_core_engine_record(session, outcome)
                && (!changed || session_state_core_engine_core_engine_run(session));
    return kept ? (int32_t)changed : -1;
}
#endif
