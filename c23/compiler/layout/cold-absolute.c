// layout/api/src/cold_absolute.rs
#include "layout.h"

// cold_absolute.rs:34-53
struct absolute_parent absolute_parent_new(struct node_key_style_box_style_ref_pair arg0,
                                           struct solver_u64_bool_pair_pair arg1, struct env_revision env,
                                           struct layout_size size) {
    struct layout_sides border = arg0.second->border;
    return (struct absolute_parent){
        .node = arg0.first,
        .solver = arg1.first,
        .run = arg1.second,
        .env = env,
        .containing_block =
            {
                .x = border.left,
                .y = border.top,
                .width = layout_unit_sub_sub(layout_unit_sub_sub(size.width, border.left), border.right),
                .height = layout_unit_sub_sub(layout_unit_sub_sub(size.height, border.top), border.bottom),
            },
    };
}

// cold_absolute.rs:59-111
struct absolute_box_option absolute_parent_resolve(const struct absolute_parent *self,
                                                   const struct style_box_style *style,
                                                   struct out_of_flow static_entry,
                                                   const struct calc_table *calc) {
    struct layout_rect cb = self->containing_block;
    struct layout_unit_option width = {true, cb.width};
    struct layout_unit_option height = {true, cb.height};
    struct layout_unit zero = LAYOUT_UNIT_ZERO;
    struct layout_unit_option_x4 insets = {.at = {{true, zero}, {true, zero}, {true, zero}, {true, zero}}};
    struct layout_unit_x4 margin = {.at = {zero, zero, zero, zero}};
    struct bool_x4 auto_margin = {};
    struct layout_unit_x2 room = {
        .at = {MAX_OF(layout_unit_compare, cb.width, zero), MAX_OF(layout_unit_compare, cb.height, zero)}};
    enum unit_diagnostic error;
    if (!resolve_all_zero_edges(&style->inset) || !resolve_all_zero_edges(&style->margin)) {
        struct layout_unit_option_x4 bases = {.at = {height, width, height, width}};
        if (!resolve_lengths_4(style->inset, bases, calc, &insets, &error))
            return (struct absolute_box_option){};
        if (!resolve_signed_edges(&style->margin, width, calc, &margin, &error))
            return (struct absolute_box_option){};
        for (size_t i = 0; i < 4; i++)
            auto_margin.at[i] = length_value_is_auto(style->margin.at[i]);
        room = positioned_simple_positioned_room(cb, insets, margin);
    }
    struct layout_unit_x4_layout_unit_x2_pair pad_edges;
    if (!resolve_pad_and_edges(&style->padding, style->border, width, calc, &pad_edges, &error))
        return (struct absolute_box_option){};
    struct layout_unit_x4 padding = pad_edges.first;
    struct layout_unit_x2 edges = pad_edges.second;
    struct constraint_space space = constraint_space_default();
    space.percent_basis = (struct layout_unit_option_x2){.at = {width, height}};
    space.new_formatting_context = true;
    space.env = self->env;
    for (size_t axis = 0; axis < 2; axis++) {
        // The ends of an axis: the low and the high inset, and the origin and extent of the containing block.
        const size_t low = axis == 0 ? 3 : 0, high = axis == 0 ? 1 : 2;
        const struct layout_unit origin = axis == 0 ? cb.x : cb.y;
        const struct layout_unit extent = axis == 0 ? cb.width : cb.height;
        if (!insets.at[low].some && !insets.at[high].some) {
            // A box at its static position fits the space that position leaves.
            struct layout_unit offer = MAX_OF(
                layout_unit_compare, out_of_flow_static_offer(static_entry, axis, origin, extent), zero);
            room.at[axis] = MAX_OF(
                layout_unit_compare,
                layout_unit_sub_sub(layout_unit_sub_sub(offer, margin.at[low]), margin.at[high]), zero);
        } else if (insets.at[low].some && insets.at[high].some
                   && length_value_is_auto(style->size.at[axis])) {
            struct layout_unit_x2 limits;
            if (!constraint_space_border_limits(&space, style, axis, edges.at[axis], calc, &limits, &error))
                return (struct absolute_box_option){};
            struct layout_unit size = MAX_OF(
                layout_unit_compare, MIN_OF(layout_unit_compare, room.at[axis], limits.at[1]), limits.at[0]);
            space.fixed.at[axis] = (struct layout_unit_definite_pair_option){true, {size, {true}}};
        }
    }
    space.available = (struct available_x2){.at = {{.kind = AVAILABLE_DEFINITE, .definite = room.at[0]},
                                                   {.kind = AVAILABLE_DEFINITE, .definite = room.at[1]}}};
    bool shrinks = length_value_is_auto(style->size.at[0]) && !space.fixed.at[0].some;
    return (struct absolute_box_option){
        true,
        {
            .shrinks = shrinks,
            .space = space,
            .room = room,
            .insets = insets,
            .margin = margin,
            .auto_margin = auto_margin,
            .padding = types_physical_sides(padding),
            .edges = edges,
            .static_entry = static_entry,
        },
    };
}

// The offset of a child on one axis: `low` and `high` are its insets, `origin` and `extent` the
// containing block's start and size on that axis, and `size` the child's size.
static struct layout_unit absolute_offset_axis(const struct absolute_box *child, struct layout_rect cb,
                                               size_t axis, size_t low, size_t high,
                                               struct layout_unit origin, struct layout_unit extent,
                                               struct layout_unit size) {
    struct layout_unit zero = LAYOUT_UNIT_ZERO;
    struct layout_unit_option start = child->insets.at[low];
    struct layout_unit_option end = child->insets.at[high];
    const struct layout_unit *margin = child->margin.at;
    bool any_auto = false;
    for (size_t i = 0; i < 4; i++)
        any_auto |= child->auto_margin.at[i];
    if (start.some && end.some && any_auto) {
        // Between two insets, automatic margins share the space that is left.
        struct layout_unit spare =
            MAX_OF(layout_unit_compare,
                   layout_unit_sub_sub(layout_unit_sub_sub(extent, start.value), end.value), zero);
        spare = layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(spare, size), margin[low]),
                                    margin[high]);
        bool low_auto = child->auto_margin.at[low];
        bool high_auto = child->auto_margin.at[high];
        struct layout_unit shift = zero;
        if (low_auto && high_auto && (axis == 1 || layout_unit_compare(spare, zero) >= 0))
            shift = positioned_abspos_margin_share(spare, false);
        else if (low_auto && !high_auto)
            shift = spare;
        return layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(origin, start.value), margin[low]),
                                   shift);
    }
    if (start.some)
        return layout_unit_add_add(layout_unit_add_add(origin, start.value), margin[low]);
    if (end.some)
        return layout_unit_sub_sub(
            layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_add_add(origin, extent), end.value), size),
            margin[high]);
    struct positioning_container containing = {.padding_box = cb, .writing = {}, .scrolls = {}};
    return out_of_flow_static_offset(child->static_entry, axis, size, types_physical_sides(child->margin),
                                     containing);
}

// cold_absolute.rs:114-149
struct layout_point absolute_parent_offset(const struct absolute_parent *self,
                                           const struct absolute_box *child, struct layout_size size) {
    struct layout_rect cb = self->containing_block;
    return (struct layout_point){
        .x = absolute_offset_axis(child, cb, 0, 3, 1, cb.x, cb.width, size.width),
        .y = absolute_offset_axis(child, cb, 1, 0, 2, cb.y, cb.height, size.height),
    };
}

// The border-box size of a child on `axis` with `content` and its edges, and whether its style or its
// insets give it (`cold_absolute.rs` `used` in `solve_childless_absolute`).
static struct layout_unit_bool_pair_option absolute_used(const struct constraint_space *space,
                                                         const struct style_box_style *style, size_t axis,
                                                         struct layout_unit content,
                                                         struct layout_unit_x2 edges,
                                                         const struct calc_table *calc) {
    struct layout_unit edge = edges.at[axis];
    // `resolve` has clamped it.
    if (space->fixed.at[axis].some)
        return (struct layout_unit_bool_pair_option){true, {space->fixed.at[axis].value.first, true}};
    enum unit_diagnostic error;
    struct layout_unit_option given;
    if (!constraint_space_border_size(space, style, axis, style->size.at[axis], edge, calc, &given, &error))
        return (struct layout_unit_bool_pair_option){};
    struct layout_unit_x2 limits;
    if (!constraint_space_border_limits(space, style, axis, edge, calc, &limits, &error))
        return (struct layout_unit_bool_pair_option){};
    struct layout_unit natural = given.some ? given.value : layout_unit_add_add(content, edge);
    struct layout_unit size =
        MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, natural, limits.at[1]), limits.at[0]);
    return (struct layout_unit_bool_pair_option){true, {size, given.some}};
}

// cold_absolute.rs:156-242
struct fragment_id_u64_child_summary_triple_option cold_context_solve_childless_absolute(
    struct cold_context *self, const struct step_context *ctx, struct node_key_node_info_ref_pair arg2,
    struct absolute_box *child) {
    struct layout_tree *tree = ctx->tree;
    const struct style_box_style *style = arg2.second->style;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct constraint_space *space = &child->space;
    struct layout_sides *padding = &child->padding;
    struct layout_unit_x2 edges = child->edges;
    struct child_summary out = child_summary_default();
    if (arg2.second->has_leaf) {
        struct measure_leaf_mut_option source = tree->leaf_source(tree->self, arg2.first);
        if (!source.some || !source.value)
            return (struct fragment_id_u64_child_summary_triple_option){};
        struct measure_leaf *src = source.value;
        // The baseline of any other leaf can follow a height that its style sets.
        if (!simple_is_simple_leaf(style, src) && !simple_is_absolute_image_of_given_size(style, src))
            return (struct fragment_id_u64_child_summary_triple_option){};
        struct layout_pages_pages_leaf_memo *memos = self->leaf_memos;
        if (child->shrinks) {
            struct layout_unit_bool_pair_option height_used =
                absolute_used(space, style, 1, LAYOUT_UNIT_ZERO, edges, calc);
            if (!height_used.some)
                return (struct fragment_id_u64_child_summary_triple_option){};
            struct layout_unit min, max;
            if (height_used.value.second) {
                struct layout_unit_option_x2 known = {
                    .at = {{false}, {true, layout_unit_sub_sub(height_used.value.first, edges.at[1])}}};
                struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option sizes =
                    leaf_measure_leaf_cached(tree, arg2.first, src, space->env, known, memos);
                if (!sizes.some)
                    return (struct fragment_id_u64_child_summary_triple_option){};
                min = sizes.value.first;
                max = sizes.value.second;
            } else {
                // A minimum within the room does not show (CSS 2 §10.3.7).
                struct layout_unit room = layout_unit_sub_sub(child->room.at[0], edges.at[0]);
                struct layout_unit_layout_unit_pair_option sizes =
                    memo_measure_leaf_over(tree, arg2.first, src, space->env, room, memos);
                if (!sizes.some)
                    return (struct fragment_id_u64_child_summary_triple_option){};
                min = sizes.value.first;
                max = sizes.value.second;
            }
            struct layout_unit_bool_pair_option fit_max = absolute_used(space, style, 0, max, edges, calc);
            if (!fit_max.some)
                return (struct fragment_id_u64_child_summary_triple_option){};
            struct layout_unit fit = MIN_OF(layout_unit_compare, fit_max.value.first, child->room.at[0]);
            struct layout_unit_bool_pair_option fit_min = absolute_used(space, style, 0, min, edges, calc);
            if (!fit_min.some)
                return (struct fragment_id_u64_child_summary_triple_option){};
            fit = MAX_OF(layout_unit_compare, fit, fit_min.value.first);
            space->available.at[0] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = fit};
        }
        struct layout_unit_x2_layout_unit_option_height_proof_triple_option measured =
            simple_measure_simple_leaf(tree, arg2.first, src, space, child->edges, memos);
        if (!measured.some)
            return (struct fragment_id_u64_child_summary_triple_option){};
        struct layout_unit_option baseline = measured.value.second;
        if (baseline.some)
            baseline.value =
                layout_unit_add_add(layout_unit_add_add(baseline.value, padding->top), style->border.top);
        out.size = (struct layout_size){measured.value.first.at[0], measured.value.first.at[1]};
        out.baselines = (struct baselines){.first = baseline, .last = baseline};
        out.proof = measured.value.third;
    } else {
        struct layout_unit_bool_pair_option width_used =
            absolute_used(space, style, 0, LAYOUT_UNIT_ZERO, edges, calc);
        if (!width_used.some)
            return (struct fragment_id_u64_child_summary_triple_option){};
        struct layout_unit_bool_pair_option height_used =
            absolute_used(space, style, 1, LAYOUT_UNIT_ZERO, edges, calc);
        if (!height_used.some)
            return (struct fragment_id_u64_child_summary_triple_option){};
        out.size = (struct layout_size){width_used.value.first, height_used.value.first};
        out.proof = height_used.value.second ? HEIGHT_PROOF_DEFINITE : HEIGHT_PROOF_MEASURED;
        // The block solver also lays out a box whose `display` is still inline.
        bool in_block = style_display_child_solver(style->display) == SOLVER_BLOCK;
        out.bfc_block_offset =
            in_block ? (struct layout_unit_option){true, LAYOUT_UNIT_ZERO} : (struct layout_unit_option){};
        if (child->shrinks)
            space->available.at[0] =
                (struct available){.kind = AVAILABLE_DEFINITE, .definite = width_used.value.first};
    }
    out.overflow = cold_child_border_box(out.size);
    struct fragment_id id = fragment_arena_insert_childless(ctx->arena, arg2, space, out.size, *padding,
                                                            out.baselines, out.bfc_block_offset, out.proof);
    uint64_t serial = cold_context_alloc_serial(self);
    return (struct fragment_id_u64_child_summary_triple_option){true, {id, serial, out}};
}

// cold_absolute.rs:248-267
struct placed_child cold_context_place_absolute(
    struct cold_context *self, const struct absolute_parent *parent, struct node_key_solver_pair arg2,
    const struct absolute_box *child, struct fragment_id_u64_bool_triple arg4, struct layout_size size) {
    if (cold_context_recording_obs(self) && !(parent->run.second && arg4.third)) {
        struct node_key_solver_u64_triple parent_side = {parent->node, parent->solver, parent->run.first};
        struct node_key_solver_u64_triple child_side = {arg2.first, arg2.second, arg4.second};
        struct cold_obs obs = cold_obs_layout(parent_side, child_side, arg4.first);
        obs.ineligible = child->shrinks;
        cold_context_record_obs(self, obs);
    }
    return (struct placed_child){absolute_parent_offset(parent, child, size), arg4.first};
}
