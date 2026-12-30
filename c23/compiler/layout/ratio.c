// layout/api/src/ratio.rs
#include "layout.h"

static struct i128_i32_pair ratio_binary_parts(float value);

// ratio.rs:16-22
struct ratio_aspect_ratio ratio_aspect_ratio_new(float width, float height) {
    return (struct ratio_aspect_ratio){width, height, false};
}

// ratio.rs:25-30
struct ratio_aspect_ratio ratio_aspect_ratio_with_auto(struct ratio_aspect_ratio self, bool auto_) {
    self.content_box = auto_;
    return self;
}

// ratio.rs:32-42
bool ratio_aspect_ratio_preferred(struct ratio_aspect_ratio_option value,
                                  struct ratio_aspect_ratio_option *out, enum unit_diagnostic *error) {
    if (!value.some) {
        *out = (struct ratio_aspect_ratio_option){};
        return true;
    }
    float width = value.value.width, height = value.value.height;
    if (isnan(width) || isnan(height)) {
        *error = UNIT_DIAGNOSTIC_NAN_INPUT;
        return false;
    }
    if (isinf(width) || isinf(height)) {
        *error = UNIT_DIAGNOSTIC_SATURATED;
        return false;
    }
    *out = width > 0 && height > 0 ? (struct ratio_aspect_ratio_option){true, value.value}
                                   : (struct ratio_aspect_ratio_option){};
    return true;
}

// ratio.rs:45-71
struct layout_unit ratio_aspect_ratio_transfer(struct ratio_aspect_ratio self, struct layout_unit from,
                                               bool to_width) {
    // Transfer from the other physical axis and truncate once in raw units.
    struct i128_i32_pair num = ratio_binary_parts(to_width ? self.width : self.height);
    struct i128_i32_pair den = ratio_binary_parts(to_width ? self.height : self.width);
    int32_t power = num.second - den.second;
    __int128 raw = layout_unit_raw(from);
    // Component significands have at most 24 bits and the input has 32.
    if (raw == 0 || power <= -64)
        return LAYOUT_UNIT_ZERO;
    if (power >= 64)
        return raw > 0 ? LAYOUT_UNIT_MAX : LAYOUT_UNIT_MIN;
    __int128 numerator = raw * num.first * ((__int128)1 << (power > 0 ? power : 0));
    __int128 denominator = den.first * ((__int128)1 << (power < 0 ? -power : 0));
    __int128 quotient = numerator / denominator;
    if (quotient < INT32_MIN)
        quotient = INT32_MIN;
    if (quotient > INT32_MAX)
        quotient = INT32_MAX;
    return layout_unit_from_raw((int32_t)quotient);
}

// ratio.rs:75-84
static struct i128_i32_pair ratio_binary_parts(float value) {
    uint32_t bits = float_bits(value);
    uint32_t fraction = bits & 0x7fffff;
    int32_t exponent = (bits >> 23) & 0xff;
    if (exponent == 0)
        return (struct i128_i32_pair){fraction, -149};
    return (struct i128_i32_pair){fraction | 0x800000, exponent - 150};
}
