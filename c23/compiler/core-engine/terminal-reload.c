// engine/core-engine/src/terminal_reload.rs
#include "core-engine.h"

// terminal_reload.rs:33-44
bool core_engine_core_engine_refresh_terminal_sources(struct core_engine_core_engine *self,
                                                      struct slice_list sources, bool *out,
                                                      struct slice *error) {
    if (!self->session.some) {
        *out = false;
        return true;
    }
    bool changed = false;
    struct action_fault_u32_event_error_trap fault = {};
    if (!state_session_refresh_terminal_sources(&self->session.value, sources, &changed, &fault)) {
        struct builder text = {};
        put(&text, TEXT("terminal source refresh failed: "));
        action_fault_u32_event_error_trap_debug(&text, &fault);
        *error = built(&text);
        return false;
    }
    if (changed)
        core_engine_core_engine_publish_turn(self, false);
    *out = changed;
    return true;
}
