// text/coretext/src/shaper.rs and ffi.rs
#include "../base/flags.h"
#if APPLE_SESSION_TIER2_TEXT && EXACT_TIER2_TEXT
#include "tier2-text.h"

struct text_map {
    CFStringRef string;
    uint32_t *bytes;
    uint32_t length;
};

static struct text_map map_text(struct slice text) {
    // Both halves of a surrogate pair refer to the first byte of its scalar.
    struct text_map map = {.bytes = allocate((text.length + 1ull) * sizeof(uint32_t))};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t start = i;
        uint32_t ch = next_code_point(text, &i);
        map.bytes[map.length++] = start;
        if (ch > UINT16_MAX)
            map.bytes[map.length++] = start;
    }
    map.bytes[map.length] = text.length;
    map.string = CFStringCreateWithBytes(nullptr, (const UInt8 *)text.at, text.length, kCFStringEncodingUTF8, false);
    return map;
}

static uint32_t byte_at(const struct text_map *map, CFIndex unit) {
    return map->bytes[unit <= 0 ? 0 : unit < map->length ? (uint32_t)unit : map->length];
}

static uint32_t unit_at(const struct text_map *map, uint32_t byte) {
    uint32_t lo = 0, hi = map->length;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (map->bytes[mid] < byte)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

static CFAttributedStringRef attributed(struct ct_fonts *fonts, struct font_instance id,
                                        struct lang lang, const struct text_map *map) {
    CFStringRef tag = tier2_language_tag(fonts, lang);
    const void *keys[] = {kCTFontAttributeName, kCTLanguageAttributeName};
    const void *values[] = {tier2_font(fonts, id), tag};
    CFDictionaryRef attrs = CFDictionaryCreate(nullptr, keys, values, tag ? 2 : 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef string = CFAttributedStringCreate(nullptr, map->string, attrs);
    CFRelease(attrs);
    return string;
}

static CTLineRef contextual_line(CFAttributedStringRef string, CFRange range, uint8_t level) {
    int8_t value = (int8_t)level;
    CFNumberRef embedding = CFNumberCreate(nullptr, kCFNumberSInt8Type, &value);
    const void *keys[] = {kCTTypesetterOptionAllowUnboundedLayout, kCTTypesetterOptionForcedEmbeddingLevel};
    const void *values[] = {kCFBooleanTrue, embedding};
    CFDictionaryRef options = CFDictionaryCreate(nullptr, keys, values, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CTTypesetterRef typesetter = CTTypesetterCreateWithAttributedStringAndOptions(string, options);
    CFRelease(options);
    CFRelease(embedding);
    if (!typesetter)
        return nullptr;
    CTLineRef line = CTTypesetterCreateLineWithOffset(typesetter, range, 0.);
    CFRelease(typesetter);
    return line;
}

static CTFontRef run_font(CTRunRef run) {
    return CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName);
}

static void append_glyphs(struct glyph_list *out, CTRunRef run, const struct text_map *map,
                          uint32_t start, struct f64_option *next) {
    CFIndex count = CTRunGetGlyphCount(run);
    CFRange all = CFRangeMake(0, 0);
    double width = CTRunGetTypographicBounds(run, all, nullptr, nullptr, nullptr);
    if (!count) {
        next->value = (next->some ? next->value : 0.) + width;
        next->some = true;
        return;
    }
    const CGGlyph *ids = CTRunGetGlyphsPtr(run);
    const CGPoint *positions = CTRunGetPositionsPtr(run);
    const CGSize *advances = CTRunGetAdvancesPtr(run);
    const CFIndex *indices = CTRunGetStringIndicesPtr(run);
    if (!ids) {
        CGGlyph *buffer = allocate(sizeof *buffer * count);
        CTRunGetGlyphs(run, all, buffer);
        ids = buffer;
    }
    if (!positions) {
        CGPoint *buffer = allocate(sizeof *buffer * count);
        CTRunGetPositions(run, all, buffer);
        positions = buffer;
    }
    if (!advances) {
        CGSize *buffer = allocate(sizeof *buffer * count);
        CTRunGetAdvances(run, all, buffer);
        advances = buffer;
    }
    if (!indices) {
        CFIndex *buffer = allocate(sizeof *buffer * count);
        CTRunGetStringIndices(run, all, buffer);
        indices = buffer;
    }
    // Trailing RTL whitespace can precede the origin. The first glyph carries the difference
    // between the run's typographic width and the sum of its advances.
    double sum = 0.;
    CFIndex first = 0;
    for (CFIndex i = 0; i < count; i++) {
        sum += advances[i].width;
        if (!advances[first].width && advances[i].width)
            first = i;
    }
    double lead = fabs(width - sum) <= 1e-3 ? 0. : width - sum;
    double pen = next->some ? next->value : positions[first].x - lead;
    *next = (struct f64_option){true, pen + width};
    for (CFIndex i = 0; i < count; i++) {
        double advance = advances[i].width + (i ? 0. : lead);
        double x = positions[i].x - pen;
        struct glyph glyph = {.id = ids[i], .advance = (float)advance,
                              .x_offset = fabs(x) < 1e-9 ? 0.f : (float)x,
                              .y_offset = (float)positions[i].y,
                              .cluster = start + byte_at(map, indices[i])};
        PUSH(out, glyph);
        pen += advance;
    }
}

struct ct_run_key {
    struct slice text;
    struct font_instance font;
    struct lang lang;
    struct feature_set_id features;
    struct bidi_level level;
};

struct ct_cached_run {
    struct ct_run_key key;
    struct shaped_run run;
};
LIST(ct_cached_runs, struct ct_cached_run);

struct ct_run_cache {
    struct hash_index index;
    struct ct_cached_runs entries;
};

struct ct_probe {
    const struct ct_run_cache *cache;
    const struct ct_run_key *key;
};

static bool same_request(void *context, uint32_t number) {
    const struct ct_probe *probe = context;
    const struct ct_run_key *a = probe->key, *b = &probe->cache->entries.at[number].key;
    return font_instance_equal(a->font, b->font) && lang_equal(a->lang, b->lang)
           && feature_set_id_equal(a->features, b->features) && bidi_level_equal(a->level, b->level)
           && slice_equal(a->text, b->text);
}

static uint64_t key_hash(const struct ct_run_key *key) {
    uint64_t h = hash_add(slice_hash(key->text), key->level.value);
    h = hash_add(h, (uint64_t)key->font.first << 32 | key->font.second);
    return hash_add(h, (uint64_t)key->lang.value << 32 | key->features.value);
}

static struct shaped_run shape(void *context, const struct shape_request *request) {
    struct ct_fonts *fonts = context;
    struct size_range target = request->target, around = request->context;
    struct shaped_run result = {.font = request->font};
    if (target.start >= target.end || !shape_request_is_valid(request))
        return result;
    struct slice text = slice_range(request->paragraph, around.start, around.end);
    struct ct_run_key key = {text, request->font, request->lang, request->features, request->level};
    struct ct_run_cache *cache = nullptr;
    uint64_t hash = 0;
    // Only isolated runs are independent of their neighbours.
    if (size_range_equal(target, around) && text.length <= 256) {
        if (!fonts->instances->runs)
            fonts->instances->runs = NEW(struct ct_run_cache);
        cache = fonts->instances->runs;
        hash = key_hash(&key);
        struct ct_probe probe = {cache, &key};
        uint32_t index = hash_index_find(cache->index, hash, same_request, &probe);
        if (index != NONE) {
            result = cache->entries.at[index].run;
            result.glyphs = COPY(result.glyphs);
            EACH (g, result.glyphs)
                g->cluster += target.start;
            return result;
        }
    }

    struct text_map map = map_text(text);
    uint32_t start = unit_at(&map, target.start - around.start);
    uint32_t end = unit_at(&map, target.end - around.start);
    CFAttributedStringRef string = attributed(fonts, request->font, request->lang, &map);
    CTLineRef line = contextual_line(string, CFRangeMake(start, end - start), request->level.value);
    CFRelease(string);
    CFRelease(map.string);
    if (!line)
        UNREACHABLE("Core Text refused a valid line range");
    CFArrayRef runs = CTLineGetGlyphRuns(line);
    struct f64_option pen = {};
    bool first = true;
    for (CFIndex i = 0; i < CFArrayGetCount(runs); i++) {
        CTRunRef run = CFArrayGetValueAtIndex(runs, i);
        CTFontRef font = run_font(run);
        if (!font)
            continue;
        if (first) {
            result.font = tier2_intern(fonts, font);
            first = false;
        }
        append_glyphs(&result.glyphs, run, &map, around.start, &pen);
    }
    CFRelease(line);
    bool rtl = (request->level.value & 1) != 0;
    for (uint32_t i = 1; i < result.glyphs.count; i++) {
        uint32_t current = rtl ? i : result.glyphs.count - i - 1;
        uint32_t previous = rtl ? current - 1 : current + 1;
        struct glyph *g = result.glyphs.at;
        g[current].cluster = min_u32(g[current].cluster, g[previous].cluster);
    }
    if (cache) {
        if (cache->entries.count >= 2048)
            *cache = (struct ct_run_cache){};
        struct shaped_run relative = result;
        relative.glyphs = COPY(result.glyphs);
        EACH (g, relative.glyphs)
            g->cluster -= target.start;
        key.text = slice_copy(text);
        hash_index_add(&cache->index, hash, cache->entries.count);
        PUSH(&cache->entries, (struct ct_cached_run){key, relative});
    }
    return result;
}

static int range_order(const void *left, const void *right) {
    const struct size_range_font_instance_pair *a = left, *b = right;
    return size_range_compare(a->first, b->first);
}

// Check the face's own character map before asking Core Text for a cascade.
static bool covers_text(struct ct_face *face, struct slice text) {
    if (!face->ascii) {
        UniChar characters[95];
        CGGlyph glyphs[95] = {};
        for (uint32_t i = 0; i < 95; i++)
            characters[i] = i + 0x20;
        CTFontGetGlyphsForCharacters(face->font, characters, glyphs, 95);
        face->ascii = allocate(2 * sizeof(uint64_t));
        for (uint32_t i = 0; i < 95; i++) {
            uint32_t ch = characters[i];
            if (glyphs[i])
                face->ascii[ch >> 6] |= UINT64_C(1) << (ch & 63);
        }
    }
    for (uint32_t i = 0; i < text.length;) {
        uint32_t ch = next_code_point(text, &i);
        if (ch == '\n' || ch == '\r' || ch == '\t')
            continue;
        if (ch < 128 && (face->ascii[ch >> 6] & (UINT64_C(1) << (ch & 63))))
            continue;
        if (ch < 0x2010 || ch > 0x2027)
            return false;
        UniChar mark = (UniChar)ch;
        CGGlyph glyph = 0;
        if (!CTFontGetGlyphsForCharacters(face->font, &mark, &glyph, 1) || !glyph)
            return false;
    }
    return true;
}

static struct size_range_font_instance_pair_list fallback(void *context, struct slice text,
                                                           const struct style_font_style *style,
                                                           struct lang lang) {
    struct ct_fonts *fonts = context;
    struct size_range_font_instance_pair_list result = {}, found = {};
    if (!text.length)
        return result;
    struct font_instance requested = tier2_resolve(fonts, style->font, style->size, style->weight);
    if (requested.first < fonts->faces.count && covers_text(&fonts->faces.at[requested.first], text)) {
        PUSH(&result, (struct size_range_font_instance_pair){{0, text.length}, requested});
        return result;
    }
    struct text_map map = map_text(text);
    CFAttributedStringRef string = attributed(fonts, requested, lang, &map);
    CTLineRef line = CTLineCreateWithAttributedString(string);
    CFRelease(string);
    CFRelease(map.string);
    if (line) {
        CFArrayRef runs = CTLineGetGlyphRuns(line);
        for (CFIndex i = 0; i < CFArrayGetCount(runs); i++) {
            CTRunRef run = CFArrayGetValueAtIndex(runs, i);
            CTFontRef font = run_font(run);
            if (!font)
                continue;
            CFRange range = CTRunGetStringRange(run);
            struct size_range bytes = {byte_at(&map, range.location), byte_at(&map, range.location + range.length)};
            PUSH(&found, (struct size_range_font_instance_pair){bytes, tier2_intern(fonts, font)});
        }
        CFRelease(line);
    }
    SORT(&found, range_order);
    // A scalar without a glyph belongs to the preceding face.
    for (uint32_t i = 0; i < found.count; i++) {
        struct size_range_font_instance_pair span = found.at[i];
        span.first.start = i ? span.first.start : 0;
        span.first.end = i + 1 < found.count ? found.at[i + 1].first.start : text.length;
        struct size_range_font_instance_pair *last = LAST(result);
        if (last && font_instance_equal(last->second, span.second))
            last->first.end = span.first.end;
        else if (span.first.start < span.first.end)
            PUSH(&result, span);
    }
    if (!result.count)
        PUSH(&result, (struct size_range_font_instance_pair){{0, text.length}, requested});
    return result;
}

static struct segmentation_option boundaries(void *context, struct slice text, struct lang lang) {
    struct ct_fonts *fonts = context;
    struct text_map map = map_text(text);
    CFStringRef tag = tier2_language_tag(fonts, lang);
    CFLocaleRef locale = tag ? CFLocaleCreate(nullptr, tag) : nullptr;
    CFStringTokenizerRef tokens = CFStringTokenizerCreate(nullptr, map.string, CFRangeMake(0, map.length),
                                                          kCFStringTokenizerUnitLineBreak, locale);
    if (locale)
        CFRelease(locale);
    CFRelease(map.string);
    if (!tokens)
        return (struct segmentation_option){};
    struct size_list bytes = {};
    while (CFStringTokenizerAdvanceToNextToken(tokens)) {
        CFRange token = CFStringTokenizerGetCurrentTokenRange(tokens);
        PUSH(&bytes, byte_at(&map, token.location));
        PUSH(&bytes, byte_at(&map, token.location + token.length));
    }
    CFRelease(tokens);
    SORT(&bytes, size_order);
    uint32_t kept = 0;
    EACH (byte, bytes)
        if (!kept || bytes.at[kept - 1] != *byte)
            bytes.at[kept++] = *byte;
    bytes.count = kept;
    return (struct segmentation_option){true, {bytes, TEXT("CFStringTokenizer"),
                                               format("{}", kCFCoreFoundationVersionNumber)}};
}

static struct collect_shapes *collector(void *) {
    return nullptr;
}

static struct shape_paragraph_option_option poll_text(void *, const struct shape_paragraph *) {
    return (struct shape_paragraph_option_option){.some = true};
}

static struct shaped_run_option poll_shape(void *context, const struct shape_request *request) {
    return (struct shaped_run_option){true, shape(context, request)};
}

static size_t window_limit(void *) {
    return SIZE_MAX;
}

static bool local_fallback(void *) {
    return false;
}

static struct size_range_font_instance_pair_list fallback_window(void *context, struct slice text,
                                                                  struct size_range target,
                                                                  const struct style_font_style *style,
                                                                  struct lang lang) {
    return fallback(context, slice_range(text, target.start, target.end), style, lang);
}

static struct shaper_capabilities capabilities(void *) {
    // Boundaries without a font-table proof need a fresh line shaped in context.
    return (struct shaper_capabilities){.range_in_context = true};
}

struct shaper *tier2_shaper_create(struct ct_fonts *fonts) {
    return BOX((struct shaper){
        .self = fonts,
        .collector = collector,
        .shape = shape,
        .poll_shape = poll_shape,
        .poll_text = poll_text,
        .metrics = tier2_metrics,
        .fallback = fallback,
        .fallback_window_limit = window_limit,
        .fallback_is_edit_local = local_fallback,
        .fallback_window = fallback_window,
        .word_boundaries = boundaries,
        .language = tier2_language,
        .capabilities = capabilities,
    });
}
#endif
