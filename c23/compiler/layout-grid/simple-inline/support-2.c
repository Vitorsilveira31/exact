// layout/grid/src/simple_inline/support.rs
#include "../layout-grid.h"

static struct bool_option support_keep_content_layout(const struct step_context *ctx,
                                                      struct cold_context *cold,
                                                      struct node_key_node_info_ref_pair arg2,
                                                      const struct cold_obs *obs);
static struct child_summary_layout_sides_pair support_childless_summary(
    const struct node_info *info,
    struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple arg1);
static struct layout_unit_option support_simple_stretch_fixed(const struct style_box_style *cs, size_t axis,
                                                              struct layout_unit available_size,
                                                              const struct constraint_space *space,
                                                              const struct calc_table *calc);

// support.rs:461-471
struct i64_layout_unit_pair support_col_span_area_x(struct tracks_track_list cols, struct layout_unit start_x,
                                                    size_t c0, size_t c1) {
    int64_t cx = cols.at[c0].start;
    const struct tracks_track *last = &cols.at[c1 - 1];
    struct layout_unit cw = tracks_unit(last->start - cx + layout_unit_raw(last->base));
    return (struct i64_layout_unit_pair){cx + layout_unit_raw(start_x), cw};
}

// support.rs:475-508
struct layout_point_i64_x2_pair_option support_positioned_item_offset(const struct item_geometry *item,
                                                                      const struct style_box_style *cs,
                                                                      struct layout_size size,
                                                                      const struct calc_table *calc) {
    int64_t ox = geometry_axis_offset(item->align.at[0], item->safe.at[0], item->margin.at[0],
                                      item->origin.at[0], item->size.at[0], size.width);
    int64_t oy = geometry_axis_offset(item->align.at[1], item->safe.at[1], item->margin.at[1],
                                      item->origin.at[1], item->size.at[1], size.height);
    struct layout_point offset = {tracks_unit(ox), tracks_unit(oy)};
    bool all_auto = true;
    for (size_t i = 0; i < 4; i++)
        all_auto = all_auto && length_value_is_auto(cs->inset.at[i]);
    if (cs->position == STYLE_POSITION_RELATIVE && !all_auto) {
        struct layout_unit_option_x2 basis = {{{true, item->size.at[0]}, {true, item->size.at[1]}}};
        struct layout_point delta;
        enum unit_diagnostic error;
        if (!positioned_relative_offset(cs->inset, basis, (struct writing){}, calc, &delta, &error))
            return (struct layout_point_i64_x2_pair_option){};
        offset.x = layout_unit_add_add(offset.x, delta.x);
        offset.y = layout_unit_add_add(offset.y, delta.y);
    }
    return (struct layout_point_i64_x2_pair_option){true, {offset, {{ox, oy}}}};
}

// support.rs:510-569
void support_record_grid_child_obs(const struct step_context *ctx, struct cold_context *cold,
                                   struct node_key_u64_pair arg2, struct node_key ch,
                                   struct tracks_track_list cols, struct size_size_bool_triple arg5,
                                   struct fragment_id_u64_pair arg6, struct bool_bool_pair arg7,
                                   struct min_max_sizes_option_bool_pair_option widths) {
    struct node_info info = ctx->tree->node_info(ctx->tree->self, ch);
    const struct style_box_style *style = info.style;
    struct node_key_solver_u64_triple parent = {arg2.first, SOLVER_GRID, arg2.second};
    struct node_key_solver_u64_triple child = {ch, style_display_child_solver(style->display), arg6.second};
    struct cold_obs obs = cold_obs_layout(parent, child, arg6.first);
    bool col_auto = false;
    for (size_t i = arg5.first; i < arg5.second; i++) {
        if (cols.at[i].min.kind == TRACKS_BREADTH_AUTO || cols.at[i].max.kind == TRACKS_BREADTH_AUTO) {
            col_auto = true;
            break;
        }
    }
    // An automatic track took its size from the item's content, which a layout that reads
    // the track's size does not show. The height is recorded beside it.
    const struct fragment *f = fragment_arena_get(ctx->arena, arg6.first);
    struct constraint_space space = fragment_storage_space(ctx->arena->store, f->key.first);
    bool by_row = space.percent_basis.at[1].some && !natural_row_basis_independent(info.deps);
    bool reads_width = space.fixed.at[0].some || space.percent_basis.at[0].some;
    bool reads_height = space.fixed.at[1].some || by_row;
    bool hides_height = arg5.third && reads_height;
    bool measured = hides_height && length_value_is_auto(style->size.at[1])
                    && !style_box_style_uses_ratio(style) && !leaf_sizing_is_replaced(style->leaf_sizing);
    bool fitted = arg7.first;
    bool kept = arg7.second;
    bool ineligible = (!widths.some && (fitted || (col_auto && reads_width))) || (hides_height && !measured);
    obs.ineligible = ineligible;
    obs.measure_unconstrained_block = measured && !ineligible;
    obs.intrinsic_sizes = widths.some && widths.value.first.some && !ineligible
                              ? (struct min_max_sizes_option){true, widths.value.first.value}
                              : (struct min_max_sizes_option){};
    obs.max_content_only = widths.some && widths.value.second;
    bool has_kids = info.children.count != 0;
    if (obs.measure_unconstrained_block && has_kids)
        cold_context_note_content_height(cold);
    if (!kept || !cold_context_observed(cold, &obs)) {
        if (obs.measure_unconstrained_block && !has_kids) {
            struct bool_option content =
                support_keep_content_layout(ctx, cold, (struct node_key_node_info_ref_pair){ch, &info}, &obs);
            if (content.some)
                obs.content_kept = content.value;
            else
                obs.ineligible = true;
        }
        cold_context_record_obs(cold, obs);
    }
}

// support.rs:574-606
// Keeps the layout of a text or an empty item at the height that its row read. `false` where the
// one in `obs` equals it. A row makes the height definite, and an edit compares that too.
static struct bool_option support_keep_content_layout(const struct step_context *ctx,
                                                      struct cold_context *cold,
                                                      struct node_key_node_info_ref_pair arg2,
                                                      const struct cold_obs *obs) {
    struct node_key ch = arg2.first;
    const struct node_info *info = arg2.second;
    const struct fragment_arena *arena = ctx->arena;
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct constraint_space space = cold_obs_content_space(obs, arena);
    struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option solved;
    if (info->has_leaf)
        solved =
            support_solve_leaf_grid_item(ctx->tree, ch, info->style, &space, false, cold->leaf_memos, calc);
    else
        solved = support_solve_empty_grid_item(info->style, &space, calc);
    const struct fragment *f = fragment_arena_get(arena, obs->fragment);
    struct layout_unit laid_out_height = f->size.height;
    enum height_proof laid_out_proof = f->proof;
    if (!solved.some)
        return (struct bool_option){};
    if (layout_unit_equal(solved.value.second, laid_out_height) && solved.value.fifth == laid_out_proof)
        return (struct bool_option){true, false};
    struct child_summary_layout_sides_pair summary = support_childless_summary(info, solved.value);
    struct fragment_id id = fragment_arena_insert_childless(
        arena, (struct node_key_node_info_ref_pair){ch, info}, &space, summary.first.size, summary.second,
        summary.first.baselines, summary.first.bfc_block_offset, summary.first.proof);
    cold_context_keep_layout(cold, ch, obs->child_solver, id);
    fragment_arena_release(arena, id);
    return (struct bool_option){true, true};
}

// support.rs:618-636
struct fragment_id_u64_child_summary_triple support_publish_childless(
    const struct fragment_arena *arena, struct cold_context *cold, struct node_key_node_info_ref_pair arg2,
    const struct constraint_space *space,
    struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple solved) {
    struct child_summary_layout_sides_pair summary = support_childless_summary(arg2.second, solved);
    struct fragment_id id = fragment_arena_insert_childless(
        arena, arg2, space, summary.first.size, summary.second, summary.first.baselines,
        summary.first.bfc_block_offset, summary.first.proof);
    uint64_t run = cold_context_alloc_serial(cold);
    return (struct fragment_id_u64_child_summary_triple){id, run, summary.first};
}

// support.rs:639-657
static struct child_summary_layout_sides_pair support_childless_summary(
    const struct node_info *info,
    struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple arg1) {
    struct layout_size size = {arg1.first, arg1.second};
    struct child_summary child = child_summary_default();
    child.size = size;
    child.overflow = cold_child_border_box(size);
    child.baselines = (struct baselines){arg1.fourth, arg1.fourth};
    child.bfc_block_offset = !info->has_leaf && info->style->display == STYLE_DISPLAY_BLOCK
                                 ? (struct layout_unit_option){true, LAYOUT_UNIT_ZERO}
                                 : (struct layout_unit_option){};
    child.proof = arg1.fifth;
    return (struct child_summary_layout_sides_pair){child, arg1.third};
}

// support.rs:662-675
struct fragment_id_u64_bool_child_summary_tuple support_insert_or_reuse_childless(
    const struct fragment_arena *arena, struct cold_context *cold, struct fragment_id_size_pair_option slot,
    struct node_key_node_info_ref_pair arg3, const struct constraint_space *space,
    struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple solved) {
    struct fragment_id_option reused = cold_context_reuse_slot(cold, arena, slot, arg3, space);
    if (reused.some)
        return (struct fragment_id_u64_bool_child_summary_tuple){
            reused.value, 0, true, support_childless_summary(arg3.second, solved).first};
    struct fragment_id_u64_child_summary_triple published =
        support_publish_childless(arena, cold, arg3, space, solved);
    return (struct fragment_id_u64_bool_child_summary_tuple){published.first, published.second, false,
                                                             published.third};
}

// support.rs:678-685
bool support_is_simple_space(const struct constraint_space *sp) {
    return !sp->fragmentainer.some && !constraint_space_block_measurement_target(sp).some
           && !sp->exclusions.some && writing_equal(sp->writing, (struct writing){})
           && sp->available.at[0].kind != AVAILABLE_MIN_CONTENT
           && sp->available.at[1].kind != AVAILABLE_MIN_CONTENT;
}

// The padding edge `s` of a box as a size, never negative. A length that does not resolve has none.
static struct layout_unit_option support_padding_edge(const struct style_box_style *cs, size_t s,
                                                      const struct constraint_space *space,
                                                      const struct calc_table *calc) {
    struct layout_unit_option value = {};
    enum unit_diagnostic error;
    if (!resolve_length(cs->padding.at[s], space->percent_basis.at[0], calc, &value, &error))
        return (struct layout_unit_option){};
    struct layout_unit length = value.some ? value.value : LAYOUT_UNIT_ZERO;
    return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, length, LAYOUT_UNIT_ZERO)};
}

// support.rs:688-718
static struct layout_unit_option support_simple_stretch_fixed(const struct style_box_style *cs, size_t axis,
                                                              struct layout_unit available_size,
                                                              const struct constraint_space *space,
                                                              const struct calc_table *calc) {
    struct layout_unit border = axis == 0 ? layout_unit_add_add(cs->border.left, cs->border.right)
                                          : layout_unit_add_add(cs->border.top, cs->border.bottom);
    struct layout_unit edges = border;
    if (!resolve_all_zero_edges(&cs->padding)) {
        size_t s0 = axis == 0 ? 3 : 0;
        size_t s1 = axis == 0 ? 1 : 2;
        struct layout_unit_option p0 = support_padding_edge(cs, s0, space, calc);
        if (!p0.some)
            return (struct layout_unit_option){};
        struct layout_unit_option p1 = support_padding_edge(cs, s1, space, calc);
        if (!p1.some)
            return (struct layout_unit_option){};
        edges = layout_unit_add_add(layout_unit_add_add(p0.value, p1.value), border);
    }
    if ((length_value_is_auto(cs->min_size.at[axis]) || length_value_is_zero_px(cs->min_size.at[axis]))
        && length_value_is_auto(cs->max_size.at[axis]))
        return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, available_size, edges)};
    struct layout_unit_x2 limits;
    enum unit_diagnostic error;
    if (!constraint_space_border_limits(space, cs, axis, edges, calc, &limits, &error))
        return (struct layout_unit_option){};
    struct layout_unit clamped = MIN_OF(layout_unit_compare, available_size, limits.at[1]);
    return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, clamped, limits.at[0])};
}

// support.rs:723-779
struct item_geometry_option support_simple_item_geometry(
    struct box_geometry_ref_style_box_style_ref_pair parent, struct style_box_style_ref_bool_pair arg1,
    struct style_align_self_bool_pair_x2 alignments, struct i64_layout_unit_pair_x2 area, bool measure,
    struct layout_unit_definite_pair_option_option measured_x, const struct calc_table *calc) {
    const struct style_box_style *cs = arg1.first;
    if (style_box_style_uses_ratio(cs)) {
        struct item_geometry geometry;
        enum unit_diagnostic error;
        if (!item_geometry_new(parent, arg1, area, measure, calc, &geometry, &error))
            return (struct item_geometry_option){};
        return (struct item_geometry_option){true, geometry};
    }
    struct style_align_self_x2 align;
    struct bool_x2 safe;
    for (size_t i = 0; i < 2; i++) {
        align.at[i] = alignments.at[i].first;
        safe.at[i] = alignments.at[i].second;
    }
    struct layout_unit_option_x2_x2 margin;
    if (resolve_all_zero_edges(&cs->margin)) {
        for (size_t i = 0; i < 2; i++)
            for (size_t j = 0; j < 2; j++)
                margin.at[i].at[j] = (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
    } else {
        struct layout_unit_option_x4 bases;
        for (size_t i = 0; i < 4; i++)
            bases.at[i] = (struct layout_unit_option){true, area.at[0].second};
        struct layout_unit_option_x4 v;
        enum unit_diagnostic error;
        if (!resolve_lengths_4(cs->margin, bases, calc, &v, &error))
            return (struct item_geometry_option){};
        margin = (struct layout_unit_option_x2_x2){{{v.at[3], v.at[1]}, {v.at[0], v.at[2]}}};
    }
    struct layout_unit_x2 size = {{area.at[0].second, area.at[1].second}};
    struct constraint_space space = constraint_space_default();
    space.available =
        (struct available_x2){{{.kind = AVAILABLE_MAX_CONTENT}, {.kind = AVAILABLE_MAX_CONTENT}}};
    space.percent_basis = (struct layout_unit_option_x2){{{true, size.at[0]}, {!measure, size.at[1]}}};
    space.new_formatting_context = true;
    space.writing = (struct writing){};
    space.env = parent.first->env;
    for (size_t axis = 0; axis < (measure ? 1 : 2); axis++) {
        struct layout_unit margin_before =
            margin.at[axis].at[0].some ? margin.at[axis].at[0].value : LAYOUT_UNIT_ZERO;
        struct layout_unit margin_after =
            margin.at[axis].at[1].some ? margin.at[axis].at[1].value : LAYOUT_UNIT_ZERO;
        struct layout_unit avail =
            MAX_OF(layout_unit_compare,
                   layout_unit_sub_sub(layout_unit_sub_sub(size.at[axis], margin_before), margin_after),
                   LAYOUT_UNIT_ZERO);
        if (axis == 0 && measured_x.some) {
            space.fixed.at[0] = measured_x.value;
        } else if ((align.at[axis] == STYLE_ALIGN_SELF_STRETCH || align.at[axis] == STYLE_ALIGN_SELF_NORMAL)
                   && margin.at[axis].at[0].some && margin.at[axis].at[1].some
                   && length_value_is_auto(cs->size.at[axis])) {
            struct layout_unit_option stretch = support_simple_stretch_fixed(cs, axis, avail, &space, calc);
            if (!stretch.some)
                return (struct item_geometry_option){};
            space.fixed.at[axis] = (struct layout_unit_definite_pair_option){true, {stretch.value, {true}}};
        }
        space.available.at[axis] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = avail};
    }
    bool fit_inline = !space.fixed.at[0].some && length_value_is_auto(cs->size.at[0]);
    return (struct item_geometry_option){true,
                                         {
                                             .align = align,
                                             .safe = safe,
                                             .margin = margin,
                                             .space = space,
                                             .origin = {{area.at[0].first, area.at[1].first}},
                                             .size = size,
                                             .fit_inline = fit_inline,
                                         }};
}

// support.rs:784-797
bool support_can_reuse_prebuilt(struct layout_tree_mut_fragment_arena_ref_pair arg0, struct node_key node,
                                const struct node_info *info,
                                struct layout_unit_definite_pair_option probe_fixed_x,
                                const struct constraint_space *final_sp, struct layout_unit nat_h) {
    if (!natural_row_basis_independent(info->deps)
        || !layout_unit_definite_pair_option_equal(probe_fixed_x, final_sp->fixed.at[0]))
        return false;
    struct layout_unit_definite_pair_option fixed_y = final_sp->fixed.at[1];
    if (!fixed_y.some)
        return true;
    return fixed_y.value.second.value && layout_unit_equal(fixed_y.value.first, nat_h)
           && natural_grid_item(arg0.first, arg0.second, node, info->style);
}
