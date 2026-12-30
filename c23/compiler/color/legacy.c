// color/src/legacy.rs
#include "color.h"

static const double POW10_1[] = {1.0, 1e1, 1e2,  1e3,  1e4,  1e5,  1e6,  1e7,
                                 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15};
const struct f64_list POW10 = {(void *)POW10_1, 16, 0};

static struct slice_x3_slice_option_bool_triple_option legacy_args_kind(struct slice body);

// Rust's `f64::clamp` for finite bounds: a NaN value stays NaN.
static double clamp_f64(double v, double low, double high) {
    if (v < low)
        return low;
    if (v > high)
        return high;
    return v;
}

// legacy.rs:20-25
struct u8_list_option legacy_ascii_key(struct slice text, struct u8_list *buffer) {
    if (text.length > buffer->count)
        return (struct u8_list_option){};
    struct u8_list key = SUBLIST(*buffer, 0, text.length);
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t b = text.at[i];
        key.at[i] = b >= 'A' && b <= 'Z' ? (uint8_t)(b + 'a' - 'A') : b;
    }
    return (struct u8_list_option){true, key};
}

// legacy.rs:28-41
struct rgba8_option legacy_simple(struct slice s) {
    struct slice hex;
    if (slice_strip_prefix(s, TEXT("#"), &hex))
        return legacy_hex_color(hex);
    if (slice_is_ignore_case(s, "transparent"))
        return (struct rgba8_option){true, {0, 0, 0, 0.0}};
    struct u8_x3_option rgb = named(s);
    if (!rgb.some)
        return (struct rgba8_option){};
    return (struct rgba8_option){true, {rgb.value.at[0], rgb.value.at[1], rgb.value.at[2], 1.0}};
}

// legacy.rs:43-57
static const uint8_t HEX_1[] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0,    1,    2,    3,    4,    5,    6,    7,    8,    9,    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 10,   11,   12,   13,   14,   15,   0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 10,   11,   12,   13,   14,   15,   0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};
const struct u8_list HEX = {(void *)HEX_1, 256, 0};

// Each digit's value, or false when one is not a hex digit (its value is 0xFF then).
static bool hex_digits(const uint8_t *bytes, uint32_t count, uint8_t *values) {
    uint8_t bits = 0;
    for (uint32_t i = 0; i < count; i++) {
        values[i] = HEX.at[bytes[i]];
        bits |= values[i];
    }
    return bits < 16;
}

// legacy.rs:59-84
struct rgba8_option legacy_hex_color(struct slice hex) {
    uint8_t d[8], c[4];
    if (hex.length == 3 || hex.length == 4) {
        uint8_t bytes[4] = {hex.at[0], hex.at[1], hex.at[2], hex.length == 3 ? 'f' : hex.at[3]};
        if (!hex_digits(bytes, 4, d))
            return (struct rgba8_option){};
        for (uint32_t i = 0; i < 4; i++)
            c[i] = (uint8_t)(d[i] * 17);
    } else if (hex.length == 6 || hex.length == 8) {
        uint8_t bytes[8] = {hex.at[0], hex.at[1], hex.at[2], hex.at[3], hex.at[4], hex.at[5], 'f', 'f'};
        if (hex.length == 8) {
            bytes[6] = hex.at[6];
            bytes[7] = hex.at[7];
        }
        if (!hex_digits(bytes, 8, d))
            return (struct rgba8_option){};
        for (uint32_t i = 0; i < 4; i++)
            c[i] = (uint8_t)((d[2 * i] << 4) | d[2 * i + 1]);
    } else {
        return (struct rgba8_option){};
    }
    return (struct rgba8_option){true, {c[0], c[1], c[2], c[3] / 255.0}};
}

// legacy.rs:92-116
struct f64_option legacy_css_number(struct slice word) {
    struct slice body = word;
    bool negative = false;
    if (word.length && word.at[0] == '-') {
        negative = true;
        body = slice_from(word, 1);
    } else if (word.length && word.at[0] == '+') {
        body = slice_from(word, 1);
    }
    uint64_t mantissa = 0;
    uint32_t digits = 0, point = 0;
    bool has_point = false;
    for (uint32_t i = 0; i < body.length; i++) {
        uint8_t b = body.at[i];
        if (b >= '0' && b <= '9' && digits < 15) {
            mantissa = mantissa * 10 + (uint64_t)(b - '0');
            digits++;
        } else if (b == '.' && !has_point) {
            has_point = true;
            point = digits;
        } else {
            return num_css_f64(word);
        }
    }
    if (digits == 0 || (has_point && point == digits))
        return (struct f64_option){};
    double value = (double)mantissa / POW10.at[digits - (has_point ? point : digits)];
    return (struct f64_option){true, negative ? -value : value};
}

// legacy.rs:130-140
struct slice_f64_pair_option legacy_angle_unit(struct slice t) {
    if (!t.length)
        return (struct slice_f64_pair_option){};
    uint8_t last = t.at[t.length - 1] | 0x20;
    struct slice unit;
    double scale;
    if (last == 'g') {
        unit = TEXT("deg");
        scale = 1.0;
    } else if (last == 'd' && t.length >= 4 && (t.at[t.length - 4] | 0x20) == 'g') {
        unit = TEXT("grad");
        scale = 0.9;
    } else if (last == 'd') {
        unit = TEXT("rad");
        scale = 180.0 / 3.14159265358979323846;
    } else if (last == 'n') {
        unit = TEXT("turn");
        scale = 360.0;
    } else {
        return (struct slice_f64_pair_option){};
    }
    if (t.length < unit.length)
        return (struct slice_f64_pair_option){};
    struct slice value = slice_to(t, t.length - unit.length);
    if (!slice_equal_ignore_case(slice_from(t, value.length), unit))
        return (struct slice_f64_pair_option){};
    return (struct slice_f64_pair_option){true, {value, scale}};
}

// legacy.rs:142-155
struct legacy_arg_option legacy_component(struct slice t) {
    if (!t.length)
        return (struct legacy_arg_option){};
    uint8_t last = t.at[t.length - 1];
    if (last == '%') {
        struct f64_option pct = legacy_css_number(slice_to(t, t.length - 1));
        if (!pct.some)
            return (struct legacy_arg_option){};
        return (struct legacy_arg_option){true, {LEGACY_ARG_PCT, .pct = pct.value}};
    }
    if (is_ascii_letter(last)) {
        if (slice_equal_ignore_case(t, TEXT("none")))
            return (struct legacy_arg_option){true, {LEGACY_ARG_NONE}};
        struct slice_f64_pair_option unit = legacy_angle_unit(t);
        if (!unit.some)
            return (struct legacy_arg_option){};
        struct f64_option angle = legacy_css_number(unit.value.first);
        if (!angle.some)
            return (struct legacy_arg_option){};
        return (struct legacy_arg_option){true, {LEGACY_ARG_ANGLE, .angle = angle.value * unit.value.second}};
    }
    struct f64_option num = legacy_css_number(t);
    if (!num.some)
        return (struct legacy_arg_option){};
    return (struct legacy_arg_option){true, {LEGACY_ARG_NUM, .num = num.value}};
}

// legacy.rs:160-160
static const uint32_t SPACE_1[] = {' ', '\t', '\n', '\r', '\x0c'};
const struct scalar_list SPACE = {(void *)SPACE_1, 5, 0};

// legacy.rs:163-165
bool legacy_is_css_space(uint8_t b) {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == '\x0c';
}

// legacy.rs:168-175
struct slice legacy_trim(struct slice s) {
    struct slice t = legacy_trim_start(s);
    uint32_t end = t.length;
    while (end > 0 && legacy_is_css_space(t.at[end - 1]))
        end--;
    return slice_to(t, end);
}

// legacy.rs:178-185
struct slice legacy_trim_start(struct slice s) {
    uint32_t start = 0;
    while (start < s.length && legacy_is_css_space(s.at[start]))
        start++;
    return slice_from(s, start);
}

// legacy.rs:188-204
struct slice_list legacy_words(struct slice s) {
    struct slice_list out = {};
    uint32_t i = 0;
    for (;;) {
        while (i < s.length && legacy_is_css_space(s.at[i]))
            i++;
        if (i >= s.length)
            break;
        uint32_t start = i;
        while (i < s.length && !legacy_is_css_space(s.at[i]))
            i++;
        PUSH(&out, slice_range(s, start, i));
    }
    return out;
}

// A part of comma-separated syntax that is empty, has a space or a slash, or is `none`.
static bool legacy_bad_comma_part(struct slice p) {
    return !p.length || slice_contains(p, TEXT(" ")) || slice_contains(p, TEXT("/"))
           || slice_equal_ignore_case(p, TEXT("none"));
}

// legacy.rs:207-234
// `a, b, c[, d]` or `a b c [/ d]`, plus whether comma-separated legacy syntax was used.
static struct slice_x3_slice_option_bool_triple_option legacy_args_kind(struct slice body) {
    body = legacy_trim(body);
    if (slice_contains(body, TEXT(","))) {
        struct slice_list parts = slice_split(body, TEXT(","));
        if (parts.count < 3 || parts.count > 4)
            return (struct slice_x3_slice_option_bool_triple_option){};
        struct slice_x3 channels = {};
        for (uint32_t i = 0; i < 3; i++)
            channels.at[i] = legacy_trim(parts.at[i]);
        struct slice_option alpha = {};
        if (parts.count == 4)
            alpha = (struct slice_option){true, legacy_trim(parts.at[3])};
        // Comma-separated syntax takes no `none` or slash (CSS Color 4 §4.1.2).
        if (legacy_bad_comma_part(channels.at[0]) || legacy_bad_comma_part(channels.at[1])
            || legacy_bad_comma_part(channels.at[2]) || (alpha.some && legacy_bad_comma_part(alpha.value)))
            return (struct slice_x3_slice_option_bool_triple_option){};
        return (struct slice_x3_slice_option_bool_triple_option){true, {channels, alpha, true}};
    }
    struct slice main = body, after = {};
    struct slice_option alpha = {};
    if (slice_split_once(body, TEXT("/"), &main, &after))
        alpha = (struct slice_option){true, legacy_trim(after)};
    struct slice_list parts = legacy_words(main);
    if (parts.count != 3 || (alpha.some && !alpha.value.length))
        return (struct slice_x3_slice_option_bool_triple_option){};
    struct slice_x3 channels = {{parts.at[0], parts.at[1], parts.at[2]}};
    return (struct slice_x3_slice_option_bool_triple_option){true, {channels, alpha, false}};
}

// legacy.rs:238-241
struct slice_x3_slice_option_pair_option legacy_args(struct slice body) {
    struct slice_x3_slice_option_bool_triple_option kind = legacy_args_kind(body);
    if (!kind.some)
        return (struct slice_x3_slice_option_pair_option){};
    return (struct slice_x3_slice_option_pair_option){true, {kind.value.first, kind.value.second}};
}

// legacy.rs:243-252
struct f64_bool_pair_option legacy_alpha_arg(struct slice_option t) {
    double a = 1.0;
    bool missing = false;
    if (t.some) {
        struct legacy_arg_option arg = legacy_component(t.value);
        if (!arg.some)
            return (struct f64_bool_pair_option){};
        if (arg.value.kind == LEGACY_ARG_NONE) {
            a = 0.0;
            missing = true;
        } else if (arg.value.kind == LEGACY_ARG_NUM) {
            a = arg.value.num;
        } else if (arg.value.kind == LEGACY_ARG_PCT) {
            a = arg.value.pct / 100.0;
        } else {
            return (struct f64_bool_pair_option){};
        }
    }
    return (struct f64_bool_pair_option){true, {clamp_f64(a, 0.0, 1.0), missing}};
}

// legacy.rs:255-257
struct f64_option legacy_alpha_value(struct slice_option t) {
    struct f64_bool_pair_option alpha = legacy_alpha_arg(t);
    if (!alpha.some)
        return (struct f64_option){};
    return (struct f64_option){true, alpha.value.first};
}

// legacy.rs:259-261
uint8_t legacy_channel(double v) {
    double r = round(clamp_f64(v, 0.0, 255.0));
    // `as u8` saturates, and maps NaN to 0.
    if (!(r > 0.0))
        return 0;
    if (r >= 255.0)
        return 255;
    return (uint8_t)r;
}

// The value of an sRGB channel, or false for an angle.
static bool srgb_channel_value(struct legacy_arg c, double *out) {
    if (c.kind == LEGACY_ARG_NONE) {
        *out = 0.0;
        return true;
    }
    if (c.kind == LEGACY_ARG_NUM) {
        *out = clamp_f64(c.num, 0.0, 255.0);
        return true;
    }
    if (c.kind == LEGACY_ARG_PCT) {
        *out = clamp_f64(c.pct * 255.0 / 100.0, 0.0, 255.0);
        return true;
    }
    return false;
}

// A saturation or lightness as a fraction, clamped to `top`; false for a form it does not take.
static bool hsl_fraction(struct legacy_arg x, bool legacy, double top, double *out) {
    if (x.kind == LEGACY_ARG_NONE) {
        *out = 0.0;
        return true;
    }
    if (x.kind == LEGACY_ARG_PCT) {
        *out = clamp_f64(x.pct / 100.0, 0.0, top);
        return true;
    }
    if (x.kind == LEGACY_ARG_NUM && !legacy) {
        *out = clamp_f64(x.num / 100.0, 0.0, top);
        return true;
    }
    return false;
}

// legacy.rs:279-379
struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option legacy_function_key(struct u8_list name,
                                                                          struct slice body, bool computed) {
    struct slice text = {(const char *)name.at, name.count};
    enum legacy_space space;
    if (slice_in(text, "rgb", "rgba"))
        space = LEGACY_SPACE_SRGB;
    else if (slice_in(text, "hsl", "hsla"))
        space = LEGACY_SPACE_HSL;
    else if (slice_is(text, "hwb"))
        space = LEGACY_SPACE_HWB;
    else
        return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};

    struct slice_x3_slice_option_bool_triple_option kind = legacy_args_kind(body);
    if (!kind.some)
        return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};
    struct slice_x3 parts = kind.value.first;
    struct slice_option alpha = kind.value.second;
    bool legacy = kind.value.third;

    struct legacy_arg c[3];
    for (uint32_t i = 0; i < 3; i++) {
        struct legacy_arg_option arg = legacy_component(parts.at[i]);
        if (!arg.some)
            return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};
        c[i] = arg.value;
    }
    struct f64_bool_pair_option alpha_arg = legacy_alpha_arg(alpha);
    if (!alpha_arg.some)
        return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};
    double a = alpha_arg.value.first;
    bool alpha_missing = alpha_arg.value.second;
    struct bool_x4 missing = {{c[0].kind == LEGACY_ARG_NONE, c[1].kind == LEGACY_ARG_NONE,
                               c[2].kind == LEGACY_ARG_NONE, alpha_missing}};

    if (space == LEGACY_SPACE_SRGB) {
        // Legacy syntax: all numbers or all percentages.
        if (legacy) {
            uint32_t pct = 0;
            for (uint32_t i = 0; i < 3; i++)
                pct += c[i].kind == LEGACY_ARG_PCT;
            if (pct != 0 && pct != 3)
                return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};
        }
        double v[3];
        for (uint32_t i = 0; i < 3; i++) {
            if (!srgb_channel_value(c[i], &v[i]))
                return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};
        }
        struct rgba8 rgba = {legacy_channel(v[0]), legacy_channel(v[1]), legacy_channel(v[2]), a};
        struct f64_x3 unit = {{v[0] / 255.0, v[1] / 255.0, v[2] / 255.0}};
        return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){true, {rgba, unit, missing, space}};
    }

    double h = 0.0;
    if (c[0].kind == LEGACY_ARG_NUM)
        h = c[0].num;
    else if (c[0].kind == LEGACY_ARG_ANGLE)
        h = c[0].angle;
    else if (c[0].kind == LEGACY_ARG_PCT)
        return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};

    // Chrome caps both percentages only on its fast path: the comma syntax, or literal percentages
    // after a hue with a number alpha. A number, a `none`, a percentage alpha or a computed value
    // converts to RGB before clipping; CSS Color 4 §7.1 sets no upper bound.
    bool is_hwb = space == LEGACY_SPACE_HWB;
    bool fast = (c[0].kind == LEGACY_ARG_NUM || c[0].kind == LEGACY_ARG_ANGLE) && c[1].kind == LEGACY_ARG_PCT
                && c[2].kind == LEGACY_ARG_PCT && !alpha_missing
                && !(alpha.some && slice_ends(alpha.value, TEXT("%")));
    double top = is_hwb || !(legacy || (fast && !computed)) ? INFINITY : 1.0;
    double s, l;
    if (!hsl_fraction(c[1], legacy, top, &s) || !hsl_fraction(c[2], legacy, top, &l))
        return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};
    struct f64_f64_f64_triple rgb;
    if (is_hwb) {
        if (legacy)
            return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){};
        rgb = legacy_hwb(h, s, l);
    } else {
        rgb = legacy_hsl(h, s, l);
    }
    struct rgba8 rgba = {legacy_channel(rgb.first * 255.0), legacy_channel(rgb.second * 255.0),
                         legacy_channel(rgb.third * 255.0), a};
    struct f64_x3 hsl_parts = {{legacy_degrees(h), s * 100.0, l * 100.0}};
    return (struct rgba8_f64_x3_bool_x4_legacy_space_tuple_option){true, {rgba, hsl_parts, missing, space}};
}

// legacy.rs:381-388
double legacy_degrees(double h) {
    double m = fmod(h, 360.0);
    return m < 0.0 ? m + 360.0 : m;
}

// One channel of `hsl`, for the hue offset `h30` (in 30-degree steps), lightness `l` and `a`.
static double hsl_channel(double n, double h30, double l, double a) {
    double k = fmod(n + h30, 12.0);
    return l - a * clamp_f64(fmin(k - 3.0, 9.0 - k), -1.0, 1.0);
}

// legacy.rs:390-398
struct f64_f64_f64_triple legacy_hsl(double h, double s, double l) {
    double h30 = legacy_degrees(h) / 30.0;
    double a = s * fmin(l, 1.0 - l);
    return (struct f64_f64_f64_triple){hsl_channel(0.0, h30, l, a), hsl_channel(8.0, h30, l, a),
                                       hsl_channel(4.0, h30, l, a)};
}

// legacy.rs:400-408
struct f64_f64_f64_triple legacy_hwb(double h, double w, double b) {
    if (w + b >= 1.0) {
        double g = w / (w + b);
        return (struct f64_f64_f64_triple){g, g, g};
    }
    struct f64_f64_f64_triple rgb = legacy_hsl(h, 1.0, 0.5);
    double scale = 1.0 - w - b;
    return (struct f64_f64_f64_triple){rgb.first * scale + w, rgb.second * scale + w, rgb.third * scale + w};
}
