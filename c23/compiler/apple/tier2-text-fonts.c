// text/coretext/src/fonts.rs and ffi.rs
#include "../base/flags.h"
#if APPLE_SESSION_TIER2_TEXT && EXACT_TIER2_TEXT
#include "tier2-text.h"
#include "../base/file.h"

static void release_cf(void *object) {
    CFRelease(object);
}

static void keep(const void *owner, CFTypeRef value) {
    if (value)
        owns(owner, release_cf, (void *)value);
}

static CFStringRef string(struct slice text) {
    return CFStringCreateWithBytes(nullptr, (const UInt8 *)text.at, text.length, kCFStringEncodingUTF8, false);
}

static struct slice postscript(CTFontRef font) {
    CFStringRef name = CTFontCopyPostScriptName(font);
    if (!name)
        return TEXT("");
    CFIndex length = CFStringGetLength(name), used = 0;
    CFIndex capacity = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8);
    struct slice result = {};
    if (capacity > 0 && capacity <= UINT32_MAX) {
        UInt8 *bytes = allocate(capacity);
        if (CFStringGetBytes(name, CFRangeMake(0, length), kCFStringEncodingUTF8, 0, false,
                             bytes, capacity, &used) == length)
            result = (struct slice){(const char *)bytes, (uint32_t)used};
    }
    CFRelease(name);
    return result;
}

struct lang tier2_language(void *context, struct slice tag) {
    struct ct_fonts *fonts = context;
    if (!tag.length)
        return (struct lang){};
    for (uint32_t i = 0; i < fonts->languages.count; i++)
        if (slice_equal(fonts->languages.at[i].tag, tag))
            return (struct lang){i + 1};
    CFStringRef value = string(tag);
    keep(fonts, value);
    PUSH(&fonts->languages, (struct ct_language){slice_copy(tag), value});
    return (struct lang){fonts->languages.count};
}

CFStringRef tier2_language_tag(struct ct_fonts *fonts, struct lang lang) {
    uint32_t i = lang.value - 1;
    return i < fonts->languages.count ? fonts->languages.at[i].value : nullptr;
}

static uint32_t push_face(struct ct_fonts *fonts, struct slice name, CTFontRef font) {
    uint32_t index = fonts->faces.count;
    keep(fonts, font);
    PUSH(&fonts->faces, (struct ct_face){.name = name, .font = font});
    return index;
}

static uint32_t lookup(const struct ct_fonts *fonts, struct slice name) {
    for (uint32_t i = 0; i < fonts->faces.count; i++)
        if (slice_equal(fonts->faces.at[i].name, name))
            return i;
    return NONE;
}

// Keep known pointers live, so Core Text cannot reuse their address for another font.
static void remember(struct ct_instances *instances, CTFontRef font, struct font_instance id) {
    keep(instances, CFRetain(font));
    ct_font_ids_put(&instances->known, (uintptr_t)font, id);
}

struct font_instance tier2_intern(struct ct_fonts *fonts, CTFontRef font) {
    struct font_instance *known = ct_font_ids_get(fonts->instances->known, (uintptr_t)font);
    if (known)
        return *known;
    struct slice name = postscript(font);
    uint32_t face = lookup(fonts, name);
    if (face == NONE)
        face = push_face(fonts, name, CFRetain(font));
    struct font_instance id = {face, float_bits((float)CTFontGetSize(font))};
    remember(fonts->instances, font, id);
    return id;
}

static CFDictionaryRef dictionary(const void **keys, const void **values, CFIndex count) {
    return CFDictionaryCreate(nullptr, keys, values, count, &kCFTypeDictionaryKeyCallBacks,
                              &kCFTypeDictionaryValueCallBacks);
}

static CTFontRef weighted(CTFontRef font, uint16_t weight, bool italic, bool axis) {
    // Named system weights have Float32 precision, including on a 64-bit host.
    static const float stops[] = {-.8f, -.6f, -.4f, 0.f, .23f, .3f, .4f, .56f, .62f};
    double value = weight;
    if (!axis) {
        double p = weight / 100.0 - 1.0;
        uint32_t i = (uint32_t)p;
        double from = stops[i];
        value = from + (stops[min_u32(8, i + 1)] - from) * (p - i);
    }
    CFNumberRef number = CFNumberCreate(nullptr, kCFNumberFloat64Type, &value);
    int32_t tag = 0x77676874; // wght
    int8_t slant = 1;
    CFNumberRef variation = axis ? CFNumberCreate(nullptr, kCFNumberSInt32Type, &tag) : nullptr;
    CFNumberRef symbolic = italic ? CFNumberCreate(nullptr, kCFNumberSInt8Type, &slant) : nullptr;
    const void *keys[] = {axis ? (CFTypeRef)variation : kCTFontWeightTrait, kCTFontSymbolicTrait};
    const void *values[] = {number, symbolic};
    CFDictionaryRef traits = dictionary(keys, values, italic ? 2 : 1);
    const void *attribute = axis ? kCTFontVariationAttribute : kCTFontTraitsAttribute;
    const void *settings = traits;
    CFDictionaryRef attributes = dictionary(&attribute, &settings, 1);
    CTFontDescriptorRef descriptor = CTFontDescriptorCreateWithAttributes(attributes);
    CTFontRef result = CTFontCreateCopyWithAttributes(font, 0, nullptr, descriptor);
    CFRelease(descriptor);
    CFRelease(attributes);
    CFRelease(traits);
    if (symbolic)
        CFRelease(symbolic);
    if (variation)
        CFRelease(variation);
    CFRelease(number);
    return result;
}

static CTFontRef system_font(float size) {
    CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, size, nullptr);
    if (!font)
        UNREACHABLE("Core Text could not load the system font");
    return font;
}

struct ct_fonts *tier2_fonts_create(const struct plan *plan) {
    struct ct_fonts *fonts = NEW(struct ct_fonts);
    fonts->plan = SHARE(plan);
    fonts->instances = NEW(struct ct_instances);
    CTFontRef regular = system_font(16);
    push_face(fonts, postscript(regular), regular);
    return fonts;
}

void tier2_fonts_reset(struct ct_fonts *fonts) {
    fonts->instances = NEW(struct ct_instances);
    CTFontRef regular = system_font(16);
    keep(fonts->instances, regular);
    EACH (entry, fonts->system) {
        CTFontRef font = weighted(regular, entry->key >> 1, entry->key & 1, false);
        if (!font)
            UNREACHABLE("Core Text could not update the system weight");
        keep(fonts->instances, font);
        fonts->faces.at[entry->value] = (struct ct_face){.name = postscript(font), .font = font};
    }
    fonts->faces.at[0] = (struct ct_face){.name = postscript(regular), .font = regular};
}

static uint32_t system_face(struct ct_fonts *fonts, uint16_t weight, bool italic) {
    weight = min_u32(900, max_u32(100, weight));
    if (weight == 400 && !italic)
        return 0;
    uint32_t key = (uint32_t)weight << 1 | italic;
    uint32_t *known = u32_u32_map_get(fonts->system, key);
    if (known)
        return *known;
    CTFontRef font = weighted(fonts->faces.at[0].font, weight, italic, false);
    if (!font)
        return 0;
    uint32_t index = tier2_intern(fonts, font).first;
    CFRelease(font);
    u32_u32_map_put(&fonts->system, key, index);
    return index;
}

static CTFontRef font_from_name(struct slice name) {
    CFStringRef label = string(name);
    if (!label)
        return nullptr;
    CTFontRef font = CTFontCreateWithName(label, 16, nullptr);
    CFRelease(label);
    return font;
}

static uint32_t named_face(struct ct_fonts *fonts, struct slice name) {
    uint32_t index = lookup(fonts, name);
    if (index != NONE)
        return index;
    CTFontRef font = font_from_name(name);
    if (!font)
        return NONE;
    struct slice ps = postscript(font);
    if (slice_equal(name, ps))
        return push_face(fonts, ps, font);
    // Core Text silently substitutes a default face for an unknown name.
    CFRelease(font);
    return NONE;
}

static uint32_t generic(struct ct_fonts *fonts, uint32_t family, uint16_t weight, bool italic) {
    if (!family)
        return system_face(fonts, weight, italic);
    static const char *const names[][2] = {
        {"Georgia", "TimesNewRomanPSMT"},
        {"Georgia-Bold", "TimesNewRomanPS-BoldMT"},
        {"Georgia-Italic", "TimesNewRomanPS-ItalicMT"},
        {"Georgia-BoldItalic", "TimesNewRomanPS-BoldItalicMT"},
        {"Menlo-Regular", "CourierNewPSMT"},
        {"Menlo-Bold", "CourierNewPS-BoldMT"},
        {"Menlo-Italic", "CourierNewPS-ItalicMT"},
        {"Menlo-BoldItalic", "CourierNewPS-BoldItalicMT"},
        {"AvenirNext-Regular", "HelveticaNeue"},
        {"AvenirNext-DemiBold", "HelveticaNeue-Bold"},
        {"AvenirNext-Italic", "HelveticaNeue-Italic"},
        {"AvenirNext-DemiBoldItalic", "HelveticaNeue-BoldItalic"},
    };
    uint32_t slot = (min_u32(family, 3) - 1) * 4 + italic * 2 + (weight >= 600);
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t index = named_face(fonts, slice_of(names[slot][i]));
        if (index != NONE)
            return index;
    }
    return system_face(fonts, weight, italic);
}

static struct slice normalized(struct slice name) {
    struct builder text = {};
    for (uint32_t i = 0; i < name.length; i++)
        if (is_ascii_alphanumeric((uint8_t)name.at[i]))
            put_byte(&text, ascii_lower(name.at[i]));
    return built(&text);
}

static uint32_t installed(struct ct_fonts *fonts, struct slice name, bool bold, bool italic) {
    struct builder compact = {};
    for (uint32_t i = 0; i < name.length;) {
        uint32_t ch = next_code_point(name, &i);
        if (!is_whitespace(ch))
            put_code_point(&compact, ch);
    }
    struct slice variants[] = {name, built(&compact)};
    static const char *const suffixes[][4] = {
        {""}, {"-Bold", "-Heavy", "-Semibold", ""}, {"-Italic", "-Oblique", ""},
        {"-BoldItalic", "-BoldOblique", "-Bold", ""},
    };
    const char *const *suffix = suffixes[italic * 2 + bold];
    for (int i = 0; i < 2; i++) {
        if (i && (!compact.length || compact.length == name.length))
            break;
        for (int j = 0; j < 4 && suffix[j]; j++) {
            uint32_t index = named_face(fonts, format("{}{}", variants[i], slice_of(suffix[j])));
            if (index != NONE)
                return index;
        }
    }
    struct slice want = normalized(name);
    if (!want.length)
        return NONE;
    CTFontRef font = font_from_name(name);
    if (!font)
        return NONE;
    struct slice ps = postscript(font), got = normalized(ps);
    uint32_t index = NONE;
    if (!slice_equal(ps, fonts->faces.at[0].name) && (!slice_is(ps, "Helvetica") || slice_is(want, "helvetica"))
        && (slice_equal(want, got) || (want.length >= 4 && slice_starts(got, want))
            || (got.length >= 4 && slice_starts(want, got)))) {
        index = lookup(fonts, ps);
        if (index == NONE)
            return push_face(fonts, ps, font);
    }
    CFRelease(font);
    return index;
}

static CTFontRef resource(struct slice path) {
    while (slice_starts(path, TEXT("./")))
        path = slice_from(path, 2);
    while (slice_starts(path, TEXT("/")))
        path = slice_from(path, 1);
    EACH (component, path_components(path))
        if (component->kind != PATH_NORMAL)
            return nullptr;
    CFBundleRef bundle = CFBundleGetMainBundle();
    CFURLRef url = bundle ? CFBundleCopyResourcesDirectoryURL(bundle) : nullptr;
    if (!url)
        return nullptr;
    UInt8 root[4096];
    bool ok = CFURLGetFileSystemRepresentation(url, true, root, sizeof root);
    CFRelease(url);
    struct u8_list bytes = {};
    struct file_error error = {};
    if (!ok || !file_read(path_join(slice_of((const char *)root), path), &bytes, &error) || !bytes.count)
        return nullptr;
    CFDataRef data = CFDataCreate(nullptr, bytes.at, bytes.count);
    CTFontDescriptorRef descriptor = CTFontManagerCreateFontDescriptorFromData(data);
    CFRelease(data);
    if (!descriptor)
        return nullptr;
    CTFontRef font = CTFontCreateWithFontDescriptor(descriptor, 16, nullptr);
    CFRelease(descriptor);
    return font;
}

static uint32_t bundled(struct ct_fonts *fonts, const struct families_row *family, uint16_t weight, bool italic) {
    struct slice source = {};
    uint32_t distance = NONE;
    uint16_t axis = 0;
    for (uint32_t i = 0; i < family->faces.len; i++) {
        const struct faces_row *f = plan_face(fonts->plan, family->faces.start + i);
        struct slice path = plan_str(fonts->plan, f->source);
        if (!path.length)
            continue;
        uint16_t w = max_u32(f->weight, min_u32(weight, f->weight_max));
        uint32_t diff = weight > w ? weight - w : w - weight;
        if (f->italic != italic)
            diff += 65536;
        if (diff < distance) {
            source = path;
            distance = diff;
            axis = w;
        }
    }
    if (!source.length)
        return NONE;
    bool fresh;
    uint32_t *base = slice_u32_map_entry(&fonts->files, source, &fresh);
    if (fresh) {
        CTFontRef font = resource(source);
        *base = NONE;
        if (font) {
            struct slice ps = postscript(font);
            *base = push_face(fonts, ps.length ? ps : source, font);
        }
    }
    if (*base == NONE)
        return NONE;
    uint64_t key = (uint64_t)*base << 16 | axis;
    uint32_t *known = u64_u32_map_get(fonts->variations, key);
    if (known)
        return *known;
    CTFontRef font = fonts->faces.at[*base].font;
    CFDataRef table = CTFontCopyTable(font, kCTFontTableFvar, kCTFontTableOptionNoOptions);
    if (!table)
        return *base;
    CFRelease(table);
    CTFontRef instance = weighted(font, axis, false, true);
    if (!instance)
        return *base;
    uint32_t index = push_face(fonts, postscript(instance), instance);
    u64_u32_map_put(&fonts->variations, key, index);
    return index;
}

static uint32_t custom(struct ct_fonts *fonts, uint16_t stack, uint16_t weight, bool italic) {
    const struct plan *plan = fonts->plan;
    if (stack >= 8 && stack < plan->stacks.count) {
        struct stack_members_range members = plan->stacks.at[stack].members;
        for (uint32_t i = 0; i < members.len; i++) {
            const struct stack_members_row *m = plan_stack_member(plan, members.start + i);
            if (m->kind == STACK_MEMBER_KIND_FAMILY) {
                if (!m->family.some)
                    continue;
                const struct families_row *family = plan_familie(plan, m->family.value);
                struct slice name = plan_str(plan, family->name);
                if (!name.length)
                    continue;
                uint32_t index = bundled(fonts, family, weight, italic);
                if (index == NONE)
                    index = installed(fonts, name, weight >= 600, italic);
                if (index != NONE)
                    return index;
                continue;
            }
            uint32_t family = 0;
            if (m->kind == STACK_MEMBER_KIND_SERIF || m->kind == STACK_MEMBER_KIND_UI_SERIF)
                family = 1;
            if (m->kind == STACK_MEMBER_KIND_MONOSPACE || m->kind == STACK_MEMBER_KIND_UI_MONOSPACE)
                family = 2;
            if (m->kind == STACK_MEMBER_KIND_UI_ROUNDED)
                family = 3;
            return generic(fonts, family, weight, italic);
        }
    }
    return system_face(fonts, weight, italic);
}

static bool portable(struct font_instance id) {
    return id.first >= font_instance_generic(0, false).first
           || (id.first >= font_instance_custom_stack(0, false).first
               && id.first <= font_instance_custom_stack(UINT16_MAX, true).first);
}

struct font_instance tier2_resolve(struct ct_fonts *fonts, struct font_instance base, float size, uint16_t weight) {
    if (!weight)
        weight = 400;
    if (!base.first)
        base.first = system_face(fonts, weight, false);
    else if (portable(base)) {
        uint64_t key = (uint64_t)base.first << 16 | weight;
        bool fresh;
        uint32_t *index = u64_u32_map_entry(&fonts->instances->resolved, key, &fresh);
        if (fresh) {
            if (base.first >= font_instance_generic(0, false).first)
                *index = generic(fonts, base.first & 7, weight, (base.first & 8) != 0);
            else
                *index = custom(fonts, base.first & UINT16_MAX, weight, (base.first & 0x10000) != 0);
        }
        base.first = *index;
    }
    return font_instance_at_size(base, size);
}

CTFontRef tier2_font(struct ct_fonts *fonts, struct font_instance id) {
    float size = font_instance_size(id);
    if (portable(id))
        id = tier2_resolve(fonts, id, size, 400);
    CTFontRef *cached = ct_sizes_get(fonts->instances->sized, id);
    if (cached)
        return *cached;
    CTFontRef sized = nullptr;
    if (id.first && id.first < fonts->faces.count)
        sized = CTFontCreateCopyWithAttributes(fonts->faces.at[id.first].font, size, nullptr, nullptr);
    if (!sized)
        sized = system_font(size);
    keep(fonts->instances, sized);
    remember(fonts->instances, sized, id);
    ct_sizes_put(&fonts->instances->sized, id, sized);
    return sized;
}

struct font_metrics tier2_metrics(void *context, struct font_instance id) {
    struct ct_fonts *fonts = context;
    if (portable(id))
        id = tier2_resolve(fonts, id, font_instance_size(id), 400);
    struct font_metrics *known = font_instance_font_metrics_map_get(fonts->instances->metrics, id);
    if (known)
        return *known;
    CTFontRef font = tier2_font(fonts, id);
    float ascent = CTFontGetAscent(font), descent = CTFontGetDescent(font);
    struct font_metrics value = {ascent, descent, CTFontGetLeading(font), CTFontGetXHeight(font),
                                 0.f, -descent, ascent};
    font_instance_font_metrics_map_put(&fonts->instances->metrics, id, value);
    return value;
}
#endif
