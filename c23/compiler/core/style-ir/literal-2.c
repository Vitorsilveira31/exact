// engine/core/src/style_ir/literal.rs
#include "../core.h"

static const struct u8_u8_pair SNAP_ALIGN_TABLE_1[] = {
    {0, 0}, {1, 1}, {2, 2}, {3, 3}, {0, 1}, {0, 2}, {0, 3}, {1, 0},
    {1, 2}, {1, 3}, {2, 0}, {2, 1}, {2, 3}, {3, 0}, {3, 1}, {3, 2},
};
static const struct u8_u8_pair_list SNAP_ALIGN_TABLE = {(void *)SNAP_ALIGN_TABLE_1, 16, 0};

static const struct slice ALIGN_WORDS[] = {TEXT("none"), TEXT("start"), TEXT("end"), TEXT("center")};
static const struct slice AXIS_WORDS[] = {TEXT("x"), TEXT("y"), TEXT("both")};

static uint32_t literal_f32_bits(float x) {
    uint32_t bits;
    memcpy(&bits, &x, sizeof bits);
    return bits;
}

// A float as Rust's `as u32` gives it: truncated, saturated at both ends, and NaN is 0.
static uint32_t literal_u32_of(float n) {
    if (!(n > 0))
        return 0;
    if (n >= 4294967296.0f)
        return UINT32_MAX;
    return (uint32_t)n;
}

// Whether a float is a whole number, or so large that it has no fraction.
static bool literal_integral(float n) {
    return n >= 16777216.0f || n == (float)literal_u32_of(n);
}

// The keyword of `scroll-snap-align` at `w`, as its index in `ALIGN_WORDS`.
static bool snap_word(struct slice w, uint8_t *out) {
    for (uint8_t i = 0; i < 4; i++) {
        if (slice_equal_ignore_case(w, ALIGN_WORDS[i])) {
            *out = i;
            return true;
        }
    }
    return false;
}

// Appends a token of `aspect_ratio`; false when six tokens are already there.
static bool aspect_push(struct slice *parts, size_t *len, struct slice token) {
    if (*len == 6)
        return false;
    parts[(*len)++] = token;
    return true;
}

// A number of `aspect_ratio`: finite and not negative, and it still fits a float.
static bool aspect_number(struct slice text, double *n) {
    return slice_f64(text, n) && isfinite((float)*n) && *n >= 0;
}

// literal.rs:460-467
struct u16_option literal_scrollbar_width(struct slice word) {
    if (slice_is(word, "auto"))
        return (struct u16_option){true, 0};
    if (slice_is(word, "thin"))
        return (struct u16_option){true, 1};
    if (slice_is(word, "none"))
        return (struct u16_option){true, 2};
    return (struct u16_option){};
}

// literal.rs:470-490
struct u16_option literal_scroll_snap_type(struct slice s) {
    struct slice_list parts = slice_split_ascii_whitespace(s);
    if (!parts.count || parts.count > 2)
        return (struct u16_option){};
    struct slice first = parts.at[0];
    bool has_second = parts.count == 2;
    struct slice second = has_second ? parts.at[1] : (struct slice){};
    if (!has_second && slice_equal_ignore_case(first, TEXT("none")))
        return (struct u16_option){true, 0};
    uint16_t axis = 0;
    while (axis < 3 && !slice_equal_ignore_case(first, AXIS_WORDS[axis]))
        axis++;
    if (axis == 3)
        return (struct u16_option){};
    axis++;
    if (!has_second || slice_equal_ignore_case(second, TEXT("proximity")))
        return (struct u16_option){true, (uint16_t)(axis + 3)};
    if (slice_equal_ignore_case(second, TEXT("mandatory")))
        return (struct u16_option){true, axis};
    return (struct u16_option){};
}

// literal.rs:493-513
struct u16_option literal_scroll_snap_align(struct slice s) {
    struct slice_list parts = slice_split_ascii_whitespace(s);
    uint8_t block = 0, inline_axis = 0;
    if (!parts.count || parts.count > 2 || !snap_word(parts.at[0], &block))
        return (struct u16_option){};
    inline_axis = block;
    if (parts.count == 2 && !snap_word(parts.at[1], &inline_axis))
        return (struct u16_option){};
    for (uint32_t i = 0; i < SNAP_ALIGN_TABLE.count; i++) {
        struct u8_u8_pair pair = SNAP_ALIGN_TABLE.at[i];
        if (pair.first == block && pair.second == inline_axis)
            return (struct u16_option){true, (uint16_t)i};
    }
    return (struct u16_option){};
}

// literal.rs:518-538
// Keep a decimal ratio such as 1.4 as 14 / 10 when both scaled
// components fit exactly. Rounding it down to f32 before the layout
// quotient can lose a layout unit on every card in a row.
struct u32_x2 literal_ratio_bits(double w, double h) {
    float original[2] = {(float)w, (float)h};
    if ((double)original[0] != w || (double)original[1] != h) {
        double scale = 10.;
        while (fmax(w, h) * scale <= (double)FLT_MAX) {
            float pair[2] = {(float)(w * scale), (float)(h * scale)};
            // Large finite floats are already integral. Dividing back
            // rejects rounded integers as well as overflow.
            if (literal_integral(pair[0]) && literal_integral(pair[1]) && (double)pair[0] / scale == w
                && (double)pair[1] / scale == h)
                return (struct u32_x2){{literal_f32_bits(pair[0]), literal_f32_bits(pair[1])}};
            scale *= 10.;
        }
    }
    return (struct u32_x2){{literal_f32_bits(original[0]), literal_f32_bits(original[1])}};
}

// literal.rs:542-554
struct value_style_value_option literal_text_fit(struct slice css) {
    struct slice_list words = slice_split_ascii_whitespace(css);
    if (words.count == 1 && slice_equal_ignore_case(words.at[0], TEXT("none")))
        return (struct value_style_value_option){
            true, {.kind = VALUE_STYLE_VALUE_FACTOR, .factor = literal_f32_bits(100.0f)}};
    if (words.count != 2 || !slice_equal_ignore_case(words.at[0], TEXT("shrink")))
        return (struct value_style_value_option){};
    struct slice number = {};
    float limit = 0;
    if (!slice_strip_suffix(words.at[1], TEXT("%"), &number) || !slice_f32(number, &limit))
        return (struct value_style_value_option){};
    if (!(limit > 0 && limit <= 100))
        return (struct value_style_value_option){};
    return (struct value_style_value_option){
        true, {.kind = VALUE_STYLE_VALUE_FACTOR, .factor = literal_f32_bits(limit)}};
}

// literal.rs:557-616
struct value_style_value_option literal_aspect_ratio(struct slice css) {
    struct slice parts[6] = {};
    size_t len = 0;
    struct slice_list words = slice_split_ascii_whitespace(css);
    for (uint32_t w = 0; w < words.count; w++) {
        struct slice rest = words.at[w];
        while (rest.length) {
            struct slice head = {}, tail = {};
            if (!slice_split_once(rest, TEXT("/"), &head, &tail)) {
                if (!aspect_push(parts, &len, rest))
                    return (struct value_style_value_option){};
                break;
            }
            if (head.length && !aspect_push(parts, &len, head))
                return (struct value_style_value_option){};
            if (!aspect_push(parts, &len, TEXT("/")))
                return (struct value_style_value_option){};
            rest = tail;
        }
    }
    size_t i = 0;
    bool automatic = false, has_ratio = false;
    struct u32_x2 ratio = {};
    while (i < len) {
        struct slice token = parts[i++];
        if (slice_equal_ignore_case(token, TEXT("auto"))) {
            if (automatic)
                return (struct value_style_value_option){};
            automatic = true;
            continue;
        }
        if (has_ratio)
            return (struct value_style_value_option){};
        double w = 0, h = 1.0;
        if (!aspect_number(token, &w))
            return (struct value_style_value_option){};
        if (i < len && slice_is(parts[i], "/")) {
            i++;
            if (i >= len)
                return (struct value_style_value_option){};
            struct slice next = parts[i++];
            if (!aspect_number(next, &h))
                return (struct value_style_value_option){};
        }
        ratio = literal_ratio_bits(w, h);
        has_ratio = true;
    }
    if (automatic && !has_ratio)
        return (struct value_style_value_option){true, {.kind = VALUE_STYLE_VALUE_AUTO}};
    if (!automatic && has_ratio)
        return (struct value_style_value_option){true, {.kind = VALUE_STYLE_VALUE_RATIO, .ratio = ratio}};
    if (automatic)
        return (struct value_style_value_option){true,
                                                 {.kind = VALUE_STYLE_VALUE_AUTO_RATIO, .auto_ratio = ratio}};
    return (struct value_style_value_option){};
}

// literal.rs:621-628
struct bool_bool_bool_triple literal_scroll_snap_type_axes(uint8_t code) {
    code &= 7;
    return (struct bool_bool_bool_triple){
        code == 1 || code == 3 || code == 4 || code == 6,
        code == 2 || code == 3 || code == 5 || code == 6,
        code >= 1 && code <= 3,
    };
}

// literal.rs:650-657
uint8_t literal_scroll_snap_align_along(uint8_t code, bool vertical) {
    size_t index = code < 15 ? code : 15;
    struct u8_u8_pair pair = SNAP_ALIGN_TABLE.at[index];
    return vertical ? pair.first : pair.second;
}
