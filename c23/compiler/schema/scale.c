// kernel/schema/src/scale.rs
#include "schema.h"

static struct f32_option scale_factor(struct slice word) {
    struct slice percent;
    if (!slice_strip_suffix(word, TEXT("%"), &percent))
        return num_css_f32(word);
    struct f64_option n = num_css_f64(percent);
    if (!n.some)
        return (struct f32_option){};
    float factor = (float)(n.value / 100.0);
    if (!isfinite(factor))
        return (struct f32_option){};
    return (struct f32_option){true, factor};
}

// scale.rs:5-16
struct f32_x2_option scale_parse(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    if (words.count == 0 || words.count > 2)
        return (struct f32_x2_option){};
    struct f32_option x = scale_factor(words.at[0]);
    if (!x.some)
        return (struct f32_x2_option){};
    float y = x.value;
    if (words.count == 2) {
        struct f32_option second = scale_factor(words.at[1]);
        if (!second.some)
            return (struct f32_x2_option){};
        y = second.value;
    }
    return (struct f32_x2_option){true, {{x.value, y}}};
}
