// engine/core-engine/src/terminal_menus.rs
#include "core-engine.h"

// terminal_menus.rs:27-29
bool terminal_menus_occurrence_equal(const struct terminal_menus_occurrence *self,
                                     const struct terminal_menus_occurrence *other) {
    return self->node == other->node && self->generation == other->generation
           && u32_option_equal(self->surface, other->surface);
}
