#include "number.h"

// A natural number in base 2^32. The largest one holds 800 decimal digits
// scaled by 10^324 and shifted by 1,130 bits, which takes 153 limbs.
enum { LIMBS = 160 };
struct big {
    uint32_t count, limb[LIMBS];
};

static void big_set(struct big *a, uint64_t n) {
    a->limb[0] = (uint32_t)n;
    a->limb[1] = (uint32_t)(n >> 32);
    a->count = a->limb[1] ? 2 : 1;
}
static void big_copy(struct big *a, const struct big *b) {
    a->count = b->count;
    memcpy(a->limb, b->limb, b->count * sizeof *b->limb);
}
static void big_multiply_add(struct big *a, uint32_t factor, uint32_t carry) {
    uint64_t t = carry;
    for (uint32_t i = 0; i < a->count; ++i) {
        t += (uint64_t)a->limb[i] * factor;
        a->limb[i] = (uint32_t)t;
        t >>= 32;
    }
    if (t) a->limb[a->count++] = (uint32_t)t;
}
static void big_power(struct big *a, uint32_t ten) {
    for (; ten >= 9; ten -= 9)
        big_multiply_add(a, 1000000000, 0);
    uint32_t rest = 1;
    while (ten--)
        rest *= 10;
    big_multiply_add(a, rest, 0);
}
static void big_trim(struct big *a) {
    while (a->count > 1 && !a->limb[a->count - 1])
        --a->count;
}
static void big_shift_left(struct big *a, uint32_t bits) {
    uint32_t limbs = bits / 32;
    bits %= 32;
    if (bits) big_multiply_add(a, 1u << bits, 0);
    if (limbs && (a->count > 1 || a->limb[0])) {
        memmove(a->limb + limbs, a->limb, a->count * sizeof *a->limb);
        memset(a->limb, 0, limbs * sizeof *a->limb);
        a->count += limbs;
    }
}
static void big_shift_right(struct big *a, uint32_t bits) {
    uint32_t limbs = bits / 32;
    bits %= 32;
    if (limbs >= a->count) {
        big_set(a, 0);
        return;
    }
    a->count -= limbs;
    memmove(a->limb, a->limb + limbs, a->count * sizeof *a->limb);
    if (bits) {
        for (uint32_t i = 0; i + 1 < a->count; ++i)
            a->limb[i] = a->limb[i] >> bits | a->limb[i + 1] << (32 - bits);
        a->limb[a->count - 1] >>= bits;
    }
    big_trim(a);
}
static int big_compare(const struct big *a, const struct big *b) {
    if (a->count != b->count) return a->count < b->count ? -1 : 1;
    for (uint32_t i = a->count; i--;)
        if (a->limb[i] != b->limb[i]) return a->limb[i] < b->limb[i] ? -1 : 1;
    return 0;
}
static void big_subtract(struct big *a, const struct big *b) {
    uint64_t borrow = 0;
    for (uint32_t i = 0; i < a->count; ++i) {
        uint64_t t = (uint64_t)a->limb[i] - (i < b->count ? b->limb[i] : 0) - borrow;
        a->limb[i] = (uint32_t)t;
        borrow = t >> 63;
    }
    big_trim(a);
}
static void big_add(struct big *a, const struct big *b) {
    uint64_t t = 0;
    uint32_t n = max_u32(a->count, b->count);
    for (uint32_t i = 0; i < n; ++i) {
        t += (uint64_t)(i < a->count ? a->limb[i] : 0) + (i < b->count ? b->limb[i] : 0);
        a->limb[i] = (uint32_t)t;
        t >>= 32;
    }
    a->count = n;
    if (t) a->limb[a->count++] = (uint32_t)t;
}
static int big_compare_twice(const struct big *a, const struct big *b) {
    struct big twice;
    big_copy(&twice, a);
    big_shift_left(&twice, 1);
    return big_compare(&twice, b);
}
static uint32_t big_bits(const struct big *a) {
    uint32_t top = a->limb[a->count - 1];
    return a->count * 32 - (top ? (uint32_t)__builtin_clz(top) : 32);
}

// value = mantissa x 2^exponent. The numbers that round to it lie between
// (mantissa - low) and (mantissa + high) times 2^exponent. At a power of two
// the numbers below are twice as close. An even mantissa owns both ends.
struct interval {
    uint64_t mantissa, low, high;
    int exponent;
    bool inclusive;
};

static struct interval interval_of(double n) {
    uint64_t bits = double_bits(n), fraction = bits & ((1ull << 52) - 1);
    int field = (int)(bits >> 52 & 0x7ff);
    bool inclusive = !(fraction & 1);
    if (!field) return (struct interval){fraction << 1, 1, 1, -1075, inclusive};
    uint64_t mantissa = fraction | 1ull << 52;
    int exponent = field - 1075;
    if (!fraction) return (struct interval){mantissa << 2, 1, 2, exponent - 2, inclusive};
    return (struct interval){mantissa << 1, 1, 1, exponent - 1, inclusive};
}

static struct interval interval_of_single(float n) {
    uint32_t bits;
    memcpy(&bits, &n, sizeof bits);
    uint32_t fraction = bits & ((1u << 23) - 1);
    int field = (int)(bits >> 23 & 0xff);
    bool inclusive = !(fraction & 1);
    if (!field) return (struct interval){fraction << 1, 1, 1, -150, inclusive};
    uint64_t mantissa = fraction | 1u << 23;
    int exponent = field - 150;
    if (!fraction) return (struct interval){mantissa << 2, 1, 2, exponent - 2, inclusive};
    return (struct interval){mantissa << 1, 1, 1, exponent - 1, inclusive};
}

static uint64_t trimmed(uint64_t digits, int places, int *exponent) {
    int length = 0;
    while (digits % 10 == 0) {
        digits /= 10;
        ++length;
    }
    for (uint64_t rest = digits; rest; rest /= 10)
        ++length;
    *exponent = length - places;
    return digits;
}

// Freestanding WebAssembly has no 128-bit multiply or shift helpers.
// The exact digit generator below also covers the fast path's inputs.
#ifndef __wasm__
// The decimal with `places` decimals that lies in the interval, if one does.
// 0 means that the value is exact with that many places, so fewer may do.
static bool with_places(const struct interval *v, int places, bool even, uint64_t *digits) {
    typedef unsigned __int128 wide;
    int shift = -(v->exponent + places);
    *digits = 0;
    if (shift <= 0) return true;
    if (shift >= 120) return false;
    uint64_t five = 1;
    for (int i = 0; i < places; ++i)
        five *= 5;
    wide n = (wide)v->mantissa * five, scale = (wide)1 << shift;
    wide quotient = n >> shift, rest = n & (scale - 1);
    wide low = (wide)v->low * five, high = rest + (wide)v->high * five;
    bool down = v->inclusive ? rest <= low : rest < low;
    bool up = v->inclusive ? scale <= high : scale < high;
    if (!down && !up) return false;
    if (down && up) {
        wide twice = 2 * rest;
        up = even ? twice > scale || (twice == scale && (quotient & 1)) : twice >= scale;
    }
    *digits = (uint64_t)(quotient + up);
    return true;
}

#endif

// Steele and White's digit generation with exact integers.
static uint64_t generate_digits(const struct interval *v, bool even, int *exponent) {
    struct big n, low, scale, sum;
    big_set(&n, v->mantissa);
    big_set(&low, v->low);
    big_set(&scale, 1);
    bool doubled = v->high == 2 * v->low;
    if (v->exponent < 0)
        big_shift_left(&scale, (uint32_t)-v->exponent);
    else {
        big_shift_left(&n, (uint32_t)v->exponent);
        big_shift_left(&low, (uint32_t)v->exponent);
    }
    // An estimate of ceil(log10(value)) that is at most one too low.
    int bits = 64 - __builtin_clzll(v->mantissa + v->high - 1);
    int k = (int)((int64_t)(bits + v->exponent) * 1292913986 >> 32);
    if (k >= 0)
        big_power(&scale, (uint32_t)k);
    else {
        big_power(&n, (uint32_t)-k);
        big_power(&low, (uint32_t)-k);
    }
    int stop = v->inclusive ? 1 : 0; // compare(...) < stop
#define SUM() (big_copy(&sum, &n), big_add(&sum, &low), doubled ? big_add(&sum, &low) : (void)0)
    SUM();
    if (big_compare(&scale, &sum) < stop)
        ++k;
    else {
        big_multiply_add(&n, 10, 0);
        big_multiply_add(&low, 10, 0);
    }
    uint64_t digits = 0, power = 1;
    bool down, up;
    for (;;) {
        uint32_t digit = 0;
        while (big_compare(&n, &scale) >= 0) {
            big_subtract(&n, &scale);
            ++digit;
        }
        digits = digits * 10 + digit;
        power *= 10;
        down = big_compare(&n, &low) < stop;
        SUM();
        up = big_compare(&scale, &sum) < stop;
        if (down || up) break;
        big_multiply_add(&n, 10, 0);
        big_multiply_add(&low, 10, 0);
    }
#undef SUM
    if (up && down) {
        int half = big_compare_twice(&n, &scale);
        up = half > 0 || (!half && (!even || (digits & 1)));
    }
    if (up && ++digits == power) {
        digits = 1;
        ++k;
    }
    *exponent = k;
    return digits;
}

static uint64_t digits_in(double n, struct interval v, bool even, int *exponent) {
    // A decimal in the interval stays one with another place, so the fewest
    // places are found by bisection.
    uint64_t digits;
#ifdef __wasm__
    (void)n;
#else
    if (n < 0x1p53 && with_places(&v, 27, even, &digits)) {
        int low = 1, high = 27;
        while (low < high) {
            int middle = (low + high) / 2;
            if (with_places(&v, middle, even, &digits))
                high = middle;
            else
                low = middle + 1;
        }
        with_places(&v, low, even, &digits);
        if (digits) return trimmed(digits, low, exponent);
    }
#endif
    digits = generate_digits(&v, even, exponent);
    int ignored;
    return trimmed(digits, 0, &ignored);
}
// An integer that the type counts one by one is its own shortest form.
uint64_t shortest_digits(double n, bool even, int *exponent) {
    if (n < 0x1p53 && (double)(uint64_t)n == n) return trimmed((uint64_t)n, 0, exponent);
    return digits_in(n, interval_of(n), even, exponent);
}
uint64_t shortest_digits_single(float n, bool even, int *exponent) {
    if (n < 0x1p24f && (float)(uint32_t)n == n) return trimmed((uint32_t)n, 0, exponent);
    return digits_in(n, interval_of_single(n), even, exponent);
}

void put_number(struct builder *b, double n) {
    if (n != n) {
        put(b, TEXT("NaN"));
        return;
    }
    if (n == 0) {
        put_byte(b, '0');
        return;
    }
    if (n < 0) {
        put_byte(b, '-');
        n = -n;
    }
    if (!is_finite(n)) {
        put(b, TEXT("Infinity"));
        return;
    }
    int point;
    struct builder digits = {};
    put_unsigned(&digits, shortest_digits(n, true, &point));
    struct slice text = built(&digits);
    int length = (int)text.length;
    if (length <= point && point <= 21) {
        put(b, text);
        put_bytes(b, '0', (uint32_t)(point - length));
    } else if (0 < point && point <= 21) {
        put(b, (struct slice){text.at, (uint32_t)point});
        put_byte(b, '.');
        put(b, slice_from(text, (uint32_t)point));
    } else if (-6 < point && point <= 0) {
        put(b, TEXT("0."));
        put_bytes(b, '0', (uint32_t)-point);
        put(b, text);
    } else {
        put_byte(b, text.at[0]);
        if (length > 1) {
            put_byte(b, '.');
            put(b, slice_from(text, 1));
        }
        put(b, point > 0 ? TEXT("e+") : TEXT("e-"));
        put_unsigned(b, (uint64_t)(point > 0 ? point - 1 : 1 - point));
    }
    builder_free(&digits);
}

static void put_big(struct builder *b, struct big *n) {
    uint32_t chunks[LIMBS * 10 / 9 + 1], count = 0;
    while (n->count > 1 || n->limb[0]) {
        uint64_t rest = 0;
        for (uint32_t i = n->count; i--;) {
            rest = rest << 32 | n->limb[i];
            n->limb[i] = (uint32_t)(rest / 1000000000);
            rest %= 1000000000;
        }
        chunks[count++] = (uint32_t)rest;
        big_trim(n);
    }
    if (!count) return;
    for (uint32_t i = count; i--;) {
        uint32_t before = b->length;
        put_unsigned(b, 1000000000 + chunks[i]);
        // The leading 1 kept the zeros of this chunk.
        memmove(b->at + before, b->at + before + 1, 9);
        b->at[--b->length] = 0;
    }
    uint32_t zeros = 0;
    while (zeros < b->length && b->at[zeros] == '0')
        ++zeros;
    memmove(b->at, b->at + zeros, b->length - zeros + 1);
    b->length -= zeros;
}

void put_fixed(struct builder *b, double n, uint32_t places, enum halves halves) {
    if (!is_finite(n)) {
        put_text(b, n != n ? "NaN" : n > 0 ? "inf" : "-inf");
        return;
    }
    if (is_negative(n)) put_byte(b, '-');
    uint64_t bits = double_bits(n), mantissa = bits & ((1ull << 52) - 1);
    int field = (int)(bits >> 52 & 0x7ff), exponent = (field ? field : 1) - 1075;
    if (field) mantissa |= 1ull << 52;
    struct builder digits = {};
    if (mantissa) {
        struct big q;
        big_set(&q, mantissa);
        big_power(&q, places);
        if (exponent >= 0)
            big_shift_left(&q, (uint32_t)exponent);
        else {
            // Compare the part shifted out with half of the last place.
            uint32_t shift = (uint32_t)-exponent;
            struct big whole, rest, unit;
            big_copy(&whole, &q);
            big_shift_right(&whole, shift);
            big_copy(&rest, &whole);
            big_shift_left(&rest, shift);
            big_subtract(&q, &rest);
            big_set(&unit, 1);
            big_shift_left(&unit, shift);
            int half = big_compare_twice(&q, &unit);
            if (half > 0 || (!half && (halves == HALF_AWAY || (whole.limb[0] & 1)))) {
                struct big one;
                big_set(&one, 1);
                big_add(&whole, &one);
            }
            big_copy(&q, &whole);
        }
        put_big(&digits, &q);
    }
    struct slice text = built(&digits);
    if (text.length > places) {
        uint32_t whole = text.length - places;
        put(b, (struct slice){text.at, whole});
        if (places) {
            put_byte(b, '.');
            put(b, slice_from(text, whole));
        }
    } else {
        put_byte(b, '0');
        if (places) {
            put_byte(b, '.');
            put_bytes(b, '0', places - text.length);
            put(b, text);
        }
    }
    builder_free(&digits);
}

// A binary format: the bits of a mantissa, and the exponents of its last bit.
struct format {
    int bits, least, most;
};
static const struct format DOUBLE = {53, -1074, 971}, SINGLE = {24, -149, 104};

// numerator x 10^power, plus a nonzero tail when digits were dropped, rounded
// half to even: long division gives the mantissa and a remainder.
static double divide(struct big *n, int power, bool tail, struct format f) {
    struct big d, r, scaled;
    big_set(&d, 1);
    if (power >= 0)
        big_power(n, (uint32_t)power);
    else
        big_power(&d, (uint32_t)-power);
    int exponent = (int)big_bits(n) - (int)big_bits(&d) - f.bits;
    for (;;) {
        int e = exponent < f.least ? f.least : exponent;
        big_copy(&r, n);
        big_copy(&scaled, &d);
        if (e >= 0)
            big_shift_left(&scaled, (uint32_t)e);
        else
            big_shift_left(&r, (uint32_t)-e);
        struct big divisor;
        big_copy(&divisor, &scaled);
        big_shift_left(&divisor, (uint32_t)f.bits);
        uint64_t q = 0;
        for (int i = 0; i <= f.bits; ++i) {
            q <<= 1;
            if (big_compare(&r, &divisor) >= 0) {
                big_subtract(&r, &divisor);
                q |= 1;
            }
            big_shift_right(&divisor, 1);
        }
        if (e == exponent && q >> f.bits) {
            ++exponent;
            continue;
        }
        int half = big_compare_twice(&r, &scaled);
        if (!half && tail) half = 1;
        if (half > 0 || (!half && (q & 1))) {
            if (++q >> f.bits) {
                q >>= 1;
                ++e;
            }
        }
        if (e > f.most) return __builtin_inf();
        // Every binary32 number is a normal binary64 one.
        if (f.bits < 53) return (double)q * bits_double((uint64_t)(e + 1023) << 52);
        return bits_double(((uint64_t)(e + 1074) << 52) + q);
    }
}

// The digits before and after the point, times 10^exponent.
static double decimal_value(struct slice whole, struct slice fraction, int64_t exponent, struct format f) {
    uint32_t length = whole.length + fraction.length;
#define DIGIT(i) ((i) < whole.length ? whole.at[i] : fraction.at[(i) - whole.length])
    uint32_t first = 0, end = length;
    while (first < length && DIGIT(first) == '0')
        ++first;
    while (end > first && DIGIT(end - 1) == '0')
        --end;
    uint32_t count = end - first;
    if (!count) return 0;
    int64_t power = (int64_t)whole.length - end + exponent, magnitude = power + count;
    if (magnitude <= -324) return 0;
    if (magnitude > 309) return __builtin_inf();
    if (count <= 19 && f.bits == 53) {
        uint64_t n = 0;
        for (uint32_t i = first; i < end; ++i)
            n = n * 10 + (uint64_t)(DIGIT(i) - '0');
        // Both operands are exact, so one operation rounds once.
        if (n <= 1ull << 53 && power >= -22 && power <= 22) {
            double scale = 1, base = 10;
            for (int64_t i = power < 0 ? -power : power; i; i >>= 1, base *= base)
                if (i & 1) scale *= base;
            return power < 0 ? (double)n / scale : (double)n * scale;
        }
    }
    // A tie between two numbers has at most 767 digits. The rest break it.
    enum { MOST = 800 };
    uint32_t kept = min_u32(count, MOST);
    struct big n;
    big_set(&n, 0);
    for (uint32_t i = first; i < first + kept; ++i)
        big_multiply_add(&n, 10, (uint32_t)(DIGIT(i) - '0'));
#undef DIGIT
    return divide(&n, (int)(power + (count - kept)), count > kept, f);
}

static struct slice digits_at(struct slice text, uint32_t *at) {
    uint32_t start = *at;
    while (*at < text.length && is_digit(text.at[*at]))
        ++*at;
    return (struct slice){text.at + start, *at - start};
}

// The exponent part at `at`, or `at` itself when it is not one.
static uint32_t exponent_at(struct slice text, uint32_t at, int64_t *exponent) {
    uint32_t i = at;
    if (i == text.length || (text.at[i] | 0x20) != 'e') return at;
    ++i;
    bool negative = i < text.length && text.at[i] == '-';
    if (negative || (i < text.length && text.at[i] == '+')) ++i;
    struct slice digits = digits_at(text, &i);
    if (!digits.length) return at;
    int64_t n = 0;
    for (uint32_t j = 0; j < digits.length && n < 0x10000; ++j)
        n = n * 10 + (digits.at[j] - '0');
    *exponent = negative ? -n : n;
    return i;
}

static uint32_t scan(struct slice text, double *n, struct format f) {
    uint32_t i = 0;
    bool negative = text.length && text.at[0] == '-';
    if (negative || (text.length && text.at[0] == '+')) ++i;
    struct slice whole = digits_at(text, &i), fraction = {"", 0};
    if (i < text.length && text.at[i] == '.') {
        ++i;
        fraction = digits_at(text, &i);
    }
    if (!whole.length && !fraction.length) return 0;
    int64_t exponent = 0;
    i = exponent_at(text, i, &exponent);
    double value = decimal_value(whole, fraction, exponent, f);
    *n = negative ? -value : value;
    return i;
}

static bool word_is(struct slice text, const char *word) {
    uint32_t i = 0;
    for (; i < text.length && word[i]; ++i)
        if ((text.at[i] | 0x20) != word[i]) return false;
    return i == text.length && !word[i];
}

uint32_t number_scan(struct slice text, double *n) {
    return scan(text, n, DOUBLE);
}
static bool read_whole(struct slice text, double *n, struct format f) {
    uint32_t used = scan(text, n, f);
    if (used) return used == text.length;
    bool negative = text.length && text.at[0] == '-';
    if (negative || (text.length && text.at[0] == '+')) text = slice_from(text, 1);
    if (word_is(text, "inf") || word_is(text, "infinity"))
        *n = __builtin_inf();
    else if (word_is(text, "nan"))
        *n = __builtin_nan("");
    else
        return false;
    if (negative) *n = -*n;
    return true;
}
bool read_number(struct slice text, double *n) {
    return read_whole(text, n, DOUBLE);
}
bool read_single(struct slice text, float *n) {
    double wide;
    if (!read_whole(text, &wide, SINGLE)) return false;
    *n = (float)wide;
    return true;
}
