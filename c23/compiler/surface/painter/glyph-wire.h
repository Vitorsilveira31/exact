#ifndef EXACT_PAINTER_GLYPH_WIRE_H
#define EXACT_PAINTER_GLYPH_WIRE_H
#include "glyph.h"
#include "resources.h"

enum { GLYPH_DIM = PAINT_GLYPH_DIM, GLYPH_LIMIT = GLYPH_DIM - 2, LINE_GLYPHS = 4096 };

struct font_host {
    struct apple_fonts *apple;
    const struct world_callbacks *android;
#if defined(__wasm__) && EXACT_WORLD_VECTOR_SWARM
    uint8_t *packet;
    uint32_t capacity;
#endif
};

struct glyph_key {
    uint32_t face;
    float size;
    uint16_t id;
};

struct shaped_glyph {
    struct glyph_key key;
    float x, y, advance, baseline;
    uint32_t color;
    uint8_t decorations;
    bool starts_run;
};

struct shaped_line {
    struct shaped_glyph *at;
    uint32_t count, capacity;
    float baseline, width, height;
};

struct glyph_bitmap {
    uint32_t width, height;
    int16_t left, top;
    bool rgba;
    uint8_t *pixels;
};

bool glyph_extend(struct shaped_line *line, uint32_t extra);
bool glyph_shape(struct font_host *host, const struct banner_line *source, struct shaped_line *line);
bool glyph_rasterize(struct font_host *host, struct glyph_key key, struct glyph_bitmap *bitmap);
void glyph_fonts_close(struct font_host *host);
#endif
