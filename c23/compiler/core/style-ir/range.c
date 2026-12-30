// engine/core/src/style_ir/range.rs
#include "../core.h"

const float FONT_SIZE_END = 3355443.0f;
const struct core_fault RANGE_REFUSED = {.kind = CORE_FAULT_LAYOUT_REFUSED,
                                         .layout_refused = LAYOUT_REFUSAL_KEY_FONT_RANGE};

// range.rs:39-50
// The one answer to a font size, whatever computed it: the size, where it is a number
// from zero to [`FONT_SIZE_END`], and otherwise the range's refusal. A size that is not
// finite, as a product that overflowed binary32 is, and one that is not a number are
// outside the range like any other. The argument holds every binary32 size and every
// count of sixty-fourths without rounding.
bool range_font_size(double points, struct ranged *out, struct core_fault *error) {
    if (!(points >= 0. && points <= (double)FONT_SIZE_END)) {
        *error = RANGE_REFUSED;
        return false;
    }
    int32_t units = (int32_t)(points * 64. + 0.5);
    float size = (float)points;
    bool held = size == (float)units / 64.0f;
    *out = (struct ranged){.units = units, .precise = held ? 0 : float_bits(size)};
    return true;
}

// range.rs:52-58
float range_points(int32_t units, uint32_t precise) {
    if (precise == 0)
        return (float)units / 64.0f;
    return bits_float(precise);
}

// range.rs:62-68
// A length an `em` multiple makes of a font size, or the range's refusal where its
// magnitude is past the greatest coordinate or the product overflowed binary32.
bool range_em_length(float size, float multiple, float *out, struct core_fault *error) {
    float length = size * multiple;
    int32_t units;
    struct core_fault refusal;
    if (!points_point_units(fabsf(length), &units, &refusal)) {
        *error = RANGE_REFUSED;
        return false;
    }
    *out = length;
    return true;
}
