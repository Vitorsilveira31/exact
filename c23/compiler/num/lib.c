// num/src/lib.rs
#include "num.h"

enum : size_t { MAX_DIGITS = 800 };
const struct format F64 = {.p = 52,
                           .min_e2 = -1074,
                           .max_e2 = 971,
                           .min_k = -324,
                           .max_k = 309,
                           .sign = (1ull << 63),
                           .inf = 9218868437227405312ull,
                           .nan = 9221120237041090560ull,
                           .fast_mantissa = (1ull << 53),
                           .fast_exp = 22};
const struct format F32 = {.p = 23,
                           .min_e2 = -149,
                           .max_e2 = 104,
                           .min_k = -46,
                           .max_k = 39,
                           .sign = (1ull << 31),
                           .inf = 2139095040,
                           .nan = 2143289344,
                           .fast_mantissa = (1ull << 24),
                           .fast_exp = 10};

static struct u8_list lib_bytes(struct slice text) {
    return (struct u8_list){(uint8_t *)text.at, text.length, 0};
}

// Counts the decimal digits of `s` from `*i` on, folding them into `mantissa`.
static size_t scan_digits(struct u8_list s, size_t *i, uint64_t *mantissa) {
    size_t start = *i;
    while (*i < s.count && is_ascii_digit(s.at[*i])) {
        *mantissa = *mantissa * 10 + (uint64_t)(s.at[*i] - '0');
        (*i)++;
    }
    return *i - start;
}

// lib.rs:73-75
bool num_parse_f64(struct slice s, double *out, struct parse_float_error *error) {
    uint64_t bits;
    TRY(num_parse(lib_bytes(s), &F64, &bits, error));
    *out = bits_double(bits);
    return true;
}

// lib.rs:79-129
struct f64_size_pair_option num_scan_decimal(struct u8_list s) {
    static const double POW10[16] = {
        1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15,
    };
    size_t i = s.count && (s.at[0] == '+' || s.at[0] == '-');
    uint64_t mantissa = 0;
    size_t int_digits = scan_digits(s, &i, &mantissa);
    size_t frac_digits = 0;
    if (i < s.count && s.at[i] == '.') {
        i++;
        frac_digits = scan_digits(s, &i, &mantissa);
    }
    if (int_digits + frac_digits == 0)
        return (struct f64_size_pair_option){};
    size_t end = i;
    if (i < s.count && (s.at[i] == 'e' || s.at[i] == 'E')) {
        size_t j = i + 1;
        if (j < s.count && (s.at[j] == '+' || s.at[j] == '-'))
            j++;
        if (j < s.count && is_ascii_digit(s.at[j])) {
            i = j + 1;
            while (i < s.count && is_ascii_digit(s.at[i]))
                i++;
        }
    }
    // At 15 digits both operands are exact, so division rounds just once.
    // Longer inputs may have wrapped the accumulator and use the full reader.
    double value;
    if (i == end && int_digits + frac_digits <= 15) {
        value = (double)mantissa / POW10[frac_digits];
        if (s.at[0] == '-')
            value = -value;
    } else {
        struct parse_float_error ignored = {};
        uint64_t bits;
        if (!num_parse((struct u8_list){s.at, (uint32_t)i, 0}, &F64, &bits, &ignored))
            return (struct f64_size_pair_option){};
        value = bits_double(bits);
    }
    return (struct f64_size_pair_option){true, {value, i}};
}

// lib.rs:132-134
bool num_parse_f32(struct slice s, float *out, struct parse_float_error *error) {
    uint64_t bits;
    TRY(num_parse(lib_bytes(s), &F32, &bits, error));
    *out = bits_float((uint32_t)bits);
    return true;
}

// Whether `text` is one or more ASCII digits.
static bool css_digits(struct slice text) {
    if (!text.length)
        return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_digit(text.at[i]))
            return false;
    return true;
}

// lib.rs:145-155
bool num_is_css_number(struct slice word) {
    struct slice unsigned_text = word;
    if (unsigned_text.length && (unsigned_text.at[0] == '+' || unsigned_text.at[0] == '-'))
        unsigned_text = slice_from(unsigned_text, 1);
    uint32_t e = 0;
    while (e < unsigned_text.length && unsigned_text.at[e] != 'e' && unsigned_text.at[e] != 'E')
        e++;
    struct slice mantissa = slice_to(unsigned_text, e);
    struct slice exponent = e < unsigned_text.length ? slice_from(unsigned_text, e + 1) : TEXT("0");
    if (exponent.length && (exponent.at[0] == '+' || exponent.at[0] == '-'))
        exponent = slice_from(exponent, 1);
    bool number;
    struct slice int_part = {}, frac_part = {};
    if (slice_split_once(mantissa, TEXT("."), &int_part, &frac_part))
        number = (int_part.length == 0 || css_digits(int_part)) && css_digits(frac_part);
    else
        number = css_digits(mantissa);
    return number && css_digits(exponent);
}

// lib.rs:158-163
struct f32_option num_css_f32(struct slice word) {
    if (!num_is_css_number(word))
        return (struct f32_option){};
    float n;
    struct parse_float_error error = {};
    if (!num_parse_f32(word, &n, &error) || !isfinite(n))
        return (struct f32_option){};
    return (struct f32_option){true, n};
}

// lib.rs:166-171
struct f64_option num_css_f64(struct slice word) {
    if (!num_is_css_number(word))
        return (struct f64_option){};
    double n;
    struct parse_float_error error = {};
    if (!num_parse_f64(word, &n, &error) || !isfinite(n))
        return (struct f64_option){};
    return (struct f64_option){true, n};
}

// lib.rs:174-177
struct f64_option num_css_percent(struct slice s) {
    if (!slice_ends(s, TEXT("%")))
        return (struct f64_option){};
    struct f64_option number = num_css_f64(slice_to(s, s.length - 1));
    if (!number.some)
        return (struct f64_option){};
    double ratio = number.value / 100.0;
    if (ratio > 0.0)
        return (struct f64_option){true, ratio};
    return (struct f64_option){};
}

// lib.rs:231-254
bool num_parse(struct u8_list s, const struct format *f, uint64_t *out, struct parse_float_error *error) {
    if (!s.count) {
        *error = (struct parse_float_error){FLOAT_ERROR_KIND_EMPTY};
        return false;
    }
    uint8_t first = s.at[0];
    uint64_t sign = first == '-' ? f->sign : 0;
    if (first == '-' || first == '+') {
        s.at++;
        s.count--;
    }
    if (!s.count) {
        *error = (struct parse_float_error){FLOAT_ERROR_KIND_INVALID};
        return false;
    }
    struct u8_list_u8_list_i64_triple_option decimal = num_decimal(s);
    uint64_t bits;
    if (decimal.some) {
        bits = num_value(decimal.value.first, decimal.value.second, decimal.value.third, f);
    } else {
        struct u64_option special = num_special(s, f);
        if (!special.some) {
            *error = (struct parse_float_error){FLOAT_ERROR_KIND_INVALID};
            return false;
        }
        bits = special.value;
    }
    *out = bits | sign;
    return true;
}

// The number of leading ASCII digits of `s`.
static size_t lib_digits(struct u8_list s) {
    size_t n = 0;
    while (n < s.count && is_ascii_digit(s.at[n]))
        n++;
    return n;
}

// lib.rs:259-295
struct u8_list_u8_list_i64_triple_option num_decimal(struct u8_list s) {
    size_t i = lib_digits(s);
    struct u8_list int_ = {s.at, (uint32_t)i, 0};
    struct u8_list rest = {s.at + i, s.count - (uint32_t)i, 0};
    struct u8_list frac = {};
    if (rest.count && rest.at[0] == '.') {
        struct u8_list after = {rest.at + 1, rest.count - 1, 0};
        size_t j = lib_digits(after);
        frac = (struct u8_list){after.at, (uint32_t)j, 0};
        rest = (struct u8_list){after.at + j, after.count - (uint32_t)j, 0};
    }
    if (!int_.count && !frac.count)
        return (struct u8_list_u8_list_i64_triple_option){};
    int64_t exp = 0;
    if (rest.count) {
        if (rest.at[0] != 'e' && rest.at[0] != 'E')
            return (struct u8_list_u8_list_i64_triple_option){};
        struct u8_list after = {rest.at + 1, rest.count - 1, 0};
        bool negative = false;
        if (after.count && (after.at[0] == '-' || after.at[0] == '+')) {
            negative = after.at[0] == '-';
            after.at++;
            after.count--;
        }
        size_t j = lib_digits(after);
        if (j == 0 || j != after.count)
            return (struct u8_list_u8_list_i64_triple_option){};
        for (uint32_t k = 0; k < after.count; k++)
            if (exp < 0x10000)
                exp = 10 * exp + (after.at[k] - '0');
        if (negative)
            exp = -exp;
    }
    return (struct u8_list_u8_list_i64_triple_option){true, {int_, frac, exp}};
}

// Whether `s` is `word`, ignoring the case of its letters.
static bool special_is(struct u8_list s, struct slice word) {
    if (s.count != word.length)
        return false;
    for (uint32_t i = 0; i < word.length; i++)
        if ((uint8_t)(s.at[i] | 0x20) != (uint8_t)word.at[i])
            return false;
    return true;
}

// lib.rs:298-307
struct u64_option num_special(struct u8_list s, const struct format *f) {
    if (special_is(s, TEXT("inf")) || special_is(s, TEXT("infinity")))
        return (struct u64_option){true, f->inf};
    if (special_is(s, TEXT("nan")))
        return (struct u64_option){true, f->nan};
    return (struct u64_option){};
}

// The byte at `i` of the integer digits followed by the fraction digits.
static uint8_t lib_at(struct u8_list int_, struct u8_list frac, size_t i) {
    return i < int_.count ? int_.at[i] : frac.at[i - int_.count];
}

// lib.rs:310-352
uint64_t num_value(struct u8_list int_, struct u8_list frac, int64_t exp, const struct format *f) {
    size_t len = int_.count + frac.count;
    size_t lead = 0;
    while (lead < len && lib_at(int_, frac, lead) == '0')
        lead++;
    size_t end = lead;
    for (size_t i = len; i > lead; i--) {
        if (lib_at(int_, frac, i - 1) != '0') {
            end = i;
            break;
        }
    }
    size_t n = end - lead;
    if (n == 0)
        return 0;
    // The significant digits D, read as an integer, times 10^e10.
    int64_t e10 = (int64_t)int_.count - (int64_t)end + exp;
    int64_t k = e10 + (int64_t)n;
    if (k <= f->min_k)
        return 0;
    if (k > f->max_k)
        return f->inf;
    if (n <= 19) {
        uint64_t d = 0;
        for (size_t i = lead; i < end; i++)
            d = d * 10 + (uint64_t)(lib_at(int_, frac, i) - '0');
        int64_t abs_e10 = e10 < 0 ? -e10 : e10;
        if (d <= f->fast_mantissa && abs_e10 <= f->fast_exp)
            return num_fast(d, e10, f);
#ifndef __wasm__
        // The exact path below also handles these inputs without 128-bit runtime helpers.
        if (abs_e10 <= 27)
            return num_medium(d, e10, f);
#endif
    }
    size_t kept = n < MAX_DIGITS ? n : MAX_DIGITS;
    struct big num = big_from_u64(0);
    for (size_t i = lead; i < lead + kept; i++)
        big_mul_add(&num, 10, (uint32_t)(lib_at(int_, frac, i) - '0'));
    return num_exact(num, e10 + (int64_t)(n - kept), n > kept, f);
}

// lib.rs:354-372
uint64_t num_fast(uint64_t d, int64_t e10, const struct format *f) {
    // The fast-path bound makes each power exact, including the cast for f32.
    uint64_t exp = (uint64_t)(e10 < 0 ? -e10 : e10);
    double p = 1.0, base = 10.0;
    while (exp > 0) {
        if (exp & 1)
            p *= base;
        exp >>= 1;
        base *= base;
    }
    if (f->p == F32.p) {
        float x = (float)d, q = (float)p;
        return float_bits(e10 < 0 ? x / q : x * q);
    }
    double x = (double)d;
    return double_bits(e10 < 0 ? x / p : x * p);
}

// The float of a normal power of two, `2^e`, built from its bits.
static float float_two(int32_t e) {
    return bits_float((uint32_t)(127 + e) << 23);
}

static double double_two(int32_t e) {
    return bits_double((uint64_t)(1023 + e) << 52);
}

// lib.rs:381-400
uint64_t num_medium(uint64_t d, int64_t e10, const struct format *f) {
    uint64_t p5_64 = 1;
    for (uint32_t i = 0; i < (uint32_t)(e10 < 0 ? -e10 : e10); i++)
        p5_64 *= 5;
    unsigned __int128 p5 = p5_64;
    unsigned __int128 n;
    int32_t e2;
    if (e10 >= 0) {
        n = (unsigned __int128)d * p5;
        e2 = (int32_t)e10;
    } else {
        uint32_t s = (uint32_t)__builtin_clzll(d) + 64;
        unsigned __int128 shifted = (unsigned __int128)d << s;
        unsigned __int128 q = shifted / p5;
        n = q | (unsigned __int128)(q * p5 != shifted);
        e2 = (int32_t)e10 - (int32_t)s;
    }
    // Halves of a power of two, each normal: two exact multiplications.
    int32_t a = e2 / 2, b = e2 - e2 / 2;
    if (f->p == F32.p)
        return float_bits((float)n * float_two(a) * float_two(b));
    return double_bits((double)n * double_two(a) * double_two(b));
}

// lib.rs:405-450
uint64_t num_exact(struct big num, int64_t e10, bool truncated, const struct format *f) {
    struct big den = big_from_u64(1);
    if (e10 >= 0)
        big_mul_pow10(&num, (uint32_t)e10);
    else
        big_mul_pow10(&den, (uint32_t)-e10);
    int32_t p = (int32_t)f->p;
    // num / den lies in (2^(nb-mb-1), 2^(nb-mb+1)), so this e2 puts the
    // quotient in [2^p, 2^(p+2)); one step up if it came out a bit long.
    int32_t e2 = (int32_t)big_bits(&num) - (int32_t)big_bits(&den) - p - 1;
    struct big r = big_from_u64(0);
    struct big d = big_from_u64(0);
    struct big scratch = big_from_u64(0);
    for (;;) {
        int32_t e = e2 > f->min_e2 ? e2 : f->min_e2;
        big_copy_from(&r, &num);
        big_copy_from(&d, &den);
        if (e >= 0)
            big_shl(&d, (uint32_t)e);
        else
            big_shl(&r, (uint32_t)-e);
        uint64_t q = big_div_rem(&r, &d, f->p + 1, &scratch);
        if (e == e2 && q >> (f->p + 1) != 0) {
            e2 += 1;
            continue;
        }
        int half = big_cmp_twice(&r, &d);
        if (!half && truncated)
            half = 1;
        if (half > 0 || (!half && (q & 1))) {
            q += 1;
            if (q >> (f->p + 1) != 0) {
                q >>= 1;
                e += 1;
            }
        }
        if (e > f->max_e2)
            return f->inf;
        return ((uint64_t)(e - f->min_e2) << f->p) + q;
    }
}
