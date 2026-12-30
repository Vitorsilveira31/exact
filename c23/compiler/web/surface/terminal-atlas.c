// gpu/surface/web/src/glyphs.rs (LLP 1009 D11)
#if EXACT_WORLD_TERMINAL && defined(__wasm__)
#include "terminal-atlas.h"
#include "terminal-runtime.h"

#define CANVAS(name) __attribute__((import_module("exact_surface"), import_name(#name)))
CANVAS(metrics)
void canvas_metrics(const char *family, size_t length, uint32_t weight, uint32_t italic,
                    float size, float out[3]);
CANVAS(rasterize)
size_t canvas_rasterize(const char *cluster, size_t cluster_length, const char *family, size_t length,
                        uint32_t weight, uint32_t italic, float size, int32_t out[5]);
CANVAS(pixels)
void canvas_pixels(uint8_t *out);

static const char family[] = "ui-monospace";

bool terminal_metrics(float font_size, float out[3]) {
    if (!(font_size > 0) || !__builtin_isfinite(font_size))
        return false;
    canvas_metrics(family, sizeof family - 1, 400, 0, font_size, out);
    return __builtin_isfinite(out[0]) && __builtin_isfinite(out[1]) && __builtin_isfinite(out[2]);
}

bool terminal_rasterize(struct terminal_fonts *fonts, const char *utf8, size_t length, float size,
                        uint16_t weight, bool italic, struct terminal_bitmap *out) {
    (void)fonts;
    *out = (struct terminal_bitmap){};
    int32_t image[5] = {};
    size_t bytes = canvas_rasterize(utf8, length, family, sizeof family - 1, weight, italic, size, image);
    if (image[0] < 0 || image[1] < 0 || bytes != (uint64_t)image[0] * image[1] * (image[4] ? 4 : 1))
        return false;
    if (!bytes)
        return true;
    uint8_t *pixels = malloc(bytes);
    if (!pixels)
        return false;
    canvas_pixels(pixels);
    *out = (struct terminal_bitmap){(uint32_t)image[0], (uint32_t)image[1], image[2], image[3],
                                    image[4] != 0, pixels};
    return true;
}

bool terminal_grid_prepare(struct terminal_cache **cache, const struct surface_terminal_frame *frame,
                           struct terminal_grid *out) {
    return terminal_cache_prepare(cache, nullptr, frame, out);
}
#endif
