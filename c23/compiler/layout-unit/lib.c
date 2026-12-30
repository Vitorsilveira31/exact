// layout/unit/src/lib.rs
#include "layout-unit.h"

const int32_t LAYOUT_UNIT_LAYOUT_UNIT_LAYOUT_UNIT_SCALE = LAYOUT_UNIT_LAYOUT_UNIT_SCALE;
const struct layout_unit LAYOUT_UNIT_ZERO = {.value = 0};
const struct layout_unit LAYOUT_UNIT_MIN = {.value = INT32_MIN};
const struct layout_unit LAYOUT_UNIT_MAX = {.value = INT32_MAX};
const struct layout_sum LAYOUT_SUM_ZERO = {.value = 0};

// `i32::clamp` of a 64-bit value.
static int32_t clamp_i32(int64_t v) {
    if (v < INT32_MIN)
        return INT32_MIN;
    if (v > INT32_MAX)
        return INT32_MAX;
    return (int32_t)v;
}

// `a.saturating_add(b)` for `i64`.
static int64_t add_saturating_i64(int64_t a, int64_t b) {
    if (b > 0 && a > INT64_MAX - b)
        return INT64_MAX;
    if (b < 0 && a < INT64_MIN - b)
        return INT64_MIN;
    return a + b;
}

// `x as i32` of a double that is not NaN: truncates, then saturates.
static int32_t trunc_to_i32(double v) {
    double t = trunc(v);
    if (t < INT32_MIN)
        return INT32_MIN;
    if (t > INT32_MAX)
        return INT32_MAX;
    return (int32_t)t;
}

// `f64::trunc`, `floor`, `ceil` or `round` of the scaled value, by rounding mode.
static double round_scaled(double raw, enum rounding r) {
    switch (r) {
    case ROUNDING_TRUNC:
        return trunc(raw);
    case ROUNDING_FLOOR:
        return floor(raw);
    case ROUNDING_CEIL:
        return ceil(raw);
    case ROUNDING_NEAREST_AWAY:
        return round(raw);
    }
    UNREACHABLE("rounding");
}

// `i128::signum`.
static __int128 signum_i128(__int128 v) {
    return (v > 0) - (v < 0);
}

// `div_euclid` for a positive divisor: the floor of the quotient.
static __int128 floor_div_i128(__int128 n, __int128 d) {
    __int128 q = n / d;
    if (n % d < 0)
        q--;
    return q;
}

// lib.rs:29-31
struct layout_unit layout_unit_from_raw(int32_t raw) {
    return (struct layout_unit){.value = raw};
}

// lib.rs:32-34
int32_t layout_unit_raw(struct layout_unit self) {
    return self.value;
}

// lib.rs:35-37
struct layout_unit layout_unit_own_add(struct layout_unit self, struct layout_unit rhs) {
    return (struct layout_unit){clamp_i32((int64_t)self.value + rhs.value)};
}

// lib.rs:38-40
struct layout_unit layout_unit_own_sub(struct layout_unit self, struct layout_unit rhs) {
    return (struct layout_unit){clamp_i32((int64_t)self.value - rhs.value)};
}

// lib.rs:46-49
bool layout_unit_from_f64(double v, enum rounding r, struct layout_unit *out, enum unit_diagnostic *error) {
    struct layout_unit_unit_diagnostic_option_pair quantized;
    TRY(layout_unit_quantize(v, r, &quantized, error));
    if (quantized.second.some) {
        *error = quantized.second.value;
        return false;
    }
    *out = quantized.first;
    return true;
}

// lib.rs:52-60
// Layout geometry clamps overflow while still refusing an undefined value.
bool layout_unit_saturating_from_f64(double v, enum rounding r, struct layout_unit *out,
                                     enum unit_diagnostic *error) {
    if (r == ROUNDING_TRUNC) {
        if (isnan(v)) {
            *error = UNIT_DIAGNOSTIC_NAN_INPUT;
            return false;
        }
        *out = (struct layout_unit){trunc_to_i32(v * LAYOUT_UNIT_LAYOUT_UNIT_SCALE)};
        return true;
    }
    struct layout_unit_unit_diagnostic_option_pair quantized;
    TRY(layout_unit_quantize(v, r, &quantized, error));
    *out = quantized.first;
    return true;
}

// lib.rs:62-88
bool layout_unit_quantize(double v, enum rounding r, struct layout_unit_unit_diagnostic_option_pair *out,
                          enum unit_diagnostic *error) {
    if (isnan(v)) {
        *error = UNIT_DIAGNOSTIC_NAN_INPUT;
        return false;
    }
    double rounded = round_scaled(v * LAYOUT_UNIT_LAYOUT_UNIT_SCALE, r);
    if (rounded < INT32_MIN)
        *out = (struct layout_unit_unit_diagnostic_option_pair){LAYOUT_UNIT_MIN,
                                                                {true, UNIT_DIAGNOSTIC_SATURATED}};
    else if (rounded > INT32_MAX)
        *out = (struct layout_unit_unit_diagnostic_option_pair){LAYOUT_UNIT_MAX,
                                                                {true, UNIT_DIAGNOSTIC_SATURATED}};
    else
        *out = (struct layout_unit_unit_diagnostic_option_pair){{(int32_t)rounded}, {}};
    return true;
}

// lib.rs:89-91
double layout_unit_to_f64(struct layout_unit self) {
    return (double)self.value / (double)LAYOUT_UNIT_LAYOUT_UNIT_SCALE;
}

// lib.rs:95-97
struct layout_unit layout_unit_add_add(struct layout_unit self, struct layout_unit rhs) {
    return layout_unit_own_add(self, rhs);
}

// lib.rs:101-103
struct layout_unit layout_unit_sub_sub(struct layout_unit self, struct layout_unit rhs) {
    return layout_unit_own_sub(self, rhs);
}

// lib.rs:109-111
struct layout_sum layout_sum_from_raw(int64_t raw) {
    return (struct layout_sum){.value = raw};
}

// lib.rs:112-114
int64_t layout_sum_raw(struct layout_sum self) {
    return self.value;
}

// lib.rs:115-117
struct layout_sum layout_sum_add_unit(struct layout_sum self, struct layout_unit v) {
    return (struct layout_sum){add_saturating_i64(self.value, v.value)};
}

// lib.rs:118-120
struct layout_sum layout_sum_sub_unit(struct layout_sum self, struct layout_unit v) {
    return (struct layout_sum){add_saturating_i64(self.value, -(int64_t)v.value)};
}

// lib.rs:122-124
struct layout_unit layout_sum_saturate_to_unit(struct layout_sum self) {
    return (struct layout_unit){clamp_i32(self.value)};
}

// lib.rs:129-131
struct layout_pos layout_pos_from_raw(int64_t raw) {
    return (struct layout_pos){.value = raw};
}

// lib.rs:132-134
int64_t layout_pos_raw(struct layout_pos self) {
    return self.value;
}

// lib.rs:183-189
struct layout_unit_unit_diagnostic_option_pair layout_unit_narrow(__int128 v) {
    __int128 raw = v;
    if (raw < INT32_MIN)
        raw = INT32_MIN;
    if (raw > INT32_MAX)
        raw = INT32_MAX;
    return (struct layout_unit_unit_diagnostic_option_pair){{(int32_t)raw},
                                                            {raw != v, UNIT_DIAGNOSTIC_SATURATED}};
}

// lib.rs:190-215
struct layout_unit_unit_diagnostic_option_pair layout_unit_mul_div(struct layout_unit len, int64_t num,
                                                                   int64_t den, enum rounding rounding) {
    if (den == 0)
        return (struct layout_unit_unit_diagnostic_option_pair){LAYOUT_UNIT_ZERO,
                                                                {true, UNIT_DIAGNOSTIC_ZERO_DENOMINATOR}};
    __int128 n = (__int128)len.value * num * (den < 0 ? -1 : 1);
    __int128 d = den < 0 ? -(__int128)den : den;
    switch (rounding) {
    case ROUNDING_TRUNC:
        return layout_unit_narrow(n / d);
    case ROUNDING_FLOOR:
        return layout_unit_narrow(floor_div_i128(n, d));
    case ROUNDING_CEIL:
        return layout_unit_narrow(-floor_div_i128(-n, d));
    case ROUNDING_NEAREST_AWAY: {
        __int128 rem = n % d;
        if (rem < 0)
            rem = -rem;
        return layout_unit_narrow(n / d + (rem * 2 >= d ? signum_i128(n) : 0));
    }
    }
    UNREACHABLE("rounding");
}

// The percentage is a fraction of the basis (1.0 means 100%).
// lib.rs:217-219
double layout_unit_percent_px(struct layout_unit basis, float fraction) {
    return layout_unit_to_f64(basis) * (double)fraction;
}
