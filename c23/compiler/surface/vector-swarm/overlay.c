// game/fixtures/vector-swarm/src/overlay.rs. Draw on the picture after the drone pass.
#if EXACT_WORLD_VECTOR_SWARM
#include "overlay.h"
#include "../game-json.h"
#include "../painter/blur.h"
#include "../painter/glyph.h"
#include "../painter/raster.h"
#include <math.h>

#pragma STDC FP_CONTRACT OFF

#define INK(r, g, b, a) ((struct paint_color){r, g, b, a})

static bool ring(struct game_painter *p, float x, float y, float radius, float stroke,
                 struct paint_color color) {
    struct paint_shape shape = {.kind = PAINT_CIRCLE, .x = x, .y = y, .radius = radius};
    return painter_shape(p, shape, stroke, color);
}

static bool ship(struct game_painter *p, float x, float y, float radius, struct paint_color color) {
    struct paint_shape shape = {
        .kind = PAINT_DIAMOND, .x = x, .y = y, .width = 2 * (radius * 0.82f), .radius = radius};
    return painter_shape(p, shape, 0, color);
}

static bool arena_shapes(struct game_painter *p, const struct vector_swarm_arena *arena) {
    float w = (float)p->frame->width, h = (float)p->frame->height;
    float cx = w * 0.5f, cy = h * 0.5f, aspect = w / h;
    float side = fminf(w, h), unit = side * 0.5f, radius = VECTOR_SWARM_RADIUS * unit;
    if (!ring(p, cx, cy, radius, fmaxf(side * 0.006f, 2), INK(40, 210, 255, 185))
        || !ring(p, cx, cy, radius * 0.52f, fmaxf(side * 0.003f, 1.5f), INK(120, 80, 255, 120)))
        return false;

    float nx = aspect > 1 ? arena->player_x / aspect : arena->player_x;
    float ny = aspect > 1 ? arena->player_y : arena->player_y * aspect;
    float x = cx + nx * w * 0.5f, y = cy + ny * h * 0.5f;
    float pulse = arena->pulse_radius * unit;
    if (arena->pulse_alpha > 0.02f && pulse > 4) {
        uint8_t alpha = (uint8_t)fminf(255, arena->pulse_alpha * 240.0f);
        if (!ring(p, x, y, pulse, fmaxf(side * 0.012f, 3), INK(255, 75, 215, alpha)))
            return false;
    }
    float size = fmaxf(side * 0.036f, 10);
    return ship(p, x, y, size, INK(35, 235, 255, 255))
           && ship(p, x, y, size * 0.52f, INK(255, 255, 255, 255));
}

static uint32_t clamp_size(uint64_t value, uint32_t low, uint32_t high) {
    return value < low ? low : value > high ? high : (uint32_t)value;
}

static bool banner(struct game_painter *p, const struct vector_swarm_arena *arena,
                   const struct vector_swarm_telemetry *telemetry) {
    uint32_t w = p->frame->width, h = p->frame->height;
    bool large = w >= 900 || h > 1400, blur = arena->blur_enabled;
    uint32_t pad_x = large ? 18 : 12, pad_y = large ? 14 : 10;
    char title[96], detail[96];
    struct game_json head = {.bytes = title, .capacity = sizeof title};
    game_json_literal(&head, "⚡ VECTOR SWARM · W");
    game_json_number(&head, arena->wave);
    game_json_literal(&head, " · SCORE ");
    game_json_number(&head, arena->score);
    struct game_json sub = {.bytes = detail, .capacity = sizeof detail};
    game_json_literal(&sub, telemetry->indirect_active ? "🛡️ IND · " : "🛡️ DIR · ");
    game_json_number(&sub, telemetry->last_visible_drones);
    game_json_literal(&sub, blur ? " DRONES · 🔥 BLUR ON" : " DRONES · 🔥 BLUR OFF");
    if (head.length > sizeof title || sub.length > sizeof detail)
        return false;
    const struct banner_line lines[] = {
        {{title, (uint32_t)head.length}, large ? 26.0f : 18.0f, true, 0xeaf8ffff, EXGL_DECO_UNDERLINE},
        {{detail, (uint32_t)sub.length},
         large ? 20.0f : 14.0f,
         false,
         0x78e6ffff,
         blur ? 0 : EXGL_DECO_LINE_THROUGH},
    };
    struct glyph_doc doc;
    if (!shape_banner_doc(p, lines, 2, large ? 8 : 5, &doc))
        return false;
    uint32_t x = clamp_size((uint32_t)((float)w * 0.06f), 0, w > 16 ? w - 16 : 0);
    uint32_t y = clamp_size((uint32_t)((float)h * 0.08f), h > 1400 ? 160 : 20, UINT32_MAX);
    y = clamp_size(y, 0, h > 16 ? h - 16 : 0);
    uint32_t width = clamp_size((uint64_t)doc.width + 2 * pad_x + 8, large ? 420 : 220, large ? 940 : 440);
    uint32_t height = clamp_size((uint64_t)doc.height + 2 * pad_y, large ? 92 : 68, large ? 140 : 104);
    width = clamp_size(width, 0, w - x > 24 ? w - x - 8 : 16);
    height = clamp_size(height, 0, h - y);
    struct paint_shape panel = {
        .kind = PAINT_RECT, .x = (float)x, .y = (float)y, .width = (float)width, .height = (float)height};
    if (blur && width >= 64 && height >= 32) {
        if (!painter_blur(p, x, y, width, height, 5, INK(12, 20, 46, 150)))
            return false;
    } else if (!painter_shape(p, panel, 0, INK(12, 20, 46, 210))) {
        return false;
    }
    panel.kind = PAINT_ROUND_RECT;
    panel.radius = 10;
    return painter_shape(p, panel, 2, INK(65, 225, 255, 220))
           && painter_glyphs(p, (float)(x + pad_x), (float)(y + pad_y), &doc, INK(235, 248, 255, 255));
}

void swarm_overlay_drop(struct swarm_overlay *overlay) {
    painter_close(&overlay->painter);
}

#if defined(__ANDROID__)
void swarm_overlay_android(struct swarm_overlay *overlay, const struct world_callbacks *callbacks) {
    overlay->callbacks = callbacks;
}
#endif

const char *swarm_overlay_draw(struct swarm_overlay *overlay, const struct vector_swarm *simulation,
                               struct game_frame *frame, struct game_view view,
                               struct vector_swarm_telemetry *telemetry) {
    struct game_painter *p = &overlay->painter;
    if (view.width != frame->width || view.height != frame->height || !painter_begin(p, frame))
        return "vector-swarm painter setup failed";
#if defined(__ANDROID__)
    if (overlay->callbacks && !painter_glyph_android(p, overlay->callbacks))
        return "vector-swarm glyph bridge failed";
#endif
    if (!arena_shapes(p, &simulation->arena) || !banner(p, &simulation->arena, telemetry) || !painter_end(p))
        return "vector-swarm painter encode failed";
    if (telemetry->frames_encoded != UINT64_MAX)
        ++telemetry->frames_encoded;
    telemetry->painter_ready = p->ready;
    telemetry->painter_charged_kib = painter_charged_kib(p);
    telemetry->glyph_backend = painter_glyph_backend(p);
    return nullptr;
}
#endif
