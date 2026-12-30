// layout/api/src/percentage.rs
#include "layout.h"

static int64_t authored_percentage_coefficient(struct authored_percentage self);

static constexpr __int128 I128_MAX = (__int128)(~(unsigned __int128)0 >> 1);
static constexpr __int128 I128_MIN = -I128_MAX - 1;

// `10^exponent`, or false when it does not fit an i128 (`checked_pow`).
static bool pow10_checked(uint32_t exponent, __int128 *out) {
    __int128 power = 1;
    for (uint32_t i = 0; i < exponent; i++) {
        if (__builtin_mul_overflow(power, (__int128)10, &power))
            return false;
    }
    *out = power;
    return true;
}

// `saturating_mul` of two i128 values.
static __int128 saturating_mul(__int128 a, __int128 b) {
    __int128 product;
    if (!__builtin_mul_overflow(a, b, &product))
        return product;
    return (a < 0) == (b < 0) ? I128_MAX : I128_MIN;
}

// `f64::powi` for a runtime exponent, computed as the compiler runtime does: by squaring.
static double powi_f64(double base, int32_t exponent) {
    bool recip = exponent < 0;
    double r = 1;
    for (;;) {
        if (exponent & 1)
            r *= base;
        exponent /= 2;
        if (exponent == 0)
            break;
        base *= base;
    }
    return recip ? 1 / r : r;
}

// percentage.rs:18-25
struct authored_percentage authored_percentage_from_parts(int64_t coefficient, int32_t exponent) {
    uint64_t bits = (uint64_t)coefficient;
    return (struct authored_percentage){
        .coeff_lo = (uint32_t)bits,
        .coeff_hi = (uint32_t)(bits >> 32),
        .exponent = exponent,
    };
}

// percentage.rs:28-30
static int64_t authored_percentage_coefficient(struct authored_percentage self) {
    return (int64_t)(((uint64_t)self.coeff_hi << 32) | self.coeff_lo);
}

// percentage.rs:76-78
struct authored_percentage authored_percentage_from_basis_points(int32_t basis_points) {
    return authored_percentage_from_parts(basis_points, -4);
}

// percentage.rs:81-87
double authored_percentage_fraction(struct authored_percentage self) {
    return (double)authored_percentage_coefficient(self) * powi_f64(10.0, self.exponent);
}

// percentage.rs:113-128
double authored_percentage_raw_units(struct authored_percentage self, struct layout_unit basis) {
    __int128 raw = (__int128)layout_unit_raw(basis) * authored_percentage_coefficient(self);
    if (raw == 0)
        return 0.0;
    if (self.exponent < 0) {
        __int128 denominator;
        if (!pow10_checked((uint32_t)-(int64_t)self.exponent, &denominator))
            return 0.0;
        return (double)(raw / denominator) + (double)(raw % denominator) / (double)denominator;
    }
    __int128 multiplier;
    if (!pow10_checked((uint32_t)self.exponent, &multiplier))
        return raw < 0 ? -(double)INFINITY : (double)INFINITY;
    return (double)saturating_mul(raw, multiplier);
}

// percentage.rs:147-166
struct layout_unit authored_percentage_against(struct authored_percentage self, struct layout_unit basis) {
    struct authored_percentage whole = authored_percentage_from_parts(1, 0);
    if (authored_percentage_equal(self, whole))
        return basis;
    __int128 raw = (__int128)layout_unit_raw(basis) * authored_percentage_coefficient(self);
    if (raw != 0) {
        if (self.exponent < 0) {
            __int128 denominator;
            if (pow10_checked((uint32_t)-(int64_t)self.exponent, &denominator))
                raw /= denominator;
            else
                raw = 0;
        } else {
            __int128 multiplier;
            if (!pow10_checked((uint32_t)self.exponent, &multiplier))
                multiplier = I128_MAX;
            raw = saturating_mul(raw, multiplier);
        }
    }
    if (raw < INT32_MIN)
        raw = INT32_MIN;
    else if (raw > INT32_MAX)
        raw = INT32_MAX;
    return layout_unit_from_raw((int32_t)raw);
}
