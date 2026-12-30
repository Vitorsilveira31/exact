// gpu/painter. Native overlays use identity transforms, source-over and round strokes.
#ifndef EXACT_SURFACE_PAINTER_H
#define EXACT_SURFACE_PAINTER_H
#include "../device.h"

struct paint_color {
    uint8_t r, g, b, a;
};
struct paint_line {
    float x0, y0, x1, y1;
};
enum paint_shape_kind { PAINT_RECT, PAINT_ROUND_RECT, PAINT_CIRCLE, PAINT_LINES, PAINT_DIAMOND };
struct paint_shape {
    enum paint_shape_kind kind;
    float x, y, width, height, radius;
    const struct paint_line *lines;
    uint32_t count;
};

enum {
#if EXACT_WORLD_VECTOR_SWARM
    PAINT_BASE = 0x30000000,
    PAINT_BLUR_TILES = 20,
#else
    PAINT_BASE = 0x32000000,
    PAINT_BLUR_TILES = 18,
#endif
    PAINT_GLYPH_ALPHA_PIPELINE = PAINT_BASE + 32,
    PAINT_GLYPH_COLOR_PIPELINE,
    PAINT_BLUR_H_PIPELINE,
    PAINT_BLUR_V_PIPELINE,
    PAINT_BLUR_UNIFORM_BUFFER = PAINT_BASE + 2,
    PAINT_BLUR_TEX_A = PAINT_BASE + 5,
    PAINT_BLUR_TEX_B,
    PAINT_BLUR_ROW_HALO,
    PAINT_BLUR_COL_HALO,
    PAINT_BLUR_STRIPE_HALO,
    PAINT_BLUR_VIEW_A = PAINT_BASE + 4,
    PAINT_BLUR_VIEW_B,
    PAINT_BLUR_GROUP_BASE = PAINT_BASE + 5
};

struct game_painter {
    struct game_frame *frame;
    struct glyph_cache *glyphs;
    struct paint_batch *batch;
    uint32_t slot, generation;
    enum game_format format;
    bool ready, blur_ready, glyph_ready;
};

// Zero-initialize each painter. The host owns the target view and the frame.
bool painter_begin(struct game_painter *p, struct game_frame *frame);
bool painter_end(struct game_painter *p);
void painter_close(struct game_painter *p);
uint32_t painter_charged_kib(const struct game_painter *p);

void painter_shape_start(struct game_painter *p);
bool painter_span(struct game_painter *p, uint32_t x, uint32_t y, uint32_t width, const uint8_t *coverage,
                  struct paint_color color);
bool painter_before_blur(struct game_painter *p);
bool painter_glyph_upload(struct game_painter *p, bool rgba, struct game_rect region, const uint8_t *pixels,
                          uint32_t bytes_per_row);
bool painter_glyph_instance(struct game_painter *p, bool rgba, float x, float y, float w, float h,
                            uint32_t origin, struct paint_color color);
#endif
