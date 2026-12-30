// engine/core/src/style_ir/literal.rs
#include "../core.h"
#include <stdckdint.h>

static struct f32_option literal_text_number(struct slice number);

static const struct slice LITERAL_BORDER_STYLE_WORDS[] = {
    TEXT("none"), TEXT("hidden"), TEXT("solid"), TEXT("inset"), TEXT("dotted"), TEXT("dashed"),
};
static const struct slice LITERAL_JUSTIFY_WORDS[] = {
    TEXT("normal"),   TEXT("start"),         TEXT("end"),          TEXT("center"),       TEXT("flex-start"),
    TEXT("flex-end"), TEXT("space-between"), TEXT("space-around"), TEXT("space-evenly"), TEXT("stretch"),
};
static const struct slice LITERAL_ALIGN_SELF_WORDS[] = {
    TEXT("auto"),       TEXT("normal"),   TEXT("start"),   TEXT("end"),      TEXT("center"),
    TEXT("flex-start"), TEXT("flex-end"), TEXT("stretch"), TEXT("baseline"),
};
static const struct slice LITERAL_OVERFLOW_WORDS[] = {
    TEXT("visible"), TEXT("hidden"), TEXT("scroll"), TEXT("auto"), TEXT("clip"),
};
static const struct slice LITERAL_WRAP_WORDS[] = {TEXT("nowrap"), TEXT("wrap"), TEXT("wrap-reverse")};
static const struct slice LITERAL_WHITE_SPACE_WORDS[] = {
    TEXT("normal"), TEXT("pre-wrap"), TEXT("nowrap"), TEXT("pre-line"), TEXT("pre"),
};
static const struct slice LITERAL_TEXT_OVERFLOW_WORDS[] = {TEXT("clip"), TEXT("ellipsis"),
                                                           TEXT("-exact-middle")};
static const struct slice LITERAL_TEXT_ALIGN_WORDS[] = {
    TEXT("left"), TEXT("center"), TEXT("right"), TEXT("justify"), TEXT("start"), TEXT("end"),
};
static const struct slice LITERAL_CORNER_STYLE_WORDS[] = {
    TEXT("dynamic"), TEXT("small"), TEXT("medium"), TEXT("large"), TEXT("capsule"),
};
static const struct slice LITERAL_FIELD_SIZING_WORDS[] = {TEXT("fixed"), TEXT("content")};
static const struct slice LITERAL_OVERSCROLL_WORDS[] = {TEXT("auto"), TEXT("contain"), TEXT("none")};
static const struct slice LITERAL_SNAP_STOP_WORDS[] = {TEXT("normal"), TEXT("always")};
static const struct slice LITERAL_OVERFLOW_WRAP_WORDS[] = {TEXT("normal"), TEXT("break-word"),
                                                           TEXT("anywhere")};
static const struct slice LITERAL_HYPHENS_WORDS[] = {TEXT("none"), TEXT("manual"), TEXT("auto")};
static const struct slice LITERAL_TEXT_BOX_TRIM_WORDS[] = {
    TEXT("none"),
    TEXT("trim-start"),
    TEXT("trim-end"),
    TEXT("trim-both"),
};
static const struct slice LITERAL_TEXT_BOX_EDGE_WORDS[] = {
    TEXT("auto"),           TEXT("text"),          TEXT("cap"), TEXT("ex"), TEXT("text-alphabetic"),
    TEXT("cap-alphabetic"), TEXT("ex-alphabetic"),
};
static const struct slice LITERAL_TEXT_WRAP_WORDS[] = {TEXT("auto"), TEXT("balance")};
static const struct slice LITERAL_WRITING_MODE_WORDS[] = {TEXT("horizontal-tb"), TEXT("vertical-rl")};
static const struct slice LITERAL_TEXT_TRANSFORM_WORDS[] = {
    TEXT("none"),
    TEXT("uppercase"),
    TEXT("lowercase"),
    TEXT("capitalize"),
};
static const struct slice LITERAL_FONT_FAMILY_WORDS[] = {
    TEXT("system-ui"), TEXT("ui-sans-serif"), TEXT("sans-serif"), TEXT("ui-serif"),
    TEXT("serif"),     TEXT("ui-monospace"),  TEXT("monospace"),  TEXT("ui-rounded"),
};
static const struct slice LITERAL_SIZE_WORDS[] = {TEXT("min-content"), TEXT("max-content"),
                                                  TEXT("fit-content")};

static struct value_style_value_option literal_some(struct value_style_value value) {
    return (struct value_style_value_option){true, value};
}

// The word's index plus `first`, when the word is one of `words`.
static struct value_style_value_option literal_word(struct slice s, struct slice_list words, uint16_t first) {
    for (uint32_t i = 0; i < words.count; i++) {
        if (slice_equal(s, words.at[i]))
            return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = first + i});
    }
    return (struct value_style_value_option){};
}

static struct value_style_value_option literal_word_ignore_case(struct slice s, struct slice_list words,
                                                                uint16_t first) {
    for (uint32_t i = 0; i < words.count; i++) {
        if (slice_equal_ignore_case(s, words.at[i]))
            return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = first + i});
    }
    return (struct value_style_value_option){};
}

// A finite number as Rust's `as u32` gives it: truncated, saturated at both ends, NaN is 0.
static uint32_t literal_u32_of(double n) {
    if (!(n > 0))
        return 0;
    if (n >= 4294967295.0)
        return UINT32_MAX;
    return (uint32_t)n;
}

// A number as Rust's `as i32` gives it: truncated, saturated at both ends, NaN is 0.
static int32_t literal_i32_of(double n) {
    if (isnan(n))
        return 0;
    if (n <= -2147483648.0)
        return INT32_MIN;
    if (n >= 2147483647.0)
        return INT32_MAX;
    return (int32_t)n;
}

// The index of the first `e` or `E`, or the length when there is none.
static uint32_t literal_exponent_at(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == 'e' || text.at[i] == 'E')
            return i;
    }
    return text.length;
}

// The digit at `i` of `whole` followed by `fraction`.
static uint8_t literal_digit_at(struct slice whole, struct slice fraction, uint32_t i) {
    return i < whole.length ? whole.at[i] : fraction.at[i - whole.length];
}

// The text of `css` before `unit`, when `css` ends with `unit` ignoring ASCII case and the cut is at a
// character boundary.
static bool literal_unit_number(struct slice css, struct slice unit, struct slice *number) {
    if (css.length < unit.length)
        return false;
    uint32_t mid = css.length - unit.length;
    if (mid < css.length && (css.at[mid] & 0xC0) == 0x80)
        return false;
    if (!slice_equal_ignore_case(slice_from(css, mid), unit))
        return false;
    *number = slice_to(css, mid);
    return true;
}

// literal.rs:11-19
struct value_flex_direction_option value_flex_direction_from_word(struct slice word) {
    if (slice_is(word, "row"))
        return (struct value_flex_direction_option){true, VALUE_FLEX_DIRECTION_ROW};
    if (slice_is(word, "column"))
        return (struct value_flex_direction_option){true, VALUE_FLEX_DIRECTION_COLUMN};
    if (slice_is(word, "row-reverse"))
        return (struct value_flex_direction_option){true, VALUE_FLEX_DIRECTION_ROW_REVERSE};
    if (slice_is(word, "column-reverse"))
        return (struct value_flex_direction_option){true, VALUE_FLEX_DIRECTION_COLUMN_REVERSE};
    return (struct value_flex_direction_option){};
}

// literal.rs:21-23
bool value_flex_direction_reversed(enum value_flex_direction self) {
    return self == VALUE_FLEX_DIRECTION_ROW_REVERSE || self == VALUE_FLEX_DIRECTION_COLUMN_REVERSE;
}

// literal.rs:27-29
bool literal_clears(struct slice text) {
    struct slice trimmed = slice_trim(text);
    return !trimmed.length || slice_in(trimmed, "inherit", "unset", "initial");
}

// literal.rs:57-60
struct value_style_value_option literal_fractional_points(struct style_prop_id property, float points) {
    struct value_style_value value = {VALUE_STYLE_VALUE_POINTS, .points = float_bits(points)};
    if (!style_prop_id_accepts(property, value))
        return (struct value_style_value_option){};
    return literal_some(value);
}

// literal.rs:62-73
struct value_style_value_option literal_length(struct style_prop_id property, double n, bool signed_) {
    double units = n * 64.;
    if ((!signed_ && n < 0.) || !isfinite(units) || fabs(units) > (double)INT32_MAX)
        return (struct value_style_value_option){};
    int32_t raw = (int32_t)units;
    if (units == (double)raw)
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_LENGTH, .length = raw});
    return literal_fractional_points(property, (float)n);
}

// literal.rs:76-78
struct value_style_value_option literal_pixel_line_height(float px) {
    int32_t units;
    struct core_fault error = {};
    if (!points_point_units(px, &units, &error))
        return (struct value_style_value_option){};
    return literal_some((struct value_style_value){VALUE_STYLE_VALUE_LENGTH, .length = units});
}

// literal.rs:82-85
struct value_style_value_option literal_line_gap(float px) {
    int32_t room;
    struct core_fault error = {};
    if (!points_point_units(px, &room, &error) || room > MAX_ROOM)
        return (struct value_style_value_option){};
    return literal_some((struct value_style_value){VALUE_STYLE_VALUE_LENGTH, .length = ~room});
}

// literal.rs:87-94
static struct f32_option literal_text_number(struct slice number) {
    // Rust accepts a trailing decimal point, including before an exponent. CSS requires a digit.
    struct slice before = slice_to(number, literal_exponent_at(number));
    if (slice_ends(before, TEXT(".")))
        return (struct f32_option){};
    double n;
    if (!slice_f64(number, &n) || !(fabs(n) <= (double)FLT_MAX))
        return (struct f32_option){};
    return (struct f32_option){true, (float)n};
}

// literal.rs:97-101
struct value_style_value_option literal_rem_line_height(struct slice number) {
    struct f32_option n = literal_text_number(number);
    if (!n.some)
        return (struct value_style_value_option){};
    // The kernel first resolves relative lengths at the initial CSS font size.
    if (n.value >= 0.f && isfinite(n.value * 16.f))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_REM, .rem = float_bits(n.value)});
    return (struct value_style_value_option){};
}

// literal.rs:103-117
struct value_style_value_option literal_letter_spacing(struct slice text) {
    struct slice css = slice_trim_of(text, TEXT("\t\n\f\r "));
    if (slice_equal_ignore_case(css, TEXT("normal")))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_FACTOR, .factor = 0});
    struct slice number;
    if (literal_unit_number(css, TEXT("rem"), &number)) {
        struct f32_option n = literal_text_number(number);
        if (!n.some)
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_REM, .rem = float_bits(n.value)});
    }
    if (literal_unit_number(css, TEXT("em"), &number)) {
        struct f32_option n = literal_text_number(number);
        if (!n.some)
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_EM, .em = float_bits(n.value)});
    }
    if (literal_unit_number(css, TEXT("px"), &number)) {
        struct f32_option n = literal_text_number(number);
        if (!n.some)
            return (struct value_style_value_option){};
        return literal_some(
            (struct value_style_value){VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(n.value)});
    }
    return (struct value_style_value_option){};
}

// literal.rs:119-133
struct u32_option literal_colour(struct slice s) {
    if (slice_equal_ignore_case(s, TEXT("transparent")))
        return (struct u32_option){true, 0};
    struct slice hex;
    if (!slice_strip_prefix(s, TEXT("#"), &hex))
        return (struct u32_option){};
    uint32_t n = 0;
    for (uint32_t i = 0; i < hex.length; i++) {
        uint8_t c = hex.at[i];
        if (!is_ascii_hex(c))
            return (struct u32_option){};
        uint32_t digit = is_ascii_digit(c) ? c - '0' : (uint32_t)((c | 0x20) - 'a' + 10);
        n = n * 16 + digit;
    }
    switch (hex.length) {
    case 6:
        return (struct u32_option){true, (n << 8) | 255};
    case 8:
        return (struct u32_option){true, n};
    default:
        return (struct u32_option){};
    }
}

// literal.rs:135-164
struct i32_option literal_basis_points(struct slice s) {
    bool negative = slice_starts(s, TEXT("-"));
    struct slice body = s;
    if (slice_starts(s, TEXT("+")) || negative)
        body = slice_from(s, 1);
    struct slice mantissa = body;
    int64_t exponent = 0;
    uint32_t e = literal_exponent_at(body);
    if (e < body.length) {
        mantissa = slice_to(body, e);
        if (!slice_i64(slice_from(body, e + 1), &exponent))
            return (struct i32_option){};
    }
    struct slice whole = mantissa, fraction = {};
    slice_split_once(mantissa, TEXT("."), &whole, &fraction);
    uint32_t total = whole.length + fraction.length;
    if (total == 0)
        return (struct i32_option){};
    for (uint32_t i = 0; i < total; i++) {
        if (!is_ascii_digit(literal_digit_at(whole, fraction, i)))
            return (struct i32_option){};
    }
    uint32_t tail = 0;
    while (tail < total && literal_digit_at(whole, fraction, total - 1 - tail) == '0')
        tail++;
    uint32_t significant = total - tail;
    if (significant == 0)
        return (struct i32_option){true, 0};
    if (negative)
        return (struct i32_option){};
    int64_t shift;
    if (ckd_add(&shift, exponent, 2))
        return (struct i32_option){};
    if (ckd_sub(&shift, shift, (int64_t)fraction.length))
        return (struct i32_option){};
    if (ckd_add(&shift, shift, (int64_t)tail))
        return (struct i32_option){};
    if (shift < 0 || shift > UINT32_MAX)
        return (struct i32_option){};
    // 10 to the power `shift`, refused when it does not fit an i32.
    int32_t scale = 1;
    for (int64_t k = 0; k < shift; k++) {
        if (ckd_mul(&scale, scale, 10))
            return (struct i32_option){};
    }
    int32_t base = 0;
    for (uint32_t i = 0; i < significant; i++) {
        int32_t digit = literal_digit_at(whole, fraction, i) - '0';
        if (ckd_mul(&base, base, 10) || ckd_add(&base, base, digit))
            return (struct i32_option){};
    }
    int32_t value;
    if (ckd_mul(&value, base, scale))
        return (struct i32_option){};
    return (struct i32_option){true, value};
}

// literal.rs:166-171
struct value_style_value_option literal_keyword(struct slice s, struct slice_list words) {
    return literal_word(s, words, 0);
}

// literal.rs:175-177
struct value_style_value_option literal_value(struct style_prop_id property, struct literal_literal value) {
    return literal_value_in(property, value, NAMED_STYLES);
}

// The border width arm of literal.rs:181-457.
static struct value_style_value_option literal_border_width(struct literal_literal value) {
    double n = 0;
    if (value.kind == LITERAL_LITERAL_NUMBER) {
        n = value.number;
    } else if (value.kind == LITERAL_LITERAL_STR && slice_is(value.str, "-exact-hairline")) {
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_HAIRLINE});
    } else if (value.kind == LITERAL_LITERAL_STR && slice_ends(value.str, TEXT("rem"))) {
        struct slice number;
        float rem;
        if (!slice_strip_suffix(value.str, TEXT("rem"), &number) || !slice_f32(number, &rem))
            return (struct value_style_value_option){};
        if (!(rem >= 0.f && isfinite(rem)))
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_REM, .rem = float_bits(rem)});
    } else if (value.kind == LITERAL_LITERAL_STR) {
        struct slice number;
        if (!slice_strip_suffix(value.str, TEXT("px"), &number) || !slice_f64(number, &n))
            return (struct value_style_value_option){};
    } else {
        return (struct value_style_value_option){};
    }
    float factor = (float)n;
    if (!(n >= 0. && isfinite(factor)))
        return (struct value_style_value_option){};
    return literal_some((struct value_style_value){VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(factor)});
}

// The value of a length, a percentage, `auto`, an intrinsic size or a `rem` for a sized property, or
// the length of a number (literal.rs:282-300).
static struct value_style_value_option literal_sized(struct style_prop_id property,
                                                     struct literal_literal value, bool signed_, bool sizing,
                                                     bool padding) {
    if (value.kind == LITERAL_LITERAL_NUMBER)
        return literal_length(property, value.number, signed_);
    if (value.kind == LITERAL_LITERAL_BOOL)
        return (struct value_style_value_option){};
    struct slice s = value.str;
    struct slice number;
    if (slice_is(s, "auto") && (signed_ || sizing))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_AUTO});
    if ((signed_ || sizing || padding) && slice_ends(s, TEXT("%"))) {
        if (!slice_strip_suffix(s, TEXT("%"), &number))
            return (struct value_style_value_option){};
        struct i32_option percent = literal_basis_points(number);
        if (!percent.some)
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_PERCENT, .percent = percent.value});
    }
    if (slice_ends(s, TEXT("rem"))) {
        float rem;
        if (!slice_strip_suffix(s, TEXT("rem"), &number) || !slice_f32(number, &rem))
            return (struct value_style_value_option){};
        if (!(isfinite(rem) && (signed_ || rem >= 0.f)))
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_REM, .rem = float_bits(rem)});
    }
    if (sizing && !slice_ends(s, TEXT("px"))) {
        struct slice trimmed = slice_trim_of(s, TEXT("\t\n\f\r "));
        if ((style_prop_id_equal(property, STYLE_PROP_ID_MAX_WIDTH)
             || style_prop_id_equal(property, STYLE_PROP_ID_MAX_HEIGHT))
            && slice_equal_ignore_case(trimmed, TEXT("none")))
            return literal_some((struct value_style_value){VALUE_STYLE_VALUE_AUTO});
        return literal_word_ignore_case(trimmed, LIST_AT(struct slice_list, LITERAL_SIZE_WORDS), 0);
    }
    double n;
    if (!slice_strip_suffix(s, TEXT("px"), &number) || !slice_f64(number, &n))
        return (struct value_style_value_option){};
    return literal_length(property, n, signed_);
}

// The colour of a colour word, or the pair of a `light-dark(…)` function (literal.rs:306-318).
static struct value_style_value_option literal_colour_value(struct slice s) {
    struct u32_option colour = literal_colour(s);
    if (colour.some)
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_COLOR, .color = colour.value});
    struct slice inner, body, light, dark;
    if (!slice_strip_prefix(s, TEXT("light-dark("), &inner) || !slice_strip_suffix(inner, TEXT(")"), &body))
        return (struct value_style_value_option){};
    if (!slice_split_once(body, TEXT(","), &light, &dark))
        return (struct value_style_value_option){};
    struct u32_option light_colour = literal_colour(slice_trim(light));
    if (!light_colour.some)
        return (struct value_style_value_option){};
    struct u32_option dark_colour = literal_colour(slice_trim(dark));
    if (!dark_colour.some)
        return (struct value_style_value_option){};
    return literal_some((struct value_style_value){VALUE_STYLE_VALUE_COLOR_PAIR,
                                                   .color_pair = {{light_colour.value, dark_colour.value}}});
}

// literal.rs:181-457
struct value_style_value_option literal_value_in(struct style_prop_id property, struct literal_literal value,
                                                 const struct named_named *names) {
    if (style_prop_id_scroll_margin(property))
        property = STYLE_PROP_ID_MARGIN_TOP;
    else if (style_prop_id_scroll_spacing(property))
        property = STYLE_PROP_ID_PAD_TOP;
    if (style_prop_id_border_style_side(property).some) {
        if (value.kind != LITERAL_LITERAL_STR)
            return (struct value_style_value_option){};
        return literal_word(value.str, LIST_AT(struct slice_list, LITERAL_BORDER_STYLE_WORDS), 0);
    }
    if (style_prop_id_border_width_side(property).some)
        return literal_border_width(value);
    bool signed_ = style_prop_id_margin_side(property).some || style_prop_id_offset(property);
    bool sizing = style_prop_id_sizing(property);
    bool padding =
        style_prop_id_equal(property, STYLE_PROP_ID_PADDING) || style_prop_id_padding_side(property).some;
    bool is_str = value.kind == LITERAL_LITERAL_STR;
    bool is_num = value.kind == LITERAL_LITERAL_NUMBER;
    struct slice s = is_str ? value.str : (struct slice){};

    if (style_prop_id_equal(property, STYLE_PROP_ID_SHORTHAND) && value.kind == LITERAL_LITERAL_BOOL)
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = value.bool_});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_WEIGHT)
        && slice_is(s, "-exact-heading-title-weight"))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_HEADING_WEIGHT});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_APPEARANCE) && slice_is(s, "auto"))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 1});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_APPEARANCE) && slice_is(s, "none"))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 2});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_TEXT_ALIGN))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_TEXT_ALIGN_WORDS), 1);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_WEIGHT) && slice_is(s, "normal"))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 400});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_WEIGHT) && slice_is(s, "bold"))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 700});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_WEIGHT)) {
        uint16_t n;
        if (!slice_u16(s, &n) || n < 1 || n > 1000)
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = n});
    }
    if (is_num && style_prop_id_equal(property, STYLE_PROP_ID_WEIGHT) && value.number >= 1.
        && value.number <= 1000. && value.number == (double)(uint16_t)value.number)
        return literal_some(
            (struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = (uint16_t)value.number});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_FONT_SIZE)
        && slice_starts(slice_trim_start(s), TEXT("-"))) {
        if (!names)
            return (struct value_style_value_option){};
        struct u16_option id = names->id(s);
        if (!id.some)
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_NAMED_FONT, .named_font = id.value});
    }
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_FONT_SIZE) && slice_ends(s, TEXT("em"))
        && !slice_ends(s, TEXT("rem"))) {
        struct slice number;
        float factor;
        if (!slice_strip_suffix(s, TEXT("em"), &number) || !slice_f32(number, &factor))
            return (struct value_style_value_option){};
        if (!(factor >= 0.f && isfinite(factor)))
            return (struct value_style_value_option){};
        return literal_some(
            (struct value_style_value){VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(factor)});
    }
    if (is_str
        && ((style_prop_id_equal(property, STYLE_PROP_ID_BOX_SIZING) && slice_is(s, "content-box"))
            || (style_prop_id_equal(property, STYLE_PROP_ID_POSITION) && slice_is(s, "static"))))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 0});
    if (is_str
        && ((style_prop_id_equal(property, STYLE_PROP_ID_BOX_SIZING) && slice_is(s, "border-box"))
            || (style_prop_id_equal(property, STYLE_PROP_ID_POSITION) && slice_is(s, "relative"))))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 1});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_POSITION) && slice_is(s, "absolute"))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 2});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_POSITION) && slice_is(s, "sticky"))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 3});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_POSITION) && slice_is(s, "fixed"))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 4});
    if (is_num && style_prop_id_equal(property, STYLE_PROP_ID_LINE_CLAMP)
        && value.number == (double)literal_u32_of(value.number))
        return literal_some(
            (struct value_style_value){VALUE_STYLE_VALUE_INTEGER, .integer = literal_u32_of(value.number)});
    if (is_num && style_prop_id_equal(property, STYLE_PROP_ID_ORDER)
        && value.number == (double)literal_i32_of(value.number))
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_INTEGER,
                                                       .integer = (uint32_t)literal_i32_of(value.number)});
    if (is_num
        && (style_prop_id_equal(property, STYLE_PROP_ID_SHRINK)
            || style_prop_id_equal(property, STYLE_PROP_ID_FLEX_GROW))
        && value.number >= 0. && isfinite((float)value.number))
        return literal_some(
            (struct value_style_value){VALUE_STYLE_VALUE_FACTOR, .factor = float_bits((float)value.number)});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_LINE_HEIGHT)) {
        struct slice number;
        if (!slice_strip_suffix(s, TEXT("rem"), &number) || !names)
            return (struct value_style_value_option){};
        return names->rem_line_height(number);
    }
    if (is_str && SYSTEM_SPACING
        && (style_prop_id_equal(property, STYLE_PROP_ID_GAP)
            || style_prop_id_equal(property, STYLE_PROP_ID_ROW_GAP)
            || style_prop_id_equal(property, STYLE_PROP_ID_COLUMN_GAP))
        && slice_is(s, "-exact-system"))
        return literal_some(VALUE_STYLE_VALUE_SYSTEM_GAP);
    if (signed_ || sizing || padding || style_prop_id_equal(property, STYLE_PROP_ID_FONT_SIZE)
        || style_prop_id_equal(property, STYLE_PROP_ID_ROW_GAP)
        || style_prop_id_equal(property, STYLE_PROP_ID_COLUMN_GAP)
        || style_prop_id_equal(property, STYLE_PROP_ID_GAP)
        || style_prop_id_equal(property, STYLE_PROP_ID_BORDER))
        return literal_sized(property, value, signed_, sizing, padding);
    if (is_num && style_prop_id_equal(property, STYLE_PROP_ID_LETTER_SPACING)
        && isfinite((float)value.number))
        return literal_some(
            (struct value_style_value){VALUE_STYLE_VALUE_FACTOR, .factor = float_bits((float)value.number)});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_LETTER_SPACING))
        return literal_letter_spacing(s);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_COLOR))
        return literal_colour_value(s);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_DISPLAY)) {
        if (slice_is(s, "block"))
            return literal_some(
                (struct value_style_value){VALUE_STYLE_VALUE_DISPLAY, .display = VALUE_DISPLAY_BLOCK});
        if (slice_is(s, "flex"))
            return literal_some(
                (struct value_style_value){VALUE_STYLE_VALUE_DISPLAY, .display = VALUE_DISPLAY_FLEX});
        if (slice_is(s, "none"))
            return literal_some(
                (struct value_style_value){VALUE_STYLE_VALUE_DISPLAY, .display = VALUE_DISPLAY_NONE});
        if (slice_is(s, "grid"))
            return literal_some(
                (struct value_style_value){VALUE_STYLE_VALUE_DISPLAY, .display = VALUE_DISPLAY_GRID});
        return (struct value_style_value_option){};
    }
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_FLEX_DIRECTION)) {
        struct value_flex_direction_option direction = value_flex_direction_from_word(s);
        if (!direction.some)
            return (struct value_style_value_option){};
        return literal_some(
            (struct value_style_value){VALUE_STYLE_VALUE_FLEX_DIRECTION, .flex_direction = direction.value});
    }
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_DIRECTION)) {
        if (slice_is(s, "ltr"))
            return literal_some(
                (struct value_style_value){VALUE_STYLE_VALUE_DIRECTION, .direction = VALUE_DIRECTION_LTR});
        if (slice_is(s, "rtl"))
            return literal_some(
                (struct value_style_value){VALUE_STYLE_VALUE_DIRECTION, .direction = VALUE_DIRECTION_RTL});
        return (struct value_style_value_option){};
    }
    if (is_str
        && (style_prop_id_equal(property, STYLE_PROP_ID_JUSTIFY)
            || style_prop_id_equal(property, STYLE_PROP_ID_ALIGN_CONTENT)))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_JUSTIFY_WORDS), 0);
    if (is_str
        && (style_prop_id_equal(property, STYLE_PROP_ID_ALIGN_SELF)
            || style_prop_id_equal(property, STYLE_PROP_ID_JUSTIFY_ITEMS))) {
        struct value_style_value_option word =
            literal_word(s, LIST_AT(struct slice_list, LITERAL_ALIGN_SELF_WORDS), 0);
        // `auto` is the first word: only `align-self` takes it.
        if (word.some && word.value.keyword == 0 && !style_prop_id_equal(property, STYLE_PROP_ID_ALIGN_SELF))
            return (struct value_style_value_option){};
        return word;
    }
    if (is_str
        && (style_prop_id_equal(property, STYLE_PROP_ID_OVERFLOW_X)
            || style_prop_id_equal(property, STYLE_PROP_ID_OVERFLOW_Y)))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_OVERFLOW_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_WRAP))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_WRAP_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_ALIGN)) {
        enum value_align align;
        if (slice_is(s, "start"))
            align = VALUE_ALIGN_START;
        else if (slice_is(s, "flex-start"))
            align = VALUE_ALIGN_FLEX_START;
        else if (slice_is(s, "end"))
            align = VALUE_ALIGN_END;
        else if (slice_is(s, "flex-end"))
            align = VALUE_ALIGN_FLEX_END;
        else if (slice_is(s, "center"))
            align = VALUE_ALIGN_CENTER;
        else if (slice_is(s, "normal") || slice_is(s, "stretch"))
            align = VALUE_ALIGN_STRETCH;
        else if (slice_is(s, "baseline"))
            align = VALUE_ALIGN_BASELINE;
        else
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_ALIGN, .align = align});
    }
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_WHITE_SPACE))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_WHITE_SPACE_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_TEXT_FIT))
        return literal_text_fit(s);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_TEXT_OVERFLOW))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_TEXT_OVERFLOW_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_TEXT_DECORATION_LINE)) {
        if (slice_is(s, "none"))
            return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 0});
        if (slice_is(s, "underline"))
            return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 1});
        if (slice_is(s, "line-through"))
            return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 2});
        if (slice_is(s, "underline line-through") || slice_is(s, "line-through underline"))
            return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 3});
        return (struct value_style_value_option){};
    }
    if (is_num && style_prop_id_equal(property, STYLE_PROP_ID_OPACITY) && value.number >= 0.
        && value.number <= 1.)
        return literal_some(
            (struct value_style_value){VALUE_STYLE_VALUE_FACTOR, .factor = float_bits((float)value.number)});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_OPACITY)) {
        float n;
        if (!slice_f32(s, &n) || !isfinite(n) || !(n >= 0.f && n <= 1.f))
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(n)});
    }
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_CONTROL_SIZE)) {
        uint16_t size;
        if (slice_is(s, "mini"))
            size = 1;
        else if (slice_is(s, "small"))
            size = 2;
        // Named state and derives keep their authored strings.
        else if (slice_is(s, "medium") || slice_is(s, "regular"))
            size = 3;
        else if (slice_is(s, "large"))
            size = 4;
        else
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = size});
    }
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_CONTROL_CORNER_STYLE))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_CORNER_STYLE_WORDS), 1);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_FIELD_SIZING))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_FIELD_SIZING_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_SCROLLBAR_WIDTH)) {
        struct u16_option width = literal_scrollbar_width(s);
        if (!width.some)
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = width.value});
    }
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_OVERSCROLL_BEHAVIOR_Y))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_OVERSCROLL_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_SCROLL_SNAP_TYPE)) {
        struct u16_option snap = literal_scroll_snap_type(s);
        if (!snap.some)
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = snap.value});
    }
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_SCROLL_SNAP_STOP))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_SNAP_STOP_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_SCROLL_SNAP_ALIGN)) {
        struct u16_option align = literal_scroll_snap_align(s);
        if (!align.some)
            return (struct value_style_value_option){};
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = align.value});
    }
    if (is_num && style_prop_id_equal(property, STYLE_PROP_ID_ASPECT_RATIO) && isfinite(value.number)
        && value.number >= 0.)
        return literal_some((struct value_style_value){VALUE_STYLE_VALUE_RATIO,
                                                       .ratio = literal_ratio_bits(value.number, 1.)});
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_ASPECT_RATIO))
        return literal_aspect_ratio(s);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_OVERFLOW_WRAP))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_OVERFLOW_WRAP_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_HYPHENS))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_HYPHENS_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_TEXT_BOX_TRIM))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_TEXT_BOX_TRIM_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_TEXT_BOX_EDGE))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_TEXT_BOX_EDGE_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_TEXT_WRAP_STYLE))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_TEXT_WRAP_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_WRITING_MODE))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_WRITING_MODE_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_TEXT_TRANSFORM))
        return literal_word(s, LIST_AT(struct slice_list, LITERAL_TEXT_TRANSFORM_WORDS), 0);
    if (is_str && style_prop_id_equal(property, STYLE_PROP_ID_FONT_FAMILY))
        return literal_word(slice_trim(s), LIST_AT(struct slice_list, LITERAL_FONT_FAMILY_WORDS), 0);
    return (struct value_style_value_option){};
}
