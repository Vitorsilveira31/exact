// svg-parse/src/color.rs
#include "svg.h"

static uint32_t color_pack_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
static struct parsed_color_option color_classify_branch(struct slice text);

// The value of one ASCII hex digit, or false for any other byte.
static bool color_hex_digit(uint8_t byte, uint8_t *value) {
    if (!is_ascii_hex(byte))
        return false;
    *value = is_ascii_digit(byte) ? (uint8_t)(byte - '0') : (uint8_t)((byte | 0x20) - 'a' + 10);
    return true;
}

// The alpha of a colour in 0–1 as a byte: Rust's `(a * 255.0).round() as u8`, which saturates and maps NaN to 0.
static uint8_t color_alpha_byte(double alpha) {
    double scaled = round(alpha * 255.0);
    if (!(scaled > 0))
        return 0;
    return scaled < 255 ? (uint8_t)scaled : 255;
}

// color.rs:8-10
// Pack `r, g, b, a` channels into `0xRRGGBBAA`.
static uint32_t color_pack_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | a;
}

// color.rs:13-24
struct u32_option color_parse_hex(struct slice text) {
    struct slice digits;
    if (!slice_strip_prefix(text, TEXT("#"), &digits))
        return (struct u32_option){};
    if (digits.length != 3 && digits.length != 4 && digits.length != 6 && digits.length != 8)
        return (struct u32_option){};
    uint8_t d[8];
    for (uint32_t i = 0; i < digits.length; i++)
        if (!color_hex_digit(digits.at[i], &d[i]))
            return (struct u32_option){};
    uint8_t r, g, b, a = 255;
    if (digits.length <= 4) {
        r = (uint8_t)(d[0] * 17);
        g = (uint8_t)(d[1] * 17);
        b = (uint8_t)(d[2] * 17);
        if (digits.length == 4)
            a = (uint8_t)(d[3] * 17);
    } else {
        r = (uint8_t)((d[0] << 4) | d[1]);
        g = (uint8_t)((d[2] << 4) | d[3]);
        b = (uint8_t)((d[4] << 4) | d[5]);
        if (digits.length == 8)
            a = (uint8_t)((d[6] << 4) | d[7]);
    }
    return (struct u32_option){true, color_pack_rgba(r, g, b, a)};
}

// color.rs:28-33
struct u32_option color_parse_srgb(struct slice text) {
    struct parsed_color_option parsed = color_classify_branch(text);
    if (!parsed.some || parsed.value.kind != PARSED_COLOR_FIXED)
        return (struct u32_option){};
    return (struct u32_option){true, parsed.value.fixed};
}

// color.rs:36-46
struct size_option color_top_level_comma(struct slice inner) {
    size_t depth = 0;
    for (uint32_t i = 0; i < inner.length; i++) {
        uint8_t byte = inner.at[i];
        if (byte == '(')
            depth++;
        else if (byte == ')')
            depth = depth > 0 ? depth - 1 : 0;
        if (byte == ',' && depth == 0)
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

// color.rs:50-55
struct slice_option color_light_dark_args(struct slice text) {
    // `text.get(..11)` is None when the text is shorter, or when byte 11 falls inside a character.
    if (text.length < 11 || (text.length > 11 && (text.at[11] & 0xC0) == 0x80))
        return (struct slice_option){};
    if (!slice_equal_ignore_case(slice_to(text, 11), TEXT("light-dark(")))
        return (struct slice_option){};
    struct slice args;
    if (!slice_strip_suffix(slice_from(text, 11), TEXT(")"), &args))
        return (struct slice_option){};
    return (struct slice_option){true, args};
}

// color.rs:119-133
static struct parsed_color_option color_classify_branch(struct slice text) {
    text = slice_trim(text);
    if (slice_starts(text, TEXT("#"))) {
        struct u32_option hex = color_parse_hex(text);
        if (!hex.some)
            return (struct parsed_color_option){};
        return (struct parsed_color_option){true, {.kind = PARSED_COLOR_FIXED, .fixed = hex.value}};
    }
    if (slice_equal_ignore_case(text, TEXT("transparent")))
        return (struct parsed_color_option){true, {.kind = PARSED_COLOR_FIXED, .fixed = 0}};
    struct color_parsed_option parsed = color_parse(text);
    if (!parsed.some)
        return (struct parsed_color_option){};
    if (parsed.value.kind != COLOR_PARSED_LEGACY)
        return (struct parsed_color_option){
            true, {.kind = PARSED_COLOR_UNSUPPORTED, .unsupported = TEXT("wide-gamut")}};
    struct rgba8 c = parsed.value.legacy.srgb;
    uint32_t rgba = color_pack_rgba(c.r, c.g, c.b, color_alpha_byte(c.a));
    return (struct parsed_color_option){true, {.kind = PARSED_COLOR_FIXED, .fixed = rgba}};
}

// color.rs:145-159
struct slice_slice_pair_option color_paint_url(struct slice body) {
    body = slice_trim_start(body);
    if (!body.length)
        return (struct slice_slice_pair_option){};
    struct slice fragment, rest;
    if (body.at[0] == '\'' || body.at[0] == '"') {
        struct slice quote = slice_to(body, 1), id, tail;
        if (!slice_split_once(slice_from(body, 1), quote, &id, &tail))
            return (struct slice_slice_pair_option){};
        if (!slice_strip_prefix(slice_trim_start(tail), TEXT(")"), &rest))
            return (struct slice_slice_pair_option){};
        fragment = id;
    } else {
        struct slice id, tail;
        if (!slice_split_once(body, TEXT(")"), &id, &tail))
            return (struct slice_slice_pair_option){};
        fragment = slice_trim_end(id);
        rest = tail;
    }
    struct slice id;
    if (!slice_strip_prefix(fragment, TEXT("#"), &id) || !id.length)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {id, slice_trim_start(rest)}};
}
