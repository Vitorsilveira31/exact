// kernel/style/src/style/border.rs
#include "../style.h"

// The width a side of a border occupies: none and hidden occupy no border area.
static float border_width_used(enum border_style style, float width) {
    switch (style) {
    case BORDER_STYLE_SOLID:
    case BORDER_STYLE_INSET:
    case BORDER_STYLE_DOTTED:
    case BORDER_STYLE_DASHED:
        return fmaxf(width, 0.0f);
    case BORDER_STYLE_NONE:
    case BORDER_STYLE_HIDDEN:
        return 0.0f;
    }
    UNREACHABLE("border style");
}

// border.rs:10-23
struct f32_x4 style_props_border_widths(const struct style_props *self) {
    const struct ordinary_rows *rows = style_props_deref(self);
    return (struct f32_x4){.at = {
                               border_width_used(rows->border_style_top, rows->border_width_top),
                               border_width_used(rows->border_style_right, rows->border_width_right),
                               border_width_used(rows->border_style_bottom, rows->border_width_bottom),
                               border_width_used(rows->border_style_left, rows->border_width_left),
                           }};
}
