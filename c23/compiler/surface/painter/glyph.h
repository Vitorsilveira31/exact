#ifndef EXACT_SURFACE_PAINTER_GLYPH_H
#define EXACT_SURFACE_PAINTER_GLYPH_H
#include "painter.h"
#include "../game-input.h"

enum { EXGL_DECO_UNDERLINE = 1, EXGL_DECO_LINE_THROUGH = 2 };

struct banner_line {
    struct game_text text;
    float size;
    bool bold;
    uint32_t color;
    uint8_t decorations;
};

// Layout belongs to the painter until the next shape operation.
struct glyph_doc {
    uint32_t width, height;
    const struct shaped_glyph *glyphs;
    uint32_t count;
};

bool shape_banner_doc(struct game_painter *p, const struct banner_line *lines, uint32_t count, float gap,
                      struct glyph_doc *doc);
bool painter_glyphs(struct game_painter *p, float x, float y, const struct glyph_doc *doc,
                    struct paint_color color);
void painter_glyph_close(struct glyph_cache *cache);
struct game_text painter_glyph_backend(const struct game_painter *p);

#if defined(__ANDROID__)
struct world_callbacks;
bool painter_glyph_android(struct game_painter *p, const struct world_callbacks *host);
#endif
#endif
