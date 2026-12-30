// game/os-text/src/apple_glyphs.rs
#ifndef EXACT_APPLE_WORLD_GLYPHS_H
#define EXACT_APPLE_WORLD_GLYPHS_H
#include "../../surface/atlas.h"

struct terminal_metrics {
    float advance, ascent, descent;
};

struct terminal_fonts *terminal_fonts_new(void);
void terminal_fonts_free(struct terminal_fonts *fonts);
struct terminal_metrics terminal_metrics(struct terminal_fonts *fonts, float size, uint16_t weight, bool italic);
// Packed cells and textures remain valid until the next call on these fonts.
bool terminal_grid_prepare(struct terminal_fonts *fonts, const struct surface_terminal_frame *frame,
                           struct terminal_grid *out);
#endif
