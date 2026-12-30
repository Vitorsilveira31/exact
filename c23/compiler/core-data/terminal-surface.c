// engine/core-data/src/terminal_surface.rs
#include "core-data.h"

// terminal_surface.rs:22-31
struct core_data_terminal_surface_sample core_data_terminal_surface_sample_default(void) {
    return (struct core_data_terminal_surface_sample){
        .mode = TEXT("fullscreen"),
        .images = TEXT("blocks"),
        .colors = 24,
        .log = 0,
        .printed = {},
        .seq = 0,
    };
}
