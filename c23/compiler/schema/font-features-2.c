// kernel/schema/src/font_features.rs
#include "schema.h"

// font_features.rs:37-39
struct u32_u32_pair_list font_features_features(const struct font_features *self) {
    return (struct u32_u32_pair_list){(struct u32_u32_pair *)self->features.at, self->len};
}

// font_features.rs:42-44
bool font_features_is_empty(const struct font_features *self) {
    return self->len == 0;
}

// font_features.rs:95-110
struct slice font_features_css(const struct font_features *self) {
    if (font_features_is_empty(self))
        return TEXT("normal");
    struct builder out = {};
    struct u32_u32_pair_list features = font_features_features(self);
    for (uint32_t idx = 0; idx < features.count; idx++) {
        if (idx > 0)
            put(&out, TEXT(", "));
        const struct u32_u32_pair *feature = &features.at[idx];
        font_features_write_css_tag(feature->first, &out);
        if (feature->second != 1)
            put_format(&out, " {}", feature->second);
    }
    return built(&out);
}

// font_features.rs:127-136
void font_features_write_css_tag(uint32_t tag, struct builder *out) {
    put_byte(out, '"');
    for (int shift = 24; shift >= 0; shift -= 8) {
        uint32_t b = (tag >> shift) & 0xff;
        if (b == '"' || b == '\\')
            put_byte(out, '\\');
        put_code_point(out, b);
    }
    put_byte(out, '"');
}
