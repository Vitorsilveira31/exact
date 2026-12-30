// svg-parse/src/lib.rs
#include "svg.h"
#include <float.h>

static const struct slice_f64_pair ABSOLUTE_UNITS_1[] = {
    {TEXT("px"), 1.0},           {TEXT("in"), 96.0},          {TEXT("cm"), (96.0 / 2.54)},
    {TEXT("mm"), (96.0 / 25.4)}, {TEXT("q"), (96.0 / 101.6)}, {TEXT("pt"), (96.0 / 72.0)},
    {TEXT("pc"), 16.0},
};
const struct slice_f64_pair_list ABSOLUTE_UNITS = {(void *)ABSOLUTE_UNITS_1, 7, 0};

// lib.rs:35-40
struct f64_option svg_pixels_per_unit(struct slice unit) {
    EACH (entry, ABSOLUTE_UNITS)
        if (slice_equal_ignore_case(unit, entry->first))
            return (struct f64_option){true, entry->second};
    return (struct f64_option){};
}

// lib.rs:44-55
struct f32_option svg_absolute_length(struct slice text, bool unitless) {
    uint32_t end = text.length;
    while (end && is_ascii_letter(text.at[end - 1]))
        end--;
    struct slice n = slice_to(text, end);
    if (n.length == text.length) {
        if (!unitless)
            return (struct f32_option){};
        return num_css_f32(n);
    }
    struct f64_option number = num_css_f64(n);
    if (!number.some)
        return (struct f32_option){};
    struct f64_option scale = svg_pixels_per_unit(slice_from(text, n.length));
    if (!scale.some)
        return (struct f32_option){};
    double value = number.value * scale.value;
    if (!(fabs(value) <= FLT_MAX))
        return (struct f32_option){};
    return (struct f32_option){true, (float)value};
}
