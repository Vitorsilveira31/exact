// engine/core/src/window.rs
#include "core.h"

// window.rs:73-75
const struct window_window *core_session_window(const struct core_session *self, struct slot_id root) {
    return directory_directory_window_window_get(&self->keyed.windows, slot_id_bits(root));
}
