// layout/block/src/positioned.rs
#include "layout-block.h"

static const struct size_x2_x2 SIDES = {{{{3, 1}}, {{0, 2}}}};

static struct layout_unit_option positioned_abspos_alignment_shift(struct grid_alignment align,
                                                                   size_t physical_axis,
                                                                   struct layout_unit spare,
                                                                   struct writing cb_writing,
                                                                   struct writing child_writing);
static struct positioning_container positioned_box_static_container(const struct positioned_box *self);

// positioned.rs:31-47
static struct layout_unit_option positioned_abspos_alignment_shift(struct grid_alignment align,
                                                                   size_t physical_axis,
                                                                   struct layout_unit spare,
                                                                   struct writing cb_writing,
                                                                   struct writing child_writing) {
    struct self_position_bool_pair_option position =
        flow_self_position(align, physical_axis, cb_writing, child_writing);
    if (!position.some)
        return (struct layout_unit_option){};
    struct layout_unit shift = flow_alignment_offset(position.value, spare);
    // Halve from logical start before converting to the physical low edge.
    bool reversed = writing_reversed_physical_axes(cb_writing).at[physical_axis];
    return (struct layout_unit_option){true, reversed ? layout_unit_sub_sub(spare, shift) : shift};
}

// positioned.rs:51-53
// The answer belongs to this position until its final layout is placed.
bool positioned_box_waiting(struct positioned_box *slot) {
    return slot && slot->started;
}

// positioned.rs:55-60
void positioned_box_install(struct positioned_box self, struct positioned_box **slot) {
    if (*slot)
        **slot = self;
    else
        *slot = BOX(self);
}

// positioned.rs:62-87
struct positioning_container_layout_sides_pair positioned_box_containing_block(
    struct out_of_flow entry, const struct style_box_style *parent, struct layout_sides b,
    struct layout_size size) {
    if (entry.containing_block.some)
        return (struct positioning_container_layout_sides_pair){entry.containing_block.value, {}};
    struct layout_sides cl = parent->absolute_clearance;
    struct layout_unit width = layout_unit_sub_sub(size.width, b.left);
    width = layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(width, b.right), cl.left), cl.right);
    struct layout_unit height = layout_unit_sub_sub(size.height, b.top);
    height =
        layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(height, b.bottom), cl.top), cl.bottom);
    struct layout_rect padding_box = {
        .x = layout_unit_add_add(b.left, cl.left),
        .y = layout_unit_add_add(b.top, cl.top),
        .width = MAX_OF(layout_unit_compare, width, GEOMETRY_Z),
        .height = MAX_OF(layout_unit_compare, height, GEOMETRY_Z),
    };
    return (struct positioning_container_layout_sides_pair){
        {padding_box, parent->writing, style_box_style_scrolls_to_low_edge(parent)},
        cl,
    };
}

// positioned.rs:99-165
bool positioned_box_new_with_clearance(struct out_of_flow entry, enum solver solver,
                                       struct positioning_container containing, struct layout_sides clearance,
                                       struct env_revision env, struct layout_tree *tree,
                                       struct positioned_box *out, enum unit_diagnostic *error) {
    if (entry.containing_block.some)
        containing = entry.containing_block.value;
    struct layout_rect rect = containing.padding_box;
    struct layout_unit_x2 bounds = {{rect.width, rect.height}};
    const struct style_box_style *s = tree->style(tree->self, entry.node);
    size_t inline_axis = s->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB;
    struct layout_unit_x2 basis = {{bounds.at[inline_axis], bounds.at[1 - inline_axis]}};
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct layout_unit_x4 clearance4 = {{clearance.top, clearance.right, clearance.bottom, clearance.left}};
    struct layout_unit_option_x4 insets = {};
    TRY(style_box_style_positioned_insets(s, rect, clearance4, calc, &insets, error));
    size_t cb_inline = types_writing_mode_is_vertical(containing.writing.mode);
    struct positioned_margins margins = {};
    TRY(style_box_style_positioned_margins(s, bounds.at[cb_inline], basis.at[0], calc, &margins, error));
    struct layout_unit_x4 placement = {};
    for (size_t i = 0; i < 4; i++)
        placement.at[i] =
            margins.placement.at[i].some ? margins.placement.at[i].value : (struct layout_unit){};
    struct layout_sides margin = types_physical_sides(placement);
    struct constraint_space space = constraint_space_default();
    for (size_t i = 0; i < 2; i++) {
        space.available.at[i] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = basis.at[i]};
        space.percent_basis.at[i] = (struct layout_unit_option){true, basis.at[i]};
    }
    space.orthogonal_flow = inline_axis != cb_inline;
    space.new_formatting_context = true;
    space.env = env;
    space.writing = s->writing;
    struct positioned_axis_x2 axes = {};
    for (size_t axis = 0; axis < 2; axis++) {
        size_t physical = axis ^ inline_axis;
        size_t cb_axis = physical ^ cb_inline;
        size_t lo = SIDES.at[physical].at[0], hi = SIDES.at[physical].at[1];
        struct layout_unit available;
        if (!insets.at[lo].some && !insets.at[hi].some) {
            struct layout_unit origin = physical == 0 ? rect.x : rect.y;
            available = out_of_flow_static_offer(entry, physical, origin, bounds.at[physical]);
        } else {
            struct layout_unit lo_inset = insets.at[lo].some ? insets.at[lo].value : GEOMETRY_Z;
            struct layout_unit hi_inset = insets.at[hi].some ? insets.at[hi].value : GEOMETRY_Z;
            available = layout_unit_sub_sub(layout_unit_sub_sub(bounds.at[physical], lo_inset), hi_inset);
        }
        bool opposed = insets.at[lo].some && insets.at[hi].some;
        struct layout_unit_x2 sizing = {{margins.sizing.at[lo], margins.sizing.at[hi]}};
        axes.at[axis] =
            positioned_axis_new(available, sizing, opposed, positioned_abspos_self_alignment(s, cb_axis));
    }
    struct positioned_fit fit = {};
    TRY(constraint_space_size_positioned(space, s, axes, calc, &fit, error));
    *out = (struct positioned_box){
        .entry = entry,
        .solver = solver,
        .fit = fit,
        .insets = insets,
        .margin = margin,
        .containing = containing,
    };
    return true;
}

// positioned.rs:178-196
// The box a static position is resolved in: the containing block.
static struct positioning_container positioned_box_static_container(const struct positioned_box *self) {
    return self->containing;
}

// positioned.rs:198-239
struct layout_unit positioned_box_offset(const struct positioned_box *self, size_t axis,
                                         struct layout_unit extent, const struct style_box_style *style) {
    struct layout_rect r = self->containing.padding_box;
    struct layout_sides m = self->margin;
    struct layout_unit origin, bound, ms, me;
    if (axis == 0) {
        origin = r.x;
        bound = r.width;
        ms = m.left;
        me = m.right;
    } else {
        origin = r.y;
        bound = r.height;
        ms = m.top;
        me = m.bottom;
    }
    size_t start = SIDES.at[axis].at[0], end = SIDES.at[axis].at[1];
    struct layout_unit_option start_inset = self->insets.at[start];
    struct layout_unit_option end_inset = self->insets.at[end];
    if (start_inset.some && end_inset.some) {
        struct writing writing = self->containing.writing;
        bool reverse = writing_reversed_physical_axes(writing).at[axis];
        struct layout_unit_layout_unit_pair inset =
            positioned_inset_modified_axis(bound, start_inset.value, end_inset.value, reverse);
        struct layout_unit lo = inset.first, available = inset.second;
        struct layout_unit spare =
            layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(available, extent), ms), me);
        size_t inline_axis = writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB;
        struct length_value lv_start = style->margin.at[start], lv_end = style->margin.at[end];
        bool both_auto = lv_start.kind == LENGTH_VALUE_AUTO && lv_end.kind == LENGTH_VALUE_AUTO;
        struct layout_unit shift;
        if (both_auto && (axis != inline_axis || layout_unit_compare(spare, GEOMETRY_Z) >= 0)) {
            shift = positioned_abspos_margin_share(spare,
                                                   writing_reversed_physical_axes(style->writing).at[axis]);
        } else if (both_auto && !reverse) {
            shift = GEOMETRY_Z;
        } else if (lv_start.kind == LENGTH_VALUE_AUTO) {
            shift = spare;
        } else if (lv_end.kind == LENGTH_VALUE_AUTO) {
            shift = GEOMETRY_Z;
        } else {
            struct grid_alignment align = positioned_abspos_self_alignment(style, axis ^ inline_axis);
            struct layout_unit_option aligned =
                positioned_abspos_alignment_shift(align, axis, spare, writing, style->writing);
            struct layout_unit aligned_shift = aligned.some ? aligned.value : (reverse ? spare : GEOMETRY_Z);
            struct layout_unit_x2 outside = {
                {lo, layout_unit_sub_sub(layout_unit_sub_sub(bound, lo), available)}};
            struct bool_option scrolls = {};
            if (self->containing.scrolls.some)
                scrolls = (struct bool_option){true, self->containing.scrolls.value.at[axis]};
            shift = positioned_abspos_overflow_shift(align, aligned_shift, spare, outside, reverse, scrolls);
        }
        return layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(origin, lo), ms), shift);
    }
    if (start_inset.some)
        return layout_unit_add_add(layout_unit_add_add(origin, start_inset.value), ms);
    if (end_inset.some) {
        struct layout_unit at = layout_unit_add_add(origin, bound);
        at = layout_unit_sub_sub(at, end_inset.value);
        at = layout_unit_sub_sub(at, extent);
        return layout_unit_sub_sub(at, me);
    }
    return out_of_flow_static_offset(self->entry, axis, extent, m, positioned_box_static_container(self));
}

// positioned.rs:241-264
struct positioned_step positioned_box_step(struct positioned_box *self, const struct step_context *ctx) {
    struct node_key node = self->entry.node;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, node);
    if (self->started) {
        if (!ctx->child.some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        if (!ctx->child.value.ok)
            UNREACHABLE("called `Result::unwrap()` on an `Err` value");
        struct frame_answer answer = ctx->child.value.value;
        struct fragment_id_option id = positioned_fit_accept(&self->fit, answer, style);
        if (id.some) {
            self->started = false;
            struct layout_size size = fragment_arena_get(ctx->arena, id.value)->size;
            struct layout_point point = {};
            point.x = positioned_box_offset(self, 0, size.width, style);
            point.y = positioned_box_offset(self, 1, size.height, style);
            return (struct positioned_step){.kind = POSITIONED_STEP_PLACE, .place = {id.value, point}};
        }
    }
    self->started = true;
    struct epoch epoch = ctx->tree->epoch(ctx->tree->self, node);
    return (struct positioned_step){
        .kind = POSITIONED_STEP_ASK,
        .ask = {.solver = self->solver,
                .node = node,
                .kind = positioned_fit_question(&self->fit, epoch, false)},
    };
}
