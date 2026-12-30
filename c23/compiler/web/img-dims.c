// web/src/img_dims.rs
#include "img-dims.h"
#include "assets.h"
#include "../plan/plan.h"
#include "../schema/schema.h"

enum { MAX_DIM = 65535, SVG_HEADER_SCAN_LIMIT = 8192 };

static bool valid(uint32_t width, uint32_t height, struct u32_u32_pair *out) {
    if (!width || width > MAX_DIM || !height || height > MAX_DIM)
        return false;
    *out = (struct u32_u32_pair){width, height};
    return true;
}

static uint16_t word(const uint8_t *p, bool little) {
    return little ? p[0] | p[1] << 8 : p[0] << 8 | p[1];
}

static uint32_t number(const uint8_t *p, bool little) {
    uint32_t a = word(p, little), b = word(p + 2, little);
    return little ? a | b << 16 : a << 16 | b;
}

// CSS Images 3 follows the main image's Exif orientation. Only the inline SHORT
// at tag 0x0112 can turn the axes. A truncated entry later in the directory is harmless.
static bool exif_turns(const uint8_t *p, uint32_t size) {
    if (size < 8)
        return false;
    bool little = !memcmp(p, "II*\0", 4);
    if (!little && memcmp(p, "MM\0*", 4))
        return false;
    uint32_t offset = number(p + 4, little);
    if (offset > size - 2)
        return false;
    uint32_t count = word(p + offset, little);
    offset += 2;
    for (uint32_t i = 0; i < count && size - offset >= 12; ++i, offset += 12) {
        const uint8_t *entry = p + offset;
        if (word(entry, little) != 0x0112)
            continue;
        uint16_t orientation = word(entry + 8, little);
        return word(entry + 2, little) == 3 && number(entry + 4, little) == 1 && orientation >= 5
               && orientation <= 8;
    }
    return false;
}

// The browser uses only the first eXIf chunk before IDAT.
static bool png_turns(const uint8_t *p, uint32_t size) {
    for (uint32_t i = 33; i <= size && size - i >= 8;) {
        uint32_t len = number(p + i, false);
        const uint8_t *kind = p + i + 4;
        i += 8;
        if (!memcmp(kind, "IDAT", 4) || len > size - i)
            break;
        if (!memcmp(kind, "eXIf", 4))
            return exif_turns(p + i, len);
        if (size - i - len < 4)
            break;
        i += len + 4;
    }
    return false;
}

static bool jpeg(const uint8_t *p, uint32_t size, struct u32_u32_pair *out) {
    bool frame = false, exif = false, turns = false;
    uint32_t w = 0, h = 0;
    // APP1 can follow the frame header. The first scan ends the search.
    for (uint32_t i = 2; i < size && p[i] == 0xff;) {
        while (i < size && p[i] == 0xff)
            ++i;
        if (i == size)
            break;
        uint8_t marker = p[i++];
        if (marker <= 1 || (marker >= 0xd0 && marker <= 0xd8))
            continue;
        if (marker == 0xd9 || marker == 0xda || size - i < 2)
            break;
        uint32_t len = word(p + i, false);
        if (len < 2 || len > size - i)
            break;
        if (marker >= 0xc0 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 && marker != 0xcc) {
            if (len < 7 || frame)
                break;
            h = word(p + i + 3, false);
            w = word(p + i + 5, false);
            frame = true;
        } else if (marker == 0xe1 && !exif && len > 8 && !memcmp(p + i + 2, "Exif\0\0", 6)) {
            turns = exif_turns(p + i + 8, len - 8);
            exif = true;
        }
        if (exif && frame)
            break;
        i += len;
    }
    return turns ? valid(h, w, out) : valid(w, h, out);
}

static bool webp(const uint8_t *p, uint32_t size, struct u32_u32_pair *out) {
    const uint8_t *data = p + 20;
    if (!memcmp(p + 12, "VP8L", 4) && data[0] == 0x2f) {
        uint32_t bits = number(data + 1, true);
        return valid((bits & 0x3fff) + 1, ((bits >> 14) & 0x3fff) + 1, out);
    }
    if (size < 30)
        return false;
    if (!memcmp(p + 12, "VP8 ", 4) && !(data[0] & 1) && !memcmp(data + 3, "\x9d\x01\x2a", 3))
        return valid(word(data + 6, true) & 0x3fff, word(data + 8, true) & 0x3fff, out);
    if (!memcmp(p + 12, "VP8X", 4)) {
        uint32_t w = word(data + 4, true) | data[6] << 16;
        uint32_t h = word(data + 7, true) | data[9] << 16;
        return valid(w + 1, h + 1, out);
    }
    return false;
}

static bool svg_tag(struct slice text, struct slice *out) {
    while (slice_split_once(text, TEXT("<"), nullptr, &text)) {
        struct slice end;
        if (slice_starts(text, TEXT("!--")))
            end = TEXT("-->");
        else if (slice_starts(text, TEXT("?")))
            end = TEXT("?>");
        else if (slice_starts(text, TEXT("!")))
            end = TEXT(">");
        else {
            if (text.length < 4 || !slice_starts(text, TEXT("svg")) || !is_ascii_space(text.at[3]))
                return false;
            char quote = 0;
            for (uint32_t i = 4; i < text.length; ++i) {
                char c = text.at[i];
                if (quote) {
                    if (c == quote)
                        quote = 0;
                } else if (c == '"' || c == '\'') {
                    quote = c;
                } else if (c == '>') {
                    *out = slice_range(text, 4, i);
                    return true;
                }
            }
            return false;
        }
        if (!slice_split_once(text, end, nullptr, &text))
            return false;
    }
    return false;
}

static bool svg_px(struct slice raw, uint32_t *out) {
    struct slice n = slice_trim_of(raw, TEXT(" \r\n\t\f"));
    if (n.length >= 2 && slice_is_ignore_case(slice_from(n, n.length - 2), "px"))
        n.length -= 2;
    if (!n.length || !is_ascii_digit(n.at[n.length - 1]))
        return false;
    for (uint32_t i = 0; i < n.length; ++i)
        if (n.at[i] != '.' && !is_ascii_digit(n.at[i]))
            return false;
    double value;
    TRY(slice_f64(n, &value));
    double rounded = round(value);
    if (!(rounded >= 1 && rounded <= MAX_DIM && fabs(value - rounded) <= 1e-6))
        return false;
    *out = (uint32_t)rounded;
    return true;
}

// A viewBox or relative unit gives no explicit CSS pixel size.
static bool svg(struct slice bytes, struct u32_u32_pair *out) {
    struct slice text =
        slice_to(bytes, valid_utf8_length(bytes.at, min_u32(bytes.length, SVG_HEADER_SCAN_LIMIT)));
    struct slice tag;
    TRY(svg_tag(text, &tag));
    uint32_t width = 0, height = 0;
    while (tag.length) {
        tag = slice_trim_start_of(tag, TEXT(" \r\n\t\f/"));
        uint32_t n = 0;
        while (n < tag.length && !is_ascii_space(tag.at[n]) && tag.at[n] != '=' && tag.at[n] != '/')
            ++n;
        struct slice name = slice_to(tag, n), val;
        tag = slice_trim_start(slice_from(tag, n));
        if (!slice_strip_prefix(tag, TEXT("="), &tag))
            continue;
        tag = slice_trim_start(tag);
        if (tag.length && (tag.at[0] == '"' || tag.at[0] == '\'')) {
            TRY(slice_split_once(slice_from(tag, 1), slice_to(tag, 1), &val, &tag));
        } else {
            uint32_t i = 0;
            while (i < tag.length && !is_ascii_space(tag.at[i]) && tag.at[i] != '/')
                ++i;
            val = slice_to(tag, i);
            tag = slice_from(tag, i);
        }
        if (slice_is(name, "width"))
            TRY(svg_px(val, &width));
        else if (slice_is(name, "height"))
            TRY(svg_px(val, &height));
    }
    return valid(width, height, out);
}

bool web_image_decode(struct slice bytes, struct u32_u32_pair *dims) {
    const uint8_t *p = (const uint8_t *)bytes.at;
    uint32_t n = bytes.length;
    if (n >= 24 && !memcmp(p, "\x89PNG\r\n\x1a\n", 8) && !memcmp(p + 12, "IHDR", 4)) {
        uint32_t w = number(p + 16, false), h = number(p + 20, false);
        return png_turns(p, n) ? valid(h, w, dims) : valid(w, h, dims);
    }
    if (n >= 2 && p[0] == 0xff && p[1] == 0xd8)
        return jpeg(p, n, dims);
    if (n >= 10 && (!memcmp(p, "GIF87a", 6) || !memcmp(p, "GIF89a", 6))
        && valid(word(p + 6, true), word(p + 8, true), dims))
        return true;
    if (n >= 25 && !memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WEBP", 4) && webp(p, n, dims))
        return true;
    return n && svg(bytes, dims);
}

bool web_image_policy(const struct plan *plan, uint32_t site, struct slice tag, struct slice literal_source,
                      const struct web_assets *assets, struct web_img_policy *out) {
    struct slice name;
    if (!slice_is(tag, "img") || !assets->dims.count || !web_local_asset(literal_source, &name, nullptr))
        return false;
    const struct u32_u32_pair *dims = slice_u32_u32_pair_map_get(assets->dims, name);
    if (!dims)
        return false;
    bool w = false, h = false, w_bound = false, h_bound = false;
    struct bindings_range range = plan_node(plan, site).bindings;
    for (uint32_t i = 0; i < range.len; ++i) {
        struct bindings_row b = plan_binding(plan, range.start + i);
        if (b.kind != BINDING_KIND_STYLE)
            continue;
        switch (b.id) {
        case GENERATED_STYLE_ID_WIDTH:
            w = true;
            break;
        case GENERATED_STYLE_ID_HEIGHT:
            h = true;
            break;
        case GENERATED_STYLE_ID_MIN_WIDTH:
        case GENERATED_STYLE_ID_MAX_WIDTH:
        case GENERATED_STYLE_ID_ASPECT_RATIO:
            w_bound = true;
            break;
        case GENERATED_STYLE_ID_MIN_HEIGHT:
        case GENERATED_STYLE_ID_MAX_HEIGHT:
            h_bound = true;
            break;
        default:
            continue;
        }
        TRY(unsettled_is_literal(plan, plan_code(plan, b.expr)));
    }
    bool auto_h = (w || w_bound) && !h;
    bool auto_w = (h || h_bound) && !w;
    struct slice css = auto_w ? (auto_h ? TEXT("width:auto;height:auto;") : TEXT("width:auto;"))
                              : (auto_h ? TEXT("height:auto;") : TEXT(""));
    *out = (struct web_img_policy){dims->first, dims->second, css};
    return true;
}

struct slice web_image_auto_css(const struct plan *plan, uint32_t site, struct slice tag,
                                bool window_row_root, const struct web_img_policy *policy) {
    struct slice css = policy ? policy->auto_css : TEXT("");
    if (!window_row_root || !slice_in(tag, "a", "button", "img", "svg"))
        return css;
    struct bindings_range range = plan_node(plan, site).bindings;
    for (uint32_t i = 0; i < range.len; ++i) {
        struct bindings_row b = plan_binding(plan, range.start + i);
        if (b.kind == BINDING_KIND_STYLE && b.id == GENERATED_STYLE_ID_DISPLAY)
            return css;
    }
    return format("display:block;{}", css);
}
