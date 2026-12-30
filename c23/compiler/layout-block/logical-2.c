// layout/block/src/logical.rs
#include "layout-block.h"

// logical.rs:12-18
struct layout_unit logical_line_offset(enum types_writing_mode mode, struct layout_unit span,
                                       struct layout_unit offset) {
    if (mode == TYPES_WRITING_MODE_VERTICAL_LR)
        return layout_unit_sub_sub(span, offset);
    return offset;
}
