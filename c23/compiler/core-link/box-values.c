// engine/core-link/src/box_values.rs
#include "core-link.h"

static struct value_style_value_option box_values_some(struct value_style_value v) {
    return (struct value_style_value_option){true, v};
}

// box_values.rs:5-8
bool box_values_supports(struct style_prop_id p) {
    return style_prop_id_equal(p, STYLE_PROP_ID_DISPLAY) || style_prop_id_equal(p, STYLE_PROP_ID_OVERFLOW_X)
           || (!style_prop_id_equal(p, STYLE_PROP_ID_LETTER_SPACING)
               && computed_declaration_supports_box_value(p));
}

// box_values.rs:10-18
struct i32_option box_values_units(float n, double scale) {
    double scaled = (double)n * scale;
    double rounded = round(scaled);
    if (!(rounded >= -2147483648.0 && rounded <= 2147483647.0))
        return (struct i32_option){};
    int32_t result = (int32_t)rounded;
    if ((float)((double)result / scale) != n)
        return (struct i32_option){};
    return (struct i32_option){true, result};
}

// box_values.rs:21-59
struct value_style_value_option box_values_dimension(struct style_prop_id p, struct dimension d,
                                                     const struct plan_value *original) {
    switch (d.kind) {
    case DIMENSION_AUTO:
        return box_values_some((struct value_style_value){VALUE_STYLE_VALUE_AUTO});
    case DIMENSION_INTRINSIC:
        return literal_value(
            p, (struct literal_literal){LITERAL_LITERAL_STR, .str = intrinsic_size_name(d.intrinsic)});
    case DIMENSION_POINTS: {
        struct i32_option length = box_values_units(d.points, 64.);
        if (length.some)
            return box_values_some(
                (struct value_style_value){VALUE_STYLE_VALUE_LENGTH, .length = length.value});
        return literal_fractional_points(p, d.points);
    }
    case DIMENSION_PERCENT: {
        struct slice_option text = plan_value_as_str(original);
        struct slice stripped = {};
        if (text.some && slice_strip_suffix(slice_trim(text.value), TEXT("%"), &stripped)) {
            struct slice digits = stripped;
            bool negative = slice_strip_prefix(stripped, TEXT("-"), &digits);
            struct i32_option bits = literal_basis_points(digits);
            if (!bits.some)
                return (struct value_style_value_option){};
            if (negative) {
                if (bits.value == INT32_MIN)
                    return (struct value_style_value_option){};
                bits.value = -bits.value;
            }
            return box_values_some(
                (struct value_style_value){VALUE_STYLE_VALUE_PERCENT, .percent = bits.value});
        }
        struct i32_option percent = box_values_units(d.percent, 100.);
        if (!percent.some)
            return (struct value_style_value_option){};
        return box_values_some(
            (struct value_style_value){VALUE_STYLE_VALUE_PERCENT, .percent = percent.value});
    }
    case DIMENSION_ENV: {
        struct i32_option adjustment = box_values_units(d.env.fallback, 64.);
        if (adjustment.some)
            return box_values_some(
                (struct value_style_value){VALUE_STYLE_VALUE_INSET, .inset = {.adjustment = adjustment.value,
                                                                              .edge = (uint8_t)d.env.edge}});
        return box_values_some((struct value_style_value){VALUE_STYLE_VALUE_MATH, .math = math_intern(d)});
    }
    case DIMENSION_REGION:
    case DIMENSION_SEGMENT:
    case DIMENSION_COMPARE:
    case DIMENSION_VIEWPORT:
        return box_values_some((struct value_style_value){VALUE_STYLE_VALUE_MATH, .math = math_intern(d)});
    case DIMENSION_CALC: {
        struct i32_option length = box_values_units(d.calc.pixels, 64.);
        struct i32_option basis_points = box_values_units(d.calc.percent, 100.);
        if (length.some && basis_points.some)
            return box_values_some((struct value_style_value){
                VALUE_STYLE_VALUE_CALC,
                .calc = {.length = length.value, .basis_points = basis_points.value}});
        return box_values_some((struct value_style_value){VALUE_STYLE_VALUE_MATH, .math = math_intern(d)});
    }
    }
    UNREACHABLE("box_values_dimension: unknown dimension");
}

// box_values.rs:61-96
struct value_style_value_option box_values_lower(struct style_prop_id p, enum generated_style_id k,
                                                 const struct style_props *patch,
                                                 const struct plan_value *original) {
    struct relative_unit_f32_pair_option relative = relative_get(&patch->relative, k);
    if (relative.some) {
        enum relative_unit_kind unit = relative.value.first.kind;
        float n = relative.value.second;
        switch (unit) {
        case RELATIVE_UNIT_HAIRLINE:
            if (style_prop_id_border_width_side(p).some)
                return box_values_some((struct value_style_value){VALUE_STYLE_VALUE_HAIRLINE});
            return (struct value_style_value_option){};
        // Also on a machine that only checks an app for an Apple host.
        case RELATIVE_UNIT_SYSTEM:
            return box_values_some(VALUE_STYLE_VALUE_SYSTEM_GAP);
        case RELATIVE_UNIT_EM:
            if (style_prop_id_accepts_font_relative(p, n))
                return box_values_some((struct value_style_value){VALUE_STYLE_VALUE_EM, .em = float_bits(n)});
            return (struct value_style_value_option){};
        case RELATIVE_UNIT_REM:
            if (style_prop_id_accepts_font_relative(p, n))
                return box_values_some(
                    (struct value_style_value){VALUE_STYLE_VALUE_REM, .rem = float_bits(n)});
            return (struct value_style_value_option){};
        default:
            return (struct value_style_value_option){};
        }
    }
    struct row_value row = style_props_get(patch, k);
    switch (row.kind) {
    case ROW_VALUE_DIMENSION:
        return box_values_dimension(p, row.dimension, original);
    case ROW_VALUE_NUMBER: {
        double n = row.number;
        int32_t points = 0;
        struct core_fault fault = {};
        bool border_point =
            style_prop_id_border_width_side(p).some && points_point_units((float)n, &points, &fault);
        if (style_prop_id_equal(p, STYLE_PROP_ID_SHRINK) || style_prop_id_equal(p, STYLE_PROP_ID_FLEX_GROW)
            || style_prop_id_equal(p, STYLE_PROP_ID_OPACITY) || style_prop_id_equal(p, STYLE_PROP_ID_ORDER)
            || border_point)
            return literal_value(p, (struct literal_literal){LITERAL_LITERAL_NUMBER, .number = n});
        if (style_prop_id_equal(p, STYLE_PROP_ID_ROW_GAP)
            || style_prop_id_equal(p, STYLE_PROP_ID_COLUMN_GAP)) {
            struct i32_option length = box_values_units((float)n, 64.);
            if (!length.some)
                return (struct value_style_value_option){};
            return box_values_some(
                (struct value_style_value){VALUE_STYLE_VALUE_LENGTH, .length = length.value});
        }
        return (struct value_style_value_option){};
    }
    case ROW_VALUE_ENUM:
        return literal_value(p, (struct literal_literal){LITERAL_LITERAL_STR, .str = row.enum_});
    default:
        return (struct value_style_value_option){};
    }
}
