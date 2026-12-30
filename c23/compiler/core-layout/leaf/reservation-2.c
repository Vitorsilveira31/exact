// engine/core-layout/src/leaf/reservation.rs
#include "../core-layout.h"

// reservation.rs:31-44
// `as i32` from a float: saturating, and NaN gives 0.
static int32_t reservation_to_i32(float n) {
    if (n != n)
        return 0;
    if (n >= 2147483648.0f)
        return INT32_MAX;
    if (n <= -2147483648.0f)
        return INT32_MIN;
    return (int32_t)n;
}

// reservation.rs:31-44
struct i32_x2 reservation_field_padding(enum layout_kind kind, const struct computed_style *style) {
    struct i32_x2 out = {};
    if (kind != LAYOUT_KIND_FIELD && kind != LAYOUT_KIND_TEXT_AREA)
        return out;
    const struct value_style_value sides[2] = {style->padding.at[0], style->padding.at[2]};
    for (uint32_t i = 0; i < 2; i++) {
        const struct value_style_value *side = &sides[i];
        if (side->kind == VALUE_STYLE_VALUE_LENGTH) {
            out.at[i] = side->length;
        } else if (side->kind == VALUE_STYLE_VALUE_POINTS) {
            // Rounds up without `ceil`, which only `std` has.
            float units = bits_float(side->points) * 64.0f;
            int32_t whole = reservation_to_i32(units);
            out.at[i] = (int32_t)((uint32_t)whole + (uint32_t)(units > (float)whole));
        }
    }
    return out;
}
