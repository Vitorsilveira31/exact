// kernel/style/src/svg/length.rs
#include "../style.h"

const struct length_length LENGTH_LENGTH_ZERO = {.kind = LENGTH_LENGTH_UNITS, .units = 0.0f};

// length.rs:25-28
struct attribute_length_option attribute_length_of(enum generated_prop_id prop) {
    struct bool_slice_list_pair_option spec = generated_prop_id_svg_attribute_length_spec(prop);
    if (!spec.some)
        return (struct attribute_length_option){};
    return (struct attribute_length_option){true, {spec.value.first, spec.value.second}};
}

// length.rs:60-60
static const struct slice_f64_pair LENGTH_LENGTH_ABSOLUTE_UNITS_1[] = {
    {TEXT("px"), 1.0},           {TEXT("in"), 96.0},          {TEXT("cm"), (96.0 / 2.54)},
    {TEXT("mm"), (96.0 / 25.4)}, {TEXT("q"), (96.0 / 101.6)}, {TEXT("pt"), (96.0 / 72.0)},
    {TEXT("pc"), 16.0},
};
const struct slice_f64_pair_list LENGTH_LENGTH_ABSOLUTE_UNITS = {(void *)LENGTH_LENGTH_ABSOLUTE_UNITS_1, 7,
                                                                 0};

// length.rs:65-71
struct length_length_option length_length_parse(struct slice text) {
    struct slice t = slice_trim(text);
    struct slice number;
    if (slice_strip_suffix(t, TEXT("%"), &number)) {
        struct f32_option percent = num_css_f32(number);
        if (!percent.some)
            return (struct length_length_option){};
        return (struct length_length_option){true, {.kind = LENGTH_LENGTH_PERCENT, .percent = percent.value}};
    }
    struct f32_option units = svg_absolute_length(t, true);
    if (!units.some)
        return (struct length_length_option){};
    return (struct length_length_option){true, {.kind = LENGTH_LENGTH_UNITS, .units = units.value}};
}

// length.rs:82-87
struct dimension length_length_dimension(struct length_length self) {
    if (self.kind == LENGTH_LENGTH_UNITS)
        return (struct dimension){.kind = DIMENSION_POINTS, .points = self.units};
    return (struct dimension){.kind = DIMENSION_PERCENT, .percent = self.percent};
}

// length.rs:93-95
struct f32_option length_number(struct slice t) {
    return num_css_f32(t);
}
