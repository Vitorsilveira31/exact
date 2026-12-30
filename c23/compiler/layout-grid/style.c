// layout/grid/src/style.rs
#include "layout-grid.h"

// style.rs:6-16
enum style_align_self style_as_self(enum style_align_items value) {
    switch (value) {
    case STYLE_ALIGN_ITEMS_NORMAL:
        return STYLE_ALIGN_SELF_NORMAL;
    case STYLE_ALIGN_ITEMS_STRETCH:
        return STYLE_ALIGN_SELF_STRETCH;
    case STYLE_ALIGN_ITEMS_START:
    case STYLE_ALIGN_ITEMS_FLEX_START:
        return STYLE_ALIGN_SELF_START;
    case STYLE_ALIGN_ITEMS_END:
    case STYLE_ALIGN_ITEMS_FLEX_END:
        return STYLE_ALIGN_SELF_END;
    case STYLE_ALIGN_ITEMS_CENTER:
        return STYLE_ALIGN_SELF_CENTER;
    case STYLE_ALIGN_ITEMS_BASELINE:
        return STYLE_ALIGN_SELF_BASELINE;
    case STYLE_ALIGN_ITEMS_LAST_BASELINE:
        return STYLE_ALIGN_SELF_LAST_BASELINE;
    }
    UNREACHABLE("align items");
}

// style.rs:18-61
struct style_align_self_bool_pair style_resolve_alignment(struct grid_alignment value,
                                                          enum style_align_self fallback, size_t axis,
                                                          struct writing parent, struct writing child) {
    // Physical axis in the parent grid: 0 = horizontal (X), 1 = vertical (Y).
    size_t physical = axis ^ (size_t)types_writing_mode_is_vertical(parent.mode);
    bool parent_rev = writing_reversed_physical_axes(parent).at[physical];
    bool child_rev = writing_reversed_physical_axes(child).at[physical];
    bool reversed = parent_rev != child_rev;
    enum style_align_self edge_start = reversed ? STYLE_ALIGN_SELF_END : STYLE_ALIGN_SELF_START;
    enum style_align_self edge_end = reversed ? STYLE_ALIGN_SELF_START : STYLE_ALIGN_SELF_END;
    switch (value.kind) {
    case GRID_ALIGNMENT_STANDARD:
        if (value.standard == STYLE_ALIGN_SELF_AUTO)
            return (struct style_align_self_bool_pair){fallback, false};
        return (struct style_align_self_bool_pair){value.standard, false};
    case GRID_ALIGNMENT_UNSAFE:
        return (struct style_align_self_bool_pair){value.unsafe, false};
    case GRID_ALIGNMENT_SAFE:
        return (struct style_align_self_bool_pair){value.safe, true};
    case GRID_ALIGNMENT_SELF_START:
        return (struct style_align_self_bool_pair){edge_start, value.self_start.safe};
    case GRID_ALIGNMENT_SELF_END:
        return (struct style_align_self_bool_pair){edge_end, value.self_end.safe};
    case GRID_ALIGNMENT_LEFT:
    case GRID_ALIGNMENT_RIGHT: {
        // CSS Box Alignment 3 §5.2: `left` / `right` align along the container's inline axis
        // (matching Chrome 156: on `vertical-lr`/`vertical-rl`, `justify-self: left|right`
        // align to the physical low/high edge of the vertical inline axis; on the block axis
        // they fall back to `start`).
        bool is_left = value.kind == GRID_ALIGNMENT_LEFT;
        bool safe = is_left ? value.left.safe : value.right.safe;
        enum style_align_self align = STYLE_ALIGN_SELF_START;
        if (axis == 0) {
            bool want_low = is_left;
            bool start_is_low = !parent_rev;
            align = want_low == start_is_low ? STYLE_ALIGN_SELF_START : STYLE_ALIGN_SELF_END;
        }
        return (struct style_align_self_bool_pair){align, safe};
    }
    }
    UNREACHABLE("grid alignment");
}

// style.rs:76-86
enum content_align content_align_from_style_justify_content(enum style_justify_content v) {
    switch (v) {
    case STYLE_JUSTIFY_CONTENT_NORMAL:
    case STYLE_JUSTIFY_CONTENT_STRETCH:
        return CONTENT_ALIGN_STRETCH;
    case STYLE_JUSTIFY_CONTENT_START:
    case STYLE_JUSTIFY_CONTENT_FLEX_START:
        return CONTENT_ALIGN_START;
    case STYLE_JUSTIFY_CONTENT_END:
    case STYLE_JUSTIFY_CONTENT_FLEX_END:
        return CONTENT_ALIGN_END;
    case STYLE_JUSTIFY_CONTENT_CENTER:
        return CONTENT_ALIGN_CENTER;
    case STYLE_JUSTIFY_CONTENT_SPACE_BETWEEN:
        return CONTENT_ALIGN_BETWEEN;
    case STYLE_JUSTIFY_CONTENT_SPACE_AROUND:
        return CONTENT_ALIGN_AROUND;
    case STYLE_JUSTIFY_CONTENT_SPACE_EVENLY:
        return CONTENT_ALIGN_EVENLY;
    }
    UNREACHABLE("justify content");
}

// style.rs:90-100
enum content_align content_align_from_style_align_content(enum style_align_content v) {
    switch (v) {
    case STYLE_ALIGN_CONTENT_NORMAL:
    case STYLE_ALIGN_CONTENT_STRETCH:
        return CONTENT_ALIGN_STRETCH;
    case STYLE_ALIGN_CONTENT_START:
    case STYLE_ALIGN_CONTENT_FLEX_START:
    case STYLE_ALIGN_CONTENT_BASELINE:
        return CONTENT_ALIGN_START;
    case STYLE_ALIGN_CONTENT_END:
    case STYLE_ALIGN_CONTENT_FLEX_END:
    case STYLE_ALIGN_CONTENT_LAST_BASELINE:
        return CONTENT_ALIGN_END;
    case STYLE_ALIGN_CONTENT_CENTER:
        return CONTENT_ALIGN_CENTER;
    case STYLE_ALIGN_CONTENT_SPACE_BETWEEN:
        return CONTENT_ALIGN_BETWEEN;
    case STYLE_ALIGN_CONTENT_SPACE_AROUND:
        return CONTENT_ALIGN_AROUND;
    case STYLE_ALIGN_CONTENT_SPACE_EVENLY:
        return CONTENT_ALIGN_EVENLY;
    }
    UNREACHABLE("align content");
}
