// route/src/project.rs
#include "route.h"

enum : uint32_t { VIEWPORT_GEOMETRY_COMPACT_MAX_PX = 600 };

static uint32_t sat_add(uint32_t a, uint32_t b) {
    return a > UINT32_MAX - b ? UINT32_MAX : a + b;
}

static uint32_t sat_sub(uint32_t a, uint32_t b) {
    return a > b ? a - b : 0;
}

// project.rs:93-102
struct viewport_geometry viewport_geometry_new(uint32_t width_px, bool dual_screen) {
    return (struct viewport_geometry){.width_px = width_px, .dual_screen = dual_screen};
}

// project.rs:105-112
// Hide the pane of each split row that has its bit here.
void viewport_geometry_hide_panes(struct viewport_geometry *self, uint32_t rows) {
#if EXACT_PANE_CHOICE || !EXACT_CORE_PRODUCT
    self->hidden_panes = rows;
#else
    (void)self;
    (void)rows;
#endif
}

// project.rs:115-120
// One bit for each split row whose pane the person has hidden.
uint32_t viewport_geometry_hidden_panes(struct viewport_geometry self) {
#if EXACT_PANE_CHOICE || !EXACT_CORE_PRODUCT
    return self.hidden_panes;
#else
    (void)self;
    return 0;
#endif
}

// project.rs:123-128
bool viewport_geometry_hides(struct viewport_geometry self, struct split_spec_list splits, size_t route) {
    if (!PANES)
        return false;
    for (uint32_t row = 0; row < splits.count && row < 32; row++) {
        const struct split_spec *split = &splits.at[row];
        if (((viewport_geometry_hidden_panes(self) >> row) & 1) != 0 && split->route == route
            && split_spec_is_open(*split, self))
            return true;
    }
    return false;
}

// project.rs:131-136
// The window traits that decide whether a split opens, before positioning columns.
struct viewport_geometry viewport_geometry_for_split(uint32_t width_px, uint8_t columns,
                                                     uint32_t preferences) {
    struct viewport_geometry geom = viewport_geometry_new(width_px, columns >= 2);
    geom.compact_split = columns < 2 && (preferences & (1u << 30)) != 0;
    return geom;
}

// project.rs:189-195
enum width_class viewport_geometry_width_class(struct viewport_geometry self) {
    if (self.width_px < VIEWPORT_GEOMETRY_COMPACT_MAX_PX)
        return WIDTH_CLASS_COMPACT;
    return WIDTH_CLASS_REGULAR;
}

// project.rs:219-329
struct column_rect_list project_compute_column_rects(uint32_t outlet_x, uint32_t outlet_width,
                                                     struct u32_option_list col_specs,
                                                     struct viewport_geometry geom, bool rtl) {
    uint32_t n = col_specs.count < 3 ? col_specs.count : 3;
    struct column_rect_list out = {};
    if (n == 0)
        return out;
    if (n == 1) {
        PUSH(&out, {.column = 0, .x_px = 0, .width_px = outlet_width, .visible = true});
        return out;
    }
    // Intersect physical hinge (or zero-width separating crease) into outlet-local coordinates.
    bool local_hinge = false;
    uint32_t left_w = 0, right_x = 0, right_w = 0;
    if (geom.hinge.some) {
        struct hinge_rect hinge = geom.hinge.value;
        uint32_t outlet_end = sat_add(outlet_x, outlet_width);
        uint32_t hinge_end = sat_add(hinge.x_px, hinge.width_px);
        if (hinge.x_px > outlet_x && hinge_end < outlet_end) {
            left_w = hinge.x_px - outlet_x;
            right_x = hinge_end - outlet_x;
            right_w = outlet_width - right_x;
            local_hinge = left_w > 0 && right_w > 0;
        }
    }
    if (local_hinge) {
        uint32_t lead_x = rtl ? right_x : 0;
        uint32_t lead_w = rtl ? right_w : left_w;
        uint32_t trail_x = rtl ? 0 : right_x;
        uint32_t trail_w = rtl ? left_w : right_w;
        if (n == 2) {
            PUSH(&out, {.column = 0, .x_px = lead_x, .width_px = lead_w, .visible = true});
            PUSH(&out, {.column = 1, .x_px = trail_x, .width_px = trail_w, .visible = true});
            return out;
        }
        PUSH(&out, {.column = 0, .x_px = 0, .width_px = 0, .visible = false});
        PUSH(&out, {.column = 1, .x_px = lead_x, .width_px = lead_w, .visible = true});
        PUSH(&out, {.column = 2, .x_px = trail_x, .width_px = trail_w, .visible = true});
        return out;
    }
    // Non-foldable multi-column allocation.
    uint32_t widths[3] = {};
    uint32_t used = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (i + 1 == n) {
            widths[i] = sat_sub(outlet_width, used);
        } else {
            uint32_t remaining_after = n - 1 - i;
            uint32_t max_for_col = sat_sub(sat_sub(outlet_width, used), remaining_after);
            uint32_t preferred = col_specs.at[i].some ? col_specs.at[i].value : 320;
            uint32_t w = preferred < max_for_col ? preferred : max_for_col;
            widths[i] = w;
            used = sat_add(used, w);
        }
    }
    uint32_t cursor = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t w = widths[i];
        uint32_t x = rtl ? sat_sub(outlet_width, sat_add(cursor, w)) : cursor;
        PUSH(&out, {.column = (uint8_t)i, .x_px = x, .width_px = w, .visible = true});
        cursor = sat_add(cursor, w);
    }
    return out;
}
