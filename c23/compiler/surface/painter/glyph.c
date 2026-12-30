// gpu/painter/src/glyph.rs and game/os-text/src/lib.rs. Banner layout stays in memory.
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM
#include "glyph-wire.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { GLYPH_MEMO = 512, SHELVES = GLYPH_DIM / 16 };

struct placement {
    struct glyph_key key;
    uint16_t x, y, width, height;
    int16_t left, top;
    uint8_t shelf;
    bool used, rgba;
};

struct shelf {
    uint32_t y, height, cursor;
    uint64_t submission, use;
};

struct glyph_atlas {
    struct shelf shelves[SHELVES];
    uint32_t count, bottom;
    uint64_t clock;
};

struct glyph_cache {
    struct font_host host;
    struct glyph_atlas atlas[2];
    struct placement memo[GLYPH_MEMO];
    uint32_t next, generation;
    struct shaped_line text;
};

static struct glyph_cache *cache_for(struct game_painter *p) {
    if (!p->glyphs)
        p->glyphs = calloc(1, sizeof *p->glyphs);
    return p->glyphs;
}

struct game_text painter_glyph_backend(const struct game_painter *p) {
#if defined(__APPLE__)
    (void)p;
    return GAME_TEXT("CoreText");
#elif defined(__wasm__) && EXACT_WORLD_VECTOR_SWARM
    (void)p;
    return GAME_TEXT("WebCanvas2D");
#else
    return p->glyphs && p->glyphs->host.android ? GAME_TEXT("AndroidCanvas") : GAME_TEXT("Fallback");
#endif
}

void painter_glyph_close(struct glyph_cache *cache) {
    if (cache) {
        glyph_fonts_close(&cache->host);
        free(cache->text.at);
        free(cache);
    }
}

#if defined(__ANDROID__)
bool painter_glyph_android(struct game_painter *p, const struct world_callbacks *host) {
    struct glyph_cache *cache = cache_for(p);
    if (!cache || !host)
        return false;
    if (cache->host.android != host) {
        cache->host.android = host;
        memset(cache->memo, 0, sizeof cache->memo);
    }
    return true;
}
#endif

bool glyph_extend(struct shaped_line *line, uint32_t extra) {
    if (extra > LINE_GLYPHS || line->count > UINT32_MAX - extra)
        return false;
    uint32_t need = line->count + extra;
    if (need <= line->capacity)
        return true;
    uint32_t capacity = need < 128 ? 128 : need;
    struct shaped_glyph *at = realloc(line->at, (size_t)capacity * sizeof *at);
    if (!at)
        return false;
    line->at = at;
    line->capacity = capacity;
    return true;
}

bool shape_banner_doc(struct game_painter *p, const struct banner_line *lines, uint32_t count, float gap,
                      struct glyph_doc *doc) {
    struct glyph_cache *cache = cache_for(p);
    if (!cache)
        return false;
    struct shaped_line *line = &cache->text;
    line->count = 0;
    if (!isfinite(gap) || gap < 0)
        gap = 4;
    float width = 0, height = 0, y = 0;
    for (uint32_t i = 0; i < count; ++i) {
        struct banner_line source = lines[i];
        if (!isfinite(source.size) || source.size <= 0)
            source.size = 16;
        uint32_t first = line->count;
        if (!glyph_shape(&cache->host, &source, line))
            return false;
        for (uint32_t j = first; j < line->count; ++j)
            line->at[j].baseline = y + line->baseline;
        width = fmaxf(width, line->width);
        height = y + line->height;
        y += line->height + gap;
    }
    if (!(width >= 0 && width < 0x1p32f && height >= 0 && height < 0x1p32f))
        return false;
    *doc = (struct glyph_doc){(uint32_t)ceilf(width), count ? (uint32_t)ceilf(height) : 44,
                              line->at, line->count};
    return true;
}

static uint32_t quantize(uint32_t h) {
    static const uint8_t heights[] = {16, 24, 32, 48, 64, 96, 128};
    for (size_t i = 0; i < sizeof heights; ++i)
        if (h <= heights[i])
            return heights[i];
    return h > 224 ? GLYPH_LIMIT : ((h + 31) & ~31u);
}

static void forget(struct glyph_cache *cache, bool rgba, int index) {
    for (size_t i = 0; i < GLYPH_MEMO; ++i) {
        struct placement *entry = &cache->memo[i];
        if (entry->rgba == rgba && (index < 0 || entry->shelf == index))
            entry->used = false;
    }
}

static struct shelf *reserve(struct glyph_cache *cache, const struct glyph_bitmap *bmp, uint64_t submission) {
    struct glyph_atlas *atlas = &cache->atlas[bmp->rgba];
    uint32_t height = quantize(bmp->height);
    struct shelf *victim = nullptr;
    bool busy = false;
    for (uint32_t i = 0; i < atlas->count; ++i) {
        struct shelf *s = &atlas->shelves[i];
        if (s->height >= bmp->height && s->height <= height && s->cursor + bmp->width + 1 <= GLYPH_DIM)
            return s;
        // Both slots can still reference texture coordinates from the current or previous submission.
        if (s->submission >= submission || submission - s->submission < 2) {
            busy = true;
            continue;
        }
        if (s->height >= bmp->height && (!victim || s->height < victim->height
            || (s->height == victim->height && s->use < victim->use)))
            victim = s;
    }
    if (atlas->bottom + height + 2 > GLYPH_DIM) {
        if (victim) {
            forget(cache, bmp->rgba, (int)(victim - atlas->shelves));
            victim->cursor = 1;
            return victim;
        }
        if (busy)
            return nullptr;
        forget(cache, bmp->rgba, -1);
        *atlas = (struct glyph_atlas){};
    }
    struct shelf *s = &atlas->shelves[atlas->count++];
    *s = (struct shelf){.y = atlas->bottom + 1, .height = height, .cursor = 1};
    atlas->bottom += height + 1;
    return s;
}

static bool place(struct game_painter *p, struct glyph_key key, struct placement **out) {
    struct glyph_cache *cache = p->glyphs;
    uint64_t submission = p->frame->submission;
    for (uint32_t i = 0; i < GLYPH_MEMO; ++i) {
        struct placement *entry = &cache->memo[i];
        if (!entry->used || entry->key.id != key.id || entry->key.face != key.face || entry->key.size != key.size)
            continue;
        if (entry->width) {
            struct glyph_atlas *atlas = &cache->atlas[entry->rgba];
            struct shelf *s = &atlas->shelves[entry->shelf];
            s->submission = submission;
            s->use = ++atlas->clock;
        }
        *out = entry;
        return true;
    }
    struct glyph_bitmap bitmap = {};
    if (!glyph_rasterize(&cache->host, key, &bitmap))
        return false;
    struct placement placed = {.used = true, .key = key};
    if (bitmap.pixels) {
        struct shelf *s = reserve(cache, &bitmap, submission);
        struct game_rect rect = {s ? s->cursor : 0, s ? s->y : 0, bitmap.width + 1, bitmap.height + 1};
        uint32_t stride = rect.width * (bitmap.rgba ? 4 : 1);
        bool uploaded = s && painter_glyph_upload(p, bitmap.rgba, rect, bitmap.pixels, stride);
        free(bitmap.pixels);
        if (!uploaded)
            return false;
        struct glyph_atlas *atlas = &cache->atlas[bitmap.rgba];
        placed.shelf = (uint8_t)(s - atlas->shelves);
        placed.x = rect.x;
        placed.y = rect.y;
        placed.width = bitmap.width;
        placed.height = bitmap.height;
        placed.left = bitmap.left;
        placed.top = bitmap.top;
        placed.rgba = bitmap.rgba;
        s->cursor += rect.width;
        s->submission = submission;
        s->use = ++atlas->clock;
    }
    *out = &cache->memo[cache->next++ % GLYPH_MEMO];
    **out = placed;
    return true;
}

static bool decorate(struct game_painter *p, float left, float right, float at, float size, struct paint_color color) {
    float x = floorf(left), y = roundf(at);
    float end = x + ceilf(right - left);
    float height = roundf(fminf(4, fmaxf(1, size / 14)));
    float limit = fminf(end, p->frame->width);
    if (x >= limit || limit <= 0 || y >= p->frame->height || y + height <= 0)
        return true;
    uint32_t start = (uint32_t)fmaxf(0, x);
    uint32_t top = (uint32_t)fmaxf(0, y);
    uint32_t bottom = (uint32_t)fminf(y + height, p->frame->height);
    painter_shape_start(p);
    for (uint32_t row = top; row < bottom; ++row)
        if (!painter_span(p, start, row, (uint32_t)limit - start, nullptr, color))
            return false;
    return true;
}

static struct paint_color tint(uint32_t rgba, struct paint_color fallback) {
    if (!rgba)
        return fallback;
    return (struct paint_color){rgba >> 24, rgba >> 16, rgba >> 8, rgba};
}

bool painter_glyphs(struct game_painter *p, float x, float y, const struct glyph_doc *doc,
                    struct paint_color color) {
    struct glyph_cache *cache = p->glyphs;
    if (!cache || !p->frame || !isfinite(x) || !isfinite(y))
        return false;
    if (cache->generation != p->frame->generation) {
        memset(cache->atlas, 0, sizeof cache->atlas);
        memset(cache->memo, 0, sizeof cache->memo);
        cache->generation = p->frame->generation;
    }
    for (uint32_t i = 0; i < doc->count; ++i) {
        const struct shaped_glyph *g = &doc->glyphs[i];
        struct paint_color ink = tint(g->color, color);
        if (!ink.a)
            continue;
        struct placement *cached;
        if (!place(p, g->key, &cached))
            return false;
        if (!cached->width)
            continue;
        float sx = floorf(x + g->x + cached->left);
        float sy = floorf(y + g->baseline + g->y - cached->top);
        uint32_t origin = (uint32_t)cached->x | ((uint32_t)cached->y << 16);
        if (!painter_glyph_instance(p, cached->rgba, sx, sy, cached->width, cached->height, origin, ink))
            return false;
    }
    for (uint32_t i = 0; i < doc->count;) {
        const struct shaped_glyph *run = &doc->glyphs[i];
        float size = fmaxf(1, run->key.size);
        float left = INFINITY, right = -INFINITY;
        do {
            const struct shaped_glyph *g = &doc->glyphs[i++];
            left = fminf(left, x + g->x);
            right = fmaxf(right, x + g->x + (g->advance > 0 ? g->advance : size * 0.6f));
        } while (i < doc->count && !doc->glyphs[i].starts_run);
        struct paint_color ink = tint(run->color, color);
        if (!ink.a || !isfinite(left) || !isfinite(right) || right <= left)
            continue;
        float base = y + run->baseline;
        if ((run->decorations & EXGL_DECO_UNDERLINE)
            && !decorate(p, left, right, base + fmaxf(1, size * 0.12f), size, ink))
            return false;
        if ((run->decorations & EXGL_DECO_LINE_THROUGH)
            && !decorate(p, left, right, base - size * 0.30f, size, ink))
            return false;
    }
    return true;
}
#endif
