// engine/core-engine/src/viewport.rs
#include "core-engine.h"

#if EXACT_APPLE && !EXACT_HOST_APPKIT
// viewport.rs:128-130
void core_engine_core_engine_set_display_scale(bool data, bool edits, bool routes, uint32_t select,
                                               struct core_engine_core_engine *self, float scale) {
#if EXACT_IOS
    self->host.display_scale = scale;
#else
    // The Rust function exists only on iOS, and its one caller is iOS code too.
    (void)data;
    (void)edits;
    (void)routes;
    (void)select;
    (void)self;
    (void)scale;
#endif
}
#endif
