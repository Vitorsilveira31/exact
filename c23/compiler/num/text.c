// num/src/text.rs
#include "num.h"

#define ZEROS TEXT("00000000000000000000000000000000")

static void text_write_fixed_digits(struct slice digits, size_t frac, struct builder *f);
static struct u64_option text_rounded_fast(const struct decoded *d, size_t frac);

static uint64_t text_f64_bits(double v) {
    union {
        double value;
        uint64_t bits;
    } x = {.value = v};
    return x.bits;
}

static uint32_t text_f32_bits(float v) {
    union {
        float value;
        uint32_t bits;
    } x = {.value = v};
    return x.bits;
}

// text.rs:51-53
void shortest_put(struct builder *b, struct shortest self) {
    shortest_write(self, b);
}

// text.rs:57-59
void shortest32_put(struct builder *b, struct shortest32 self) {
    shortest32_write(self, b);
}

// text.rs:65-67
void shortest_write(struct shortest self, struct builder *out) {
    text_write(text_f64_bits(self.value), &F64, TEXT_LAYOUT_DECIMAL, out);
}

// text.rs:71-73
void shortest32_write(struct shortest32 self, struct builder *out) {
    text_write(text_f32_bits(self.value), &F32, TEXT_LAYOUT_DECIMAL, out);
}

// text.rs:95-115
void fixed_put(struct builder *b, struct fixed self) {
    struct decoded_option_option sign = {};
    struct slice error = {};
    if (!text_sign(text_f64_bits(self.value), &F64, b, &sign, &error))
        return;
    if (!sign.some)
        return;
    if (!sign.value.some) {
        text_zero(self.places, b);
        return;
    }
    struct decoded d = sign.value.value;
    struct u64_option q = text_rounded_fast(&d, self.places);
    if (q.some) {
        if (q.value == 0) {
            text_zero(self.places, b);
            return;
        }
        struct u8_x20 buf;
        text_write_fixed_digits(text_ascii(q.value, &buf), self.places, b);
        return;
    }
    struct slice digits = text_rounded_big(&d, self.places);
    if (!digits.length) {
        text_zero(self.places, b);
        return;
    }
    text_write_fixed_digits(digits, self.places, b);
}

// text.rs:118-132
static void text_write_fixed_digits(struct slice digits, size_t frac, struct builder *f) {
    if (digits.length > frac) {
        uint32_t split = digits.length - (uint32_t)frac;
        put(f, slice_to(digits, split));
        if (frac > 0) {
            put_byte(f, '.');
            put(f, slice_from(digits, split));
        }
    } else {
        put(f, TEXT("0."));
        text_zeros(frac - digits.length, f);
        put(f, digits);
    }
}

// text.rs:153-173
bool text_sign(uint64_t bits, const struct format *f, struct builder *out,
               struct decoded_option_option *result, struct slice *error) {
    (void)error;
    uint32_t width = f->p == F32.p ? 32 : 64;
    uint32_t exp_bits = f->p == F32.p ? 8 : 11;
    bool negative = ((bits >> (width - 1)) & 1) == 1;
    uint64_t field = (bits >> f->p) & ((1ull << exp_bits) - 1);
    uint64_t frac = bits & ((1ull << f->p) - 1);
    int32_t bias = (1 << (exp_bits - 1)) - 1;
    if (field == (1ull << exp_bits) - 1) {
        if (frac != 0)
            put(out, TEXT("NaN"));
        else if (negative)
            put(out, TEXT("-inf"));
        else
            put(out, TEXT("inf"));
        *result = (struct decoded_option_option){};
        return true;
    }
    if (negative)
        put_byte(out, '-');
    if (field != 0 || frac != 0)
        *result = (struct decoded_option_option){true, {true, text_decode(field, frac, bias, f)}};
    else
        *result = (struct decoded_option_option){true, {}};
    return true;
}

// text.rs:175-189
struct decoded text_decode(uint64_t field, uint64_t frac, int32_t bias, const struct format *f) {
    if (field == 0)
        return (struct decoded){.mant = frac << 1, .exp = -(bias + (int32_t)f->p), .subnormal = true};
    return (struct decoded){
        .mant = frac | (1ull << f->p), .exp = (int32_t)field - bias - (int32_t)f->p, .subnormal = false};
}

// text.rs:193-198
struct u64_i32_pair text_shortest_f64_even(uint64_t bits) {
    uint64_t field = (bits >> F64.p) & 0x7ff;
    uint64_t frac = bits & ((1ull << F64.p) - 1);
    struct decoded d = text_decode(field, frac, 1023, &F64);
    return text_shortest(&d, &F64, TIE_EVEN);
}

// text.rs:200-225
void text_write(uint64_t bits, const struct format *f, enum text_layout layout, struct builder *out) {
    struct decoded_option_option sign = {};
    struct slice error = {};
    if (!text_sign(bits, f, out, &sign, &error))
        return;
    if (!sign.some)
        return;
    if (!sign.value.some) {
        switch (layout) {
        case TEXT_LAYOUT_DECIMAL:
            put(out, TEXT("0"));
            break;
        case TEXT_LAYOUT_POINT:
            put(out, TEXT("0.0"));
            break;
        case TEXT_LAYOUT_EXPONENTIAL:
            put(out, TEXT("0e0"));
            break;
        }
        return;
    }
    struct decoded d = sign.value.value;
    struct u64_i32_pair shortest = text_shortest(&d, f, TIE_UP);
    struct u8_x20 buf;
    struct slice digits = text_ascii(shortest.first, &buf);
    switch (layout) {
    case TEXT_LAYOUT_DECIMAL:
        text_decimal(digits, shortest.second, out);
        break;
    case TEXT_LAYOUT_POINT:
        text_decimal(digits, shortest.second, out);
        if (shortest.second >= (int32_t)digits.length)
            put(out, TEXT(".0"));
        break;
    case TEXT_LAYOUT_EXPONENTIAL:
        text_exponential(digits, shortest.second, out);
        break;
    }
}

// text.rs:228-239
struct slice text_ascii(uint64_t v, struct u8_x20 *buf) {
    size_t i = sizeof buf->at;
    do {
        buf->at[--i] = (uint8_t)('0' + v % 10);
        v /= 10;
    } while (v != 0);
    return slice_from((struct slice){(const char *)buf->at, sizeof buf->at}, (uint32_t)i);
}

// text.rs:241-247
void text_push_zeros(struct builder *out, size_t n) {
    text_zeros(n, out);
}

// text.rs:249-256
void text_zeros(size_t n, struct builder *out) {
    while (n > 0) {
        size_t take = n < ZEROS.length ? n : ZEROS.length;
        put(out, slice_to(ZEROS, (uint32_t)take));
        n -= take;
    }
}

// text.rs:258-265
void text_zero(size_t frac, struct builder *out) {
    put_byte(out, '0');
    if (frac > 0) {
        put_byte(out, '.');
        text_zeros(frac, out);
    }
}

// text.rs:269-283
void text_decimal(struct slice digits, int32_t exp, struct builder *out) {
    if (exp <= 0) {
        put(out, TEXT("0."));
        text_zeros((size_t)-(int64_t)exp, out);
        put(out, digits);
    } else if ((size_t)exp < digits.length) {
        put(out, slice_to(digits, (uint32_t)exp));
        put_byte(out, '.');
        put(out, slice_from(digits, (uint32_t)exp));
    } else {
        put(out, digits);
        text_zeros((size_t)exp - digits.length, out);
    }
}

// text.rs:286-300
void text_exponential(struct slice digits, int32_t exp, struct builder *out) {
    put(out, slice_to(digits, 1));
    if (digits.length > 1) {
        put_byte(out, '.');
        put(out, slice_from(digits, 1));
    }
    put_byte(out, 'e');
    int32_t e = exp - 1;
    if (e < 0)
        put_byte(out, '-');
    struct u8_x20 buf;
    put(out, text_ascii((uint64_t)(e < 0 ? -(int64_t)e : e), &buf));
}

// text.rs:304-328
// Fast `u128` path for `round_half_even(mant × 2^exp × 10^frac)`, returning `Some(q)` whenever
// the rounded integer fits in `u64` without big-integer arithmetic.
static struct u64_option text_rounded_fast(const struct decoded *d, size_t frac) {
    if (frac > 19)
        return (struct u64_option){};
    uint64_t scale = 1;
    for (size_t i = 0; i < frac; i++)
        scale *= 10;
    unsigned __int128 pow10 = scale;
    if (d->exp < 0) {
        // mant × 10^frac < 2^53 × 2^64 fits a u128.
        unsigned __int128 n = (unsigned __int128)d->mant * pow10;
        uint32_t s = (uint32_t)-d->exp;
        if (s >= 120)
            return (struct u64_option){true, 0};
        unsigned __int128 q = n >> s;
        unsigned __int128 rem = n & (((unsigned __int128)1 << s) - 1);
        unsigned __int128 half = (unsigned __int128)1 << (s - 1);
        bool up = rem > half || (rem == half && (q & 1) == 1);
        unsigned __int128 v = q + (unsigned __int128)up;
        if (v > UINT64_MAX)
            return (struct u64_option){};
        return (struct u64_option){true, (uint64_t)v};
    }
    if (d->exp <= 10) {
        // mant < 2^53 and exp <= 10 keep the product below 2^127: checked_mul cannot overflow.
        unsigned __int128 shifted = (unsigned __int128)d->mant << d->exp;
        unsigned __int128 v = shifted * pow10;
        if (v > UINT64_MAX)
            return (struct u64_option){};
        return (struct u64_option){true, (uint64_t)v};
    }
    return (struct u64_option){};
}
