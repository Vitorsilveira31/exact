// num/src/lib.rs
#include "num.h"

// Rust's `f64 as i32`: truncates toward zero, saturates at the bounds, and maps NaN to 0.
static int32_t num_f64_to_i32(double x) {
    if (isnan(x))
        return 0;
    if (x >= 2147483647.0)
        return INT32_MAX;
    if (x <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)x;
}

// lib.rs:137-141
struct i32_option num_roundtrip_basis_points(float percent) {
    double scaled = (double)percent * 100.0;
    int32_t points = num_f64_to_i32(scaled + copysign(0.5, scaled));
    if ((float)((double)points / 100.0) != percent)
        return (struct i32_option){};
    return (struct i32_option){true, points};
}
