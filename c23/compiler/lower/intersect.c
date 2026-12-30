// contract/lower/src/intersect.rs
#include "lower.h"

// A run of ASCII digits, not empty.
static bool intersect_digits(struct slice s) {
    if (!s.length)
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        if (!is_ascii_digit(s.at[i]))
            return false;
    }
    return true;
}

// Without its one optional sign.
static struct slice intersect_unsigned(struct slice s) {
    if (s.length && (s.at[0] == '+' || s.at[0] == '-'))
        return slice_from(s, 1);
    return s;
}

// intersect.rs:5-21
bool intersect_css_number(struct slice number) {
    struct slice mantissa = number;
    struct slice exponent = {};
    if (slice_split_once(number, TEXT("e"), &mantissa, &exponent)) {
        if (!intersect_digits(intersect_unsigned(exponent)))
            return false;
    }
    mantissa = intersect_unsigned(mantissa);
    struct slice integer = {}, fraction = {};
    if (slice_split_once(mantissa, TEXT("."), &integer, &fraction))
        return (integer.length == 0 || intersect_digits(integer)) && intersect_digits(fraction);
    return intersect_digits(mantissa);
}

// One part of a margin: a px or % length, lower case, that is a finite number.
static bool intersect_margin_part(struct slice part) {
    struct slice lower = slice_ascii_lower(part);
    struct slice number = {};
    if (!slice_strip_suffix(lower, TEXT("px"), &number) && !slice_strip_suffix(lower, TEXT("%"), &number))
        return false;
    double n = 0;
    return intersect_css_number(number) && slice_f64(number, &n) && isfinite(n);
}

// Between one and four parts, each a margin part.
static bool intersect_margin_text(struct slice text) {
    struct slice_list parts = slice_split_ascii_whitespace(text);
    if (parts.count < 1 || parts.count > 4)
        return false;
    EACH (part, parts) {
        if (!intersect_margin_part(*part))
            return false;
    }
    return true;
}

// intersect.rs:23-40
bool intersect_margin(const struct expr *value, struct syntax_span span, struct expr *out,
                      struct lower_error *error) {
    const struct expr *styled = style_syntax_style_input(value);
    if (styled->kind == EXPR_STR && intersect_margin_text(styled->str.text)) {
        *out = (struct expr){EXPR_STR, .str = {slice_ascii_lower(styled->str.text), styled->str.span}};
        return true;
    }
    return error_err(TEXT("lower-intersect-margin"),
                     TEXT("`intersect-margin` takes a literal rootMargin: one to four px or % lengths "
                          "(for example \"200px 0px\")"),
                     span, error);
}
