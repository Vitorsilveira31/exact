// engine/core-plan/src/computed.rs
#include "core-plan.h"

bool computed_css_wide(struct slice raw, struct slice_list also);

// theme.rs:321-329: a theme token of the line height that is a keyword or a number, as a value.
static struct plan_value_option themed_line_height_value(const struct plan *p,
                                                         const struct plan_value *value) {
    struct slice_option word = plan_value_as_str(value);
    if (!word.some)
        return (struct plan_value_option){};
    struct u8_slice_pair_option fixed = theme_fixed_scalar(p, slice_trim(word.value));
    if (!fixed.some)
        return (struct plan_value_option){};
    if (fixed.value.first == 1)
        return (struct plan_value_option){true, plan_value_str(fixed.value.second)};
    if (fixed.value.first == 2) {
        double number;
        struct parse_float_error error;
        if (!num_parse_f64(fixed.value.second, &number, &error))
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = number}};
    }
    return (struct plan_value_option){};
}

// A set declaration of an optional value; none when the value is none.
static struct computed_declaration_option declaration_set(struct value_style_value_option value) {
    if (!value.some)
        return (struct computed_declaration_option){};
    return (struct computed_declaration_option){true, {.kind = COMPUTED_DECLARATION_SET, .set = value.value}};
}

// computed.rs:500-526, `times`: a non-negative finite number as a factor, or as an em length.
static struct computed_declaration_option open_scaled(double n, bool em) {
    float value = (float)n;
    if (!(n >= 0. && isfinite(value)))
        return (struct computed_declaration_option){};
    struct value_style_value set = {.kind = em ? VALUE_STYLE_VALUE_EM : VALUE_STYLE_VALUE_FACTOR};
    if (em)
        set.em = float_bits(value);
    else
        set.factor = float_bits(value);
    return (struct computed_declaration_option){true, {.kind = COMPUTED_DECLARATION_SET, .set = set}};
}

// computed.rs:498: an em length must stay finite at the initial font size of 16 px.
static struct computed_declaration_option open_em(double n) {
    if (!isfinite((float)n * 16.0f))
        return (struct computed_declaration_option){};
    return open_scaled(n, true);
}

// computed.rs:484-487
struct computed_declaration_option computed_themed_line_height(const struct plan *p, struct bindings_row arg1,
                                                               const struct plan_value *value) {
    (void)arg1;
    struct plan_value_option resolved = themed_line_height_value(p, value);
    return computed_open_line_height(resolved.some ? &resolved.value : value);
}

// computed.rs:491-528
struct computed_declaration_option computed_open_line_height(const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_NUMBER)
        return open_scaled(value->number, false);
    struct slice_option word = plan_value_as_str(value);
    if (!word.some)
        return (struct computed_declaration_option){};
    // The kernel trims Unicode whitespace for keywords and pixels, CSS whitespace for rem.
    struct slice s = slice_trim(word.value);
    if (computed_css_wide(s, (struct slice_list){}))
        return (struct computed_declaration_option){true, {.kind = COMPUTED_DECLARATION_CLEAR}};
    if (slice_equal_ignore_case(s, TEXT("normal")))
        return declaration_set((struct value_style_value_option){true, {.kind = VALUE_STYLE_VALUE_AUTO}});
    struct slice css = legacy_trim(word.value);
    struct slice name, room;
    if (slice_split_once(css, TEXT("("), &name, &room)) {
        struct slice inner;
        if (!slice_strip_suffix(room, TEXT(")"), &inner))
            return (struct computed_declaration_option){};
        struct f32_option px = computed_parse_pixel_length_open(legacy_trim(inner));
        if (!px.some)
            return (struct computed_declaration_option){};
        if (!slice_equal_ignore_case(name, TEXT("-exact-gap")))
            return (struct computed_declaration_option){};
        return declaration_set(literal_line_gap(px.value));
    }
    struct slice_option number = computed_strip_unit(css, TEXT("rem"));
    if (number.some)
        return declaration_set(literal_rem_line_height(number.value));
    number = computed_strip_unit(css, TEXT("em"));
    if (number.some) {
        struct f64_option n = num_css_f64(number.value);
        if (!n.some)
            return (struct computed_declaration_option){};
        return open_em(n.value);
    }
    struct slice percent;
    if (slice_strip_suffix(css, TEXT("%"), &percent)) {
        struct f64_option n = num_css_f64(percent);
        if (!n.some)
            return (struct computed_declaration_option){};
        return open_em(n.value / 100.);
    }
    number = computed_strip_unit(s, TEXT("px"));
    if (!number.some)
        return (struct computed_declaration_option){};
    struct f64_option px = num_css_f64(number.value);
    if (!px.some)
        return (struct computed_declaration_option){};
    return declaration_set(literal_pixel_line_height((float)px.value));
}
