// game/os-text/src/apple_glyphs.rs and apple_ffi.rs (LLP 1009 D11)
#if EXACT_WORLD_TERMINAL
#include "glyphs.h"
#include <CoreText/CoreText.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_FONTS = 16, MAX_PIXELS = 2048 };

struct terminal_face {
    float size;
    uint16_t weight;
    bool italic;
    CTFontRef font;
    struct terminal_metrics metrics;
    bool measured;
};

struct terminal_fonts {
    struct terminal_cache *cache;
    CGColorSpaceRef gray, rgb;
    struct terminal_face faces[MAX_FONTS];
    unsigned count;
};

struct terminal_fonts *terminal_fonts_new(void) {
    struct terminal_fonts *fonts = calloc(1, sizeof *fonts);
    if (!fonts)
        return nullptr;
    fonts->gray = CGColorSpaceCreateDeviceGray();
    fonts->rgb = CGColorSpaceCreateDeviceRGB();
    if (!fonts->gray || !fonts->rgb) {
        terminal_fonts_free(fonts);
        return nullptr;
    }
    return fonts;
}

void terminal_fonts_free(struct terminal_fonts *fonts) {
    if (!fonts)
        return;
    for (unsigned i = 0; i < fonts->count; ++i)
        CFRelease(fonts->faces[i].font);
    if (fonts->gray)
        CGColorSpaceRelease(fonts->gray);
    if (fonts->rgb)
        CGColorSpaceRelease(fonts->rgb);
    terminal_cache_drop(fonts->cache);
    free(fonts);
}

static CGFloat system_weight(uint16_t css) {
    static const CGFloat stops[] = {-.8, -.6, -.4, 0, .23, .3, .4, .56, .62};
    CGFloat place = (css < 100 ? 100 : css > 900 ? 900 : css) / 100.0 - 1.0;
    unsigned low = (unsigned)place;
    unsigned high = low < 8 ? low + 1 : low;
    return stops[low] + (stops[high] - stops[low]) * (place - low);
}

// The terminal uses ui-monospace. UIKit supplies the system's fixed-pitch font.
void *objc_getClass(const char *name);
void *sel_registerName(const char *name);
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *);
CTFontRef terminal_send_font(void *, const void *, CGFloat, CGFloat) __asm__("_objc_msgSend");

static struct terminal_face *terminal_face(struct terminal_fonts *fonts, float size, uint16_t weight, bool italic) {
    if (!fonts)
        return nullptr;
    size = size > 0 ? fminf(size, 1024) : 1;
    for (unsigned i = 0; i < fonts->count; ++i) {
        struct terminal_face *face = &fonts->faces[i];
        if (face->size == size && face->weight == weight && face->italic == italic)
            return face;
    }
    void *pool = objc_autoreleasePoolPush();
    CTFontRef font = terminal_send_font(objc_getClass("UIFont"),
                                        sel_registerName("monospacedSystemFontOfSize:weight:"),
                                        size, system_weight(weight));
    if (font)
        CFRetain(font);
    objc_autoreleasePoolPop(pool);
    if (!font)
        return nullptr;
    if (italic) {
        CTFontRef slanted = CTFontCreateCopyWithSymbolicTraits(font, size, nullptr,
                                                              kCTFontItalicTrait, kCTFontItalicTrait);
        if (slanted) {
            CFRelease(font);
            font = slanted;
        }
    }
    if (fonts->count == MAX_FONTS) {
        CFRelease(fonts->faces[0].font);
        --fonts->count;
        memmove(fonts->faces, fonts->faces + 1, fonts->count * sizeof *fonts->faces);
    }
    struct terminal_face *face = &fonts->faces[fonts->count++];
    *face = (struct terminal_face){.size = size, .weight = weight, .italic = italic, .font = font};
    return face;
}

static CTLineRef layout(CTFontRef font, const char *utf8, size_t length) {
    if (!font || !utf8 || length > INTPTR_MAX)
        return nullptr;
    CFStringRef text = CFStringCreateWithBytes(nullptr, (const UInt8 *)utf8, (CFIndex)length,
                                               kCFStringEncodingUTF8, false);
    if (!text)
        return nullptr;
    const void *key = kCTFontAttributeName;
    const void *value = font;
    CFDictionaryRef attributes = CFDictionaryCreate(nullptr, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
                                                    &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef string = attributes ? CFAttributedStringCreate(nullptr, text, attributes) : nullptr;
    CFRelease(text);
    if (attributes)
        CFRelease(attributes);
    if (!string)
        return nullptr;
    CTLineRef line = CTLineCreateWithAttributedString(string);
    CFRelease(string);
    return line;
}

struct terminal_metrics terminal_metrics(struct terminal_fonts *fonts, float size, uint16_t weight, bool italic) {
    struct terminal_face *face = terminal_face(fonts, size, weight, italic);
    if (!face)
        return (struct terminal_metrics){};
    if (face->measured)
        return face->metrics;
    CTFontRef font = face->font;
    struct terminal_metrics metrics = {.ascent = (float)CTFontGetAscent(font),
                                       .descent = (float)CTFontGetDescent(font)};
    CTLineRef zero = layout(font, "0", 1);
    if (zero) {
        metrics.advance = (float)CTLineGetTypographicBounds(zero, nullptr, nullptr, nullptr);
        CFRelease(zero);
        face->metrics = metrics;
        face->measured = true;
    }
    return metrics;
}

struct glyph_run {
    CTFontRef font;
    CFIndex count;
    CGGlyph *glyphs;
    CGPoint *positions;
};

struct ink_bounds {
    CGFloat left, bottom, right, top;
    bool ink, color;
};

static void extend_ink(struct ink_bounds *ink, CGRect box, CGPoint at) {
    CGFloat x = box.origin.x + at.x, y = box.origin.y + at.y;
    CGFloat right = x + box.size.width, top = y + box.size.height;
    if (box.size.width <= 0 || box.size.height <= 0
        || !isfinite(x) || !isfinite(y) || !isfinite(right) || !isfinite(top))
        return;
    ink->left = ink->ink ? fmin(ink->left, x) : x;
    ink->bottom = ink->ink ? fmin(ink->bottom, y) : y;
    ink->right = ink->ink ? fmax(ink->right, right) : right;
    ink->top = ink->ink ? fmax(ink->top, top) : top;
    ink->ink = true;
}

static bool place_run(CTRunRef run, CTFontRef base, struct glyph_run *placed, struct ink_bounds *ink) {
    CFIndex count = CTRunGetGlyphCount(run);
    if (count <= 0)
        return true;
    CFDictionaryRef attributes = CTRunGetAttributes(run);
    CTFontRef font = attributes ? CFDictionaryGetValue(attributes, kCTFontAttributeName) : nullptr;
    if (!font)
        font = base;
    CFStringRef name = CTFontCopyPostScriptName(font);
    if (name) {
        bool missing = CFStringHasSuffix(name, CFSTR("LastResort"));
        if (CFStringFind(name, CFSTR("emoji"), kCFCompareCaseInsensitive).location != kCFNotFound)
            ink->color = true;
        CFRelease(name);
        if (missing)
            return false;
    }
    if (CTFontGetSymbolicTraits(font) & kCTFontColorGlyphsTrait)
        ink->color = true;
    placed->font = font;
    placed->count = count;
    placed->glyphs = calloc((size_t)count, sizeof(CGGlyph));
    placed->positions = calloc((size_t)count, sizeof(CGPoint));
    if (!placed->glyphs || !placed->positions)
        return false;
    CTRunGetGlyphs(run, CFRangeMake(0, 0), placed->glyphs);
    CTRunGetPositions(run, CFRangeMake(0, 0), placed->positions);
    for (CFIndex i = 0; i < count; ++i)
        if (!placed->glyphs[i])
            return false;
    CGRect *boxes = calloc((size_t)count, sizeof *boxes);
    if (!boxes)
        return false;
    CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationDefault, placed->glyphs, boxes, count);
    for (CFIndex i = 0; i < count; ++i)
        extend_ink(ink, boxes[i], placed->positions[i]);
    free(boxes);
    return true;
}

static bool draw_runs(const struct terminal_fonts *fonts, struct glyph_run *runs, CFIndex count,
                      struct ink_bounds ink, struct terminal_bitmap *out) {
    if (!ink.ink)
        return true;
    // Leave one pixel of padding for antialiasing. The first bitmap row is the top.
    CGFloat left = floor(ink.left) - 1, bottom = floor(ink.bottom) - 1;
    if (left < INT32_MIN || left > INT32_MAX || bottom < INT32_MIN || bottom > INT32_MAX - MAX_PIXELS)
        return false;
    uint32_t w = (uint32_t)fmin(MAX_PIXELS, fmax(1, ceil(ink.right) + 1 - left));
    uint32_t h = (uint32_t)fmin(MAX_PIXELS, fmax(1, ceil(ink.top) + 1 - bottom));
    size_t stride = w * (ink.color ? 4 : 1);
    uint8_t *pixels = calloc(h, stride);
    if (!pixels)
        return false;
    CGColorSpaceRef space = ink.color ? fonts->rgb : fonts->gray;
    CGBitmapInfo info = ink.color ? kCGImageAlphaPremultipliedLast : kCGImageAlphaNone;
    CGContextRef context = CGBitmapContextCreate(pixels, w, h, 8, stride, space, info);
    if (!context) {
        free(pixels);
        return false;
    }
    CGContextSetAllowsAntialiasing(context, true);
    CGContextSetShouldAntialias(context, true);
    CGContextSetAllowsFontSmoothing(context, false);
    CGContextSetShouldSmoothFonts(context, false);
    if (ink.color)
        CGContextSetRGBFillColor(context, 1, 1, 1, 1);
    else
        CGContextSetGrayFillColor(context, 1, 1);
    for (CFIndex i = 0; i < count; ++i) {
        struct glyph_run *run = &runs[i];
        if (!run->count)
            continue;
        for (CFIndex j = 0; j < run->count; ++j) {
            run->positions[j].x -= left;
            run->positions[j].y -= bottom;
        }
        CTFontDrawGlyphs(run->font, run->glyphs, run->positions, (size_t)run->count, context);
    }
    CGContextRelease(context);
    *out = (struct terminal_bitmap){w, h, (int32_t)left, (int32_t)bottom + (int32_t)h, ink.color, pixels};
    return true;
}

bool terminal_rasterize(struct terminal_fonts *fonts, const char *utf8, size_t length, float size,
                        uint16_t weight, bool italic, struct terminal_bitmap *out) {
    *out = (struct terminal_bitmap){};
    struct terminal_face *face = terminal_face(fonts, size, weight, italic);
    CTLineRef line = face ? layout(face->font, utf8, length) : nullptr;
    if (!line)
        return false;
    CFArrayRef array = CTLineGetGlyphRuns(line);
    CFIndex count = array ? CFArrayGetCount(array) : 0;
    struct glyph_run *runs = calloc((size_t)count, sizeof *runs);
    struct ink_bounds ink = {};
    bool ok = runs || !count;
    for (CFIndex i = 0; ok && i < count; ++i) {
        CTRunRef run = CFArrayGetValueAtIndex(array, i);
        if (run)
            ok = place_run(run, face->font, &runs[i], &ink);
    }
    if (ok)
        ok = draw_runs(fonts, runs, count, ink, out);
    if (runs)
        for (CFIndex i = 0; i < count; ++i) {
            free(runs[i].positions);
            free(runs[i].glyphs);
        }
    free(runs);
    CFRelease(line);
    return ok;
}

bool terminal_grid_prepare(struct terminal_fonts *fonts, const struct surface_terminal_frame *frame,
                           struct terminal_grid *out) {
    return fonts && terminal_cache_prepare(&fonts->cache, fonts, frame, out);
}
#endif
