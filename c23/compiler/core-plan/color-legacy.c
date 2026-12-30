// engine/core-plan/src/../../../color/src/legacy.rs
#include "core-plan.h"

static const double LEGACY_POW10_1[] = {1.0, 1e1, 1e2,  1e3,  1e4,  1e5,  1e6,  1e7,
                                        1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15};
const struct f64_list LEGACY_POW10 = {(void *)LEGACY_POW10_1, 16, 0};


static double legacy_clamp(double x, double low, double high) {
    return x < low ? low : x > high ? high : x;
}

// legacy.rs:20-25
struct u8_list_option computed_legacy_ascii_key(struct slice text, struct u8_list *buffer) {
    if (text.length > buffer->count)
        return (struct u8_list_option){};
    for (uint32_t i = 0; i < text.length; i++)
        buffer->at[i] = (uint8_t)ascii_lower((uint8_t)text.at[i]);
    return (struct u8_list_option){true, SUBLIST(*buffer, 0, text.length)};
}

// legacy.rs:28-41
struct legacy_rgba8_option computed_legacy_simple(struct slice s) {
    struct slice hex;
    if (slice_strip_prefix(s, TEXT("#"), &hex))
        return computed_legacy_hex_color(hex);
    if (slice_equal_ignore_case(s, TEXT("transparent")))
        return (struct legacy_rgba8_option){true, {0, 0, 0, 0.0}};
    struct u8_x3_option rgb = legacy_named_named(s);
    if (!rgb.some)
        return (struct legacy_rgba8_option){};
    return (struct legacy_rgba8_option){true, {rgb.value.at[0], rgb.value.at[1], rgb.value.at[2], 1.0}};
}

// legacy.rs:43-57
static const uint8_t LEGACY_HEX_1[256] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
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
const struct u8_list LEGACY_HEX = {(void *)LEGACY_HEX_1, 256, 0};

// legacy.rs:59-84
// The hex values of `bytes`, or false when one of them is not a hex digit.
static bool legacy_hex_digits(const uint8_t *bytes, uint8_t *values, uint32_t count) {
    uint8_t bits = 0;
    for (uint32_t i = 0; i < count; i++) {
        values[i] = LEGACY_HEX.at[bytes[i]];
        bits |= values[i];
    }
    return bits < 16;
}

struct legacy_rgba8_option computed_legacy_hex_color(struct slice hex) {
    const uint8_t *s = (const uint8_t *)hex.at;
    uint8_t digits[8], rgba[4];
    if (hex.length == 3) {
        uint8_t bytes[4] = {s[0], s[1], s[2], 'f'};
        if (!legacy_hex_digits(bytes, digits, 4))
            return (struct legacy_rgba8_option){};
        for (uint32_t i = 0; i < 4; i++)
            rgba[i] = (uint8_t)(digits[i] * 17);
    } else if (hex.length == 4) {
        if (!legacy_hex_digits(s, digits, 4))
            return (struct legacy_rgba8_option){};
        for (uint32_t i = 0; i < 4; i++)
            rgba[i] = (uint8_t)(digits[i] * 17);
    } else if (hex.length == 6 || hex.length == 8) {
        uint8_t a0 = 'f', a1 = 'f';
        if (hex.length == 8) {
            a0 = s[6];
            a1 = s[7];
        }
        uint8_t bytes[8] = {s[0], s[1], s[2], s[3], s[4], s[5], a0, a1};
        if (!legacy_hex_digits(bytes, digits, 8))
            return (struct legacy_rgba8_option){};
        for (uint32_t i = 0; i < 4; i++)
            rgba[i] = (uint8_t)((digits[2 * i] << 4) | digits[2 * i + 1]);
    } else {
        return (struct legacy_rgba8_option){};
    }
    return (struct legacy_rgba8_option){true, {rgba[0], rgba[1], rgba[2], (double)rgba[3] / 255.0}};
}

// legacy.rs:92-116
// With at most 15 digits both operands of the division are exact in binary64.
struct f64_option computed_legacy_css_number(struct slice word) {
    bool negative = word.length && word.at[0] == '-';
    uint32_t start = word.length && (word.at[0] == '-' || word.at[0] == '+') ? 1 : 0;
    uint64_t mantissa = 0;
    size_t digits = 0, point = 0;
    bool has_point = false;
    for (uint32_t i = start; i < word.length; i++) {
        uint8_t b = (uint8_t)word.at[i];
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
    double value = (double)mantissa / LEGACY_POW10.at[has_point ? digits - point : 0];
    return (struct f64_option){true, negative ? -value : value};
}

// legacy.rs:130-140
// Split off an angle unit and return the numeric token and its scale in degrees.
struct slice_f64_pair_option computed_legacy_angle_unit(struct slice t) {
    if (!t.length)
        return (struct slice_f64_pair_option){};
    uint8_t last = (uint8_t)t.at[t.length - 1] | 0x20;
    struct slice unit;
    double scale;
    switch (last) {
    case 'g':
        unit = TEXT("deg");
        scale = 1.0;
        break;
    case 'd':
        if (t.length >= 4 && ((uint8_t)t.at[t.length - 4] | 0x20) == 'g') {
            unit = TEXT("grad");
            scale = 0.9;
        } else {
            unit = TEXT("rad");
            scale = 180.0 / M_PI;
        }
        break;
    case 'n':
        unit = TEXT("turn");
        scale = 360.0;
        break;
    default:
        return (struct slice_f64_pair_option){};
    }
    if (t.length < unit.length)
        return (struct slice_f64_pair_option){};
    uint32_t split = t.length - unit.length;
    // The split must be at a character boundary: a byte that continues a character is not one.
    if (((uint8_t)t.at[split] & 0xC0) == 0x80)
        return (struct slice_f64_pair_option){};
    if (!slice_equal_ignore_case(slice_from(t, split), unit))
        return (struct slice_f64_pair_option){};
    return (struct slice_f64_pair_option){true, {{t.at, split}, scale}};
}

// legacy.rs:142-155
struct arg_option computed_legacy_component(struct slice t) {
    if (!t.length)
        return (struct arg_option){};
    uint8_t last = (uint8_t)t.at[t.length - 1];
    if (last == '%') {
        struct f64_option pct = computed_legacy_css_number((struct slice){t.at, t.length - 1});
        if (!pct.some)
            return (struct arg_option){};
        return (struct arg_option){true, {.kind = ARG_PCT, .pct = pct.value}};
    }
    if (is_ascii_letter(last)) {
        if (t.length == 4 && slice_equal_ignore_case(t, TEXT("none")))
            return (struct arg_option){true, {.kind = ARG_NONE}};
        struct slice_f64_pair_option unit = computed_legacy_angle_unit(t);
        if (!unit.some)
            return (struct arg_option){};
        struct f64_option value = computed_legacy_css_number(unit.value.first);
        if (!value.some)
            return (struct arg_option){};
        return (struct arg_option){true, {.kind = ARG_ANGLE, .angle = value.value * unit.value.second}};
    }
    struct f64_option num = computed_legacy_css_number(t);
    if (!num.some)
        return (struct arg_option){};
    return (struct arg_option){true, {.kind = ARG_NUM, .num = num.value}};
}

// legacy.rs:160-160
// CSS's white space, as code points.
static const uint32_t LEGACY_SPACE_1[] = {' ', '\t', '\n', '\r', '\x0c'};
const struct scalar_list LEGACY_SPACE = {(void *)LEGACY_SPACE_1, 5, 0};

// legacy.rs:163-165
bool computed_legacy_is_css_space(uint8_t b) {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == '\x0c';
}

// legacy.rs:168-175
struct slice computed_legacy_trim(struct slice s) {
    struct slice rest = computed_legacy_trim_start(s);
    uint32_t end = rest.length;
    while (end > 0 && computed_legacy_is_css_space((uint8_t)rest.at[end - 1]))
        end--;
    return (struct slice){rest.at, end};
}

// legacy.rs:178-185
struct slice computed_legacy_trim_start(struct slice s) {
    uint32_t start = 0;
    while (start < s.length && computed_legacy_is_css_space((uint8_t)s.at[start]))
        start++;
    return slice_from(s, start);
}

// legacy.rs:188-204
struct slice_list computed_legacy_words(struct slice s) {
    struct slice_list words = {};
    uint32_t i = 0;
    for (;;) {
        while (i < s.length && computed_legacy_is_css_space((uint8_t)s.at[i]))
            i++;
        if (i >= s.length)
            return words;
        uint32_t start = i;
        while (i < s.length && !computed_legacy_is_css_space((uint8_t)s.at[i]))
            i++;
        struct slice word = {s.at + start, i - start};
        PUSH(&words, word);
    }
}

// A channel of the comma syntax that is empty, has a space or a slash, or is `none`.
static bool legacy_bad_channel(struct slice p) {
    return p.length == 0 || slice_contains(p, TEXT(" ")) || slice_contains(p, TEXT("/"))
           || slice_equal_ignore_case(p, TEXT("none"));
}

// legacy.rs:207-234
// `a, b, c[, d]` or `a b c [/ d]`, plus whether comma-separated legacy syntax was used.
struct slice_x3_slice_option_bool_triple_option computed_legacy_args_kind(struct slice body) {
    body = computed_legacy_trim(body);
    if (slice_contains(body, TEXT(","))) {
        struct slice_list parts = slice_split(body, TEXT(","));
        if (parts.count < 3 || parts.count > 4)
            return (struct slice_x3_slice_option_bool_triple_option){};
        struct slice channels[3];
        for (uint32_t i = 0; i < 3; i++) {
            channels[i] = computed_legacy_trim(parts.at[i]);
            if (legacy_bad_channel(channels[i]))
                return (struct slice_x3_slice_option_bool_triple_option){};
        }
        struct slice_option alpha = {};
        if (parts.count == 4) {
            alpha = (struct slice_option){true, computed_legacy_trim(parts.at[3])};
            if (legacy_bad_channel(alpha.value))
                return (struct slice_x3_slice_option_bool_triple_option){};
        }
        struct slice_x3 triple = {{channels[0], channels[1], channels[2]}};
        return (struct slice_x3_slice_option_bool_triple_option){true, {triple, alpha, true}};
    }
    struct slice main = body, after;
    struct slice_option alpha = {};
    if (slice_split_once(body, TEXT("/"), &main, &after))
        alpha = (struct slice_option){true, computed_legacy_trim(after)};
    struct slice_list words = computed_legacy_words(main);
    if (words.count != 3 || (alpha.some && alpha.value.length == 0))
        return (struct slice_x3_slice_option_bool_triple_option){};
    struct slice_x3 triple = {{words.at[0], words.at[1], words.at[2]}};
    return (struct slice_x3_slice_option_bool_triple_option){true, {triple, alpha, false}};
}

// legacy.rs:243-252
struct f64_bool_pair_option computed_legacy_alpha_arg(struct slice_option t) {
    double a = 1.0;
    bool missing = false;
    if (t.some) {
        struct arg_option c = computed_legacy_component(t.value);
        if (!c.some)
            return (struct f64_bool_pair_option){};
        switch (c.value.kind) {
        case ARG_NONE:
            a = 0.0;
            missing = true;
            break;
        case ARG_NUM:
            a = c.value.num;
            break;
        case ARG_PCT:
            a = c.value.pct / 100.0;
            break;
        case ARG_ANGLE:
            return (struct f64_bool_pair_option){};
        }
    }
    return (struct f64_bool_pair_option){true, {legacy_clamp(a, 0.0, 1.0), missing}};
}

// legacy.rs:259-261
uint8_t computed_legacy_channel(double v) {
    double rounded = round(legacy_clamp(v, 0.0, 255.0));
    // `as u8` saturates, and NaN gives 0.
    if (!(rounded > 0.0))
        return 0;
    if (rounded >= 255.0)
        return 255;
    return (uint8_t)rounded;
}

// legacy.rs:272-277
struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option legacy_function(
    struct slice name, struct slice body) {
    uint8_t lower[4];
    struct u8_list buffer = {lower, 4, 4};
    struct u8_list_option key = computed_legacy_ascii_key(name, &buffer);
    if (!key.some)
        return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
    return computed_legacy_function_key(key.value, body, false);
}

// A saturation or lightness of an hsl or hwb colour as a fraction up to `top`; false where the
// syntax takes no such number.
static bool legacy_fraction(struct arg x, bool legacy, double top, double *out) {
    switch (x.kind) {
    case ARG_NONE:
        *out = 0.0;
        return true;
    case ARG_PCT:
        *out = legacy_clamp(x.pct / 100.0, 0.0, top);
        return true;
    case ARG_NUM:
        if (legacy)
            return false;
        *out = legacy_clamp(x.num / 100.0, 0.0, top);
        return true;
    case ARG_ANGLE:
        return false;
    }
    return false;
}

// legacy.rs:279-379
struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option
computed_legacy_function_key(struct u8_list name, struct slice body, bool computed) {
    struct slice text = {(const char *)name.at, name.count};
    enum core_plan_legacy_legacy_space space;
    if (slice_is(text, "rgb") || slice_is(text, "rgba"))
        space = CORE_PLAN_LEGACY_LEGACY_SPACE_SRGB;
    else if (slice_is(text, "hsl") || slice_is(text, "hsla"))
        space = CORE_PLAN_LEGACY_LEGACY_SPACE_HSL;
    else if (slice_is(text, "hwb"))
        space = CORE_PLAN_LEGACY_LEGACY_SPACE_HWB;
    else
        return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};

    struct slice_x3_slice_option_bool_triple_option kind = computed_legacy_args_kind(body);
    if (!kind.some)
        return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
    bool legacy = kind.value.third;
    struct arg c[3];
    for (uint32_t i = 0; i < 3; i++) {
        struct arg_option component = computed_legacy_component(kind.value.first.at[i]);
        if (!component.some)
            return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
        c[i] = component.value;
    }
    struct f64_bool_pair_option alpha = computed_legacy_alpha_arg(kind.value.second);
    if (!alpha.some)
        return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
    double a = alpha.value.first;
    bool alpha_missing = alpha.value.second;
    struct bool_x4 missing = {
        {c[0].kind == ARG_NONE, c[1].kind == ARG_NONE, c[2].kind == ARG_NONE, alpha_missing}};

    if (space == CORE_PLAN_LEGACY_LEGACY_SPACE_SRGB) {
        // Legacy syntax: all numbers or all percentages.
        if (legacy) {
            uint32_t pct = 0;
            for (uint32_t i = 0; i < 3; i++)
                pct += c[i].kind == ARG_PCT;
            if (pct != 0 && pct != 3)
                return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
        }
        double v[3] = {0.0, 0.0, 0.0};
        for (uint32_t i = 0; i < 3; i++) {
            switch (c[i].kind) {
            case ARG_NONE:
                v[i] = 0.0;
                break;
            case ARG_NUM:
                v[i] = legacy_clamp(c[i].num, 0.0, 255.0);
                break;
            case ARG_PCT:
                v[i] = legacy_clamp(c[i].pct * 255.0 / 100.0, 0.0, 255.0);
                break;
            case ARG_ANGLE:
                return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
            }
        }
        struct legacy_rgba8 rgba = {computed_legacy_channel(v[0]), computed_legacy_channel(v[1]),
                                    computed_legacy_channel(v[2]), a};
        struct f64_x3 values = {{v[0] / 255.0, v[1] / 255.0, v[2] / 255.0}};
        return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){
            true, {rgba, values, missing, space}};
    }

    double h = 0.0;
    switch (c[0].kind) {
    case ARG_NONE:
        break;
    case ARG_NUM:
        h = c[0].num;
        break;
    case ARG_ANGLE:
        h = c[0].angle;
        break;
    case ARG_PCT:
        return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
    }
    bool is_hwb = space == CORE_PLAN_LEGACY_LEGACY_SPACE_HWB;
    // Chrome caps both percentages only on its fast path: the comma
    // syntax, or literal percentages after a hue with a number alpha.
    // A number, a `none`, a percentage alpha or a computed value
    // converts to RGB before clipping; CSS Color 4 §7.1 sets no upper
    // bound.
    bool fast = (c[0].kind == ARG_NUM || c[0].kind == ARG_ANGLE) && c[1].kind == ARG_PCT
                && c[2].kind == ARG_PCT && !alpha_missing
                && !(kind.value.second.some && slice_ends(kind.value.second.value, TEXT("%")));
    double top = (is_hwb || !(legacy || (fast && !computed))) ? INFINITY : 1.0;
    double s = 0.0, l = 0.0;
    if (!legacy_fraction(c[1], legacy, top, &s) || !legacy_fraction(c[2], legacy, top, &l))
        return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
    if (is_hwb && legacy)
        return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){};
    struct f64_f64_f64_triple rgb = is_hwb ? computed_legacy_hwb(h, s, l) : computed_legacy_hsl(h, s, l);
    struct legacy_rgba8 rgba = {computed_legacy_channel(rgb.first * 255.0),
                                computed_legacy_channel(rgb.second * 255.0),
                                computed_legacy_channel(rgb.third * 255.0), a};
    struct f64_x3 values = {{computed_legacy_degrees(h), s * 100.0, l * 100.0}};
    return (struct legacy_rgba8_f64_x3_bool_x4_core_plan_legacy_legacy_space_tuple_option){
        true, {rgba, values, missing, space}};
}

// legacy.rs:381-388
double computed_legacy_degrees(double h) {
    double x = fmod(h, 360.0);
    return x < 0.0 ? x + 360.0 : x;
}

// One channel of an hsl colour; `n` is 0, 8 or 4 for red, green and blue.
static double legacy_hsl_channel(double n, double h30, double l, double a) {
    double k = fmod(n + h30, 12.0);
    return l - a * legacy_clamp(fmin(k - 3.0, 9.0 - k), -1.0, 1.0);
}

// legacy.rs:390-398
struct f64_f64_f64_triple computed_legacy_hsl(double h, double s, double l) {
    double h30 = computed_legacy_degrees(h) / 30.0;
    double a = s * fmin(l, 1.0 - l);
    return (struct f64_f64_f64_triple){legacy_hsl_channel(0.0, h30, l, a), legacy_hsl_channel(8.0, h30, l, a),
                                       legacy_hsl_channel(4.0, h30, l, a)};
}

// legacy.rs:400-408
struct f64_f64_f64_triple computed_legacy_hwb(double h, double w, double b) {
    if (w + b >= 1.0) {
        double g = w / (w + b);
        return (struct f64_f64_f64_triple){g, g, g};
    }
    struct f64_f64_f64_triple rgb = computed_legacy_hsl(h, 1.0, 0.5);
    double f_r = rgb.first * (1.0 - w - b) + w;
    double f_g = rgb.second * (1.0 - w - b) + w;
    double f_b = rgb.third * (1.0 - w - b) + w;
    return (struct f64_f64_f64_triple){f_r, f_g, f_b};
}
