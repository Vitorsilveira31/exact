// engine/core/src/style_ir/value.rs
#include "../core.h"

const struct value_style_value VALUE_STYLE_VALUE_UNSET_ALIGNMENT = {.kind = VALUE_STYLE_VALUE_KEYWORD,
                                                                    .keyword = 0};
const struct value_style_value VALUE_STYLE_VALUE_SYSTEM_GAP = {.kind = VALUE_STYLE_VALUE_KEYWORD,
                                                               .keyword = 1};

// The eight bytes of a little-endian `u64`.
static uint64_t bytes_u64_le(const struct u8_x8 *bytes) {
    uint64_t n = 0;
    for (int i = 7; i >= 0; i--)
        n = (n << 8) | bytes->at[i];
    return n;
}

// value.rs:11-13
bool calc_expr_evaluate(struct calc_expr self, int32_t basis, int32_t *out, struct core_fault *error) {
    int64_t wide = calc_expr_wide(self, basis);
    if (wide < INT32_MIN || wide > INT32_MAX) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    *out = (int32_t)wide;
    return true;
}

// value.rs:15-17
int64_t calc_expr_wide(struct calc_expr self, int32_t basis) {
    return (int64_t)self.length + (int64_t)basis * (int64_t)self.basis_points / 10000;
}

// value.rs:19-21
double value_font_share(float points, int32_t basis_points) {
    return (double)points * (double)basis_points / 10000.;
}

// value.rs:123-125
bool value_style_value_is_pixels(struct value_style_value self) {
    return self.kind == VALUE_STYLE_VALUE_LENGTH || self.kind == VALUE_STYLE_VALUE_POINTS;
}

// value.rs:127-133
struct u32_f64_pair_option value_style_value_math_input(struct value_style_value self) {
    switch (self.kind) {
    case VALUE_STYLE_VALUE_MATH:
        return (struct u32_f64_pair_option){true, {self.math, 0.}};
    case VALUE_STYLE_VALUE_MATH_PX:
        return (struct u32_f64_pair_option){
            true, {self.math_px.first, bits_double(bytes_u64_le(&self.math_px.second))}};
    default:
        return (struct u32_f64_pair_option){};
    }
}

// value.rs:135-153
bool value_style_value_length(struct value_style_value self, int32_t basis, struct i32_option *out,
                              struct core_fault *error) {
    switch (self.kind) {
    case VALUE_STYLE_VALUE_AUTO:
        *out = (struct i32_option){};
        return true;
    case VALUE_STYLE_VALUE_LENGTH:
        *out = (struct i32_option){true, self.length};
        return true;
    case VALUE_STYLE_VALUE_POINTS: {
        float n = bits_float(self.points);
        int32_t units = 0;
        if (!points_point_units(fabsf(n), &units, error))
            return false;
        *out = (struct i32_option){true, signbit(n) ? -units : units};
        return true;
    }
    case VALUE_STYLE_VALUE_PERCENT: {
        struct calc_expr percent = {.length = 0, .basis_points = self.percent};
        int32_t units = 0;
        if (!calc_expr_evaluate(percent, basis, &units, error))
            return false;
        *out = (struct i32_option){true, units};
        return true;
    }
    case VALUE_STYLE_VALUE_CALC: {
        int32_t units = 0;
        if (!calc_expr_evaluate(self.calc, basis, &units, error))
            return false;
        *out = (struct i32_option){true, units};
        return true;
    }
    default:
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
}
