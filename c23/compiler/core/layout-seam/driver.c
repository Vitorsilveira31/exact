// engine/core/src/layout_seam/driver.rs
#include "../core.h"

const int32_t OWNER_BLOCK_GROUPED_GAP = (35 * 64);
#if EXACT_LAYOUT_DIAGNOSTICS
const struct core_fault DRIVER_LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS = {
    .kind = CORE_FAULT_LAYOUT_REFUSED, .layout_refused = LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS};
#else
const struct core_fault DRIVER_LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS = {.kind = CORE_FAULT_INVALID_PLAN};
#endif

// Rust's `saturating_add` for i32.
static int32_t driver_saturating_add(int32_t a, int32_t b) {
    int32_t sum;
    if (__builtin_add_overflow(a, b, &sum))
        return b > 0 ? INT32_MAX : INT32_MIN;
    return sum;
}

// The distance a box scrolls past its port, in points; never negative.
static double driver_scroll_span(int32_t extent, int32_t port) {
    return fmax((double)extent - (double)port, 0.) / 64.;
}

// driver.rs:32-42
bool view_regions_changed(const struct view_regions *self, const struct i32_x4_x4 *old,
                          const struct i32_x4_x4 *next) {
    if (!old || !next)
        return (old != nullptr) != (next != nullptr);
    uint32_t bit = 0;
    for (size_t row = 0; row < 4; row++) {
        for (size_t column = 0; column < 4; column++, bit++) {
            if ((self->edges & (1u << bit)) && old->at[row].at[column] != next->at[row].at[column])
                return true;
        }
    }
    return false;
}

// driver.rs:74-76
void padding_path_push(struct padding_path *self, struct i64_x2 offset, int32_t width, int32_t height,
                       struct i32_x4 edges) {
    PUSH(&self->value, (struct i64_x2_constraints_i32_x4_triple){offset, {width, height}, edges});
}

// driver.rs:78-80
bool padding_path_is_empty(const struct padding_path *self) {
    return self->value.count == 0;
}

// driver.rs:84-94
// A scroll surface consumes the outer band. A reservation below that surface still contributes to its own
// descendants.
struct i32_x4_option padding_path_observed(struct padding_path self, struct owner_block_option owner,
                                           bool consumed, struct i64_x4 arg3) {
    int64_t x = arg3.at[0], y = arg3.at[1], w = arg3.at[2], h = arg3.at[3];
    struct owner_block_i64_i64_triple_option outer = {};
    if (owner.some && !consumed)
        outer = (struct owner_block_i64_i64_triple_option){true, {owner.value, x, y}};
    struct owner_block_i64_i64_triple_option resolved = padding_path_resolve(self, outer);
    if (resolved.some) {
        struct i32_x4 band =
            owner_block_overlap(&resolved.value.first, resolved.value.second, resolved.value.third, w, h);
        return (struct i32_x4_option){true, band};
    }
    if (owner.some)
        return (struct i32_x4_option){true, {}};
    return (struct i32_x4_option){};
}

// driver.rs:98-117
// Project incoming bands into each box before adding its own reservation. The reader keeps its controller
// coordinates for geometry and native guides.
struct owner_block_i64_i64_triple_option padding_path_resolve(
    struct padding_path self, struct owner_block_i64_i64_triple_option outer) {
    struct owner_block_i64_i64_triple_option result = outer;
    EACH_BACK (reserving, self.value) {
        int64_t x = reserving->first.at[0], y = reserving->first.at[1];
        struct constraints size = reserving->second;
        struct i32_x4 band = {};
        if (result.some) {
            int64_t w = size.width, h = size.height;
            band = owner_block_overlap(&result.value.first, result.value.second - x, result.value.third - y,
                                       w, h);
        }
        for (size_t i = 0; i < 4; i++) {
            int32_t depth = driver_saturating_add(band.at[i], reserving->third.at[i]);
            band.at[i] = depth > 0 ? depth : 0;
        }
        struct owner_block local = {.size = size, .band = band, .reserved = 15};
        result = (struct owner_block_i64_i64_triple_option){true, {local, x, y}};
    }
    return result;
}

// driver.rs:121-124
struct owner_block owner_block_with_title_scroll(struct owner_block self, struct slot_id_option scroll) {
    self.title_scroll = self.first_section_top == 0 ? scroll : (struct slot_id_option){};
    return self;
}

// driver.rs:129-135
// Only the title scroller omits the ordinary grouped section gap (LLP 1263 R115).
int32_t owner_block_section_top(const struct owner_block *self, struct slot_id port, bool automatic) {
    bool title = self->title_scroll.some ? slot_id_equal(self->title_scroll.value, port) : automatic;
    if (self->first_section_top == 0 && !title)
        return OWNER_BLOCK_GROUPED_GAP;
    return self->first_section_top;
}

// driver.rs:138-140
// The same bottom band can be reserved by the safe area and the keyboard.
int32_t owner_block_reserved_depth(const struct owner_block *self, size_t edge, uint16_t ignored) {
    int32_t keyboard = self->keyboard.some ? self->keyboard.value : 0;
    return owner_block_depth(self, edge, ignored, keyboard);
}

// driver.rs:142-154
int32_t owner_block_depth(const struct owner_block *self, size_t edge, uint16_t ignored, int32_t keyboard) {
    uint16_t bits = self->reserved & (uint16_t)~ignored;
    int32_t safe = (bits & (1 << edge)) != 0 ? self->band.at[edge] : 0;
    if (edge == 2 && (bits & 16) != 0)
        return safe > keyboard ? safe : keyboard;
    return safe;
}

// driver.rs:156-161
struct i32_x4 owner_block_clearance(const struct owner_block *self) {
    // A docked keyboard can cover the remaining height of a short pane.
    int32_t height = self->size.height - owner_block_reserved_depth(self, 0, 0);
    int32_t keyboard = self->keyboard.some ? self->keyboard.value : 0;
    keyboard = keyboard < height ? keyboard : height;
    struct i32_x4 out = {};
    for (size_t i = 0; i < 4; i++)
        out.at[i] = owner_block_depth(self, i, 0, keyboard);
    return out;
}

// driver.rs:165-189
// The port reaches back through clearance paid to the controller. Padding internal to a descendant leaves
// the keyboard gap unchanged.
struct i32_x4_i32_x4_i64_i32_option_tuple owner_block_port_terms(const struct owner_block *self,
                                                                 struct i64_x4 arg1, struct i32_x4 overlap,
                                                                 uint8_t ignored, bool consumed) {
    int64_t x = arg1.at[0], y = arg1.at[1], w = arg1.at[2], h = arg1.at[3];
    for (size_t edge = 0; edge < 4; edge++) {
        if (ignored & (1 << edge))
            overlap.at[edge] = 0;
    }
    if (consumed)
        return (struct i32_x4_i32_x4_i64_i32_option_tuple){overlap, {}, INT64_MAX, {}};
    struct i64_x4 gaps = owner_block_gaps(self, x, y, w, h);
    struct i32_x4 reach = {};
    for (size_t i = 0; i < 4; i++) {
        if (!self->cover && gaps.at[i] == self->band.at[i])
            reach.at[i] = self->band.at[i];
    }
    int64_t gap = gaps.at[2] - reach.at[2];
    gap = gap > 0 ? gap : 0;
    return (struct i32_x4_i32_x4_i64_i32_option_tuple){overlap, reach, gap, self->keyboard};
}

// driver.rs:191-198
struct i64_x4 owner_block_gaps(const struct owner_block *self, int64_t x, int64_t y, int64_t width,
                               int64_t height) {
    return (struct i64_x4){
        .at = {y, (int64_t)self->size.width - x - width, (int64_t)self->size.height - y - height, x}};
}

// driver.rs:201-203
// A box reaching beyond the allocation observes at most the full band.
struct i32_x4 owner_block_overlap(const struct owner_block *self, int64_t x, int64_t y, int64_t width,
                                  int64_t height) {
    return owner_block_overlap_with(self, self->band, x, y, width, height);
}

// driver.rs:205-218
struct i32_x4 owner_block_overlap_with(const struct owner_block *self, struct i32_x4 band, int64_t x,
                                       int64_t y, int64_t width, int64_t height) {
    struct i64_x4 gaps = owner_block_gaps(self, x, y, width, height);
    for (size_t i = 0; i < 4; i++) {
        int64_t gap = gaps.at[i] > 0 ? gaps.at[i] : 0;
        int64_t depth = (int64_t)band.at[i] - gap;
        band.at[i] = (int32_t)(depth > 0 ? depth : 0);
    }
    return band;
}

// driver.rs:221-234
struct owner_block_option owner_block_from_points(float width, float height, struct f32_x4 edges,
                                                  bool cover) {
    // Require a positive content rectangle after rounding each edge to layout units.
    struct constraints_option size = constraints_from_points(width, height);
    if (!size.some)
        return (struct owner_block_option){};
    struct i32_x4_option band = env_layout_env_edges_units(edges);
    if (!band.some)
        return (struct owner_block_option){};
    if (band.value.at[0] >= size.value.height - band.value.at[2]
        || band.value.at[3] >= size.value.width - band.value.at[1])
        return (struct owner_block_option){};
    struct owner_block block = {.size = size.value, .band = band.value, .cover = cover};
    return (struct owner_block_option){true, block};
}

// driver.rs:268-277
// What the author does about the refusal.
struct slice layout_refusal_key_fix(enum layout_refusal_key self) {
    switch (self) {
    case LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT:
        return TEXT("limit the grid to 4,096 tracks per axis");
    case LAYOUT_REFUSAL_KEY_REVERSE_SCROLL:
        return TEXT("put the reversed row or column inside the scroll container");
#if EXACT_LAYOUT_DIAGNOSTICS
    case LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS:
        return TEXT("Layout did not settle. If a local inset moves the box that reads it, "
                    "use the inset as padding on a stationary parent.");
#endif
    case LAYOUT_REFUSAL_KEY_FONT_RANGE:
        return TEXT("keep each font size at or under 3,355,443 points");
    default:
        return TEXT("repair the plan or launch URL, or regenerate its evaluator links");
    }
}

// driver.rs:279-281
struct slice layout_refusal_key_key(enum layout_refusal_key self) {
    return LAYOUT_REFUSAL_KEY_KEYS.at[self].second;
}

// driver.rs:283-285
// The refusal a key names.
struct layout_refusal_key_option layout_refusal_key_named(struct slice key) {
    EACH (pair, LAYOUT_REFUSAL_KEY_KEYS) {
        if (slice_equal(pair->second, key))
            return (struct layout_refusal_key_option){true, pair->first};
    }
    return (struct layout_refusal_key_option){};
}

// driver.rs:287-304
static const struct layout_refusal_key_slice_pair LAYOUT_REFUSAL_KEY_KEYS_1[] = {
    {LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT, TEXT("layout.grid-track-limit")},
    {LAYOUT_REFUSAL_KEY_WRITING_MODE, TEXT("layout.writing-mode")},
    {LAYOUT_REFUSAL_KEY_UNLINKED_FLEX, TEXT("layout.solver.flex")},
    {LAYOUT_REFUSAL_KEY_UNLINKED_GRID, TEXT("layout.solver.grid")},
    {LAYOUT_REFUSAL_KEY_UNLINKED_INLINE, TEXT("layout.solver.inline")},
    {LAYOUT_REFUSAL_KEY_UNLINKED_COLUMNS, TEXT("layout.solver.columns")},
    {LAYOUT_REFUSAL_KEY_UNLINKED_SOLVER, TEXT("layout.solver")},
    {LAYOUT_REFUSAL_KEY_SPACE, TEXT("layout.space")},
    {LAYOUT_REFUSAL_KEY_FRAGMENTATION, TEXT("layout.fragmentation")},
    {LAYOUT_REFUSAL_KEY_LENGTH, TEXT("layout.length")},
    {LAYOUT_REFUSAL_KEY_LEAF, TEXT("layout.measured-leaf")},
    {LAYOUT_REFUSAL_KEY_NODE, TEXT("layout.node")},
    {LAYOUT_REFUSAL_KEY_FONT_RANGE, TEXT("layout.font-range")},
    {LAYOUT_REFUSAL_KEY_REVERSE_SCROLL, TEXT("layout.reverse-scroll")},
#if EXACT_LAYOUT_DIAGNOSTICS
    {LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS, TEXT("layout.unstable-insets")},
#endif
};
const struct layout_refusal_key_slice_pair_list LAYOUT_REFUSAL_KEY_KEYS = {
    (void *)LAYOUT_REFUSAL_KEY_KEYS_1, sizeof LAYOUT_REFUSAL_KEY_KEYS_1 / sizeof LAYOUT_REFUSAL_KEY_KEYS_1[0],
    0};

// driver.rs:322-345
uint8_t layout_row_edge_flags(const struct layout_row *self, const struct computed_style *style) {
    bool present = self->interior && self->interior->at[0].kind == LAYOUT_INTERIOR_SCROLL;
    uint8_t flags = (uint8_t)present << 1;
    if (self->kind == LAYOUT_KIND_SCROLL) {
        if (computed_style_horizontal_scroll(style))
            flags |= HORIZONTAL_SCROLL;
        struct value_style_value_option width =
            computed_style_extension(style, STYLE_PROP_ID_SCROLLBAR_WIDTH);
        if (width.some && width.value.kind == VALUE_STYLE_VALUE_KEYWORD)
            flags |= (uint8_t)((uint8_t)width.value.keyword << 4);
#if EXACT_HOST_APPKIT
        struct value_style_value_option value =
            computed_style_extension(style, STYLE_PROP_ID_OVERSCROLL_BEHAVIOR_Y);
        if (value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD)
            flags |= (uint8_t)((uint8_t)value.value.keyword << 2);
#endif
    }
    return flags;
}

// driver.rs:350-352
// A box without its own scroll geometry is its own port.
struct scroll_bounds_option extended_scroll(const struct extended *self) {
    if ((self->edge_flags & 2) != 0)
        return (struct scroll_bounds_option){true, self->bounds};
    return (struct scroll_bounds_option){};
}

// driver.rs:354-360
struct i32_x2 extended_field_margin_units(const struct extended *self) {
    if (EXACT_NATIVE && EXACT_ANDROID_CANVAS && !extended_scroll(self).some)
        return (struct i32_x2){.at = {self->bounds.top, self->bounds.overflow_bottom}};
    return (struct i32_x2){};
}

// driver.rs:362-364
struct f32_x2 extended_field_margins(const struct extended *self) {
    struct i32_x2 units = extended_field_margin_units(self);
    return (struct f32_x2){.at = {points(units.at[0]), points(units.at[1])}};
}

// driver.rs:366-369
struct f32_x4_option extended_content_insets(const struct extended *self) {
    struct i32_x4 edges = self->bounds.padding;
    struct i32_x4 none = {};
    if (extended_scroll(self).some || i32_x4_equal(&edges, &none))
        return (struct f32_x4_option){};
    struct f32_x4 insets = {};
    for (size_t i = 0; i < 4; i++)
        insets.at[i] = points(edges.at[i]);
    return (struct f32_x4_option){true, insets};
}

// driver.rs:371-373
uint8_t extended_overscroll_y(const struct extended *self) {
    return (self->edge_flags & OVERSCROLL_Y) >> 2;
}

// driver.rs:375-377
uint8_t extended_scrollbar_width(const struct extended *self) {
    return (self->edge_flags >> 4) & 3;
}

// driver.rs:379-381
bool extended_horizontal_scroll(const struct extended *self) {
    return (self->edge_flags & HORIZONTAL_SCROLL) != 0;
}

// driver.rs:394-400
// The main-axis offset is a magnitude, even when overflow starts before the port.
struct f64_f64_pair scroll_bounds_travel(struct scroll_bounds self) {
    return (struct f64_f64_pair){driver_scroll_span(self.overflow_width, self.width),
                                 driver_scroll_span(self.overflow_height, self.height)};
}
