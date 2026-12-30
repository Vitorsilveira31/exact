// engine/core/src/style_ir/wire.rs
#include "../core.h"

// wire.rs:27-35
struct u32_option value_style_value_edge_scalar(struct value_style_value self) {
    switch (self.kind) {
    case VALUE_STYLE_VALUE_FACTOR:
        return (struct u32_option){true, self.factor};
    case VALUE_STYLE_VALUE_OVERLAY_WIDTH:
        return (struct u32_option){true, self.overlay_width};
    case VALUE_STYLE_VALUE_KEYWORD:
        return (struct u32_option){true, self.keyword};
    // Negative widths are invalid and u32::MAX denotes a cleared declaration.
    case VALUE_STYLE_VALUE_HAIRLINE:
        return (struct u32_option){true, float_bits(-1.0f)};
    default:
        return (struct u32_option){};
    }
}
