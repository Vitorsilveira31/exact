// kernel/schema/src/font_variations.rs
#include "schema.h"

// font_variations.rs:18-21
const struct font_variations FONT_VARIATIONS_DEFAULT = {};

// font_variations.rs:51-79
struct font_variations_option font_variations_parse(struct slice css) {
    css = slice_trim(css);
    struct font_variations out = {};
    if (slice_equal_ignore_case(css, TEXT("normal")))
        return (struct font_variations_option){true, out};
    struct slice remaining = css;
    for (;;) {
        struct u32_slice_pair_option split = font_features_split_tag(slice_trim_start(remaining));
        if (!split.some)
            return (struct font_variations_option){};
        uint32_t tag = split.value.first;
        struct slice rest = split.value.second;
        struct slice value_text = {};
        struct slice next = {};
        bool has_next = slice_split_once(rest, TEXT(","), &value_text, &next);
        if (!has_next)
            value_text = rest;
        struct f32_option value = num_css_f32(slice_trim(value_text));
        if (!value.some)
            return (struct font_variations_option){};
        bool found = false;
        for (uint32_t i = 0; i < out.len && !found; i++) {
            if (out.axes.at[i].first == tag) {
                out.axes.at[i].second = value.value;
                found = true;
            }
        }
        if (!found) {
            if (out.len == FONT_VARIATIONS_MAX)
                return (struct font_variations_option){};
            out.axes.at[out.len] = (struct u32_f32_pair){tag, value.value};
            out.len++;
        }
        if (!has_next)
            return (struct font_variations_option){true, out};
        remaining = next;
    }
}
