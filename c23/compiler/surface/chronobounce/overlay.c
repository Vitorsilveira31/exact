// game/fixtures/chronobounce/src/overlay.rs
#if EXACT_WORLD_CHRONOBOUNCE
#include "overlay.h"
#include "../game-json.h"
#include "../game-math.h"
#include "../painter/painter.h"
#include "../painter/raster.h"
#include "../painter/blur.h"
#include "../painter/glyph.h"

#pragma STDC FP_CONTRACT OFF

struct arena {
    float left, top, size, scale;
};

struct pill {
    uint32_t x, y, width, height, pad_x, pad_y;
};

static float maximum(float a, float b) {
    return a < b ? b : a;
}

static float clamp(float value, float low, float high) {
    return value < low ? low : value > high ? high : value;
}

static struct chrono_vec2 point(struct arena a, struct chrono_vec2 p) {
    return (struct chrono_vec2){
        a.left + (p.x + CHRONOBOUNCE_ARENA_HALF) * a.scale,
        a.top + (CHRONOBOUNCE_ARENA_HALF - p.y) * a.scale,
    };
}

static struct chrono_vec2 trail_at(const struct chrono_overlay *state, uint32_t index) {
    return state->trail[(state->first + index) % CHRONOBOUNCE_TRAIL];
}

static void update_state(struct chrono_overlay *state, const struct chronobounce *world) {
    const struct chrono_orb *orb = &world->orb;
    if (!orb->active || orb->ticks_flying < state->last_orb_ticks
        || world->aim.bumper_hits < state->last_bumper_hits || world->score.shards_carried != state->last_shards)
        state->count = 0;
    if (orb->active) {
        bool append = true;
        if (state->count) {
            struct chrono_vec2 previous = trail_at(state, state->count - 1);
            float dx = previous.x - orb->pos.x, dy = previous.y - orb->pos.y;
            append = dx * dx + dy * dy >= 0.0025f;
        }
        if (append) {
            if (state->count == CHRONOBOUNCE_TRAIL) {
                state->first = (state->first + 1) % CHRONOBOUNCE_TRAIL;
                --state->count;
            }
            state->trail[(state->first + state->count) % CHRONOBOUNCE_TRAIL] = orb->pos;
            ++state->count;
        }
    }
    state->bumper_pulse = world->aim.bumper_hits > state->last_bumper_hits
        ? 1.0f : maximum(0.0f, state->bumper_pulse - 0.08f);
    state->last_orb_ticks = orb->ticks_flying;
    state->last_bumper_hits = world->aim.bumper_hits;
    state->last_shards = world->score.shards_carried;
}

static bool banner(struct game_painter *p, const struct chronobounce *world, bool large, struct glyph_doc *doc) {
    char headline[64], subline[64];
    struct game_json head = {.bytes = headline, .capacity = sizeof headline};
    struct game_json sub = {.bytes = subline, .capacity = sizeof subline};
    unsigned remaining = 0;
    for (unsigned i = 0; i < CHRONOBOUNCE_CHIMES; ++i)
        remaining += !world->chimes[i].hit;
    game_json_literal(&head, "⚡ COMBO x");
    game_json_number(&head, world->score.combo);
    game_json_literal(&head, " · SCORE ");
    game_json_number(&head, world->score.points);
    game_json_literal(&sub, "⏪ SHARDS ");
    game_json_number(&sub, world->score.shards_carried);
    game_json_literal(&sub, " · CHIMES ");
    game_json_number(&sub, remaining);
    game_json_literal(&sub, "/5");
    const struct banner_line lines[] = {
        {{headline, (uint32_t)head.length}, large ? 24.0f : 15.0f, true, 0xffd87aff, EXGL_DECO_UNDERLINE},
        {{subline, (uint32_t)sub.length}, large ? 18.0f : 12.0f, false, 0x8ce8ffff, 0},
    };
    return shape_banner_doc(p, lines, 2, large ? 6.0f : 4.0f, doc);
}

static uint32_t fit(uint64_t value, uint32_t low, uint32_t high, uint32_t span, uint32_t inset) {
    uint32_t size = value < low ? low : value > high ? high : (uint32_t)value;
    uint32_t available = span > inset + 16 ? span - inset : 16;
    return size < available ? size : available;
}

static struct arena layout(uint32_t width, uint32_t height, bool large, const struct glyph_doc *doc,
                           struct pill *pill) {
    float w = width ? (float)width : 1.0f;
    float h = height ? (float)height : 1.0f;
    float top = maximum(h * 0.14f, large ? 180.0f : 66.0f);
    float bottom = maximum(h * 0.14f, large ? 170.0f : 64.0f);
    float margin = maximum(w * 0.06f, 16.0f);
    pill->pad_x = large ? 18 : 10;
    pill->pad_y = large ? 12 : 8;
    pill->width = fit((uint64_t)doc->width + 2 * pill->pad_x + 8, large ? 380 : 196, large ? 880 : 380, width, 24);
    pill->height = fit((uint64_t)doc->height + 2 * pill->pad_y, large ? 82 : 54, large ? 128 : 88, height, 32);
    pill->x = width > pill->width ? (width - pill->width) / 2 : 0;
    uint32_t limit = height > pill->height + 8 ? height - pill->height - 8 : 0;
    pill->y = (uint32_t)top < limit ? (uint32_t)top : limit;

    float start = (float)(pill->y + pill->height) + maximum(h * 0.025f, 10.0f);
    float end = maximum(h - bottom, start + 64.0f);
    float available_w = maximum(w - 2.0f * margin, 64.0f);
    float available_h = maximum(end - start, 64.0f);
    float side = available_w < available_h ? available_w : available_h;
    float cy = start + available_h * 0.5f;
    return (struct arena){(w - side) * 0.5f, cy - side * 0.5f, side, side / (2.0f * CHRONOBOUNCE_ARENA_HALF)};
}

#define INK(r, g, b, a) ((struct paint_color){r, g, b, a})

static bool circle(struct game_painter *p, struct chrono_vec2 center, float radius, float stroke,
                   struct paint_color color) {
    struct paint_shape shape = {.kind = PAINT_CIRCLE, .x = center.x, .y = center.y, .radius = radius};
    return painter_shape(p, shape, stroke, color);
}

static bool segment(struct game_painter *p, struct chrono_vec2 from, struct chrono_vec2 to,
                    float stroke, struct paint_color color) {
    struct paint_line line = {from.x, from.y, to.x, to.y};
    struct paint_shape shape = {.kind = PAINT_LINES, .lines = &line, .count = 1};
    return painter_shape(p, shape, stroke, color);
}

static bool grid(struct game_painter *p, struct arena a) {
    struct paint_shape border = {
        .kind = PAINT_ROUND_RECT, .x = a.left, .y = a.top, .width = a.size, .height = a.size, .radius = 14,
    };
    if (!painter_shape(p, border, 0, INK(10, 17, 34, 240)))
        return false;
    struct paint_line lines[18];
    unsigned count = 0;
    for (unsigned i = 1; i < 10; ++i) {
        float offset = (i / 10.0f) * a.size;
        float x = a.left + offset, y = a.top + offset;
        lines[count++] = (struct paint_line){x, a.top + 4, x, a.top + a.size - 4};
        lines[count++] = (struct paint_line){a.left + 4, y, a.left + a.size - 4, y};
    }
    struct paint_shape grid = {.kind = PAINT_LINES, .lines = lines, .count = count};
    return painter_shape(p, grid, 1, INK(45, 86, 145, 80))
        && painter_shape(p, border, clamp(a.size * 0.018f, 4, 10), INK(56, 168, 255, 70))
        && painter_shape(p, border, clamp(a.size * 0.007f, 2, 4), INK(92, 196, 255, 235));
}

static bool launcher(struct game_painter *p, struct arena a, const struct chronobounce *world) {
    float sine, cosine;
    game_sin_cos(world->aim.angle_rad, &sine, &cosine);
    struct chrono_vec2 origin = point(a, (struct chrono_vec2){0, -4});
    struct chrono_vec2 end = point(a, (struct chrono_vec2){sine * 3.8f, -4.0f + cosine * 3.8f});
    return segment(p, origin, end, clamp(a.size * 0.008f, 2, 4.5f), INK(255, 214, 102, world->orb.active ? 110 : 225))
        && circle(p, origin, maximum(CHRONOBOUNCE_BALL_RADIUS * 1.45f * a.scale, 6), 2, INK(120, 210, 255, 180));
}

static bool bumper(struct game_painter *p, struct arena a, struct chrono_vec2 pos, float pulse) {
    struct chrono_vec2 center = point(a, pos);
    float radius = maximum(CHRONOBOUNCE_BUMPER_RADIUS * a.scale, 8);
    float halo = radius * (1.28f + 0.35f * pulse);
    return circle(p, center, halo, 0, INK(255, 80, 205, (uint8_t)(70.0f + 115.0f * pulse)))
        && circle(p, center, radius, 0, INK(176, 58, 224, 245))
        && circle(p, center, radius, clamp(a.size * 0.008f, 2, 4.5f),
                  INK(255, (uint8_t)(160.0f + 95.0f * pulse), 245, 255));
}

static bool chime(struct game_painter *p, struct arena a, const struct chrono_chime *chime) {
    struct chrono_vec2 center = point(a, chime->pos);
    float radius = maximum(CHRONOBOUNCE_CHIME_RADIUS * a.scale, 7);
    if (chime->hit)
        return circle(p, center, radius * 1.38f, 0, INK(255, 209, 102, 85))
            && circle(p, center, radius * 0.72f, 0, INK(255, 220, 120, 245))
            && circle(p, center, radius * 1.05f, clamp(a.size * 0.008f, 2, 4), INK(255, 242, 180, 255));
    struct paint_shape diamond = {.kind = PAINT_DIAMOND, .x = center.x, .y = center.y, .radius = radius * 0.42f};
    return circle(p, center, radius * 0.85f, 0, INK(32, 185, 245, 72))
        && circle(p, center, radius, clamp(a.size * 0.009f, 2.2f, 4.5f), INK(72, 238, 255, 245))
        && painter_shape(p, diamond, 0, INK(210, 252, 255, 240));
}

static bool orb(struct game_painter *p, struct arena a, struct chrono_vec2 pos, const struct chrono_overlay *state) {
    for (uint32_t i = 1; i < state->count; ++i) {
        struct chrono_vec2 from = point(a, trail_at(state, i - 1));
        struct chrono_vec2 to = point(a, trail_at(state, i));
        float fraction = (float)i / state->count;
        float stroke = maximum(CHRONOBOUNCE_BALL_RADIUS * 1.15f * a.scale * fraction, 2);
        if (!segment(p, from, to, stroke, INK(90, 235, 255, (uint8_t)(fraction * 200.0f))))
            return false;
    }
    struct chrono_vec2 center = point(a, pos);
    float radius = maximum(CHRONOBOUNCE_BALL_RADIUS * a.scale, 6);
    return circle(p, center, radius * 1.65f, 0, INK(72, 225, 255, 95))
        && circle(p, center, radius, 0, INK(125, 245, 255, 255))
        && circle(p, center, radius * 0.48f, 0, INK(255, 255, 255, 255));
}

static bool status(struct game_painter *p, struct pill pill, const struct glyph_doc *doc) {
    struct paint_shape shape = {
        .kind = PAINT_RECT, .x = pill.x, .y = pill.y, .width = pill.width, .height = pill.height,
    };
    if (pill.width >= 64 && pill.height >= 32) {
        if (!painter_blur(p, pill.x, pill.y, pill.width, pill.height, 5.0f, INK(12, 22, 48, 155)))
            return false;
    } else if (!painter_shape(p, shape, 0, INK(12, 22, 48, 215))) {
        return false;
    }
    shape.kind = PAINT_ROUND_RECT;
    shape.radius = 12.0f;
    return painter_shape(p, shape, 2.0f, INK(112, 210, 255, 225))
        && painter_glyphs(p, (float)(pill.x + pill.pad_x), (float)(pill.y + pill.pad_y), doc, INK(238, 248, 255, 255));
}

bool chronobounce_overlay(struct chrono_overlay *state, const struct chronobounce *world,
                          uint32_t width, uint32_t height, struct game_painter *painter) {
    update_state(state, world);
    if (painter) {
        bool large = width >= 900 || height > 1400;
        struct glyph_doc doc = {};
        if (!banner(painter, world, large, &doc))
            return false;
        struct pill pill;
        struct arena a = layout(width, height, large, &doc, &pill);
        if (!grid(painter, a) || !launcher(painter, a, world))
            return false;
        for (unsigned i = 0; i < CHRONOBOUNCE_BUMPERS; ++i)
            if (!bumper(painter, a, world->bumpers[i].pos, state->bumper_pulse))
                return false;
        for (unsigned i = 0; i < CHRONOBOUNCE_CHIMES; ++i)
            if (!chime(painter, a, &world->chimes[i]))
                return false;
        if (!orb(painter, a, world->orb.pos, state) || !status(painter, pill, &doc))
            return false;
    }
    if (state->frames_encoded < UINT64_MAX)
        ++state->frames_encoded;
    return true;
}
#endif
