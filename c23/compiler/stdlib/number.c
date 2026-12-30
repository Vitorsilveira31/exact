// engine/stdlib/src/number.rs
#include "stdlib.h"

enum : size_t { SHORT_DIGITS = 800 };

static struct slice number_short_numeral(struct u8_list b, size_t mantissa_end);

// number.rs:10-24
double number_js_round(double x) {
    if (!isfinite(x))
        return x;
    double f = floor(x);
    double r = x - f >= 0.5 ? f + 1.0 : f;
    return r == 0.0 && signbit(x) ? -0.0 : r;
}

// number.rs:29-38
double number_js_max(double a, double b) {
    if (isnan(a) || isnan(b))
        return NAN;
    if (a > b || (a == b && !signbit(a)))
        return a;
    return b;
}

// number.rs:43-51
double number_js_min(double a, double b) {
    if (isnan(a) || isnan(b))
        return NAN;
    if (a < b || (a == b && signbit(a)))
        return a;
    return b;
}

// Advances `*i` past the ASCII digits of `text` from there, and gives how many it passed.
static size_t number_digits(struct slice text, size_t *i) {
    size_t start = *i;
    while (*i < text.length && is_ascii_digit(text.at[*i]))
        (*i)++;
    return *i - start;
}

// number.rs:58-101
struct f64_option number_parse_number(struct slice text) {
    struct slice t = text_trim(text);
    struct u8_list b = {(uint8_t *)t.at, t.length, t.length};
    size_t i = t.length && (t.at[0] == '+' || t.at[0] == '-') ? 1 : 0;
    size_t whole = number_digits(t, &i);
    size_t fraction = 0;
    if (i < t.length && t.at[i] == '.') {
        i++;
        fraction = number_digits(t, &i);
    }
    if (whole + fraction == 0)
        return (struct f64_option){};
    size_t mantissa_end = i;
    if (i < t.length && (t.at[i] == 'e' || t.at[i] == 'E')) {
        i++;
        if (i < t.length && (t.at[i] == '+' || t.at[i] == '-'))
            i++;
        if (number_digits(t, &i) == 0)
            return (struct f64_option){};
    }
    if (i != t.length)
        return (struct f64_option){};
    // `exact_num` stops an exponent at 65,536 as std does, which a numeral
    // of more digits than that can outrun (`0.`, 65,535 zeros, `1e655360`
    // is past the largest finite), so a long one is read short first.
    double n = 0;
    struct parse_float_error error = {};
    bool parsed = whole + fraction <= SHORT_DIGITS
                      ? num_parse_f64(t, &n, &error)
                      : num_parse_f64(number_short_numeral(b, mantissa_end), &n, &error);
    if (!parsed)
        return (struct f64_option){};
    bool nonzero = false;
    for (size_t k = 0; k < mantissa_end; k++)
        nonzero |= t.at[k] >= '1' && t.at[k] <= '9';
    if (!isfinite(n) || (n == 0.0 && nonzero))
        return (struct f64_option){};
    return (struct f64_option){true, n};
}

// number.rs:111-160
// A numeral `parse_number` admitted, of the same value to the double it rounds to: its first
// `SHORT_DIGITS` significant digits, a `1` after them for any nonzero rest, and the exponent that
// keeps their place; past `10^±400`, `1e±400`, which overflows or underflows as the numeral does.
static struct slice number_short_numeral(struct u8_list b, size_t mantissa_end) {
    size_t start = b.count && (b.at[0] == '+' || b.at[0] == '-') ? 1 : 0;
    bool sign = start && b.at[0] == '-';
    struct builder out = {};
    if (sign)
        put_byte(&out, '-');
    size_t point = mantissa_end - start;
    for (size_t k = start; k < mantissa_end; k++)
        if (b.at[k] == '.') {
            point = k - start;
            break;
        }
    struct u8_list digits = {};
    for (size_t k = start; k < mantissa_end; k++)
        if (is_ascii_digit(b.at[k]))
            PUSH(&digits, b.at[k]);
    size_t lead = 0;
    while (lead < digits.count && digits.at[lead] == '0')
        lead++;
    if (lead == digits.count) {
        put_byte(&out, '0');
        return built(&out);
    }
    size_t last = digits.count - 1;
    while (digits.at[last] == '0')
        last--;

    size_t r = mantissa_end + 1 < b.count ? mantissa_end + 1 : b.count;
    bool negative = false;
    if (r < b.count && (b.at[r] == '+' || b.at[r] == '-')) {
        negative = b.at[r] == '-';
        r++;
    }
    // Saturated far past any reach a numeral within `MAX_STRING` has.
    int64_t exponent = 0;
    for (; r < b.count; r++) {
        exponent = exponent * 10 + (b.at[r] - '0');
        if (exponent > ((int64_t)1 << 50))
            exponent = (int64_t)1 << 50;
    }
    if (negative)
        exponent = -exponent;
    // The value is `0.D × 10^place`, `D` the significant digits.
    int64_t place = (int64_t)point - (int64_t)lead + exponent;
    if (place < -400 || place > 400) {
        put(&out, place > 0 ? TEXT("1e400") : TEXT("1e-400"));
        return built(&out);
    }
    size_t significant = last - lead + 1;
    size_t kept = significant < SHORT_DIGITS ? significant : SHORT_DIGITS;
    for (size_t k = 0; k < kept; k++)
        put_byte(&out, digits.at[lead + k]);
    int64_t written = (int64_t)kept;
    if (kept < significant) {
        put_byte(&out, '1');
        written++;
    }
    put_byte(&out, 'e');
    js_push_js((double)(place - written), &out);
    return built(&out);
}

// number.rs:166-178
struct size_option number_at_index(size_t len, double index) {
    double i = isnan(index) ? 0.0 : trunc(index);
    double n = (double)len;
    double at = i < 0.0 ? n + i : i;
    if (at >= 0.0 && at < n)
        return (struct size_option){true, (size_t)at};
    return (struct size_option){};
}

// number.rs:183-194
bool number_range_count(double n, size_t *out, bool *error) {
    bool is_whole = isfinite(n) && trunc(n) == n && n >= 0.0;
    if (is_whole) {
        // A count past `usize` saturates.
        *out = n >= (double)SIZE_MAX ? SIZE_MAX : (size_t)n;
        return true;
    }
    *error = !isfinite(n);
    return false;
}
