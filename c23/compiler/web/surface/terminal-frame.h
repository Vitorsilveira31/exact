// gpu/surface/web/src/session.rs
#ifndef COMPILER_WEB_SURFACE_TERMINAL_FRAME_H
#define COMPILER_WEB_SURFACE_TERMINAL_FRAME_H
#include "../../surface/terminal.h"

struct terminal_frame {
    uint8_t *bytes;
    uint32_t length, arena;
    bool staging, pictured;
    uint32_t generation;
    struct terminal_frame_state *state;
};

// Start with a zeroed frame. Device loss invalidates all GPU handles and glyph uploads.
void terminal_frame_device(struct terminal_frame *frame, uint32_t generation);
void terminal_frame_drop(struct terminal_frame *frame);
bool terminal_frame_encode(struct terminal_frame *frame, const struct surface_terminal_frame *grid,
                           uint32_t width, uint32_t height, bool draw, bool present, bool present_only);
#endif
