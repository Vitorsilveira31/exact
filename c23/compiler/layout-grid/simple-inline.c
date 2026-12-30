// layout/grid/src/simple_inline.rs
#include "layout-grid.h"

static bool simple_inline_ratio_gives_height(const struct style_box_style *style);

// The line of a child's baseline, at `origin` in the grid's coordinates.
static struct layout_unit simple_inline_baseline_line(int64_t origin, struct baselines child,
                                                      struct layout_unit height, bool last) {
    struct layout_unit_option baseline = baselines_for_alignment(child, last);
    struct layout_unit value = baseline.some ? baseline.value : height;
    return tracks_unit(origin + layout_unit_raw(value));
}

// simple_inline.rs:26-41
void simple_inline_record_baselines(struct baselines *lines, size_t index, struct size_x2 arg2,
                                    int64_t origin, struct layout_unit height, struct baselines child) {
    if (index == arg2.at[0])
        lines->first =
            (struct layout_unit_option){true, simple_inline_baseline_line(origin, child, height, false)};
    if (index == arg2.at[1])
        lines->last =
            (struct layout_unit_option){true, simple_inline_baseline_line(origin, child, height, true)};
}

// simple_inline.rs:44-53
struct layout_unit_x2_option box_geometry_simple_gaps(const struct box_geometry *self,
                                                      const struct style_box_style *style,
                                                      const struct calc_table *calc) {
    if (!self->basis.at[1].some && length_value_reads_basis(style->gap.at[1], calc))
        return (struct layout_unit_x2_option){};
    struct layout_unit_option_x2 gaps = {};
    enum unit_diagnostic error;
    if (!resolve_lengths_2(style->gap, self->basis, calc, &gaps, &error))
        return (struct layout_unit_x2_option){};
    struct layout_unit_x2 out = {};
    for (size_t i = 0; i < 2; i++)
        out.at[i] = MAX_OF(layout_unit_compare, gaps.at[i].some ? gaps.at[i].value : LAYOUT_UNIT_ZERO,
                           LAYOUT_UNIT_ZERO);
    return (struct layout_unit_x2_option){true, out};
}

// simple_inline.rs:55-70
struct tracks_track_option box_geometry_simple_row(const struct box_geometry *self,
                                                   const struct style_box_style *style, size_t row,
                                                   const struct calc_table *calc) {
    size_t rows = style->grid.rows.count;
    struct size_grid_track_size_ref_pair explicit_row = {rows,
                                                         row < rows ? &style->grid.rows.at[row] : nullptr};
    struct tracks_track_bool_pair built = {};
    enum unit_diagnostic error;
    if (!tracks_track_new((int64_t)row, explicit_row, style->grid_container.auto_tracks.at[1],
                          self->basis.at[1], calc, &built, &error))
        return (struct tracks_track_option){};
    struct tracks_track track = built.first;
    bool cyclic = built.second;
    // A fixed maximum can cap a content-based automatic minimum.
    bool auto_auto = track.min.kind == TRACKS_BREADTH_AUTO && track.max.kind == TRACKS_BREADTH_AUTO;
    bool fixed_fits = track.min.kind == TRACKS_BREADTH_FIXED
                      && (track.max.kind == TRACKS_BREADTH_FIXED || track.max.kind == TRACKS_BREADTH_AUTO);
    if ((auto_auto || fixed_fits) && !cyclic)
        return (struct tracks_track_option){true, track};
    return (struct tracks_track_option){};
}

// simple_inline.rs:72-78
bool box_geometry_natural_height_suffices(const struct box_geometry *self, const struct style_box_style *item,
                                          const struct calc_table *calc) {
    // A row in a definite grid can shrink below the natural height when
    // the item's preferred height depends on the row.
    if (!self->basis.at[1].some)
        return true;
    if (style_box_style_automatic_content_minimum(item, 1))
        return true;
    struct layout_unit_option resolved = {};
    enum unit_diagnostic error;
    return resolve_length(item->size.at[1], (struct layout_unit_option){}, calc, &resolved, &error)
           && resolved.some;
}

// simple_inline.rs:83-90
bool simple_inline_plain_item(const struct node_info *info) {
    const struct style_box_style *style = info->style;
    return (style->position == STYLE_POSITION_STATIC || style->position == STYLE_POSITION_RELATIVE)
           && writing_equal(style->writing, (struct writing){}) && !style->block && !info->has_text
           && info->deps.nan_lengths == 0;
}

// Whether the ratio of a leaf gives it a height from a width of its own, and nothing else.
static bool simple_inline_ratio_gives_height(const struct style_box_style *style) {
    return !length_value_is_auto(style->size.at[0]) && !style_box_style_uses_intrinsic_keyword(style, 0)
           && !leaf_sizing_is_replaced(style->leaf_sizing) && length_value_is_auto(style->size.at[1])
           && length_value_is_auto(style->min_size.at[1]) && length_value_is_auto(style->max_size.at[1]);
}

// Whether the item's ratio depends on its row. False when the ratio cannot be read.
static bool simple_inline_row_dependent(const struct style_box_style *style, const struct calc_table *calc,
                                        bool *dependent) {
    struct ratio_aspect_ratio_option ratio = {};
    enum unit_diagnostic error;
    if (!geometry_row_dependent_ratio(style, calc, &ratio, &error))
        return false;
    *dependent = ratio.some;
    return true;
}

// The minimum and maximum width of the grid with the columns `cols` and `gaps` between them, as
// `intrinsic_widths` gives them. None when that fails.
static struct min_max_sizes_option simple_inline_grid_widths(
    const struct intrinsic_input *input, const struct box_geometry *geom, const struct style_box_style *s,
    const struct calc_table *calc, const struct tracks_track_list *cols, int64_t gaps) {
    struct layout_sum min_sum = LAYOUT_SUM_ZERO, max_sum = LAYOUT_SUM_ZERO;
    EACH (t, *cols) {
        min_sum = layout_sum_add_unit(min_sum, t->base);
        max_sum = layout_sum_add_unit(max_sum, tracks_track_limit(t));
    }
    if (input->max_content_only)
        // A lower bound: the minimums were not measured.
        min_sum = layout_sum_from_raw(-gaps);
    struct layout_unit lo = geom->limits.at[0].at[0], hi = geom->limits.at[0].at[1];
    struct layout_unit min_content = layout_unit_add_add(
        MAX_OF(layout_unit_compare,
               MIN_OF(layout_unit_compare, tracks_unit(layout_sum_raw(min_sum) + gaps), hi), lo),
        geom->edges.at[0]);
    struct layout_unit max_content = layout_unit_add_add(
        MAX_OF(layout_unit_compare,
               MIN_OF(layout_unit_compare, tracks_unit(layout_sum_raw(max_sum) + gaps), hi), lo),
        geom->edges.at[0]);
    struct min_max_sizes raw = {min_content, max_content};
    struct min_max_sizes out = {};
    enum unit_diagnostic error;
    if (!box_geometry_intrinsic_widths(geom, s, input, raw, calc, &out, &error))
        return (struct min_max_sizes_option){};
    return (struct min_max_sizes_option){true, out};
}

// simple_inline.rs:112-120
struct item_solvers item_solvers_new(struct cold_context *cold, const struct style_box_style *parent,
                                     bool sizes_columns) {
    struct item_solvers solvers = {};
    solvers.block = cold_context_has_builtin(cold, SOLVER_BLOCK);
    solvers.flex = cold_context_has_builtin(cold, SOLVER_FLEX);
    solvers.leaf = cold_context_has_builtin_leaf(cold);
    solvers.sizes_columns = sizes_columns;
    solvers.default_align = geometry_default_item_alignment(parent);
    return solvers;
}

// simple_inline.rs:124-155
struct bool_bool_pair_option item_solvers_supports(const struct item_solvers *self, struct layout_tree *tree,
                                                   struct node_key node, const struct node_info *info) {
    const struct style_box_style *style = info->style;
    bool has_kids = info->children.count != 0;
    bool is_leaf = !has_kids && info->has_leaf;
    bool solver;
    switch (style->display) {
    case STYLE_DISPLAY_BLOCK:
        solver = self->block;
        break;
    case STYLE_DISPLAY_FLEX:
        solver = self->flex;
        break;
    case STYLE_DISPLAY_GRID:
    case STYLE_DISPLAY_GRID_LANES:
        solver = true;
        break;
    default:
        return (struct bool_bool_pair_option){};
    }
    bool supported;
    if (has_kids) {
        supported = solver && !info->has_leaf;
    } else if (is_leaf) {
        supported = self->leaf
                    && (!style_box_style_uses_ratio(style) || simple_inline_ratio_gives_height(style))
                    && !tree->text_style(tree->self, node)->properties.some;
        if (supported) {
            struct measure_leaf_mut_option source = tree->leaf_source(tree->self, node);
            supported = source.some && source.value && simple_is_simple_leaf(style, source.value);
        }
    } else {
        supported = solver && (!style_box_style_uses_ratio(style) || style->display == STYLE_DISPLAY_BLOCK)
                    && !cold_child_childless_needs_tracks(style);
    }
    if (supported && resolve_non_scrolling_overflow(style))
        return (struct bool_bool_pair_option){true, {has_kids, is_leaf}};
    return (struct bool_bool_pair_option){};
}

// simple_inline.rs:158-197
struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option item_solvers_eligible(
    const struct item_solvers *self, struct layout_tree_mut_fragment_arena_ref_pair arg1,
    const struct style_box_style *parent, const struct calc_table *calc, struct node_key node,
    const struct node_info *info) {
    const struct style_box_style *style = info->style;
    if (!simple_inline_plain_item(info) || style->grid_container.projected_subgrid
        || style_box_style_uses_intrinsic_keyword(style, 0) || style_box_style_has_intrinsic_bounds(style, 1))
        return (struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option){};
    if (self->sizes_columns || length_value_is_auto(style->size.at[0])) {
        bool dependent = false;
        if (!simple_inline_row_dependent(style, calc, &dependent) || dependent)
            return (struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option){};
    }
    if (info->hints.intrinsic_depends_on_block != 0
        && natural_stretches_a_ratio(arg1.first, arg1.second, node, false))
        return (struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option){};
    struct bool_bool_pair_option solved = item_solvers_supports(self, arg1.first, node, info);
    if (!solved.some)
        return (struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option){};
    struct grid_alignment unset = grid_alignment_default();
    struct style_align_self_bool_pair_x2 alignments = {};
    if (grid_alignment_equal(style->grid_item.justify_self, unset)
        && grid_alignment_equal(style->grid_item.align_self, unset)
        && style->align_self == STYLE_ALIGN_SELF_AUTO) {
        alignments = self->default_align;
    } else {
        alignments.at[0] = geometry_item_alignment(parent, style, 0);
        alignments.at[1] = geometry_item_alignment(parent, style, 1);
    }
    for (size_t i = 0; i < 2; i++) {
        enum style_align_self align = alignments.at[i].first;
        if (align == STYLE_ALIGN_SELF_BASELINE || align == STYLE_ALIGN_SELF_LAST_BASELINE)
            return (struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option){};
    }
    return (struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option){true,
                                                                             {solved.value, alignments}};
}

// simple_inline.rs:201-314
struct frame_answer_layout_refusal_result_option simple_inline_try_answer_cold_grid_intrinsic(
    const struct intrinsic_input *input, const struct step_context *ctx, const struct style_box_style *s,
    struct node_key_list kids, const struct box_geometry *geom, const struct calc_table *calc,
    struct layout_unit enough, struct cold_context *cold, struct job_budget *budget) {
    if (cold_context_recording_obs(cold) || !writing_equal(input->writing, (struct writing){})
        || input->orthogonal_flow || geom->basis.at[0].some || length_value_reads_basis(s->gap.at[0], calc))
        return (struct frame_answer_layout_refusal_result_option){};
    struct layout_unit_option gap = {};
    enum unit_diagnostic gap_error;
    if (!resolve_length(s->gap.at[0], (struct layout_unit_option){}, calc, &gap, &gap_error))
        return (struct frame_answer_layout_refusal_result_option){};
    struct layout_unit col_gap =
        MAX_OF(layout_unit_compare, gap.some ? gap.value : LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO);
    struct grid_track_size_list columns = support_grid_columns(s);
    size_t ncols = columns.count;
    struct tracks_track_list col_tracks = {};
    for (size_t c = 0; c < ncols; c++)
        PUSH(&col_tracks, tracks_track_collapsed());
    struct bool_bool_pair_option init =
        support_init_simple_cols(columns, (struct layout_unit_option){}, calc, &col_tracks);
    if (!init.some)
        return (struct frame_answer_layout_refusal_result_option){};
    bool any_auto_col = init.value.second;
    struct layout_unit hi = geom->limits.at[0].at[1];
    int64_t gaps = (int64_t)layout_unit_raw(col_gap) * (int64_t)(ncols ? ncols - 1 : 0);
    struct layout_unit room = layout_unit_sub_sub(enough, geom->edges.at[0]);
    struct layout_unit first = enough;
    if (!layout_unit_equal(enough, LAYOUT_UNIT_MIN) && !layout_unit_equal(enough, LAYOUT_UNIT_MAX)) {
        // Content that is wider than the greatest width does not widen the box.
        struct layout_unit_option only = support_room_for_only_column(col_tracks, col_gap, room);
        first = (only.some && layout_unit_compare(hi, room) > 0) ? only.value : LAYOUT_UNIT_MAX;
    }
    bool ask_again = layout_unit_equal(first, LAYOUT_UNIT_MAX) && any_auto_col;
    struct placer placer = placer_new(s, ncols, kids.count);
    size_t item_len = 0;
    EACH (ch, kids) {
        struct node_info cinfo = ctx->tree->node_info(ctx->tree->self, *ch);
        const struct style_box_style *cs = cinfo.style;
        if (cs->display == STYLE_DISPLAY_NONE)
            continue;
        // A table is at least as wide as its cells, whatever its own width.
        if (!simple_inline_plain_item(&cinfo) || cs->order != 0 || cs->display == STYLE_DISPLAY_TABLE
            || cs->grid_container.projected_subgrid || style_box_style_uses_intrinsic_keyword(cs, 0)
            || (leaf_sizing_is_replaced(cs->leaf_sizing) && !style_box_style_has_given_sizes(cs)))
            return (struct frame_answer_layout_refusal_result_option){};
        bool dependent = false;
        if (!simple_inline_row_dependent(cs, calc, &dependent) || dependent)
            return (struct frame_answer_layout_refusal_result_option){};
        enum style_align_self align = geometry_item_alignment(s, cs, 0).first;
        if (align == STYLE_ALIGN_SELF_BASELINE || align == STYLE_ALIGN_SELF_LAST_BASELINE)
            return (struct frame_answer_layout_refusal_result_option){};
        struct size_size_size_triple_option next = placer_next(&placer, &cs->grid_item);
        if (!next.some)
            return (struct frame_answer_layout_refusal_result_option){};
        size_t col_start = next.value.second, col_end = next.value.third;
        if (any_auto_col) {
            struct tracks_track_list span = SUBLIST(col_tracks, col_start, col_end);
            if (!support_accumulate_simple_col(ctx, *ch, cs, input->env, first, cold, budget, &span).some)
                return (struct frame_answer_layout_refusal_result_option){};
        }
        item_len++;
        if (ask_again && col_end == ncols) {
            struct min_max_sizes_option w =
                simple_inline_grid_widths(input, geom, s, calc, &col_tracks, gaps);
            if (!w.some)
                return (struct frame_answer_layout_refusal_result_option){};
            if (layout_unit_compare(w.value.min_content, enough) > 0)
                break;
        }
    }
    if (item_len == 0)
        return (struct frame_answer_layout_refusal_result_option){};
    struct min_max_sizes_option widths = simple_inline_grid_widths(input, geom, s, calc, &col_tracks, gaps);
    if (!widths.some)
        return (struct frame_answer_layout_refusal_result_option){};
    // The count is taken as u32 with saturating arithmetic, as `saturating_mul` and `saturating_add` do.
    uint64_t units = (uint64_t)(uint32_t)item_len * 3 + 3;
    job_budget_charge(budget, units > UINT32_MAX ? UINT32_MAX : (uint32_t)units);
    if (ask_again && layout_unit_compare(widths.value.min_content, enough) > 0)
        return simple_inline_try_answer_cold_grid_intrinsic(input, ctx, s, kids, geom, calc, LAYOUT_UNIT_MIN,
                                                            cold, budget);
    struct frame_answer answer = {.kind = FRAME_ANSWER_INTRINSIC, .intrinsic = widths.value};
    return (struct frame_answer_layout_refusal_result_option){.some = true,
                                                              .value = {.ok = true, .value = answer}};
}
