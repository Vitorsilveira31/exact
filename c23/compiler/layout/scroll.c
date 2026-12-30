// layout/api/src/scroll.rs
#include "layout.h"

static struct layout_rect scroll_border_union(struct i64_x4 arg0, struct layout_size size);
static void scroll_content_include_visual(struct scroll_content *self, struct layout_rect r,
                                          struct layout_point p);

const struct layout_unit SCROLL_Z = {.value = 0};

static int64_t scroll_i64_min(int64_t a, int64_t b) {
    return b < a ? b : a;
}

static int64_t scroll_i64_max(int64_t a, int64_t b) {
    return b < a ? a : b;
}

// `a.saturating_add(b)` for `i64`.
static int64_t scroll_add_saturating(int64_t a, int64_t b) {
    if (b > 0 && a > INT64_MAX - b)
        return INT64_MAX;
    if (b < 0 && a < INT64_MIN - b)
        return INT64_MIN;
    return a + b;
}

// `a.saturating_sub(b)` for `i64`.
static int64_t scroll_sub_saturating(int64_t a, int64_t b) {
    if (b < 0 && a > INT64_MAX + b)
        return INT64_MAX;
    if (b > 0 && a < INT64_MIN + b)
        return INT64_MIN;
    return a - b;
}

// `a - b` for `i64`, wrapping as the release build of the Rust does.
static int64_t scroll_sub_wrapping(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a - (uint64_t)b);
}

// scroll.rs:13-19
struct overflow_x2 overflow_computed_pair(struct overflow_x2 arg0) {
    enum overflow inline_axis = arg0.at[0], block_axis = arg0.at[1];
    return (struct overflow_x2){{
        inline_axis == OVERFLOW_VISIBLE && overflow_is_scrollable(block_axis) ? OVERFLOW_AUTO : inline_axis,
        block_axis == OVERFLOW_VISIBLE && overflow_is_scrollable(inline_axis) ? OVERFLOW_AUTO : block_axis,
    }};
}

// scroll.rs:21-23
bool overflow_is_scrollable(enum overflow self) {
    return self == OVERFLOW_AUTO || self == OVERFLOW_SCROLL || self == OVERFLOW_HIDDEN;
}

// scroll.rs:28-34
struct layout_unit style_box_sizing_border_size(enum style_box_sizing self, struct layout_unit length,
                                                struct layout_unit padding_and_border) {
    struct layout_unit outer = length;
    if (self == STYLE_BOX_SIZING_CONTENT_BOX)
        outer = layout_unit_add_add(MAX_OF(layout_unit_compare, length, SCROLL_Z), padding_and_border);
    return MAX_OF(layout_unit_compare, outer, padding_and_border);
}

// scroll.rs:38-40
bool style_box_style_is_scroll_container(const struct style_box_style *self) {
    return overflow_is_scrollable(self->overflow.at[0]) || overflow_is_scrollable(self->overflow.at[1]);
}

// scroll.rs:44-58
// Whether a scroll container's content is scrolled to past its left and past its top
// edge, instead of its right and bottom ones. `None` if the box does not scroll.
struct bool_x2_option style_box_style_scrolls_to_low_edge(const struct style_box_style *self) {
    if (!style_box_style_is_scroll_container(self))
        return (struct bool_x2_option){};
    struct bool_x2 low = writing_reversed_physical_axes(self->writing);
    if (self->display == STYLE_DISPLAY_FLEX || self->display == STYLE_DISPLAY_INLINE_FLEX) {
        bool vertical = types_writing_mode_is_vertical(self->writing.mode);
        bool column = self->flex_direction == STYLE_FLEX_DIRECTION_COLUMN
                      || self->flex_direction == STYLE_FLEX_DIRECTION_COLUMN_REVERSE;
        bool flip_main = self->flex_direction == STYLE_FLEX_DIRECTION_ROW_REVERSE
                         || self->flex_direction == STYLE_FLEX_DIRECTION_COLUMN_REVERSE;
        size_t main = column != vertical;
        low.at[main] = low.at[main] != flip_main;
        low.at[1 - main] = low.at[1 - main] != style_flex_wrap_is_reverse(self->flex_wrap);
    }
    return (struct bool_x2_option){true, low};
}

// scroll.rs:61-73
// The physical inset to the padding edge. A gutter belongs outside padding.
struct layout_sides style_box_style_padding_edge_inset(const struct style_box_style *self) {
    struct layout_sides b = self->border;
    if (!style_box_style_is_scroll_container(self))
        return b;
    struct layout_sides g = self->scrollbar_gutter;
    return (struct layout_sides){
        .top = layout_unit_add_add(b.top, MAX_OF(layout_unit_compare, g.top, SCROLL_Z)),
        .right = layout_unit_add_add(b.right, MAX_OF(layout_unit_compare, g.right, SCROLL_Z)),
        .bottom = layout_unit_add_add(b.bottom, MAX_OF(layout_unit_compare, g.bottom, SCROLL_Z)),
        .left = layout_unit_add_add(b.left, MAX_OF(layout_unit_compare, g.left, SCROLL_Z)),
    };
}

// scroll.rs:77-80
bool style_box_style_has_gutter(const struct style_box_style *self) {
    struct layout_sides g = self->scrollbar_gutter;
    return style_box_style_is_scroll_container(self)
           && (layout_unit_compare(g.top, SCROLL_Z) > 0 || layout_unit_compare(g.right, SCROLL_Z) > 0
               || layout_unit_compare(g.bottom, SCROLL_Z) > 0 || layout_unit_compare(g.left, SCROLL_Z) > 0);
}

// scroll.rs:82-93
struct layout_unit style_box_style_gutter_extent(const struct style_box_style *self, size_t axis) {
    if (!style_box_style_is_scroll_container(self))
        return SCROLL_Z;
    size_t physical = axis ^ (size_t)(self->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB);
    struct layout_sides g = self->scrollbar_gutter;
    if (physical == 0)
        return layout_unit_add_add(MAX_OF(layout_unit_compare, g.left, SCROLL_Z),
                                   MAX_OF(layout_unit_compare, g.right, SCROLL_Z));
    return layout_unit_add_add(MAX_OF(layout_unit_compare, g.top, SCROLL_Z),
                               MAX_OF(layout_unit_compare, g.bottom, SCROLL_Z));
}

// scroll.rs:96-100
struct layout_unit style_box_style_specified_border_size(const struct style_box_style *self,
                                                         struct layout_unit length, size_t axis,
                                                         struct layout_unit edges) {
    // A reserved gutter consumes space inside an explicitly sized box.
    struct layout_unit inner = layout_unit_sub_sub(edges, style_box_style_gutter_extent(self, axis));
    struct layout_unit border = style_box_sizing_border_size(self->box_sizing, length, inner);
    return MAX_OF(layout_unit_compare, border, edges);
}

// scroll.rs:102-114
struct layout_rect style_box_style_scrollport(const struct style_box_style *self, struct layout_size size) {
    struct layout_sides border = style_box_style_padding_edge_inset(self);
    return (struct layout_rect){
        .x = MIN_OF(layout_unit_compare, border.left,
                    MAX_OF(layout_unit_compare, layout_unit_sub_sub(size.width, self->border.right),
                           self->border.left)),
        .y = MIN_OF(layout_unit_compare, border.top,
                    MAX_OF(layout_unit_compare, layout_unit_sub_sub(size.height, self->border.bottom),
                           self->border.top)),
        .width =
            MAX_OF(layout_unit_compare,
                   layout_unit_sub_sub(layout_unit_sub_sub(size.width, border.left), border.right), SCROLL_Z),
        .height = MAX_OF(layout_unit_compare,
                         layout_unit_sub_sub(layout_unit_sub_sub(size.height, border.top), border.bottom),
                         SCROLL_Z),
    };
}

// scroll.rs:127-139
struct layout_rect scroll_geometry_border_overflow(struct scroll_geometry self, struct layout_size size) {
    int64_t left = scroll_raw(self.port.x) + scroll_raw(self.overflow.x);
    int64_t top = scroll_raw(self.port.y) + scroll_raw(self.overflow.y);
    return scroll_border_union((struct i64_x4){{left, top, left + scroll_raw(self.overflow.width),
                                                top + scroll_raw(self.overflow.height)}},
                               size);
}

// scroll.rs:151-158
struct scroll_content scroll_content_default(void) {
    return (struct scroll_content){.bounds = {.at = {INT64_MAX, INT64_MAX, INT64_MIN, INT64_MIN}}};
}

// scroll.rs:161-163
int64_t scroll_raw(struct layout_unit u) {
    return layout_unit_raw(u);
}

// scroll.rs:165-167
struct layout_unit scroll_unit(int64_t n) {
    return layout_sum_saturate_to_unit(layout_sum_from_raw(n));
}

// scroll.rs:169-178
static struct layout_rect scroll_border_union(struct i64_x4 arg0, struct layout_size size) {
    int64_t x = scroll_i64_min(arg0.at[0], 0);
    int64_t y = scroll_i64_min(arg0.at[1], 0);
    return (struct layout_rect){
        .x = scroll_unit(x),
        .y = scroll_unit(y),
        .width = scroll_unit(scroll_sub_wrapping(scroll_i64_max(arg0.at[2], scroll_raw(size.width)), x)),
        .height = scroll_unit(scroll_sub_wrapping(scroll_i64_max(arg0.at[3], scroll_raw(size.height)), y)),
    };
}

// scroll.rs:181-183
// Zero-area border boxes contribute only their visible descendant overflow.
bool scroll_has_scrollable_area(struct layout_rect rect) {
    return layout_unit_compare(rect.width, SCROLL_Z) > 0 && layout_unit_compare(rect.height, SCROLL_Z) > 0;
}

// scroll.rs:191-193
struct layout_rect scroll_content_border_overflow(struct scroll_content self, struct layout_size size) {
    return scroll_border_union(self.bounds, size);
}

// scroll.rs:195-201
void scroll_content_include(struct scroll_content *self, struct layout_rect r, struct layout_point p) {
    scroll_content_include_visual(self, r, p);
}

// scroll.rs:203-213
static void scroll_content_include_visual(struct scroll_content *self, struct layout_rect r,
                                          struct layout_point p) {
    if (!scroll_has_scrollable_area(r))
        return;
    int64_t x = scroll_raw(r.x) + scroll_raw(p.x);
    int64_t y = scroll_raw(r.y) + scroll_raw(p.y);
    scroll_include(&self->bounds, (struct i64_x4){{x, y, x + scroll_raw(r.width), y + scroll_raw(r.height)}});
}

// scroll.rs:221-252
// A visual contribution wholly in the unreachable region of either axis extends neither. The
// region lies before the scrollport's start edge, or past the end edge of a reversed axis.
void scroll_content_include_reachable(struct scroll_content *self, struct layout_rect overflow,
                                      struct layout_point offset, struct layout_rect port,
                                      struct bool_x2 reverse) {
    if (!scroll_has_scrollable_area(overflow))
        return;
    // What counts is where the overflow lies, not the box: Chromium scrolls to the
    // content of a box that is itself out of reach.
    struct layout_unit start[2] = {layout_unit_add_add(offset.x, overflow.x),
                                   layout_unit_add_add(offset.y, overflow.y)};
    struct layout_unit origin[2] = {port.x, port.y};
    struct layout_unit extent[2] = {port.width, port.height};
    struct layout_unit length[2] = {overflow.width, overflow.height};
    for (size_t axis = 0; axis < 2; axis++) {
        int64_t low = scroll_raw(origin[axis]);
        int64_t high = low + scroll_raw(extent[axis]);
        if ((reverse.at[axis] && scroll_raw(start[axis]) >= high)
            || (!reverse.at[axis] && scroll_raw(start[axis]) + scroll_raw(length[axis]) <= low))
            return;
    }
    scroll_content_include_visual(self, overflow, offset);
}

// The extent of one side of a flow box: an end side takes a negative margin down to the
// box's own size, and both kinds of side count the padding at the end.
static int64_t scroll_flow_side(struct layout_unit margin, struct layout_unit padding,
                                struct layout_unit size, bool end) {
    if (!end)
        return scroll_raw(margin);
    return scroll_i64_max(scroll_raw(margin), -scroll_raw(size)) + scroll_raw(padding);
}

// scroll.rs:254-287
void scroll_content_include_flow(struct scroll_content *self, struct layout_point offset,
                                 struct layout_size size, struct layout_sides margin,
                                 struct layout_sides padding, struct bool_x2 reverse) {
    // The pinned browser stops a negative margin at an end side at the box's start edge.
    // Padding counts at the end sides too.
    int64_t x = scroll_raw(offset.x);
    int64_t y = scroll_raw(offset.y);
    int64_t left = scroll_flow_side(margin.left, padding.left, size.width, reverse.at[0]);
    int64_t top = scroll_flow_side(margin.top, padding.top, size.height, reverse.at[1]);
    int64_t right = scroll_flow_side(margin.right, padding.right, size.width, !reverse.at[0]);
    int64_t bottom = scroll_flow_side(margin.bottom, padding.bottom, size.height, !reverse.at[1]);
    scroll_include(&self->bounds, (struct i64_x4){{
                                      x - left,
                                      y - top,
                                      x + scroll_raw(size.width) + right,
                                      y + scroll_raw(size.height) + bottom,
                                  }});
}

// scroll.rs:289-295
void scroll_content_include_block_flow_end(struct scroll_content *self, struct layout_sum bottom) {
    self->bounds.at[3] = scroll_i64_max(self->bounds.at[3], layout_sum_raw(bottom));
}

// scroll.rs:300-308
bool scroll_content_adjust_vertical_padding(struct scroll_content *self, struct layout_unit top,
                                            struct layout_unit bottom) {
    // Independent rows keep their overflow inside their margin boxes.
    // Each bottom edge includes both paddings. A saturated coordinate
    // cannot tell us where the row would land after a shift.
    int64_t end = self->bounds.at[3];
    // Wrapping addition, as the release build of the Rust does.
    int64_t next = (int64_t)((uint64_t)end + (uint64_t)scroll_raw(top) + (uint64_t)scroll_raw(bottom));
    int64_t limit = scroll_raw(LAYOUT_UNIT_MAX);
    if (end < 0 || end >= limit || next < 0 || next >= limit)
        return false;
    self->bounds.at[3] = next;
    return true;
}

// scroll.rs:310-314
void scroll_content_shift_block(struct scroll_content *self, struct layout_unit shift) {
    self->bounds.at[1] = scroll_add_saturating(self->bounds.at[1], scroll_raw(shift));
    self->bounds.at[3] = scroll_add_saturating(self->bounds.at[3], scroll_raw(shift));
}

// scroll.rs:319-328
struct scroll_content scroll_content_vertical_to_physical(struct scroll_content self,
                                                          struct layout_unit width, bool from_right) {
    int64_t top = self.bounds.at[0];
    int64_t start = self.bounds.at[1];
    int64_t bottom = self.bounds.at[2];
    int64_t end = self.bounds.at[3];
    int64_t left = start;
    int64_t right = end;
    if (from_right) {
        left = scroll_sub_saturating(scroll_raw(width), end);
        right = scroll_sub_saturating(scroll_raw(width), start);
    }
    self.bounds = (struct i64_x4){{left, top, right, bottom}};
    return self;
}

// scroll.rs:331-341
// `scroll_content_finish`, and what a box of `size` shows outside itself.
struct scroll_geometry_shared_layout_rect_pair scroll_content_finish_box(struct scroll_content self,
                                                                         const struct style_box_style *style,
                                                                         struct layout_size size,
                                                                         struct bool_x2 reverse) {
    struct scroll_geometry *scroll = scroll_content_finish(self, style, size, reverse);
    struct layout_rect overflow =
        scroll ? scroll_geometry_border_overflow(*scroll, size) : scroll_content_border_overflow(self, size);
    return (struct scroll_geometry_shared_layout_rect_pair){scroll, overflow};
}

// scroll.rs:343-384
struct scroll_geometry *scroll_content_finish(struct scroll_content self, const struct style_box_style *style,
                                              struct layout_size size, struct bool_x2 reverse) {
    if (!style_box_style_is_scroll_container(style))
        return nullptr;
    struct layout_rect port = style_box_style_scrollport(style, size);
    struct layout_unit origin[2] = {port.x, port.y};
    struct layout_unit span[2] = {port.width, port.height};
    struct layout_unit starts[2];
    struct layout_unit lengths[2];
    for (size_t axis = 0; axis < 2; axis++) {
        int64_t low = scroll_raw(origin[axis]);
        int64_t high = low + scroll_raw(span[axis]);
        if (reverse.at[axis])
            low = scroll_i64_min(low, self.bounds.at[axis]);
        else
            high = scroll_i64_max(high, self.bounds.at[axis + 2]);
        starts[axis] = scroll_unit(scroll_sub_wrapping(low, scroll_raw(origin[axis])));
        lengths[axis] = scroll_unit(scroll_sub_wrapping(high, low));
    }
    struct layout_rect overflow = {starts[0], starts[1], lengths[0], lengths[1]};
    // The scrollport united with every contribution is discarded when it
    // has no area: the scrollable area is then the scrollport alone (the
    // pinned browser's zero-area controls, both axes).
    if (!scroll_has_scrollable_area(overflow))
        overflow =
            (struct layout_rect){.x = SCROLL_Z, .y = SCROLL_Z, .width = port.width, .height = port.height};
    return BOX((struct scroll_geometry){port, overflow});
}

// scroll.rs:387-390
void scroll_include(struct i64_x4 *bounds, struct i64_x4 arg1) {
    bounds->at[0] = scroll_i64_min(bounds->at[0], arg1.at[0]);
    bounds->at[1] = scroll_i64_min(bounds->at[1], arg1.at[1]);
    bounds->at[2] = scroll_i64_max(bounds->at[2], arg1.at[2]);
    bounds->at[3] = scroll_i64_max(bounds->at[3], arg1.at[3]);
}
