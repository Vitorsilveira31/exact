// kernel/style/src/ratio.rs
#include "style.h"

// ratio.rs:21-26
struct aspect_ratio aspect_ratio_default(void) {
    return (struct aspect_ratio){.auto_ = true};
}

// ratio.rs:33-58
struct aspect_ratio_option aspect_ratio_parse(struct slice css) {
    struct slice_list tokens = slice_split_ascii_whitespace(slice_replace(css, TEXT("/"), TEXT(" / ")));
    bool auto_ = false;
    struct f32_x2_option ratio = {};
    for (uint32_t i = 0; i < tokens.count; i++) {
        struct slice token = tokens.at[i];
        if (slice_equal_ignore_case(token, TEXT("auto"))) {
            if (auto_)
                return (struct aspect_ratio_option){};
            auto_ = true;
            continue;
        }
        if (ratio.some)
            return (struct aspect_ratio_option){};
        struct f32_option width = ratio_number(token);
        if (!width.some)
            return (struct aspect_ratio_option){};
        float height = 1.0f;
        if (i + 1 < tokens.count && slice_equal(tokens.at[i + 1], TEXT("/"))) {
            if (i + 2 == tokens.count)
                return (struct aspect_ratio_option){};
            struct f32_option second = ratio_number(tokens.at[i + 2]);
            if (!second.some)
                return (struct aspect_ratio_option){};
            height = second.value;
            i += 2;
        }
        struct f32_x2 pair = {{width.value, height}};
        ratio = (struct f32_x2_option){true, pair};
    }
    if (!auto_ && !ratio.some)
        return (struct aspect_ratio_option){};
    return (struct aspect_ratio_option){true, {.auto_ = auto_, .ratio = ratio}};
}

// ratio.rs:102-106
struct f32_option ratio_number(struct slice token) {
    if (!num_css_f64(token).some)
        return (struct f32_option){};
    float n = 0.0f;
    struct parse_float_error error = {};
    if (!num_parse_f32(token, &n, &error))
        return (struct f32_option){};
    return (struct f32_option){isfinite(n) && n >= 0.0f, n};
}
