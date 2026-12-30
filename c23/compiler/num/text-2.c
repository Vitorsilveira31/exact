// num/src/text.rs
#include "num.h"

static struct u64_i32_pair text_dragon(const struct decoded *d, const struct format *f, enum tie tie);

// text.rs:331-358
struct slice text_rounded_big(const struct decoded *d, size_t frac) {
    struct big num = big_from_u64(d->mant);
    big_mul_pow10(&num, (uint32_t)frac);
    struct big q = big_clone(&num);
    if (d->exp >= 0) {
        big_shl(&q, (uint32_t)d->exp);
    } else {
        uint32_t s = (uint32_t)-d->exp;
        big_shr(&q, s);
        // The remainder num - q·2^s against half of 2^s.
        struct big back = big_clone(&q);
        big_shl(&back, s);
        struct big rem = num;
        big_sub(&rem, &back);
        struct big unit = big_from_u64(1);
        big_shl(&unit, s);
        int order = big_cmp_twice(&rem, &unit);
        if (order > 0 || (order == 0 && (big_low_limb(&q) & 1) == 1))
            big_add_u32(&q, 1);
    }
    struct slice digits = big_to_decimal(&q);
    if (slice_is(digits, "0"))
        return (struct slice){};
    return digits;
}

// text.rs:361-379
struct u64_i32_pair text_shortest(const struct decoded *d, const struct format *f, enum tie tie) {
    // An integer below 2^(p + 1) is its own shortest decimal.
    bool integral = d->exp >= 0 || (d->exp > -64 && (d->mant & ((UINT64_C(1) << -d->exp) - 1)) == 0);
    if (integral) {
        struct u64_option value = {};
        if (d->exp >= 0) {
            if (d->exp < 64) {
                value = (struct u64_option){true, d->mant << d->exp};
                if ((value.value >> d->exp) != d->mant)
                    value = (struct u64_option){};
            }
        } else {
            value = (struct u64_option){true, d->mant >> -d->exp};
        }
        if (value.some && value.value < (UINT64_C(1) << (f->p + 1)))
            return text_trimmed(value.value, 0);
    } else {
        struct u64_i32_pair_option found = text_places(d, f, tie);
        if (found.some)
            return found.value;
    }
    return text_dragon(d, f, tie);
}

// text.rs:382-395
// `value × 10^-places` without trailing zeros, and its `exp`.
struct u64_i32_pair text_trimmed(uint64_t value, int32_t places) {
    int32_t stripped = 0;
    while (value % 10 == 0) {
        value /= 10;
        stripped++;
    }
    int32_t len = stripped;
    uint64_t rest = value;
    while (rest > 0) {
        rest /= 10;
        len++;
    }
    return (struct u64_i32_pair){value, len - places};
}

// text.rs:400-408
struct u64_u64_u64_i32_tuple text_interval(const struct decoded *d, const struct format *f) {
    if (d->subnormal)
        return (struct u64_u64_u64_i32_tuple){d->mant, 1, 1, d->exp};
    if (d->mant == UINT64_C(1) << f->p)
        return (struct u64_u64_u64_i32_tuple){d->mant << 2, 1, 2, d->exp - 2};
    return (struct u64_u64_u64_i32_tuple){d->mant << 1, 1, 1, d->exp - 1};
}

// text.rs:435-475
struct u128_option text_stop(uint64_t mant, uint64_t minus, uint64_t plus, int32_t exp, bool inclusive,
                             uint32_t k, enum tie tie) {
    // value × 10^k = mant × 5^k / 2^t, and mant < 2^56, 5^27 < 2^63.
    int32_t t = -(exp + (int32_t)k);
    if (t <= 0)
        return (struct u128_option){true, 0}; // exact at k places: past the first stop
    if (t >= 120)
        return (struct u128_option){}; // (mant + plus) × 5^k < 2^119: no decimal here
    uint64_t pow5 = 1;
    for (uint32_t i = 0; i < k; i++)
        pow5 *= 5;
    unsigned __int128 p5 = pow5;
    unsigned __int128 n = (unsigned __int128)mant * p5;
    unsigned __int128 q = n >> t;
    unsigned __int128 scale = (unsigned __int128)1 << t;
    unsigned __int128 rem = n & (scale - 1);
    unsigned __int128 low = (unsigned __int128)minus * p5;
    unsigned __int128 high = rem + (unsigned __int128)plus * p5;
    bool down = inclusive ? rem <= low : rem < low;
    bool up = inclusive ? scale <= high : scale < high;
    if (!down && !up)
        return (struct u128_option){};
    if (down && !up)
        return (struct u128_option){true, q};
    if (!down)
        return (struct u128_option){true, q + 1};
    unsigned __int128 twice = 2 * rem;
    bool round_up = tie == TIE_UP ? twice >= scale : (twice > scale || (twice == scale && (q & 1) == 1));
    return (struct u128_option){true, q + round_up};
}

// Dragon's stopping test at `places`, on the interval `iv`.
static struct u128_option text_stop_at(struct u64_u64_u64_i32_tuple iv, bool inclusive, uint32_t places,
                                       enum tie tie) {
    return text_stop(iv.first, iv.second, iv.third, iv.fourth, inclusive, places, tie);
}

// text.rs:414-430
struct u64_i32_pair_option text_places(const struct decoded *d, const struct format *f, enum tie tie) {
    struct u64_u64_u64_i32_tuple iv = text_interval(d, f);
    bool inclusive = (d->mant & 1) == 0;
    if (!text_stop_at(iv, inclusive, 27, tie).some)
        return (struct u64_i32_pair_option){};
    uint32_t lo = 1, hi = 27;
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;
        if (text_stop_at(iv, inclusive, mid, tie).some)
            hi = mid;
        else
            lo = mid + 1;
    }
    struct u128_option at = text_stop_at(iv, inclusive, lo, tie);
    if (!at.some || at.value > UINT64_MAX || at.value == 0)
        return (struct u64_i32_pair_option){};
    return (struct u64_i32_pair_option){true, text_trimmed((uint64_t)at.value, (int32_t)lo)};
}

// text.rs:478-557
// Core's Dragon `format_shortest`, on this crate's stack-backed big integers.
static struct u64_i32_pair text_dragon(const struct decoded *d, const struct format *f, enum tie tie) {
    bool inclusive = (d->mant & 1) == 0;
    struct u64_u64_u64_i32_tuple iv = text_interval(d, f);
    uint64_t mant = iv.first, minus = iv.second, plus = iv.third;
    int32_t exp = iv.fourth;
    // The ordering the comparisons test against: Greater when inclusive, else Equal; as 1 or 0.
    int rounding = inclusive ? 1 : 0;
    // `10^(k-1) < high <= 10^(k+1)`: core's `estimate_scaling_factor`.
    int64_t nbits = 64 - (int64_t)__builtin_clzll(mant + plus - 1);
    int32_t k = (int32_t)(((nbits + exp) * 1292913986) >> 32);
    bool double_plus = plus == 2 * minus;
    struct big big_mant = big_from_u64(mant);
    struct big big_minus = big_from_u64(minus);
    struct big scale = big_from_u64(1);
    if (exp < 0) {
        big_shl(&scale, (uint32_t)-exp);
    } else {
        big_shl(&big_mant, (uint32_t)exp);
        big_shl(&big_minus, (uint32_t)exp);
    }
    if (k >= 0) {
        big_mul_pow10(&scale, (uint32_t)k);
    } else {
        big_mul_pow10(&big_mant, (uint32_t)-k);
        big_mul_pow10(&big_minus, (uint32_t)-k);
    }
    struct big sum = big_from_u64(0);
    big_set_sum(&sum, &big_mant, &big_minus, double_plus);
    if (big_cmp(&scale, &sum) < rounding) {
        k++;
    } else {
        big_mul_add(&big_mant, 10, 0);
        big_mul_add(&big_minus, 10, 0);
    }
    struct big m2 = big_clone(&scale);
    big_shl(&m2, 1);
    struct big m4 = big_clone(&m2);
    big_shl(&m4, 1);
    struct big m8 = big_clone(&m4);
    big_shl(&m8, 1);
    const uint64_t weights[4] = {8, 4, 2, 1};
    const struct big *multiples[4] = {&m8, &m4, &m2, &scale};
    uint64_t digits = 0;
    uint32_t len = 0;
    bool down, up;
    for (;;) {
        uint64_t digit = 0;
        for (size_t i = 0; i < 4; i++) {
            if (big_cmp(&big_mant, multiples[i]) >= 0) {
                big_sub(&big_mant, multiples[i]);
                digit += weights[i];
            }
        }
        digits = digits * 10 + digit;
        len++;
        down = big_cmp(&big_mant, &big_minus) < rounding;
        big_set_sum(&sum, &big_mant, &big_minus, double_plus);
        up = big_cmp(&scale, &sum) < rounding;
        if (down || up)
            break;
        big_mul_add(&big_mant, 10, 0);
        big_mul_add(&big_minus, 10, 0);
    }
    int twice = big_cmp_twice(&big_mant, &scale);
    bool round_up = up && (!down || twice > 0 || (twice == 0 && (tie == TIE_UP || (digits & 1) == 1)));
    if (round_up) {
        // Core's round_up: all nines become 1 then zeros, one digit longer.
        digits++;
        uint64_t limit = 1;
        for (uint32_t i = 0; i < len; i++)
            limit *= 10;
        if (digits == limit) {
            digits = 1;
            k++;
        }
    }
    return (struct u64_i32_pair){digits, k};
}
