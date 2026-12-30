// layout/grid/src/geometry.rs
#include "layout-grid.h"

// An `Option<(bool, LayoutUnit)>`: whether the baseline is at the end, and its distance.
struct end_distance_option {
    bool some;
    struct bool_layout_unit_pair value;
};

// `Option::unwrap_or_default` of a layout unit.
static struct layout_unit option_unit_or_zero(struct layout_unit_option option) {
    return option.some ? option.value : (struct layout_unit){};
}

// The sharing end of an item's baseline: `Some(false)` for a first baseline, `Some(true)` for a last
// one, and `None` for any other alignment.
static struct bool_option baseline_share_end(const struct step_context *ctx,
                                             const struct style_box_style *parent, struct placement_item item,
                                             size_t axis) {
    switch (geometry_item_alignment(parent, ctx->tree->style(ctx->tree->self, item.node), axis).first) {
    case STYLE_ALIGN_SELF_BASELINE:
        return (struct bool_option){true, false};
    case STYLE_ALIGN_SELF_LAST_BASELINE:
        return (struct bool_option){true, true};
    default:
        return (struct bool_option){};
    }
}

static bool reads_block_intrinsic(const struct step_context *ctx, struct node_key node) {
    return ctx->tree->hints(ctx->tree->self, node).intrinsic_depends_on_block != 0;
}

// The baseline of an item measured at an outer size, with the margin on its side: whether the
// baseline is at the end, and the distance to it.
static struct end_distance_option review_ratio_distance(const struct item_geometry *area,
                                                        const struct box_geometry *parent,
                                                        struct layout_unit_x2 margins,
                                                        struct layout_unit outer) {
    struct layout_unit size = layout_unit_sub_sub(layout_unit_sub_sub(outer, margins.at[0]), margins.at[1]);
    struct layout_unit_bool_pair_option baseline =
        item_geometry_baseline(area, parent, 0, size, (struct baselines){});
    if (!baseline.some)
        return (struct end_distance_option){};
    bool end = baseline.value.second;
    struct layout_unit distance =
        end ? layout_unit_sub_sub(size, baseline.value.first) : baseline.value.first;
    return (struct end_distance_option){true, {end, layout_unit_add_add(distance, margins.at[end])}};
}

// geometry.rs:1068-1086
bool grid_frame_excludes_baseline(const struct grid_frame *self, const struct style_box_style *style,
                                  struct size_x2 arg2, struct size_range tracks, struct baselines lines,
                                  bool last, const struct calc_table *calc) {
    size_t axis = arg2.at[0], child_axis = arg2.at[1];
    bool depends = geometry_depends_on_area(style->size.at[child_axis], calc)
                   || geometry_depends_on_area(style->min_size.at[child_axis], calc)
                   || geometry_depends_on_area(style->max_size.at[child_axis], calc);
    return self->lanes == nullptr && (child_axis == 0 || !baselines_for_alignment(lines, last).some)
           && depends && axis_sizing_intrinsic_or_flexible(&self->axes.at[axis].value, tracks);
}

// geometry.rs:1090-1131
bool grid_frame_moves_baseline(struct grid_frame *self, const struct step_context *ctx,
                               struct placement_item item, size_t axis) {
    const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
    struct bool_option shares_item = baseline_share_end(ctx, parent, item, axis);
    if (!shares_item.some)
        return false;
    bool end = shares_item.value;
    struct axis_sizing *sizing = &self->axes.at[axis].value;
    if (!sizing->sized_baselines.some) {
        size_t count = sizing->tracks.count;
        struct bool_x2 *cells = allocate(count * sizeof *cells);
        struct bool_x2_list sized = {cells, (uint32_t)count, (uint32_t)count};
        EACH (other, self->placement.value.items) {
            struct bool_option shares_other = baseline_share_end(ctx, parent, *other, axis);
            if (!shares_other.some)
                continue;
            struct size_range tracks = grid_frame_sizing_range(self, *other, axis);
            if (axis_sizing_contribution_need(sizing, tracks) == CONTRIBUTION_NEED_NONE)
                continue;
            struct size_range span_range = grid_frame_range(self, *other, axis);
            size_t span = span_range.end > span_range.start ? span_range.end - span_range.start : 0;
            for (size_t start = tracks.start; start <= tracks.end - span; start++) {
                size_t track =
                    sizing_sharing_track((struct size_range){start, start + span}, shares_other.value);
                sized.at[track].at[shares_other.value] = true;
            }
        }
        sizing->sized_baselines = (struct bool_x2_list_option){true, sized};
    }
    size_t track = sizing_sharing_track(grid_frame_range(self, item, axis), end);
    return sizing->sized_baselines.value.at[track].at[end];
}

// geometry.rs:1133-1171
bool grid_frame_layout_geometry(struct grid_frame *self, const struct step_context *ctx,
                                struct placement_item item, size_t index, struct item_geometry *out,
                                enum unit_diagnostic *error) {
    struct item_geometry geometry = {};
    TRY(grid_frame_item_geometry(self, ctx, item, (struct size_option){}, &geometry, error));
    struct layout_unit_definite_pair_option *fixed = &geometry.space.fixed.at[1];
    if (fixed->some)
        fixed->value.second.value |= grid_frame_table_grows_cell(self, item.node, fixed->value.first);
    const struct inline_contribution *column = grid_frame_next_column(self, index);
    if (!geometry.space.orthogonal_flow || item_geometry_baseline_preference(&geometry, 1).some) {
        *out = geometry;
        return true;
    }
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    if (column && column->input.kind == COLUMN_INPUT_ROW_FIT) {
        if (layout_unit_equal(column->input.row_fit.row, geometry.size.at[1]))
            TRY(item_geometry_keep_review_fit(&geometry, style, column->input.row_fit.inline_, calc, error));
    } else if (item_geometry_baseline_preference(&geometry, 0).some
               && geometry_orthogonal_stretch(style, geometry.align.at[1], geometry.margin.at[1])
               && geometry_orthogonal_fit_reads_edges(style, calc)
               && layout_unit_option_equal(
                   axis_sizing_fixed_maximum(&self->axes.at[1].value, grid_frame_range(self, item, 1)),
                   (struct layout_unit_option){true, geometry.size.at[1]})) {
        // Fixed columns skip contribution measurement. A baseline item
        // still fits the row with cyclic edges before the column is known.
        struct item_geometry fit = {};
        TRY(grid_frame_item_geometry(self, ctx, item, (struct size_option){true, 0}, &fit, error));
        geometry.space.percent_basis.at[1] = (struct layout_unit_option){};
        geometry.space.available.at[0] = fit.space.available.at[0];
        geometry.space.fixed.at[0] = fit.space.fixed.at[0];
        geometry.space.stretch_fit.at[0] = fit.space.stretch_fit.at[0];
    }
    *out = geometry;
    return true;
}

// geometry.rs:1173-1227
bool grid_frame_orthogonal_column(const struct grid_frame *self, const struct step_context *ctx,
                                  struct placement_item item,
                                  struct contribution_probe_question_kind_pair *out,
                                  enum unit_diagnostic *error) {
    const struct box_geometry *parent = &self->geometry.value;
    const struct style_box_style *child = ctx->tree->style(ctx->tree->self, item.node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct ratio_aspect_ratio_option ratio = {};
    TRY(ratio_aspect_ratio_preferred(child->aspect_ratio, &ratio, error));
    struct layout_unit_option block_size = {};
    TRY(resolve_length(child->size.at[1], (struct layout_unit_option){}, calc, &block_size, error));
    bool definite_block = block_size.some;
    const struct axis_sizing *rows = &self->axes.at[1].value;
    struct size_range span = grid_frame_range(self, item, 1);
    struct layout_unit_option row = {};
    if (self->phase.kind == LAYOUT_GRID_PHASE_REVIEW_INLINE)
        row = (struct layout_unit_option){true, axis_sizing_review_extent(rows, span)};
    else
        row = axis_sizing_fixed_maximum(rows, span);
    struct layout_unit_option_x4 margin_bases = {};
    TRY(resolve_lengths_4(child->margin,
                          (struct layout_unit_option_x4){{{true, LAYOUT_UNIT_ZERO},
                                                          {true, LAYOUT_UNIT_ZERO},
                                                          {true, LAYOUT_UNIT_ZERO},
                                                          {true, LAYOUT_UNIT_ZERO}}},
                          calc, &margin_bases, error));
    struct layout_unit_option_x2 edges =
        geometry_logical_edges_layout_unit_option(parent->writing, margin_bases).at[1];
    struct layout_unit_option before = edges.at[0], after = edges.at[1];
    struct layout_unit_option offer = {};
    if (row.some) {
        struct layout_unit inner = layout_unit_sub_sub(
            layout_unit_sub_sub(row.value, option_unit_or_zero(before)), option_unit_or_zero(after));
        offer = (struct layout_unit_option){true, MAX_OF(layout_unit_compare, inner, LAYOUT_UNIT_ZERO)};
    }
    enum style_align_self align =
        geometry_item_alignment(ctx->tree->style(ctx->tree->self, ctx->node), child, 1).first;
    bool stretch =
        length_value_is_auto(child->size.at[0])
        && geometry_orthogonal_stretch(child, align, (struct layout_unit_option_x2){{before, after}})
        && (align != STYLE_ALIGN_SELF_NORMAL || !ratio.some || !definite_block);
    struct constraint_space space = constraint_space_default();
    space.available.at[0] = offer.some
                                ? (struct available){.kind = AVAILABLE_DEFINITE, .definite = offer.value}
                                : (struct available){.kind = AVAILABLE_MAX_CONTENT};
    space.available.at[1] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    space.percent_basis = (struct layout_unit_option_x2){{row, {}}};
    space.orthogonal_flow = true;
    space.new_formatting_context = true;
    space.writing = child->writing;
    space.env = parent->env;
    if (offer.some && stretch) {
        struct layout_unit_x2 boxed = {};
        TRY(resolve_box_edges(child, constraint_space_padding_basis(&space), calc, &boxed, error));
        struct layout_unit_x2 limits = {};
        TRY(constraint_space_border_limits(&space, child, 0, boxed.at[0], calc, &limits, error));
        struct layout_unit fitted = MIN_OF(layout_unit_compare, offer.value, limits.at[1]);
        fitted = MAX_OF(layout_unit_compare, fitted, limits.at[0]);
        space.fixed.at[0] = (struct layout_unit_definite_pair_option){true, {fitted, {true}}};
    }
    if (ratio.some && !definite_block && !leaf_sizing_is_replaced(child->leaf_sizing)) {
        struct intrinsic_input input =
            geometry_inline_content(&space, ctx->tree->epoch(ctx->tree->self, item.node));
        out->first = (struct contribution_probe){.kind = CONTRIBUTION_PROBE_RATIO_COLUMN,
                                                 .ratio_column = {ratio.value, space}};
        out->second = (struct question_kind){.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input};
    } else {
        out->first = (struct contribution_probe){.kind = CONTRIBUTION_PROBE_COLUMN};
        out->second = (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space};
    }
    return true;
}

// geometry.rs:1229-1241
bool grid_frame_column_uses_content(const struct grid_frame *self, struct placement_item item) {
    struct size_range span = grid_frame_range(self, item, 0);
    const struct axis_sizing *columns = &self->axes.at[0].value;
    bool shares_flex = axis_sizing_shares_flexible(columns, span);
    enum contribution_need need = axis_sizing_contribution_need(columns, span);
    if (need == CONTRIBUTION_NEED_NONE)
        return false;
    if (need == CONTRIBUTION_NEED_FULL && !shares_flex)
        return true;
    struct contribution first = self->inline_contributions.at[self->index].second.initial;
    return first.specified_size || (first.cap_automatic_minimum && !shares_flex);
}

// geometry.rs:1243-1268
struct column_input grid_frame_review_row_fit(const struct grid_frame *self, struct placement_item item,
                                              struct layout_unit initial,
                                              struct layout_unit_option intrinsic_row,
                                              struct layout_unit inline_) {
    const struct axis_sizing *rows = &self->axes.at[1].value;
    struct size_range span = grid_frame_range(self, item, 1);
    struct layout_unit row = axis_sizing_area(rows, span).second;
    bool uses_content = grid_frame_column_uses_content(self, item);
    bool fixed_row = layout_unit_option_equal(axis_sizing_fixed_maximum(rows, span),
                                              (struct layout_unit_option){true, row});
    // A fixed row can supply a fit even to a column whose maximum
    // becomes definite only after intrinsic sizing. Refit other rows
    // when fitting the grid left their extent unchanged.
    bool keep;
    if (fixed_row)
        keep = uses_content || intrinsic_row.some;
    else
        keep = uses_content && !layout_unit_equal(initial, inline_)
               && !layout_unit_option_equal(intrinsic_row, (struct layout_unit_option){true, row});
    if (keep)
        return (struct column_input){.kind = COLUMN_INPUT_ROW_FIT, .row_fit = {row, inline_}};
    return (struct column_input){.kind = COLUMN_INPUT_REMEASURE};
}

// geometry.rs:1272-1315
bool grid_frame_review_ratio_column(struct grid_frame *self, const struct step_context *ctx,
                                    struct placement_item item, struct min_max_sizes content,
                                    enum unit_diagnostic *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct ratio_aspect_ratio_option ratio = {};
    TRY(geometry_row_dependent_ratio(style, calc, &ratio, error));
    if (!ratio.some)
        return true;
    const struct style_box_style *grid = ctx->tree->style(ctx->tree->self, ctx->node);
    bool stretches = style_box_style_uses_stretch(style, 1) || geometry_block_reads_row(grid, style, calc);
    bool reads_row = stretches || length_value_is_auto_or_intrinsic(style->size.at[1]);
    struct item_geometry area = {};
    TRY(grid_frame_item_geometry(self, ctx, item, (struct size_option){true, 0}, &area, error));
    struct layout_unit_x2 edges = {};
    TRY(resolve_box_edges(style, constraint_space_padding_basis(&area.space), calc, &edges, error));
    const struct box_geometry *parent = &self->geometry.value;
    struct layout_unit_x2 margins = {
        {option_unit_or_zero(area.margin.at[0].at[0]), option_unit_or_zero(area.margin.at[0].at[1])}};
    struct contribution initial = self->inline_contributions.at[self->index].second.initial;
    struct contribution contribution = initial;
    struct min_max_sizes sizes = {};
    TRY(geometry_ratio_column_sizes(style, ratio.value, edges, content, &area, calc, &sizes, error));
    contribution.min_content =
        layout_unit_add_add(layout_unit_add_add(sizes.min_content, margins.at[0]), margins.at[1]);
    contribution.max_content =
        layout_unit_add_add(layout_unit_add_add(sizes.max_content, margins.at[0]), margins.at[1]);
    if (initial.cap_automatic_minimum)
        contribution.minimum = contribution.min_content;
    if (initial.specified_size || length_value_is_intrinsic_keyword(style->min_size.at[0])) {
        contribution.minimum = contribution.min_content;
        contribution.explicit_minimum = contribution.min_content;
    }
    if (contribution.baseline.some) {
        struct end_distance_option min_distance =
            review_ratio_distance(&area, parent, margins, contribution.min_content);
        struct end_distance_option max_distance =
            review_ratio_distance(&area, parent, margins, contribution.max_content);
        contribution.baseline = (struct bool_layout_unit_x2_pair_option){};
        if (min_distance.some && max_distance.some)
            contribution.baseline = (struct bool_layout_unit_x2_pair_option){
                true, {min_distance.value.first, {{min_distance.value.second, max_distance.value.second}}}};
    }
    grid_frame_revise_column(self, item, contribution, reads_row, stretches);
    return true;
}

// geometry.rs:1317-1334
bool grid_frame_orthogonal_row_content(const struct grid_frame *self, const struct step_context *ctx,
                                       struct placement_item item, struct layout_unit_x2 edges,
                                       struct min_max_sizes content, struct min_max_sizes *out,
                                       enum unit_diagnostic *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
    if (!leaf_sizing_is_replaced(style->leaf_sizing)) {
        struct ratio_aspect_ratio_option ratio = {};
        TRY(ratio_aspect_ratio_preferred(style->aspect_ratio, &ratio, error));
        if (ratio.some) {
            struct item_geometry area = {};
            TRY(grid_frame_item_geometry(self, ctx, item, (struct size_option){true, 1}, &area, error));
            struct inline_transfer transfer = {};
            TRY(item_geometry_inline_transfer(&area, style, ratio.value, edges, 0,
                                              ctx->tree->calc_table(ctx->tree->self), &transfer, error));
            *out = inline_transfer_apply(&transfer, content);
            return true;
        }
    }
    *out = content;
    return true;
}

// geometry.rs:1337-1341
bool geometry_block_reads_percentage(const struct style_box_style *style, const struct calc_table *calc) {
    return length_value_reads_basis(style->size.at[1], calc)
           || length_value_reads_basis(style->min_size.at[1], calc)
           || length_value_reads_basis(style->max_size.at[1], calc);
}

// geometry.rs:1345-1358
bool geometry_holds_row_dependent(const struct step_context *ctx, struct placement_item item) {
    if (!reads_block_intrinsic(ctx, item.node))
        return false;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct node_key_list children = ctx->tree->children(ctx->tree->self, item.node);
    EACH (child, children) {
        const struct style_box_style *inner = ctx->tree->style(ctx->tree->self, *child);
        if ((!style->aspect_ratio.some || reads_block_intrinsic(ctx, *child))
            && (style->display != STYLE_DISPLAY_BLOCK || style->block != nullptr
                || geometry_block_reads_percentage(inner, calc) || style_box_style_uses_stretch(inner, 1)))
            return true;
    }
    return false;
}

// geometry.rs:1361-1366
bool geometry_block_reads_row(const struct style_box_style *grid, const struct style_box_style *style,
                              const struct calc_table *calc) {
    if (geometry_block_reads_percentage(style, calc))
        return true;
    struct length_value_x2 margin = geometry_logical_edges_length_value(grid->writing, style->margin).at[1];
    return length_value_is_auto(style->size.at[1])
           && geometry_item_alignment(grid, style, 1).first == STYLE_ALIGN_SELF_STRETCH
           && !(length_value_is_auto(margin.at[0]) || length_value_is_auto(margin.at[1]));
}

// geometry.rs:1368-1380
bool geometry_row_dependent_ratio(const struct style_box_style *style, const struct calc_table *calc,
                                  struct ratio_aspect_ratio_option *out, enum unit_diagnostic *error) {
    *out = (struct ratio_aspect_ratio_option){};
    if (leaf_sizing_is_replaced(style->leaf_sizing))
        return true;
    struct ratio_aspect_ratio_option preferred = {};
    TRY(ratio_aspect_ratio_preferred(style->aspect_ratio, &preferred, error));
    if (preferred.some
        && (length_value_is_auto_or_intrinsic(style->size.at[0])
            || geometry_depends_on_area(style->size.at[0], calc)
            || style_box_style_has_intrinsic_bounds(style, 0)))
        *out = preferred;
    return true;
}
