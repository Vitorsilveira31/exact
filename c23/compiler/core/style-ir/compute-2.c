// engine/core/src/style_ir/compute.rs
#include "../core.h"

// compute.rs:342-348
struct bool_option value_style_value_definite_image_height(struct value_style_value self, bool in_flow) {
    if (self.kind == VALUE_STYLE_VALUE_LENGTH || self.kind == VALUE_STYLE_VALUE_POINTS)
        return (struct bool_option){true, true};
    if (self.kind == VALUE_STYLE_VALUE_PERCENT && in_flow)
        return (struct bool_option){};
    return (struct bool_option){true, false};
}

// compute.rs:352-354
bool computed_style_has_image_height(const struct computed_style *self) {
    return (self->inherits & DEFINITE_IMAGE_HEIGHT) != 0;
}
