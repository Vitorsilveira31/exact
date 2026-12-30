// gpu/cells/src/{atlas,lib}.rs
#ifndef COMPILER_SURFACE_ATLAS_H
#define COMPILER_SURFACE_ATLAS_H
#include "terminal.h"

struct terminal_fonts;
struct terminal_cache;

struct terminal_bitmap {
    uint32_t width, height;
    int32_t left, top;
    bool color;
    uint8_t *pixels;
};
struct terminal_atlas {
    const uint8_t *pixels;
    uint32_t width, height;
    uint64_t revision;
#if defined(__wasm__)
    const struct atlas *updates;
#endif
};
struct terminal_grid {
    const struct surface_cell *cells;
    struct terminal_atlas alpha, color;
#if defined(__wasm__)
    const bool *changed;
#endif
};

// Each host supplies its rasterizer. The atlas frees the returned bitmap after copying it.
bool terminal_rasterize(struct terminal_fonts *fonts, const char *utf8, size_t length, float size,
                        uint16_t weight, bool italic, struct terminal_bitmap *out);
void terminal_cache_drop(struct terminal_cache *cache);
bool terminal_cache_prepare(struct terminal_cache **cache, struct terminal_fonts *fonts,
                            const struct surface_terminal_frame *frame, struct terminal_grid *out);
#if defined(__wasm__)
bool terminal_atlas_each(const struct terminal_atlas *atlas, void *context,
                         bool (*write)(void *, uint32_t x, uint32_t y, uint32_t width,
                                       uint32_t height, uint32_t pitch, const uint8_t *pixels));
#endif
#endif
