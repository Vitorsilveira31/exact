// engine/core/src/layout_seam/eligibility.rs
#include "../core.h"

static_assert(sizeof(struct box_summary) <= 4);

enum : uint16_t { ELIGIBILITY_PLAIN_TEXT = 2 };
enum : uint16_t { LEAF = 8 };
enum : uint16_t { BLOCK_OFFSET = 256 };
enum : uint16_t { RELATIVE = 512 };
enum : uint16_t { AUTO_HEIGHT = 1024 };
enum : uint16_t { CONSTRAINED = 2048 };
enum : uint16_t { FILLS_VIEWPORT = 4096 };
enum : uint16_t { ZERO_MINIMA = 8192 };

// The values that the Rust code names as `V::Auto`, `V::Length(0)` and `V::Percent(10_000)`.
static const struct value_style_value AUTO_VALUE = {VALUE_STYLE_VALUE_AUTO};
static const struct value_style_value ZERO_LENGTH = {VALUE_STYLE_VALUE_LENGTH, .length = 0};
static const struct value_style_value FULL_PERCENT = {VALUE_STYLE_VALUE_PERCENT, .percent = 10000};

// The names of the bindings already seen with a computed flag, and that flag.
MAP(eligibility_seen, struct slice, bool, slice_order);

static bool eligibility_box_style_fills_viewport(const struct eligibility_box_style *self);
static struct positioned_gap_option eligibility_viewport_containing_block(
    struct box_summary_list boxes, size_t node, struct size_option (*parent)(void *context, size_t),
    void *context);
static bool eligibility_grid_track_limit(size_t children, struct size_x2 tracks, size_t minor);

static uint16_t flag_if(uint16_t flag, bool on) {
    return on ? flag : 0;
}

// Whether each of the `count` values equals `want`.
static bool all_values(const struct value_style_value *at, size_t count, struct value_style_value want) {
    for (size_t i = 0; i < count; i++)
        if (!value_style_value_equal(at[i], want))
            return false;
    return true;
}

// The values a zero minimum may take: `auto` and a zero length.
static bool auto_or_zero(struct value_style_value v) {
    return value_style_value_equal(v, AUTO_VALUE) || value_style_value_equal(v, ZERO_LENGTH);
}

// eligibility.rs:38-133
struct eligibility_box_style eligibility_box_style_inspect(struct box_kind kind, bool direct_child,
                                                           struct binding_use_list bindings,
                                                           void (*gap)(void *context, struct slice),
                                                           void *context) {
    struct eligibility_box_style result = eligibility_box_style_default();
    // A Head carries metadata, not boxes: nothing is laid out or painted under it.
    result.leaf = kind.text || kind.image || kind.metadata;
    result.text = kind.text;
    result.plain_text = kind.text && !kind.field;
    struct style_rule initial = style_rule_initial_content_box();
    if (initial.operand.kind == STYLE_OPERAND_IMPLIED)
        eligibility_box_style_apply(&result, initial.property, initial.operand.implied);
    struct eligibility_seen seen = {};
    EACH (b, bindings) {
        result.computed_block_offset |= b->computed_block_offset;
        if (b->computed.some) {
            bool fresh = false;
            bool *stored = eligibility_seen_entry(&seen, b->name, &fresh);
            bool duplicate = !fresh && (*stored || b->computed.value);
            *stored = b->computed.value;
            if (duplicate)
                gap(context, TEXT("style-binding.duplicate-computed"));
        }
        if (b->style.some) {
            struct style_prop_id p = b->style.value.first;
            struct value_style_value_option v = b->style.value.second;
            bool computed_true = b->computed.some && b->computed.value;
            result.computed_limit |= style_prop_id_limit(p).some && computed_true;
            result.computed_root_edge |= computed_true && eligibility_viewport_edge(p);
            if (v.some) {
                eligibility_box_style_apply(&result, p, v.value);
                struct slice_option key =
                    style_prop_id_admission_gap(p, v.value, kind.control && !kind.button);
                if (key.some)
                    gap(context, key.value);
            }
        }
        if (b->text && !kind.text)
            gap(context, TEXT("prop.text.non-text-node"));
        if (slice_is(b->name, "prop.imageSource")) {
            if (!kind.image)
                gap(context, TEXT("prop.imageSource.non-image-node"));
            if (!direct_child && kind.image)
                gap(context, TEXT("layout.image-paint-order"));
        }
    }
    if (kind.metadata)
        result.style.display = VALUE_DISPLAY_NONE;
    // The driver rounds each side once. Paint keeps the authored width.
    struct f32_x4 border = computed_style_painted_border(&result.style);
    bool border_grid = false;
    for (size_t i = 0; i < 4 && !border_grid; i++) {
        int32_t units = 0;
        struct core_fault fault = {};
        border_grid = !points_point_units(border.at[i], &units, &fault);
    }
    if (border_grid)
        gap(context, TEXT("layout.border-width-grid"));
    return result;
}

// eligibility.rs:135-141
void eligibility_box_style_apply(struct eligibility_box_style *self, struct style_prop_id property,
                                 struct value_style_value value) {
    property = style_prop_id_physical(property, self->style.direction);
    if (style_prop_id_offset(property))
        self->style.insets.at[(size_t)(property.value - STYLE_PROP_ID_TOP.value)] = value;
    computed_style_apply_box(&self->style, property, value);
}

// eligibility.rs:145-151
static bool eligibility_box_style_fills_viewport(const struct eligibility_box_style *self) {
    const struct computed_style *s = &self->style;
    struct f32_x4 border = computed_style_painted_border(s);
    bool zero_border = true;
    for (size_t i = 0; i < 4; i++)
        zero_border = zero_border && border.at[i] == 0.0f;
    return value_style_value_equal(s->width, FULL_PERCENT) && value_style_value_equal(s->height, FULL_PERCENT)
           && all_values(s->margin.at, 4, ZERO_LENGTH) && all_values(s->padding.at, 4, ZERO_LENGTH)
           && zero_border;
}

// eligibility.rs:154-162
// A zero minimum cannot enlarge a block that already fills the viewport.
bool eligibility_box_style_viewport_with_zero_minima(const struct eligibility_box_style *self) {
    const struct value_style_value *min = self->style.limits.at[0].at;
    const struct value_style_value *max = self->style.limits.at[1].at;
    return !self->computed_limit && !self->computed_root_edge && self->style.display == VALUE_DISPLAY_BLOCK
           && all_values(max, 2, AUTO_VALUE) && auto_or_zero(min[0]) && auto_or_zero(min[1])
           && eligibility_box_style_fills_viewport(self);
}

// eligibility.rs:188-213
struct box_summary eligibility_box_style_summary(const struct eligibility_box_style *self, bool zero_minima) {
    const struct computed_style *s = &self->style;
    bool constrained =
        self->computed_limit || self->computed_root_edge
        || !(all_values(s->limits.at[0].at, 2, AUTO_VALUE) && all_values(s->limits.at[1].at, 2, AUTO_VALUE));
    uint16_t flags =
        flag_if(ELIGIBILITY_TEXT, self->text) | flag_if(ELIGIBILITY_PLAIN_TEXT, self->plain_text)
        | flag_if(LEAF, self->leaf) | flag_if(BLOCK_OFFSET, self->computed_block_offset)
        | flag_if(RELATIVE, s->relative)
        | flag_if(AUTO_HEIGHT, value_style_value_equal(s->height, AUTO_VALUE))
        | flag_if(CONSTRAINED, constrained)
        | flag_if(FILLS_VIEWPORT, eligibility_box_style_fills_viewport(self))
        | flag_if(ZERO_MINIMA, zero_minima && eligibility_box_style_viewport_with_zero_minima(self));
    return (struct box_summary){s->display, s->position, flags};
}

// eligibility.rs:217-220
void box_summary_set_position(struct box_summary *self, uint8_t keyword) {
    self->position = keyword;
    self->flags = (uint16_t)((self->flags & ~RELATIVE) | flag_if(RELATIVE, keyword != 0));
}

// eligibility.rs:221-223
bool box_summary_has(struct box_summary self, uint16_t flag) {
    return (self.flags & flag) != 0;
}

// eligibility.rs:224-226
bool box_summary_is_leaf(struct box_summary self) {
    return box_summary_has(self, LEAF);
}

// eligibility.rs:227-229
bool box_summary_viewport_with_zero_minima(struct box_summary self) {
    return box_summary_has(self, ZERO_MINIMA);
}

// eligibility.rs:241-261
void eligibility_paint_gaps(struct size_box_summary_pair_list nodes, struct box_summary_list boxes,
                            struct size_option (*layout_parent)(void *context, size_t),
                            void *layout_parent_context,
                            void (*gap)(void *context, size_t, struct positioned_gap), void *gap_context) {
    EACH (pair, nodes) {
        if (!box_summary_has(pair->second, RELATIVE))
            continue;
        struct positioned_gap_option geometry =
            eligibility_viewport_containing_block(boxes, pair->first, layout_parent, layout_parent_context);
        bool gap_here = geometry.some && geometry.value.kind == POSITIONED_GAP_VIEWPORT_GEOMETRY
                        && geometry.value.viewport_geometry.constrained;
        if (!gap_here) {
            struct size_option parent = layout_parent(layout_parent_context, pair->first);
            gap_here = parent.some && layout_parent(layout_parent_context, parent.value).some
                       && !box_summary_has(boxes.at[parent.value], RELATIVE);
        }
        if (gap_here)
            gap(gap_context, pair->first,
                geometry.some ? geometry.value : (struct positioned_gap){.kind = POSITIONED_GAP_PAINT_ORDER});
    }
}

// eligibility.rs:264-270
bool eligibility_viewport_edge(struct style_prop_id p) {
    return p.value == STYLE_PROP_ID_WIDTH.value || p.value == STYLE_PROP_ID_HEIGHT.value
           || p.value == STYLE_PROP_ID_PADDING.value || p.value == STYLE_PROP_ID_BORDER.value
           || style_prop_id_margin_side(p).some || style_prop_id_padding_side(p).some
           || style_prop_id_border_width_side(p).some || style_prop_id_border_style_side(p).some;
}

// eligibility.rs:275-300
// The solvers use the viewport for an absolute box with no positioned ancestor. The current
// engine uses the document root. This gap is geometry, independent of the ranks the scene can
// express for either layout.
static struct positioned_gap_option eligibility_viewport_containing_block(
    struct box_summary_list boxes, size_t node, struct size_option (*parent)(void *context, size_t),
    void *context) {
    if (boxes.at[node].position != 2)
        return (struct positioned_gap_option){};
    struct size_option at = parent(context, node);
    for (size_t step = 0; step < boxes.count; step++) {
        if (!at.some)
            return (struct positioned_gap_option){};
        struct box_summary root = boxes.at[at.value];
        if (box_summary_has(root, RELATIVE))
            return (struct positioned_gap_option){};
        at = parent(context, at.value);
        if (!at.some) {
            // An edge or limit that can change after mount cannot be proven to keep the viewport's geometry,
            // even along a chain of only children.
            bool constrained = box_summary_has(root, CONSTRAINED);
            bool viewport = !constrained && box_summary_has(root, FILLS_VIEWPORT);
            if (viewport)
                return (struct positioned_gap_option){};
            return (struct positioned_gap_option){
                true, {.kind = POSITIONED_GAP_VIEWPORT_GEOMETRY, .viewport_geometry = {constrained}}};
        }
    }
    return (struct positioned_gap_option){};
}

// eligibility.rs:306-348
void eligibility_solver_gaps(struct box_summary_list boxes,
                             struct size_option (*layout_parent)(void *context, size_t),
                             void *layout_parent_context,
                             struct size_option (*grid_columns)(void *context, size_t),
                             void *grid_columns_context, struct u8_option (*positions)(void *context, size_t),
                             void *positions_context, void (*gap)(void *context, struct slice),
                             void *gap_context) {
    bool has_grid = false;
    for (size_t node = 0; node < boxes.count && !has_grid; node++)
        has_grid = boxes.at[node].display == VALUE_DISPLAY_GRID;
    uint32_t *in_flow = allocate(has_grid ? sizeof(uint32_t) * boxes.count : 0);
    for (size_t node = 0; node < boxes.count; node++) {
        struct box_summary b = boxes.at[node];
        struct size_option parent = layout_parent(layout_parent_context, node);
        struct u8_option choices = positions(positions_context, node);
        bool position_gap = choices.some ? (choices.value & 2) != 0 : b.position == 1;
        if (position_gap && box_summary_has(b, BLOCK_OFFSET) && parent.some
            && box_summary_has(boxes.at[parent.value], AUTO_HEIGHT))
            gap(gap_context, TEXT("layout.positioned-percent-block-offset"));
        if (has_grid) {
            // Absolute and fixed boxes take no grid track.
            uint8_t mask = choices.some ? choices.value : (uint8_t)(1u << b.position);
            bool may_flow = (mask & (uint8_t)~(4 | 16)) != 0;
            if (parent.some && may_flow && b.display != VALUE_DISPLAY_NONE)
                in_flow[parent.value]++;
        }
    }
    if (has_grid) {
        for (size_t node = 0; node < boxes.count; node++) {
            if (boxes.at[node].display != VALUE_DISPLAY_GRID)
                continue;
            // Each explicit template already fits the limit. Only columns determine
            // when row auto-placement wraps and needs another implicit row.
            struct size_option columns = grid_columns(grid_columns_context, node);
            struct size_x2 tracks = {{columns.some ? columns.value : 0, 0}};
            if (eligibility_grid_track_limit(in_flow[node], tracks, 0))
                gap(gap_context, layout_refusal_key_key(LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT));
        }
    }
}

// eligibility.rs:350-358
static bool eligibility_grid_track_limit(size_t children, struct size_x2 tracks, size_t minor) {
    if (children != 0) {
        tracks.at[minor] = tracks.at[minor] > 1 ? tracks.at[minor] : 1;
        size_t lines = children / tracks.at[minor] + (children % tracks.at[minor] != 0);
        if (lines > tracks.at[1 - minor])
            tracks.at[1 - minor] = lines;
    }
    return tracks.at[0] > GRID_TRACK_LIMIT || tracks.at[1] > GRID_TRACK_LIMIT;
}

// eligibility.rs:361-373
// Check the direct children of a validated acyclic tree.
void eligibility_tree_gaps(struct box_summary_list boxes, struct size_option (*parent)(void *context, size_t),
                           void *parent_context, void (*gap)(void *context, struct slice),
                           void *gap_context) {
    for (size_t node = 0; node < boxes.count; node++) {
        struct size_option i = parent(parent_context, node);
        if (!i.some)
            continue;
        struct box_summary b = boxes.at[node];
        if (box_summary_is_leaf(boxes.at[i.value])
            && !(box_summary_has(boxes.at[i.value], ELIGIBILITY_PLAIN_TEXT)
                 && box_summary_has(b, ELIGIBILITY_PLAIN_TEXT)))
            gap(gap_context, TEXT("nodes.parent.non-container"));
    }
}
