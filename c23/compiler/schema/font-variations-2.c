// kernel/schema/src/font_variations.rs
#include "schema.h"

// font_variations.rs:39-41
struct u32_f32_pair_list font_variations_axes(const struct font_variations *self) {
    return (struct u32_f32_pair_list){(struct u32_f32_pair *)self->axes.at, self->len};
}

// font_variations.rs:44-46
bool font_variations_is_empty(const struct font_variations *self) {
    return self->len == 0;
}

// font_variations.rs:82-95
struct slice font_variations_css(const struct font_variations *self) {
    if (font_variations_is_empty(self))
        return TEXT("normal");
    struct builder out = {};
    struct u32_f32_pair_list axes = font_variations_axes(self);
    for (uint32_t idx = 0; idx < axes.count; idx++) {
        if (idx > 0)
            put(&out, TEXT(", "));
        font_features_write_css_tag(axes.at[idx].first, &out);
        // Shortest(f64::from(value)) writes the f64 of the value, as `{}` does for a double.
        put_format(&out, " {}", (double)axes.at[idx].second);
    }
    return built(&out);
}
