// engine/core-engine/src/terminal_motion.rs
#include "core-engine.h"

// terminal_motion.rs:22-35
bool terminal_motion_declared(struct slice_size_map uses) {
    EACH (entry, uses) {
        // Without the prefix the style is the empty text.
        struct slice style = {};
        slice_strip_prefix(entry->key, TEXT("style."), &style);
        if (slice_in(style, "transition", "animation", "exit_animation", "rotate", "rotate_axis")
            || slice_starts(style, TEXT("scale")) || slice_starts(style, TEXT("translate")))
            return true;
    }
    return false;
}
