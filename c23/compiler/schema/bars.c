// kernel/schema/src/bars.rs
#include "schema.h"

// bars.rs:422-425
bool bars_rel_has(struct slice rel, struct slice token) {
    uint32_t start = 0;
    for (uint32_t i = 0; i <= rel.length; i++) {
        if (i < rel.length && !is_ascii_space((uint8_t)rel.at[i]))
            continue;
        if (slice_equal_ignore_case(slice_range(rel, start, i), token))
            return true;
        start = i + 1;
    }
    return false;
}

// bars.rs:441-455
bool bars_authored_row_box(struct style_mask written, bool column) {
    return style_mask_has(written, GENERATED_STYLE_ID_HEIGHT)
           || style_mask_has(written, GENERATED_STYLE_ID_BACKGROUND_COLOR)
           || style_mask_has(written, GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT)
           || style_mask_has(written, GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT)
           || style_mask_has(written, GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT)
           || style_mask_has(written, GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT)
           || (column
               && (style_mask_has(written, GENERATED_STYLE_ID_ALIGN_ITEMS)
                   || style_mask_has(written, GENERATED_STYLE_ID_JUSTIFY_CONTENT)));
}

// bars.rs:458-460
bool bars_authored_subtitle_box(struct style_mask written) {
    return bars_authored_row_box(written, true) || style_mask_has(written, GENERATED_STYLE_ID_MIN_HEIGHT);
}
