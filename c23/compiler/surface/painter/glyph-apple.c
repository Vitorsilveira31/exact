// game/os-text/src/apple_ffi.rs
#if defined(__APPLE__) && (EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM)
#include "glyph-wire.h"
#include <CoreText/CoreText.h>
#include <math.h>
#include <stdlib.h>

struct apple_face {
    CTFontRef font;
    CFStringRef name;
    bool color;
};

struct apple_fonts {
    struct apple_face faces[256];
    uint32_t count;
    CGColorSpaceRef gray, rgb;
};

void glyph_fonts_close(struct font_host *host) {
    struct apple_fonts *fonts = host->apple;
    if (!fonts)
        return;
    for (uint32_t i = 0; i < fonts->count; ++i) {
        CFRelease(fonts->faces[i].font);
        CFRelease(fonts->faces[i].name);
    }
    CGColorSpaceRelease(fonts->gray);
    CGColorSpaceRelease(fonts->rgb);
    free(fonts);
}

static uint32_t intern_face(struct apple_fonts *fonts, CTFontRef font) {
    CFStringRef name = CTFontCopyPostScriptName(font);
    if (!name)
        name = CFRetain(CFSTR("system"));
    for (uint32_t i = 0; i < fonts->count; ++i) {
        if (CFEqual(fonts->faces[i].name, name)) {
            CFRelease(name);
            return i;
        }
    }
    if (fonts->count == sizeof fonts->faces / sizeof *fonts->faces) {
        CFRelease(name);
        return 0;
    }
    bool color = (CTFontGetSymbolicTraits(font) & kCTFontTraitColorGlyphs)
        || CFStringFind(name, CFSTR("emoji"), kCFCompareCaseInsensitive).location != kCFNotFound;
    uint32_t index = fonts->count++;
    fonts->faces[index] = (struct apple_face){CFRetain(font), name, color};
    return index;
}

static CTLineRef shape_text(const struct banner_line *source, CTFontRef base) {
    CFStringRef text = CFStringCreateWithBytes(nullptr, (const UInt8 *)source->text.at, source->text.length,
                                               kCFStringEncodingUTF8, false);
    if (!text)
        return nullptr;
    const void *keys[] = {kCTFontAttributeName}, *values[] = {base};
    CFDictionaryRef attributes = CFDictionaryCreate(nullptr, keys, values, 1,
                                                    &kCFTypeDictionaryKeyCallBacks,
                                                    &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef attr = attributes ? CFAttributedStringCreate(nullptr, text, attributes) : nullptr;
    if (attributes)
        CFRelease(attributes);
    CFRelease(text);
    if (!attr)
        return nullptr;
    CTLineRef line = CTLineCreateWithAttributedString(attr);
    CFRelease(attr);
    return line;
}

static float finite_value(float value) {
    return isfinite(value) ? value : 0;
}

static bool add_run(struct apple_fonts *fonts, CTFontRef base, CTRunRef run, const struct banner_line *source,
                    struct shaped_line *line) {
    CFIndex n = CTRunGetGlyphCount(run);
    if (!n)
        return true;
    if (n < 0 || n > LINE_GLYPHS || !glyph_extend(line, (uint32_t)n))
        return false;
    CTFontRef font = CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName);
    if (!font)
        font = base;
    uint32_t face = intern_face(fonts, font);
    bool color = fonts->faces[face].color;
    float size = (float)CTFontGetSize(font);
    if (!isfinite(size) || size <= 0)
        size = source->size;
    // The pointer forms may be unavailable for transformed and fallback runs.
    const CGGlyph *ids = CTRunGetGlyphsPtr(run);
    const CGPoint *positions = CTRunGetPositionsPtr(run);
    const CGSize *advances = CTRunGetAdvancesPtr(run);
    for (CFIndex i = 0; i < n; ++i) {
        CGGlyph id;
        CGPoint position;
        CGSize advance;
        if (!ids)
            CTRunGetGlyphs(run, CFRangeMake(i, 1), &id);
        if (!positions)
            CTRunGetPositions(run, CFRangeMake(i, 1), &position);
        if (!advances)
            CTRunGetAdvances(run, CFRangeMake(i, 1), &advance);
        CGPoint point = positions ? positions[i] : position;
        line->at[line->count++] = (struct shaped_glyph){
            .key = {face, size, ids ? ids[i] : id},
            .x = finite_value(point.x),
            .y = finite_value(-point.y),
            .advance = fmaxf(0, finite_value(advances ? advances[i].width : advance.width)),
            .color = color ? UINT32_MAX : source->color,
            .decorations = color ? 0 : source->decorations,
            .starts_run = i == 0,
        };
    }
    return true;
}

bool glyph_shape(struct font_host *host, const struct banner_line *source, struct shaped_line *line) {
    if (!host->apple) {
        host->apple = calloc(1, sizeof *host->apple);
        if (!host->apple)
            return false;
        host->apple->gray = CGColorSpaceCreateDeviceGray();
        host->apple->rgb = CGColorSpaceCreateDeviceRGB();
    }
    CTFontUIFontType kind = source->bold ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem;
    CTFontRef base = CTFontCreateUIFontForLanguage(kind, source->size, nullptr);
    if (!base)
        return false;
    CTLineRef text = shape_text(source, base);
    if (!text) {
        CFRelease(base);
        return false;
    }
    CGFloat ascent, descent, leading;
    line->width = fmaxf(0, finite_value(CTLineGetTypographicBounds(text, &ascent, &descent, &leading)));
    line->baseline = fmaxf(ascent, source->size * 0.8f);
    line->height = fmaxf(line->baseline + fmaxf(descent, 0) + fmaxf(leading, 0), source->size * 1.15f);
    CFArrayRef runs = CTLineGetGlyphRuns(text);
    bool ok = true;
    for (CFIndex i = 0; ok && i < CFArrayGetCount(runs); ++i)
        ok = add_run(host->apple, base, CFArrayGetValueAtIndex(runs, i), source, line);
    CFRelease(text);
    CFRelease(base);
    return ok;
}

static bool raster(struct apple_fonts *fonts, CTFontRef font, CGGlyph id, bool rgba, struct glyph_bitmap *out) {
    CGRect box = CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationDefault, &id, nullptr, 1);
    if (CGRectIsEmpty(box) || !isfinite(CGRectGetMinX(box)) || !isfinite(CGRectGetMinY(box))
        || !isfinite(CGRectGetMaxX(box)) || !isfinite(CGRectGetMaxY(box)))
        return true;
    double left = floor(CGRectGetMinX(box)) - 1, bottom = floor(CGRectGetMinY(box)) - 1;
    uint32_t width = (uint32_t)fmin(GLYPH_LIMIT, ceil(CGRectGetMaxX(box)) + 1 - left);
    uint32_t height = (uint32_t)fmin(GLYPH_LIMIT, ceil(CGRectGetMaxY(box)) + 1 - bottom);
    uint32_t stride = (width + 1) * (rgba ? 4 : 1);
    uint8_t *pixels = calloc(height + 1, stride);
    if (!pixels)
        return false;
    CGColorSpaceRef space = rgba ? fonts->rgb : fonts->gray;
    CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, stride, space,
                                                rgba ? kCGImageAlphaPremultipliedLast : kCGImageAlphaNone);
    if (!context) {
        free(pixels);
        return false;
    }
    CGContextSetAllowsAntialiasing(context, true);
    CGContextSetShouldAntialias(context, true);
    CGContextSetAllowsFontSmoothing(context, false);
    CGContextSetShouldSmoothFonts(context, false);
    if (rgba)
        CGContextSetRGBFillColor(context, 1, 1, 1, 1);
    else
        CGContextSetGrayFillColor(context, 1, 1);
    CGPoint point = {-left, -bottom};
    CTFontDrawGlyphs(font, &id, &point, 1, context);
    CGContextRelease(context);
    *out = (struct glyph_bitmap){
        width, height,
        (int16_t)fmax(INT16_MIN, fmin(INT16_MAX, left)),
        (int16_t)fmax(INT16_MIN, fmin(INT16_MAX, bottom + height)),
        rgba, pixels,
    };
    return true;
}

bool glyph_rasterize(struct font_host *host, struct glyph_key key, struct glyph_bitmap *bitmap) {
    if (!host->apple || key.face >= host->apple->count)
        return false;
    struct apple_face *face = &host->apple->faces[key.face];
    CTFontRef sized = nullptr;
    if (fabsf((float)CTFontGetSize(face->font) - key.size) > 0.05f)
        sized = CTFontCreateCopyWithAttributes(face->font, key.size, nullptr, nullptr);
    bool ok = raster(host->apple, sized ? sized : face->font, key.id, face->color, bitmap);
    if (sized)
        CFRelease(sized);
    return ok;
}
#endif
