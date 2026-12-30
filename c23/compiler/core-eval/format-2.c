// engine/core-eval/src/format/mod.rs
#include "core-eval.h"

enum : size_t { DECIMAL_CAPACITY = 413 };

static struct u8_list format_trim_fraction(struct u8_list frac, size_t min);
static void format_push_places(struct slice digits, uint32_t places, struct builder *out);

// The digit of zero for an empty integer part.
static uint8_t COMPACT_ZERO[] = {'0'};

// mod.rs:371-373
int64_t format_day_index(double wall) {
    double day = floor(wall / 86400000.);
    // `as` saturates, and NaN is zero.
    if (isnan(day))
        return 0;
    if (day >= 9223372036854775808.0)
        return INT64_MAX;
    if (day < -9223372036854775808.0)
        return INT64_MIN;
    return (int64_t)day;
}

// mod.rs:385-395
void decimal_write_str(struct decimal *self, struct slice s) {
    for (uint32_t i = 0; i < s.length; i++) {
        if (s.at[i] == '.')
            self->point = (struct size_option){true, self->end};
        else
            self->bytes.at[self->end++] = (uint8_t)s.at[i];
    }
}

// mod.rs:399-403
#define ZERO8 '0', '0', '0', '0', '0', '0', '0', '0'
#define ZERO64 ZERO8, ZERO8, ZERO8, ZERO8, ZERO8, ZERO8, ZERO8, ZERO8
const struct decimal DECIMAL_EMPTY = {
    .bytes = {{ZERO64, ZERO64, ZERO64, ZERO64, ZERO64, ZERO64, ZERO8, ZERO8, ZERO8, '0', '0', '0', '0', '0'}},
    .end = 1,
};

// mod.rs:407-414
struct size_u8_list_pair decimal_shortest(struct decimal *self, double n) {
    decimal_write_str(self, shortest_text((struct shortest){fabs(n)}));
    size_t start = self->bytes.at[1] == '0' ? 2 : 1;
    size_t point = self->point.some ? self->point.value : self->end;
    return (struct size_u8_list_pair){point - start, {self->bytes.at + start, (uint32_t)(self->end - start)}};
}

// mod.rs:418-452
struct u8_list_u8_list_pair decimal_rounded(struct decimal *self, double n, size_t shift, size_t min,
                                            size_t max) {
    double x = fabs(n);
    int32_t exponent = 0;
    if ((x >= 1e-6 && x < 1e21) || x == 0.)
        decimal_write_str(self, shortest_text((struct shortest){x}));
    // As in exact_num::push_js, fewer than 16 digits cannot tie.
    if (self->end == 1 || self->end - 1 >= 16) {
        *self = DECIMAL_EMPTY;
        struct slice text = js(x);
        struct slice mantissa = {}, exponent_text = {};
        if (slice_split_once(text, TEXT("e"), &mantissa, &exponent_text)) {
            slice_i32(exponent_text, &exponent);
            // Leave the leading fractional zeros in place for negative exponents.
            self->end += exponent < 0 ? (size_t)-exponent : 0;
            decimal_write_str(self, mantissa);
        } else {
            decimal_write_str(self, text);
        }
    }
    int32_t before_point = (int32_t)(self->point.some ? self->point.value : self->end) + exponent;
    if (before_point < 0)
        UNREACHABLE("usize::try_from of a negative point");
    size_t point = (size_t)before_point + shift;
    size_t cut = point + max;
    uint8_t *digits = self->bytes.at;
    if (digits[cut] >= '5') {
        size_t i = cut;
        while (i > 0 && digits[i - 1] == '9')
            i--;
        if (i == 0)
            UNREACHABLE("rounding carry without a digit to carry into");
        digits[i - 1] += 1;
        for (size_t j = i; j < cut; j++)
            digits[j] = '0';
    }
    size_t first = point - 1;
    for (size_t j = 0; j < point; j++) {
        if (digits[j] != '0') {
            first = j;
            break;
        }
    }
    struct u8_list frac = {digits + point, (uint32_t)(cut - point)};
    return (struct u8_list_u8_list_pair){
        {digits + first, (uint32_t)(point - first)},
        format_trim_fraction(frac, min),
    };
}

// mod.rs:455-458
static struct u8_list format_trim_fraction(struct u8_list frac, size_t min) {
    size_t kept = 0;
    for (uint32_t i = frac.count; i > 0; i--) {
        if (frac.at[i - 1] != '0') {
            kept = i;
            break;
        }
    }
    return (struct u8_list){frac.at, (uint32_t)(kept > min ? kept : min)};
}

// mod.rs:460-469
struct u8_list_u8_list_pair format_compact_parts(struct u8_list digits, size_t cut) {
    struct u8_list int_ = {digits.at, (uint32_t)cut};
    struct u8_list frac = {digits.at + cut, digits.count - (uint32_t)cut};
    size_t places;
    if (int_.count == 0) {
        size_t zeros = 0;
        while (zeros < frac.count && frac.at[zeros] == '0')
            zeros++;
        places = zeros + 2;
    } else if (int_.count == 1) {
        places = 1;
    } else {
        places = 0;
    }
    if (places > frac.count)
        places = frac.count;
    struct u8_list kept = format_trim_fraction((struct u8_list){frac.at, (uint32_t)places}, 0);
    if (int_.count == 0)
        int_ = (struct u8_list){COMPACT_ZERO, 1};
    return (struct u8_list_u8_list_pair){int_, kept};
}

// mod.rs:481-501
struct plan_value format_compact(double n) {
    if (!isfinite(n))
        return plan_value_str(TEXT(""));
    if (n == 0.0)
        return plan_value_str(TEXT("0"));
    struct decimal decimal = DECIMAL_EMPTY;
    struct size_u8_list_pair text = decimal_shortest(&decimal, n);
    size_t len = text.first;
    size_t scale = len ? (len - 1) / 3 : 0;
    if (scale > 4)
        scale = 4;
    struct u8_list_u8_list_pair parts = format_compact_parts(text.second, len - 3 * scale);
    struct builder out = {};
    if (n < 0.0)
        put_byte(&out, '-');
    format_grouped_number(&out, parts.first, parts.second, 5);
    if (scale > 0)
        put_byte(&out, "KMBT"[scale - 1]);
    return plan_value_str(built(&out));
}

// mod.rs:535-546
void format_grouped_number(struct builder *out, struct u8_list int_, struct u8_list frac, size_t minimum) {
    for (uint32_t i = 0; i < int_.count; i++) {
        if (int_.count >= minimum && i > 0 && (int_.count - i) % 3 == 0)
            put_byte(out, ',');
        put_byte(out, (char)int_.at[i]);
    }
    if (frac.count) {
        put_byte(out, '.');
        put(out, (struct slice){(const char *)frac.at, frac.count});
    }
}

// mod.rs:565-596
struct plan_value_option format_styled(double n, struct slice style, struct slice code,
                                       struct size_option digits) {
    struct slice symbol = {};
    size_t min = 0, max = 0, shift = 0;
    if (slice_is(style, "decimal")) {
        min = digits.some ? digits.value : 0;
        max = digits.some ? digits.value : 3;
    } else if (slice_is(style, "percent")) {
        min = max = digits.some ? digits.value : 0;
        shift = 2;
    } else if (slice_is(style, "currency")) {
        const struct slice_slice_u32_triple *found = nullptr;
        EACH (c, CURRENCIES) {
            if (slice_equal(c->first, code)) {
                found = c;
                break;
            }
        }
        if (!found)
            return (struct plan_value_option){};
        symbol = found->second;
        min = max = found->third;
    } else {
        return (struct plan_value_option){};
    }
    if (!isfinite(n))
        return (struct plan_value_option){true, plan_value_str(TEXT(""))};
    struct decimal decimal = DECIMAL_EMPTY;
    struct u8_list_u8_list_pair parts = decimal_rounded(&decimal, n, shift, min, max);
    struct builder out = {};
    if (signbit(n))
        put_byte(&out, '-');
    put(&out, symbol);
    // A symbol that ends in a letter is set apart by a no-break space.
    if (is_ascii_letter(slice_last(symbol)))
        put_code_point(&out, 0xa0);
    format_grouped_number(&out, parts.first, parts.second, 4);
    if (slice_is(style, "percent"))
        put_byte(&out, '%');
    return (struct plan_value_option){true, plan_value_str(built(&out))};
}

// mod.rs:600-602
struct u32_option format_digits(double d, uint32_t max) {
    if (d >= 0.0 && d <= (double)max && (double)(uint32_t)d == d)
        return (struct u32_option){true, (uint32_t)d};
    return (struct u32_option){};
}

// mod.rs:610-634
struct plan_value format_to_fixed(double x, uint32_t digits) {
    if (!isfinite(x))
        return plan_value_str(TEXT(""));
    if (fabs(x) >= 1e21)
        return plan_value_str(js(x));
    if (x == 0.0)
        x = 0.0;
    struct builder out = {};
    fixed_put(&out, (struct fixed){x, digits});
    // Fixed rounds ties to even. A normal magnitude is m × 2^(exp − 1075).
    // After scaling by 10^digits, exactly one remaining denominator bit
    // means a tie. Subnormals cannot tie at the supported 0 to 100 places.
    uint64_t bits = double_bits(fabs(x));
    uint32_t exp = (uint32_t)(bits >> 52);
    uint64_t m = (bits & ((1ull << 52) - 1)) | (1ull << 52);
    uint32_t zeros = 0;
    while (!(m >> zeros & 1))
        zeros++;
    // The odd numerator keeps its low two bits since 5^digits ≡ 1 mod 4.
    // A remainder of 1 means Fixed chose the lower, even neighbour. Its
    // final digit can increase by one without a carry.
    if (exp + zeros + digits == 1074 && (m >> zeros) % 4 == 1)
        out.at[out.length - 1] += 1;
    return plan_value_str(built(&out));
}

// mod.rs:639-651
struct plan_value core_eval_format_format_decimal(double units, uint32_t digits) {
    if (!isfinite(units) || trunc(units) != units)
        return plan_value_str(TEXT(""));
    // Whole units are exact at zero places, even above the exponential notation threshold.
    struct slice magnitude = fixed_text((struct fixed){fabs(units), 0});
    struct builder out = {};
    if (units < 0.0)
        put_byte(&out, '-');
    format_push_places(magnitude, digits, &out);
    return plan_value_str(built(&out));
}

// mod.rs:655-667
// The digits of an integer `n` read as `n / 10^places`: at least one digit before the point,
// `places` after it, no point for none.
static void format_push_places(struct slice digits, uint32_t places, struct builder *out) {
    size_t pad = places + 1 > digits.length ? places + 1 - digits.length : 0;
    size_t total = pad + digits.length;
    size_t cut = total - places;
    for (size_t i = 0; i < total; i++) {
        if (i == cut && places > 0)
            put_byte(out, '.');
        put_byte(out, i < pad ? '0' : digits.at[i - pad]);
    }
}
