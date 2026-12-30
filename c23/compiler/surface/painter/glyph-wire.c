// game/os-text/src/decode.rs. The bridge lends each packet for the duration of its callback.
#if !defined(__APPLE__) && (EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM)
#include "glyph-wire.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#if defined(__ANDROID__)
#include "../../android/world/product.h"
#elif defined(__wasm__) && EXACT_WORLD_VECTOR_SWARM
// game/os-text/src/wasm_ffi.rs. Imports borrow memory without re-entering the allocator.
struct world_bytes {
    const uint8_t *data;
    size_t size;
};

__attribute__((import_module("exact_os_text"), import_name("shape_line"))) extern uint32_t web_shape_line(
    const char *, uint32_t, float, uint32_t, uint8_t *, uint32_t);
__attribute__((import_module("exact_os_text"), import_name("rasterize_glyph"))) extern uint32_t
web_rasterize_glyph(uint32_t, uint16_t, float, uint8_t *, uint32_t);

static struct world_bytes web_packet(struct font_host *host, const struct banner_line *line,
                                     struct glyph_key key) {
    uint32_t wanted = 16 * 1024;
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        if (host->capacity < wanted) {
            void *packet = realloc(host->packet, wanted);
            if (!packet)
                break;
            host->packet = packet;
            host->capacity = wanted;
        }
        wanted = line ? web_shape_line(line->text.at, line->text.length, line->size, line->bold, host->packet,
                                       host->capacity)
                      : web_rasterize_glyph(key.face, key.id, key.size, host->packet, host->capacity);
        if (!wanted || wanted > 262144)
            break;
        if (wanted <= host->capacity)
            return (struct world_bytes){host->packet, wanted};
    }
    return (struct world_bytes){};
}
#endif

#if defined(__ANDROID__) || (defined(__wasm__) && EXACT_WORLD_VECTOR_SWARM)
static uint16_t read16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read32(const uint8_t *p) {
    return read16(p) | ((uint32_t)read16(p + 2) << 16);
}

static float real32(const uint8_t *p) {
    uint32_t bits = read32(p);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

struct shape_request {
    const struct banner_line *source;
    struct shaped_line *line;
    bool ok, failed;
};

static void shaped(void *context, struct world_bytes bytes) {
    struct shape_request *request = context;
    const uint8_t *p = bytes.data;
    if (!p || bytes.size < 24 || memcmp(p, "EXSL", 4) || request->ok)
        return;
    uint32_t count = read32(p + 20);
    if (count > LINE_GLYPHS || bytes.size != 24 + 20 * count)
        return;
    float ascent = real32(p + 4), descent = real32(p + 8), leading = real32(p + 12), width = real32(p + 16);
    if (!isfinite(ascent + descent + leading) || !isfinite(width)
        || ascent < 0 || descent < 0 || leading < 0 || width < 0)
        return;
    struct shaped_line *line = request->line;
    if (!glyph_extend(line, count)) {
        request->failed = true;
        return;
    }
    const struct banner_line *source = request->source;
    p += 24;
    for (uint32_t i = 0; i < count; ++i, p += 20) {
        uint32_t face = read32(p);
        bool color = read16(p + 6) & 1;
        float x = real32(p + 8), y = real32(p + 12), advance = real32(p + 16);
        if (!isfinite(x) || !isfinite(y) || !isfinite(advance) || advance < 0)
            return;
        struct shaped_glyph *g = &line->at[line->count + i];
        *g = (struct shaped_glyph){
            .key = {face, source->size, read16(p + 4)},
            .x = x, .y = y, .advance = advance,
            .color = color ? UINT32_MAX : source->color,
            .decorations = color ? 0 : source->decorations,
        };
        g->starts_run = !i || g[-1].key.face != face || g[-1].color != g->color
                        || g[-1].decorations != g->decorations;
    }
    line->count += count;
    line->width = width;
    line->baseline = fmaxf(ascent, source->size * 0.8f);
    line->height = fmaxf(ascent + descent + leading, source->size * 1.15f);
    request->ok = true;
}

struct raster_request {
    struct glyph_bitmap *bitmap;
    bool failed;
};

static void rasterized(void *context, struct world_bytes bytes) {
    struct raster_request *request = context;
    const uint8_t *p = bytes.data;
    if (!p || bytes.size < 20 || memcmp(p, "EXOG", 4) || request->bitmap->pixels)
        return;
    uint32_t w = read32(p + 4), h = read32(p + 8);
    if (w == 0 || w > GLYPH_LIMIT || h == 0 || h > GLYPH_LIMIT || p[16] > 1)
        return;
    uint32_t bpp = p[16] ? 4 : 1;
    if (bytes.size != 20 + w * h * bpp)
        return;
    uint8_t *pixels = calloc(h + 1, (w + 1) * bpp);
    if (!pixels) {
        request->failed = true;
        return;
    }
    for (uint32_t i = 0; i < h; ++i)
        memcpy(pixels + i * (w + 1) * bpp, p + 20 + i * w * bpp, w * bpp);
    *request->bitmap = (struct glyph_bitmap){w, h, (int16_t)read16(p + 12), (int16_t)read16(p + 14),
                                             p[16] != 0, pixels};
}
#endif

void glyph_fonts_close(struct font_host *host) {
#if defined(__wasm__) && EXACT_WORLD_VECTOR_SWARM
    free(host->packet);
    host->packet = nullptr;
    host->capacity = 0;
#endif
    host->android = nullptr;
}

// game/os-text/src/fallback.rs
static const uint8_t bitmap[128][7] = {
    ['0'] = {0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110},
    ['1'] = {0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},
    ['2'] = {0b01110, 0b10001, 0b00001, 0b00110, 0b01000, 0b10000, 0b11111},
    ['3'] = {0b11110, 0b00001, 0b00001, 0b01110, 0b00001, 0b00001, 0b11110},
    ['4'] = {0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010},
    ['5'] = {0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110},
    ['6'] = {0b01110, 0b10000, 0b11110, 0b10001, 0b10001, 0b10001, 0b01110},
    ['7'] = {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000},
    ['8'] = {0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110},
    ['9'] = {0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100},
    ['A'] = {0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
    ['B'] = {0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110},
    ['C'] = {0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110},
    ['D'] = {0b11100, 0b10010, 0b10001, 0b10001, 0b10001, 0b10010, 0b11100},
    ['E'] = {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111},
    ['F'] = {0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000},
    ['G'] = {0b01110, 0b10001, 0b10000, 0b10111, 0b10001, 0b10001, 0b01111},
    ['H'] = {0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001},
    ['I'] = {0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110},
    ['J'] = {0b00111, 0b00010, 0b00010, 0b00010, 0b10010, 0b10010, 0b01100},
    ['K'] = {0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001},
    ['L'] = {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111},
    ['M'] = {0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001},
    ['N'] = {0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001},
    ['O'] = {0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110},
    ['P'] = {0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000},
    ['Q'] = {0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101},
    ['R'] = {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001},
    ['S'] = {0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110},
    ['T'] = {0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100},
    ['U'] = {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110},
    ['V'] = {0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100},
    ['W'] = {0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b11011, 0b10001},
    ['X'] = {0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001},
    ['Y'] = {0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100},
    ['Z'] = {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111},
    [':'] = {0b00000, 0b00100, 0b00100, 0b00000, 0b00100, 0b00100, 0b00000},
    ['-'] = {0b00000, 0b00000, 0b00000, 0b11111, 0b00000, 0b00000, 0b00000},
    ['+'] = {0b00000, 0b00100, 0b00100, 0b11111, 0b00100, 0b00100, 0b00000},
    ['/'] = {0b00001, 0b00010, 0b00010, 0b00100, 0b01000, 0b01000, 0b10000},
    ['.'] = {0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b01100, 0b01100},
    ['%'] = {0b11001, 0b11010, 0b00010, 0b00100, 0b01000, 0b01011, 0b10011},
    ['|'] = {0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100},
    ['!'] = {0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00000, 0b00100},
};

static unsigned scale_for_size(float size) {
    return size >= 24 ? 3 : size >= 14 ? 2 : 1;
}

static uint16_t simplified(uint32_t ch) {
    switch (ch) {
    case 0x26a1: return 0xe000;
    case 0x1f525: return 0xe001;
    case 0x1f6e1: return 0xe002;
    case 0x2605:
    case 0x2b50: return 0xe003;
    case 0xb7:
    case 0x2022: return '.';
    default:
        if (ch >= 'a' && ch <= 'z')
            ch -= 'a' - 'A';
        return ch < 128 && memcmp(bitmap[ch], (const uint8_t[7]){}, 7) ? (uint16_t)ch : 0;
    }
}

static bool fallback(const struct banner_line *source, struct shaped_line *line) {
    const uint8_t *bytes = (const uint8_t *)source->text.at;
    uint32_t first = line->count;
    unsigned scale = scale_for_size(source->size);
    float advance = 6 * scale, badge = fminf(28, fmaxf(16, source->size * 1.15f));
    line->baseline = fmaxf(7.5f * scale, source->size * 0.8f);
    line->height = fmaxf(9.5f * scale, source->size * 1.2f);
    line->width = 0;
    for (uint32_t i = 0; i < source->text.length;) {
        uint32_t ch = bytes[i++];
        if (ch >= 128) {
            uint32_t more = ch >= 240 ? 3 : ch >= 224 ? 2 : 1;
            if (more > source->text.length - i)
                return false;
            ch &= 63u >> more;
            while (more--)
                ch = (ch << 6) | (bytes[i++] & 63);
        }
        if (ch == ' ')
            line->width += advance * 0.7f;
        uint16_t id = simplified(ch);
        if (!id)
            continue;
        if (line->count - first >= LINE_GLYPHS || !glyph_extend(line, 1))
            return false;
        bool color = id >= 0xe000;
        struct shaped_glyph *g = &line->at[line->count++];
        *g = (struct shaped_glyph){
            .key = {color, source->size, id},
            .x = line->width, .advance = color ? badge : advance,
            .color = color ? UINT32_MAX : source->color,
            .decorations = color ? 0 : source->decorations,
            .starts_run = line->count == first + 1 || g[-1].key.face != color,
        };
        line->width += g->advance;
    }
    return true;
}

bool glyph_shape(struct font_host *host, const struct banner_line *source, struct shaped_line *line) {
#if defined(__ANDROID__)
    const struct world_callbacks *cb = host->android;
    if (cb && cb->shape) {
        struct shape_request request = {source, line, false, false};
        struct world_bytes text = {(const uint8_t *)source->text.at, source->text.length};
        uint32_t before = line->count;
        if (cb->shape(cb->context, text, source->size, source->bold, &request, shaped) && request.ok)
            return true;
        if (request.failed)
            return false;
        line->count = before;
    }
#elif defined(__wasm__) && EXACT_WORLD_VECTOR_SWARM
    struct shape_request request = {source, line, false, false};
    shaped(&request, web_packet(host, source, (struct glyph_key){}));
    if (request.ok || request.failed)
        return request.ok;
#else
    (void)host;
#endif
    return fallback(source, line);
}

static struct paint_color badge_pixel(uint16_t id, float x, float y) {
    float r = sqrtf(x * x + y * y);
    if (id == 0xe000 && r <= 7.2f) {
        if (fabsf(x + y * 0.45f) < 1.8f && fabsf(y) < 5.2f)
            return (struct paint_color){255, 232, 68, 255};
        return (struct paint_color){225, 45, 155, 235};
    }
    if (id == 0xe001) {
        float fx = x * 1.15f, fy = y - 0.8f, flame = fx * fx + fy * fy;
        if (flame <= 14 && y > -1)
            return (struct paint_color){255, 245, 110, 255};
        if (flame <= 28)
            return (struct paint_color){255, 140, 24, 255};
        if (flame <= 46)
            return (struct paint_color){235, 52, 36, 240};
    }
    if (id == 0xe002 && r <= 7.2f) {
        if (r < 2.8f)
            return (struct paint_color){255, 255, 255, 255};
        if (fabsf(r - 5.2f) < 1.3f)
            return (struct paint_color){45, 240, 255, 255};
        return (struct paint_color){18, 95, 190, 230};
    }
    if (id == 0xe003 && fabsf(x) + fabsf(y) <= 6.8f) {
        if (fabsf(x) + fabsf(y) <= 2.6f)
            return (struct paint_color){255, 255, 255, 255};
        return (struct paint_color){255, 198, 42, 255};
    }
    return (struct paint_color){};
}

bool glyph_rasterize(struct font_host *host, struct glyph_key key, struct glyph_bitmap *out) {
#if defined(__ANDROID__)
    const struct world_callbacks *cb = host->android;
    if (cb && cb->glyph) {
        struct raster_request req = {out, false};
        if (!cb->glyph(cb->context, key.face, key.id, key.size, &req, rasterized)) {
            free(out->pixels);
            *out = (struct glyph_bitmap){};
        }
        return !req.failed;
    }
#elif defined(__wasm__) && EXACT_WORLD_VECTOR_SWARM
    struct raster_request req = {out, false};
    rasterized(&req, web_packet(host, nullptr, key));
    return !req.failed;
#else
    (void)host;
#endif
    bool color = key.face == 1;
    if (!color && key.id >= 128)
        return true;
    unsigned scale = scale_for_size(key.size);
    uint32_t w = color ? 16 : 5 * scale, h = color ? 16 : 7 * scale;
    uint8_t *pixels = calloc((w + 1) * (h + 1), color ? 4 : 1);
    if (!pixels)
        return false;
    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            uint32_t pos = y * (w + 1) + x;
            if (color) {
                struct paint_color ink = badge_pixel(key.id, x - 7.5f, y - 7.5f);
                pixels[4 * pos] = (ink.r * ink.a + 127) / 255;
                pixels[4 * pos + 1] = (ink.g * ink.a + 127) / 255;
                pixels[4 * pos + 2] = (ink.b * ink.a + 127) / 255;
                pixels[4 * pos + 3] = ink.a;
            } else if ((bitmap[key.id][y / scale] >> (4 - x / scale)) & 1) {
                pixels[pos] = 255;
            }
        }
    }
    *out = (struct glyph_bitmap){w, h, 0, (int16_t)h, color, pixels};
    return true;
}
#endif
