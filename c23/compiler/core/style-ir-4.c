// engine/core/src/style_ir.rs
#include "core.h"

// style_ir.rs:1056-1064
bool computed_style_needs_image_size(const struct computed_style *self) {
    struct value_style_value_option ratio = computed_style_extension(self, STYLE_PROP_ID_ASPECT_RATIO);
    if (computed_style_has_intrinsic_bounds(self))
        return true;
    struct bool_x3 sizes = {{
        style_ir_specifies_image_size(self->width),
        (self->inherits & DEFINITE_IMAGE_HEIGHT) != 0,
        ratio.some && style_ir_specifies_image_size(ratio.value),
    }};
    return style_ir_image_needs_measurement(sizes);
}

// style_ir.rs:1363-1365
bool style_ir_image_needs_measurement(struct bool_x3 arg0) {
    bool width = arg0.at[0], height = arg0.at[1], ratio = arg0.at[2];
    return !((width && height) || (ratio && (width || height)));
}

// style_ir.rs:1368-1374
bool style_ir_specifies_image_size(struct value_style_value value) {
    if (value.kind == VALUE_STYLE_VALUE_RATIO)
        return style_ir_valid_aspect_ratio(
            (struct f32_x2){{bits_float(value.ratio.at[0]), bits_float(value.ratio.at[1])}});
    return !(value.kind == VALUE_STYLE_VALUE_AUTO || value.kind == VALUE_STYLE_VALUE_AUTO_RATIO
             || value.kind == VALUE_STYLE_VALUE_KEYWORD);
}
