// kernel/style/src/style/shadow.rs
#include "../style.h"

enum : size_t { MAX_SHADOWS = 8 };

static bool shadow_one_shadow(struct slice text, struct box_shadow *out, struct slice *error);
static struct slice_list shadow_parts(struct slice text, uint8_t sep);
static struct slice_list shadow_tokens(struct slice text);

// A colour word of a shadow: a light-dark or role colour, or a fixed colour.
static bool shadow_color(struct slice token, struct color_value *out) {
    struct color_value_option value = color_value_parse_light_dark(token);
    if (!value.some) {
        struct style_color_option color = style_color_parse(token);
        if (!color.some)
            return false;
        value = (struct color_value_option){true, {.kind = COLOR_VALUE_FIXED, .fixed = color.value}};
    }
    *out = value.value;
    return true;
}

// shadow.rs:55-60
// The row's parse, as every codec's: `None` for anything not drawn.
struct box_shadows_option box_shadows_parse(struct slice css) {
#if EXACT_WASM
    if (!SHADOW_LINKED.some)
        return (struct box_shadows_option){};
    return SHADOW_LINKED.value.first.call(css);
#else
    struct box_shadows value = {};
    struct slice error = {};
    if (!box_shadows_check(css, &value, &error))
        return (struct box_shadows_option){};
    return (struct box_shadows_option){true, value};
#endif
}

// shadow.rs:66-88
// `none`, or up to MAX_SHADOWS shadows separated by commas, each `inset? <length>{2,4} <color>` in any order,
// lengths in `px` (unitless zero). Refused, by name: a missing colour (CSS's default is `currentcolor`, which
// LLP 1064 D1 refused and this keeps refusing).
bool box_shadows_check(struct slice css, struct box_shadows *out, struct slice *error) {
    css = slice_trim(css);
    *out = (struct box_shadows){};
    if (slice_is_ignore_case(css, "none"))
        return true;
    struct slice_list pieces = shadow_parts(css, ',');
    if (pieces.count == 1) {
        struct box_shadow shadow = {};
        if (!shadow_one_shadow(css, &shadow, error))
            return false;
        PUSH(&out->value, shadow);
        return true;
    }
    if (pieces.count > MAX_SHADOWS) {
        *error = TEXT("at most 8 shadows in one box-shadow");
        return false;
    }
    EACH (piece, pieces) {
        struct box_shadow shadow = {};
        if (!shadow_one_shadow(slice_trim(*piece), &shadow, error))
            return false;
        PUSH(&out->value, shadow);
    }
    return true;
}

// shadow.rs:91-93
// The shadows, the first painted on top.
struct box_shadow_list box_shadows_shadows(const struct box_shadows *self) {
    return self->value;
}

// shadow.rs:144-197
static bool shadow_one_shadow(struct slice text, struct box_shadow *out, struct slice *error) {
    float lengths[4] = {};
    size_t nlen = 0;
    bool inset = false, closed = false, has_color = false;
    struct color_value color = {};
    struct slice_list tokens = shadow_tokens(text);
    for (uint32_t i = 0; i < tokens.count; i++) {
        struct slice token = tokens.at[i];
        if (slice_is_ignore_case(token, "inset")) {
            if (inset) {
                *error = TEXT("`inset` once per shadow");
                return false;
            }
            inset = true;
            closed = nlen > 0;
            continue;
        }
        struct f32_option length = style_parse_pixel_length(token);
        if (length.some) {
            if (closed) {
                *error = TEXT("the lengths are written together: <offset-x> <offset-y> [<blur> [<spread>]]");
                return false;
            }
            if (nlen < 4)
                lengths[nlen] = length.value;
            nlen++;
            continue;
        }
        if (has_color) {
            *error = TEXT("one colour, and lengths in px (unitless zero)");
            return false;
        }
        closed = nlen > 0;
        if (!shadow_color(token, &color)) {
            *error = TEXT("a word is neither a length in px (unitless zero) nor a colour");
            return false;
        }
        has_color = true;
    }
    if (nlen < 2 || nlen > 4) {
        *error = TEXT("two to four lengths: <offset-x> <offset-y> [<blur> [<spread>]]");
        return false;
    }
    float blur = nlen > 2 ? lengths[2] : 0, spread = nlen > 3 ? lengths[3] : 0;
    if (blur < 0) {
        *error = TEXT("a blur radius is never negative");
        return false;
    }
    if (!has_color) {
        *error = TEXT("write the colour: CSS's default, currentcolor, is not one a shadow row holds");
        return false;
    }
    *out = (struct box_shadow){
        .color = color,
        .offset = {lengths[0], lengths[1]},
        .blur = blur,
        .spread = spread,
        .inset = inset,
    };
    return true;
}

// shadow.rs:200-218
// A stray closing parenthesis in a shadow leaves subsequent separators at the top level.
static struct slice_list shadow_parts(struct slice text, uint8_t sep) {
    struct slice_list out = {};
    uint32_t depth = 0, start = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t b = (uint8_t)text.at[i];
        if (b == '(') {
            depth++;
        } else if (b == ')') {
            if (depth > 0)
                depth--;
        } else if (depth == 0 && (b == sep || (sep == ' ' && is_ascii_space(b)))) {
            PUSH(&out, slice_range(text, start, i));
            start = i + 1;
        }
    }
    PUSH(&out, slice_from(text, start));
    return out;
}

// shadow.rs:220-222
static struct slice_list shadow_tokens(struct slice text) {
    struct slice_list parts = shadow_parts(text, ' ');
    RETAIN(part, &parts, part->length > 0);
    return parts;
}

// shadow.rs:242-247
// The row's parse, as every codec's: `None` for anything not drawn.
struct text_shadow_option text_shadow_parse(struct slice css) {
#if EXACT_WASM
    if (!SHADOW_LINKED.some)
        return (struct text_shadow_option){};
    return SHADOW_LINKED.value.second.call(css);
#else
    struct text_shadow value = {};
    struct slice error = {};
    if (!text_shadow_check(css, &value, &error))
        return (struct text_shadow_option){};
    return (struct text_shadow_option){true, value};
#endif
}

// shadow.rs:252-302
// `none`, or `<color>? <length>{2,3} <color>?` with lengths in `px` (unitless zero). Refused, by name: a list and
// a fourth length (text shadows have no spread).
bool text_shadow_check(struct slice css, struct text_shadow *out, struct slice *error) {
    css = slice_trim(css);
    *out = (struct text_shadow){};
    if (slice_is_ignore_case(css, "none"))
        return true;
    if (shadow_parts(css, ',').count > 1) {
        *error = TEXT("one shadow: CSS's comma-separated list is not implemented");
        return false;
    }
    float lengths[4] = {};
    size_t nlen = 0;
    bool closed = false, has_color = false;
    struct color_value_option color = {};
    struct slice_list tokens = shadow_tokens(css);
    for (uint32_t i = 0; i < tokens.count; i++) {
        struct slice token = tokens.at[i];
        struct f32_option length = style_parse_pixel_length(token);
        if (length.some) {
            if (closed) {
                *error = TEXT("the lengths are written together: <offset-x> <offset-y> [<blur>], the colour "
                              "before or after them");
                return false;
            }
            if (nlen < 4)
                lengths[nlen] = length.value;
            nlen++;
            continue;
        }
        if (has_color) {
            *error = TEXT("one colour, and lengths in px (unitless zero)");
            return false;
        }
        closed = nlen > 0;
        has_color = true;
        if (slice_is_ignore_case(token, "currentcolor")) {
            color = (struct color_value_option){};
            continue;
        }
        struct color_value value = {};
        if (!shadow_color(token, &value)) {
            *error = TEXT("a word is neither a length in px (unitless zero) nor a colour");
            return false;
        }
        color = (struct color_value_option){true, value};
    }
    if (nlen == 4) {
        *error = TEXT("a text shadow has no spread: <offset-x> <offset-y> [<blur>]");
        return false;
    }
    if (nlen < 2 || nlen > 3) {
        *error = TEXT("two or three lengths: <offset-x> <offset-y> [<blur>]");
        return false;
    }
    float blur = nlen > 2 ? lengths[2] : 0;
    if (blur < 0) {
        *error = TEXT("a blur radius is never negative");
        return false;
    }
    struct glyph_shadow glyph = {
        .color = color,
        .offset = {lengths[0], lengths[1]},
        .blur = blur,
    };
    out->value = (struct glyph_shadow_option){true, glyph};
    return true;
}

// shadow.rs:305-307
// The shadow, or `None` for `none`.
const struct glyph_shadow *text_shadow_shadow(const struct text_shadow *self) {
    return self->value.some ? &self->value.value : nullptr;
}
