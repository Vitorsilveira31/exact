#ifndef EXACT_SURFACE_PAINTER_RESOURCES_H
#define EXACT_SURFACE_PAINTER_RESOURCES_H
#include "painter.h"

enum {
    PAINT_ATLAS_DIM = 2048,
    PAINT_GLYPH_DIM = 256,
    PAINT_INSTANCE_BYTES = 36,
    PAINT_VERTEX_BYTES = 1 << 20,
    PAINT_GLYPH_ALPHA_TEXTURE = PAINT_BASE + 3,
    PAINT_GLYPH_COLOR_TEXTURE,
    PAINT_GLYPH_GROUP_BASE = PAINT_BASE + 3
};

bool painter_setup(struct game_frame *frame);
bool painter_setup_glyphs(struct game_frame *frame);
bool painter_setup_blur(struct game_frame *frame);
#endif
