// engine/core-engine/src/input/host_commands.rs
#include "../core-engine.h"

// host_commands.rs:80-85
uint8_t core_engine_core_engine_app_scheme(struct core_engine_core_engine *self) {
    return self->window.app ? exact_app_app_scheme(self->window.app) : self->window.local_app_scheme;
}

#if EXACT_APPLE && EXACT_CORE_DYNAMIC
// host_commands.rs:90-92
struct slice_option core_engine_core_engine_take_missed_reveal(struct core_engine_core_engine *self) {
    return TAKE(&self->window.missed_reveal);
}
#endif
