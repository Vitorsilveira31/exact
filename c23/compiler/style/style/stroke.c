// kernel/style/src/style/stroke.rs
#include "../style.h"

// stroke.rs:21-28
bool stroke_parse(struct slice text, struct f32_color_value_option_pair *out, struct slice *error) {
#if EXACT_WASM
    if (!STROKE_LINKED) {
        *error = TEXT("`-webkit-text-stroke` is not linked into this artifact");
        return false;
    }
    return STROKE_LINKED(text, out, error);
#else
    return stroke_grammar(text, out, error);
#endif
}

// stroke.rs:30-77
bool stroke_grammar(struct slice text, struct f32_color_value_option_pair *out, struct slice *error) {
    // The words are split where `values` splits a shorthand: ASCII white space outside parentheses.
    struct slice_list words = sides_values(text);
    bool has_width = false, has_color = false;
    float width = 0.0f;
    struct color_value_option color = {};
    EACH (word, words) {
        struct f32_option length = style_parse_pixel_length(*word);
        if (length.some) {
            if (has_width) {
                *error = TEXT("one width");
                return false;
            }
            has_width = true;
            width = length.value;
            continue;
        }
        if (has_color) {
            *error = TEXT("one colour");
            return false;
        }
        has_color = true;
        if (slice_equal_ignore_case(*word, TEXT("currentcolor")))
            continue;
        struct color_value_option parsed = color_value_parse_light_dark(*word);
        if (!parsed.some) {
            struct style_color_option fixed = style_color_parse(*word);
            if (fixed.some)
                parsed = (struct color_value_option){true, {.kind = COLOR_VALUE_FIXED, .fixed = fixed.value}};
        }
        if (!parsed.some) {
            *error = TEXT("a word is neither a width in px (unitless zero) nor a colour");
            return false;
        }
        color = parsed;
    }
    if (!has_width) {
        *error = TEXT("write the width: `-webkit-text-stroke: <width> <colour>`");
        return false;
    }
    if (width < 0.0f || !isfinite(width)) {
        *error = TEXT("a stroke width is never negative");
        return false;
    }
    *out = (struct f32_color_value_option_pair){width, color};
    return true;
}
