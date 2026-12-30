// layout/api/src/types.rs
#include "layout.h"

const uint32_t NODE_KEY_ANONYMOUS_TEXT = (1u << 31);
const struct break_rules BREAK_RULES_COLUMN = {.value = 0};
const struct break_rules BREAK_RULES_COLUMN_CONTENT = {.value = 1};
const uint8_t SUBTREE_HINTS_NODE_NO_OWN_INLINE_BASIS = (1 << 0);
const uint8_t SUBTREE_HINTS_NODE_FIXED_PX_INLINE = (1 << 1);
const uint8_t SUBTREE_HINTS_NODE_NO_OWN_BLOCK_BASIS = (1 << 2);
const uint8_t SUBTREE_HINTS_NODE_ONLY_WIDTH_READS_BASIS = (1 << 3);
const uint8_t SUBTREE_HINTS_NODE_SIMPLE_FLEX = (1 << 4);
const uint8_t SUBTREE_HINTS_NODE_PLAIN_ITEM = (1 << 5);
const uint8_t SUBTREE_HINTS_NODE_NO_OWN_BLOCK_OFFER = (1 << 6);
const struct subtree_hints SUBTREE_HINTS_UNPROVEN = {
    .unproven_natural_height = 1, .intrinsic_depends_on_block = 1, .node_flags = 0};

static struct layout_unit_layout_unit_pair out_of_flow_static_space(struct out_of_flow self, size_t axis,
                                                                    struct layout_unit origin,
                                                                    struct layout_unit bound);

// types.rs:21-26
struct node_key node_key_anonymous_text(struct node_key self) {
    return (struct node_key){self.index, self.generation | NODE_KEY_ANONYMOUS_TEXT};
}

// types.rs:27-29
bool node_key_is_anonymous_text(struct node_key self) {
    return (self.generation & NODE_KEY_ANONYMOUS_TEXT) != 0;
}

// types.rs:32-37
struct node_key node_key_owner(struct node_key self) {
    return (struct node_key){self.index, self.generation & ~NODE_KEY_ANONYMOUS_TEXT};
}

// types.rs:73-73
uint32_t break_token_id_get(struct break_token_id self) {
    return self.value - 1;
}

// types.rs:73-73
struct break_token_id break_token_id_new(uint32_t id) {
    if (id == UINT32_MAX)
        UNREACHABLE("ids exhausted");
    return (struct break_token_id){id + 1};
}

// types.rs:73-73
uint32_t exclusion_space_id_get(struct exclusion_space_id self) {
    return self.value - 1;
}

// types.rs:73-73
struct exclusion_space_id exclusion_space_id_new(uint32_t id) {
    if (id == UINT32_MAX)
        UNREACHABLE("ids exhausted");
    return (struct exclusion_space_id){id + 1};
}

// types.rs:77-79
struct estimate_revision estimate_revision_new(uint64_t serial) {
    if (serial == UINT64_MAX)
        UNREACHABLE("serials exhausted");
    return (struct estimate_revision){serial + 1};
}

// types.rs:96-98
bool types_writing_mode_is_vertical(enum types_writing_mode self) {
    return self != TYPES_WRITING_MODE_HORIZONTAL_TB;
}

// types.rs:101-103
bool types_writing_mode_is_unsupported(enum types_writing_mode self) {
    return self == TYPES_WRITING_MODE_SIDEWAYS_RL || self == TYPES_WRITING_MODE_SIDEWAYS_LR;
}

// types.rs:119-121
bool text_orientation_uses_central_baseline(enum text_orientation self, enum types_writing_mode mode) {
    return types_writing_mode_is_vertical(mode) && self == TEXT_ORIENTATION_MIXED;
}

// types.rs:161
static struct layout_unit_option baseline_clamped(struct layout_unit_option baseline,
                                                  struct layout_unit block) {
    if (baseline.some)
        baseline.value = CLAMP_OF(layout_unit_compare, baseline.value, LAYOUT_UNIT_ZERO, block);
    return baseline;
}

// types.rs:160-166
struct baselines baselines_clamped(struct baselines self, struct layout_unit block) {
    return (struct baselines){baseline_clamped(self.first, block), baseline_clamped(self.last, block)};
}

// types.rs:169-175
struct layout_unit_option baselines_for_alignment(struct baselines self, bool last) {
    if (!last)
        return self.first;
    return self.last.some ? self.last : self.first;
}

// types.rs:180-199
struct layout_unit_x2 baselines_for_export(struct baselines self, enum types_writing_mode parent,
                                           enum text_orientation orientation, enum types_writing_mode item,
                                           struct layout_unit block) {
    struct layout_unit fallback = block;
    if (text_orientation_uses_central_baseline(orientation, parent))
        fallback = layout_unit_from_raw(layout_unit_raw(block) / 2);
    else if (parent == TYPES_WRITING_MODE_VERTICAL_LR)
        fallback = LAYOUT_UNIT_ZERO;
    struct layout_unit_x2 out = {};
    for (size_t i = 0; i < 2; i++) {
        struct layout_unit_option line = baselines_for_alignment(self, i == 1);
        out.at[i] = parent == item && line.some ? line.value : fallback;
    }
    return out;
}

// types.rs:204-239
struct layout_unit_bool_pair baselines_in_axis(struct baselines self, struct writing parent,
                                               enum text_orientation orientation, size_t axis,
                                               enum types_writing_mode item, struct layout_unit size,
                                               bool last) {
    size_t physical = axis ^ types_writing_mode_is_vertical(parent.mode);
    bool reversed = writing_reversed_physical_axes(parent).at[physical];
    bool vertical = physical == 0;
    bool from_right;
    if (item == TYPES_WRITING_MODE_HORIZONTAL_TB)
        from_right = vertical && reversed;
    else if (item == TYPES_WRITING_MODE_VERTICAL_RL || item == TYPES_WRITING_MODE_SIDEWAYS_RL)
        from_right = vertical;
    else
        from_right = false;
    struct layout_unit_option line = baselines_for_alignment(self, last);
    line.some = line.some && vertical == types_writing_mode_is_vertical(item);
    struct layout_unit offset;
    if (line.some && from_right)
        offset = layout_unit_sub_sub(size, line.value);
    else if (line.some)
        offset = line.value;
    // Synthesize from the border box using the parent's dominant
    // baseline. The alphabetic edges are the bottom and the left.
    else if (text_orientation_uses_central_baseline(orientation, parent.mode))
        offset = layout_unit_from_raw(layout_unit_raw(size) / 2);
    else if (vertical)
        offset = LAYOUT_UNIT_ZERO;
    else
        offset = size;
    struct layout_unit start = reversed ? layout_unit_sub_sub(size, offset) : offset;
    return (struct layout_unit_bool_pair){start, (bool)(last ^ reversed ^ from_right)};
}

// types.rs:294-300
struct layout_unit_x2 types_logical_size(struct writing writing, struct layout_size size) {
    if (types_writing_mode_is_vertical(writing.mode))
        return (struct layout_unit_x2){.at = {size.height, size.width}};
    return (struct layout_unit_x2){.at = {size.width, size.height}};
}

// types.rs:303-310
struct layout_size types_physical_size(struct writing writing, struct layout_unit_x2 arg1) {
    struct layout_unit inline_size = arg1.at[0];
    struct layout_unit block = arg1.at[1];
    if (types_writing_mode_is_vertical(writing.mode))
        return (struct layout_size){block, inline_size};
    return (struct layout_size){inline_size, block};
}

// types.rs:313-320
struct layout_sides types_physical_sides(struct layout_unit_x4 arg0) {
    return (struct layout_sides){arg0.at[0], arg0.at[1], arg0.at[2], arg0.at[3]};
}

// types.rs:325-331
struct size_x2 writing_axis_sides(struct writing self, size_t axis) {
    if (axis == types_writing_mode_is_vertical(self.mode))
        return (struct size_x2){.at = {3, 1}};
    return (struct size_x2){.at = {0, 2}};
}

// types.rs:334-340
struct size_x2 writing_logical_sides(struct writing self, size_t axis) {
    struct size_x2 sides = writing_axis_sides(self, axis);
    if (writing_reversed_physical_axes(self).at[axis ^ types_writing_mode_is_vertical(self.mode)]) {
        size_t first = sides.at[0];
        sides.at[0] = sides.at[1];
        sides.at[1] = first;
    }
    return sides;
}

// types.rs:343-351
struct bool_x2 writing_reversed_physical_axes(struct writing self) {
    bool rtl = self.direction == TYPES_DIRECTION_RTL;
    if (self.mode == TYPES_WRITING_MODE_HORIZONTAL_TB)
        return (struct bool_x2){.at = {rtl, false}};
    if (self.mode == TYPES_WRITING_MODE_VERTICAL_RL || self.mode == TYPES_WRITING_MODE_SIDEWAYS_RL)
        return (struct bool_x2){.at = {true, rtl}};
    if (self.mode == TYPES_WRITING_MODE_VERTICAL_LR)
        return (struct bool_x2){.at = {false, rtl}};
    return (struct bool_x2){.at = {false, !rtl}};
}

// types.rs:361-397
// The space a box with both insets of `axis` automatic is sized and aligned in, between `origin`
// and `origin + bound`: its low edge and its size (CSS Position 3 §4). An end position leaves the
// space up to it, a start position the space after it, and a centred one the largest space
// centred on it. The centre a containing block resolves is the rectangle's start, as
// `static_writing` reads it, plus half its size toward zero.
static struct layout_unit_layout_unit_pair out_of_flow_static_space(struct out_of_flow self, size_t axis,
                                                                    struct layout_unit origin,
                                                                    struct layout_unit bound) {
    struct layout_unit at = axis == 0 ? self.static_position.x : self.static_position.y;
    bool ends_low = writing_reversed_physical_axes(self.static_writing).at[axis];
    struct layout_unit end = layout_unit_add_add(origin, bound);
    enum static_alignment align;
    struct layout_unit span;
    if (self.static_rect.some) {
        align = self.static_rect.value.align.at[axis];
        span = axis == 0 ? self.static_rect.value.size.width : self.static_rect.value.size.height;
    } else {
        align = ends_low ? STATIC_ALIGNMENT_FAR : STATIC_ALIGNMENT_NEAR;
        span = LAYOUT_UNIT_ZERO;
    }
    struct layout_unit half = layout_unit_from_raw(layout_unit_raw(span) / 2);
    bool in_space = align == STATIC_ALIGNMENT_SPACE_CENTER || align == STATIC_ALIGNMENT_SAFE_SPACE_CENTER;
    if (align == STATIC_ALIGNMENT_CENTER || align == STATIC_ALIGNMENT_SAFE_CENTER_NEAR
        || align == STATIC_ALIGNMENT_SAFE_CENTER_FAR || align == STATIC_ALIGNMENT_SPACE_CENTER
        || align == STATIC_ALIGNMENT_SAFE_SPACE_CENTER) {
        struct layout_unit offset = in_space && ends_low ? layout_unit_sub_sub(span, half) : half;
        struct layout_unit point = layout_unit_add_add(at, offset);
        // A point outside the containing block leaves no space.
        struct layout_unit reach = layout_unit_sub_sub(point, origin);
        struct layout_unit room = layout_unit_sub_sub(end, point);
        reach = MIN_OF(layout_unit_compare, reach, room);
        reach = MAX_OF(layout_unit_compare, reach, LAYOUT_UNIT_ZERO);
        return (struct layout_unit_layout_unit_pair){layout_unit_sub_sub(point, reach),
                                                     layout_unit_add_add(reach, reach)};
    }
    if ((align == STATIC_ALIGNMENT_SPACE_END || align == STATIC_ALIGNMENT_SAFE_SPACE_END) && ends_low)
        return (struct layout_unit_layout_unit_pair){at, layout_unit_sub_sub(end, at)};
    if (align == STATIC_ALIGNMENT_SAFE_SPACE_START && !ends_low)
        return (struct layout_unit_layout_unit_pair){at, layout_unit_sub_sub(end, at)};
    if (align == STATIC_ALIGNMENT_FAR || align == STATIC_ALIGNMENT_SAFE_FAR
        || align == STATIC_ALIGNMENT_SPACE_END || align == STATIC_ALIGNMENT_SAFE_SPACE_END
        || align == STATIC_ALIGNMENT_SAFE_SPACE_START)
        return (struct layout_unit_layout_unit_pair){
            origin, layout_unit_sub_sub(layout_unit_add_add(at, span), origin)};
    return (struct layout_unit_layout_unit_pair){at, layout_unit_sub_sub(end, at)};
}

// types.rs:405-470
struct layout_unit out_of_flow_static_offset(struct out_of_flow self, size_t axis, struct layout_unit extent,
                                             struct layout_sides margins,
                                             struct positioning_container containing) {
    struct layout_unit at, low, high;
    if (axis == 0) {
        at = self.static_position.x;
        low = margins.left;
        high = margins.right;
    } else {
        at = self.static_position.y;
        low = margins.top;
        high = margins.bottom;
    }
    bool ends_low = writing_reversed_physical_axes(self.static_writing).at[axis];
    if (self.static_rect.some) {
        struct static_position_rect rect = self.static_rect.value;
        enum static_alignment align = rect.align.at[axis];
        bool centre = align == STATIC_ALIGNMENT_SPACE_CENTER || align == STATIC_ALIGNMENT_SAFE_SPACE_CENTER;
        bool start = align == STATIC_ALIGNMENT_SAFE_SPACE_START;
        if (centre || start || align == STATIC_ALIGNMENT_SPACE_END
            || align == STATIC_ALIGNMENT_SAFE_SPACE_END) {
            struct layout_rect cb = containing.padding_box;
            struct layout_unit origin = axis == 0 ? cb.x : cb.y;
            struct layout_unit bound = axis == 0 ? cb.width : cb.height;
            struct layout_unit_layout_unit_pair space = out_of_flow_static_space(self, axis, origin, bound);
            struct layout_unit spare = layout_unit_sub_sub(
                layout_unit_sub_sub(layout_unit_sub_sub(space.second, extent), low), high);
            bool reversed = writing_reversed_physical_axes(containing.writing).at[axis];
            bool safe = align == STATIC_ALIGNMENT_SAFE_SPACE_CENTER
                        || align == STATIC_ALIGNMENT_SAFE_SPACE_END
                        || align == STATIC_ALIGNMENT_SAFE_SPACE_START;
            // One rule for every alignment: a safe one holds the box
            // that overflows its space at the space's start.
            struct layout_unit from_start;
            if (safe && layout_unit_compare(spare, LAYOUT_UNIT_ZERO) < 0)
                from_start = LAYOUT_UNIT_ZERO;
            else if (centre)
                from_start = layout_unit_from_raw(layout_unit_raw(spare) / 2);
            else if ((ends_low == reversed) != start)
                from_start = spare;
            else
                from_start = LAYOUT_UNIT_ZERO;
            if (reversed)
                return layout_unit_sub_sub(
                    layout_unit_sub_sub(
                        layout_unit_sub_sub(layout_unit_add_add(space.first, space.second), from_start),
                        high),
                    extent);
            return layout_unit_add_add(layout_unit_add_add(space.first, from_start), low);
        }
        struct layout_unit size = axis == 0 ? rect.size.width : rect.size.height;
        struct layout_unit spare =
            layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(size, extent), low), high);
        struct layout_unit inside;
        if (align == STATIC_ALIGNMENT_FAR)
            inside = spare;
        else if (align == STATIC_ALIGNMENT_CENTER)
            inside = layout_unit_from_raw(layout_unit_raw(spare) / 2);
        else if (align == STATIC_ALIGNMENT_SAFE_CENTER_NEAR)
            inside = layout_unit_from_raw((layout_unit_raw(spare) < 0 ? 0 : layout_unit_raw(spare)) / 2);
        else if (align == STATIC_ALIGNMENT_SAFE_CENTER_FAR)
            inside = layout_unit_from_raw(layout_unit_raw(spare) < 0 ? layout_unit_raw(spare)
                                                                     : layout_unit_raw(spare) / 2);
        else if (align == STATIC_ALIGNMENT_SAFE_FAR)
            inside = MAX_OF(layout_unit_compare, spare, LAYOUT_UNIT_ZERO);
        else if (align == STATIC_ALIGNMENT_SAFE_NEAR)
            inside = MIN_OF(layout_unit_compare, spare, LAYOUT_UNIT_ZERO);
        else
            inside = LAYOUT_UNIT_ZERO;
        return layout_unit_add_add(layout_unit_add_add(at, low), inside);
    }
    if (ends_low)
        return layout_unit_sub_sub(layout_unit_sub_sub(at, high), extent);
    return layout_unit_add_add(at, low);
}

// types.rs:473-475
struct layout_unit out_of_flow_static_offer(struct out_of_flow self, size_t axis, struct layout_unit origin,
                                            struct layout_unit size) {
    return out_of_flow_static_space(self, axis, origin, size).second;
}

// types.rs:477-505
struct out_of_flow out_of_flow_forwarded(struct out_of_flow self, struct layout_point offset,
                                         const struct fragment *fragment, struct layout_tree *tree) {
    self.static_position.x = layout_unit_add_add(self.static_position.x, offset.x);
    self.static_position.y = layout_unit_add_add(self.static_position.y, offset.y);
    if (self.containing_block.some) {
        struct layout_rect *cb = &self.containing_block.value.padding_box;
        cb->x = layout_unit_add_add(cb->x, offset.x);
        cb->y = layout_unit_add_add(cb->y, offset.y);
    } else {
        const struct style_box_style *style = tree->style(tree->self, fragment->node);
        const struct style_box_style *own = tree->style(tree->self, self.node);
        if (style_box_style_contains_positioned(style, own->position)) {
            struct layout_sides border = style_box_style_padding_edge_inset(style);
            struct layout_rect padding_box = {
                .x = layout_unit_add_add(offset.x, border.left),
                .y = layout_unit_add_add(offset.y, border.top),
                .width =
                    layout_unit_sub_sub(layout_unit_sub_sub(fragment->size.width, border.left), border.right),
                .height = layout_unit_sub_sub(layout_unit_sub_sub(fragment->size.height, border.top),
                                              border.bottom),
            };
            self.containing_block = (struct positioning_container_option){
                true, {padding_box, style->writing, style_box_style_scrolls_to_low_edge(style)}};
        }
    }
    return self;
}

// types.rs:523
static bool subtree_deps_reads_axis(struct subtree_deps self, size_t axis) {
    return self.percentage.at[axis] != 0 || self.calc.at[axis] != 0;
}

// types.rs:522-525
bool subtree_deps_reads_basis(struct subtree_deps self, size_t axis, bool orthogonal_flow) {
    return subtree_deps_reads_axis(self, axis)
           || (axis == 1 && orthogonal_flow && subtree_deps_reads_axis(self, 0));
}

// types.rs:527-537
void subtree_deps_replace(struct subtree_deps *self, struct subtree_deps old, struct subtree_deps new) {
    for (size_t axis = 0; axis < 2; axis++) {
        self->percentage.at[axis] =
            self->percentage.at[axis] - old.percentage.at[axis] + new.percentage.at[axis];
        self->calc.at[axis] = self->calc.at[axis] - old.calc.at[axis] + new.calc.at[axis];
    }
    self->available_block = self->available_block - old.available_block + new.available_block;
    self->viewport = self->viewport - old.viewport + new.viewport;
    self->clearance = self->clearance - old.clearance + new.clearance;
    self->nan_lengths = self->nan_lengths - old.nan_lengths + new.nan_lengths;
}

// types.rs:582-584
bool subtree_hints_node_no_own_inline_basis(struct subtree_hints self) {
    return (self.node_flags & SUBTREE_HINTS_NODE_NO_OWN_INLINE_BASIS) != 0;
}

// types.rs:587-590
bool subtree_hints_node_no_inline_basis_at_given_width(struct subtree_hints self) {
    return (self.node_flags
            & (SUBTREE_HINTS_NODE_NO_OWN_INLINE_BASIS | SUBTREE_HINTS_NODE_ONLY_WIDTH_READS_BASIS))
           != 0;
}

// types.rs:593-595
bool subtree_hints_node_fixed_px_inline(struct subtree_hints self) {
    return (self.node_flags & SUBTREE_HINTS_NODE_FIXED_PX_INLINE) != 0;
}

// types.rs:598-600
bool subtree_hints_node_no_own_block_offer(struct subtree_hints self) {
    return (self.node_flags & SUBTREE_HINTS_NODE_NO_OWN_BLOCK_OFFER) != 0;
}

// types.rs:603-605
bool subtree_hints_node_no_own_block_basis(struct subtree_hints self) {
    return (self.node_flags & SUBTREE_HINTS_NODE_NO_OWN_BLOCK_BASIS) != 0;
}

// types.rs:608-611
bool subtree_hints_counts_equal(struct subtree_hints self, struct subtree_hints other) {
    return self.unproven_natural_height == other.unproven_natural_height
           && self.intrinsic_depends_on_block == other.intrinsic_depends_on_block;
}

// types.rs:613-619
void subtree_hints_replace(struct subtree_hints *self, struct subtree_hints old, struct subtree_hints new) {
    self->unproven_natural_height =
        self->unproven_natural_height - old.unproven_natural_height + new.unproven_natural_height;
    self->intrinsic_depends_on_block =
        self->intrinsic_depends_on_block - old.intrinsic_depends_on_block + new.intrinsic_depends_on_block;
}
