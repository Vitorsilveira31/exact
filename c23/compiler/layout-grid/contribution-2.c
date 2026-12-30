// layout/grid/src/contribution.rs
#include "layout-grid.h"

static struct layout_unit outer_size(const struct style_box_style *style, size_t axis,
                                     struct layout_unit edges, struct layout_unit value) {
    return style_box_style_specified_border_size(style, value, axis, edges);
}

static struct layout_unit_option outer_option(const struct style_box_style *style, size_t axis,
                                              struct layout_unit edges, struct layout_unit_option value) {
    if (!value.some)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, outer_size(style, axis, edges, value.value)};
}

// contribution.rs:245-537
bool grid_frame_advance_contribution(struct grid_frame *self, const struct step_context *ctx, size_t index,
                                     struct contribution_probe probe, struct frame_answer answer,
                                     struct frame_step_option *out, enum unit_diagnostic *error) {
    size_t axis = probe.kind == CONTRIBUTION_PROBE_ROW ? 1 : 0;
    struct placement_item item = grid_frame_item(self, index);
    const struct box_geometry *parent = &self->geometry.value;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
    bool caption = style->part.some && style->part.value == BOX_PART_TABLE_CAPTION;
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_unit_option inline_basis = {};
    if (axis != 0) {
        struct layout_unit width =
            axis_sizing_area(&self->axes.at[0].value, grid_frame_range(self, item, 0)).second;
        inline_basis = (struct layout_unit_option){
            true, caption ? layout_unit_add_add(width, parent->edges.at[0]) : width};
    }
    struct layout_unit_x4 margin_edges;
    TRY(resolve_signed_edges(&style->margin, inline_basis, calc, &margin_edges, error));
    struct layout_unit_x2 margin = geometry_logical_edges_layout_unit(parent->writing, margin_edges).at[axis];
    struct layout_unit margins = layout_unit_add_add(margin.at[0], margin.at[1]);
    if (caption)
        margins = layout_unit_sub_sub(margins, grid_frame_caption_extra(self, item, axis));
    bool orthogonal = types_writing_mode_is_vertical(parent->writing.mode)
                      != types_writing_mode_is_vertical(style->writing.mode);
    struct layout_unit_x2 axis_edges;
    TRY(resolve_box_edges(style, inline_basis, calc, &axis_edges, error));
    struct min_max_sizes content = {};
    struct baselines_option measured_baseline = {};
    struct layout_unit_option orthogonal_inline = {};
    if (answer.kind == FRAME_ANSWER_INTRINSIC) {
        struct min_max_sizes intrinsic_sizes = answer.intrinsic;
        if (probe.kind == CONTRIBUTION_PROBE_RATIO_COLUMN) {
            struct ratio_aspect_ratio ratio = probe.ratio_column.first;
            struct constraint_space space = probe.ratio_column.second;
            struct layout_unit inline_size;
            TRY(geometry_ratio_column_inline(style, &space, intrinsic_sizes, axis_edges, calc, &inline_size,
                                             error));
            if (length_value_is_auto_or_intrinsic(style->size.at[1])
                && style_box_style_ratio_can_grow_to_content(style, 1)) {
                // The ratio supplies a floor. Measure the block contents
                // at the fitted inline size in case they need more room.
                space.fixed.at[0] = (struct layout_unit_definite_pair_option){true, {inline_size, {true}}};
                space.ignore_own_bounds.at[0] = true;
                space.ignore_own_size.at[0] = true;
                self->pending = (struct layout_grid_pending_option){
                    true,
                    {.kind = LAYOUT_GRID_PENDING_CONTRIBUTION,
                     .contribution = {index, {.kind = CONTRIBUTION_PROBE_COLUMN}}}};
                *out = (struct frame_step_option){
                    true, grid_frame_child_question(
                              ctx, item.node,
                              (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space})};
                return true;
            }
            struct layout_unit size =
                style_box_style_transfer_border_size(style, ratio, axis_edges, 1, inline_size);
            content = min_max_sizes_fixed(size);
            orthogonal_inline = (struct layout_unit_option){true, inline_size};
        } else if (axis == 0 && grid_frame_reads_max_content_alone(self, ctx, item)) {
            // The minimum was not asked for: 0 or exact, it says nothing.
            content = min_max_sizes_fixed(intrinsic_sizes.max_content);
        } else {
            content = intrinsic_sizes;
        }
    } else {
        const struct fragment *fragment = fragment_arena_borrow(ctx->arena, answer.layout);
        enum height_proof proof = fragment->proof;
        struct layout_size f_size = fragment->size;
        struct baselines f_baselines = fragment->baselines;
        bool can_reuse = proof != HEIGHT_PROOF_UNPROVED && !out_of_flows_deref(&fragment->out_of_flow).count
                         && (!fragment->scroll || resolve_non_scrolling_overflow(style));
        self->measured_block &= proof != HEIGHT_PROOF_UNPROVED;
        if (probe.kind == CONTRIBUTION_PROBE_ROW && probe.row.some && can_reuse) {
            if (!self->row_measured.count) {
                uint32_t count = self->placement.value.items.count;
                for (uint32_t i = 0; i < count; i++)
                    PUSH(&self->row_measured, (struct row_measured_option){});
            }
            fragment_arena_retain(ctx->arena, answer.layout);
            self->row_measured.at[index] =
                (struct row_measured_option){true, {answer.layout, probe.row.value}};
        }
        struct layout_unit_x2 measured = types_logical_size(parent->writing, f_size);
        struct layout_unit size = measured.at[axis];
        // A row-dependent height contributes the fitted width through
        // the ratio. A table grows to fit taller cells instead.
        if (axis == 1 && !orthogonal && style->display != STYLE_DISPLAY_TABLE
            && !leaf_sizing_is_replaced(style->leaf_sizing)
            && geometry_depends_on_area(style->size.at[1], calc)) {
            struct ratio_aspect_ratio_option ratio;
            TRY(ratio_aspect_ratio_preferred(style->aspect_ratio, &ratio, error));
            if (ratio.some)
                size =
                    style_box_style_transfer_border_size(style, ratio.value, axis_edges, 1, measured.at[0]);
        }
        content = min_max_sizes_fixed(size);
        measured_baseline = (struct baselines_option){true, f_baselines};
        orthogonal_inline = (struct layout_unit_option){axis == 0 && orthogonal, measured.at[1]};
    }
    size_t child_axis = axis ^ (size_t)orthogonal;
    struct ratio_aspect_ratio_option column_ratio = {};
    if (axis == 0 && !orthogonal)
        TRY(geometry_row_dependent_ratio(style, calc, &column_ratio, error));
    bool reviews = self->phase.kind == LAYOUT_GRID_PHASE_REVIEW_INLINE;
    if (reviews && column_ratio.some) {
        TRY(grid_frame_review_ratio_column(self, ctx, item, content, error));
        self->index++;
        *out = (struct frame_step_option){};
        return true;
    }
    struct layout_unit_option preferred;
    TRY(resolve_length(style->size.at[child_axis], (struct layout_unit_option){}, calc, &preferred, error));
    struct layout_unit edges = axis_edges.at[child_axis];
    struct layout_unit_option min_value;
    TRY(resolve_minimum(style->min_size.at[child_axis], (struct layout_unit_option){}, calc, &min_value,
                        error));
    struct layout_unit min_bound =
        min_value.some ? outer_size(style, child_axis, edges, min_value.value) : edges;
    struct layout_unit_option max_value;
    TRY(resolve_length(style->max_size.at[child_axis], (struct layout_unit_option){}, calc, &max_value,
                       error));
    struct layout_unit max_bound =
        max_value.some ? outer_size(style, child_axis, edges, max_value.value) : LAYOUT_UNIT_MAX;
    struct layout_unit_x2 limits = {min_bound, max_bound};
    // A replaced item's cyclic percentage can shrink its min-content
    // contribution to the independent minimum. Its max-content size
    // still uses the natural dimensions (CSS Sizing 3 §5.2.2).
    bool shrinks = child_axis == 0 && leaf_sizing_is_replaced(style->leaf_sizing)
                   && (length_value_reads_basis(style->size.at[0], calc)
                       || length_value_reads_basis(style->max_size.at[0], calc));
    struct min_max_sizes sized = {};
    if (axis == 1 && orthogonal) {
        struct min_max_sizes row_content;
        TRY(grid_frame_orthogonal_row_content(self, ctx, item, axis_edges, content, &row_content, error));
        struct layout_unit_x2 row_limits =
            min_max_sizes_inline_limits(row_content, style, limits, (struct layout_unit_option){}, false);
        sized = min_max_sizes_constrained(row_content, row_limits,
                                          length_value_intrinsic_keyword(style->size.at[0]),
                                          outer_option(style, child_axis, edges, preferred));
        if (shrinks) {
            sized.min_content = row_limits.at[0];
        } else if (parent->basis.at[1].some) {
            struct layout_unit block = parent->basis.at[1].value;
            sized.max_content =
                MAX_OF(layout_unit_compare,
                       MIN_OF(layout_unit_compare, sized.max_content, layout_unit_sub_sub(block, margins)),
                       sized.min_content);
        }
    } else if (column_ratio.some) {
        struct item_geometry area = {};
        bool has_area = false;
        struct layout_unit_option known_row = grid_frame_known_area_height(self, item);
        if (known_row.some) {
            struct i64_layout_unit_pair_x2 row_area = {{{0, LAYOUT_UNIT_ZERO}, {0, known_row.value}}};
            TRY(item_geometry_with_block_basis(
                (struct box_geometry_ref_style_box_style_ref_pair){
                    parent, ctx->tree->style(ctx->tree->self, ctx->node)},
                (struct style_box_style_ref_bool_pair){
                    style, ctx->tree->has_measured_leaf(ctx->tree->self, item.node)},
                row_area, grid_frame_stacks_items(self), known_row, calc, &area, error));
            has_area = true;
        }
        TRY(geometry_ratio_column_sizes(style, column_ratio.value, axis_edges, content,
                                        has_area ? &area : nullptr, calc, &sized, error));
    } else if (style->display == STYLE_DISPLAY_TABLE
               || (axis == 0 && style->part.some && style->part.value == BOX_PART_TABLE_CELL)
               || length_value_is_intrinsic_keyword(style->min_size.at[child_axis])) {
        // A table's cells or an intrinsic minimum can exceed a numeric maximum.
        sized = content;
    } else {
        struct layout_unit_option specified = {};
        if (preferred.some && !style_box_style_has_intrinsic_bounds(style, child_axis))
            specified = preferred;
        sized = min_max_sizes_constrained(content, limits, (struct size_keyword_option){},
                                          outer_option(style, child_axis, edges, specified));
        if (shrinks)
            sized.min_content = limits.at[0];
    }
    struct baselines lines = measured_baseline.value;
    struct bool_layout_unit_x2_pair_option baseline = {};
    enum style_align_self align =
        geometry_item_alignment(ctx->tree->style(ctx->tree->self, ctx->node), style, axis).first;
    bool last = align == STYLE_ALIGN_SELF_LAST_BASELINE;
    struct length_value_x2 margin_axis =
        geometry_logical_edges_length_value(parent->writing, style->margin).at[axis];
    if ((last || align == STYLE_ALIGN_SELF_BASELINE)
        && grid_frame_allows_baseline_sharing(self, axis, style->display)
        && !length_value_is_auto(margin_axis.at[0]) && !length_value_is_auto(margin_axis.at[1])
        && !grid_frame_excludes_baseline(self, style, (struct size_x2){axis, child_axis},
                                         grid_frame_range(self, item, axis), lines, last, calc)) {
        struct layout_unit_bool_pair min_group =
            baselines_in_axis(lines, parent->writing, parent->text_orientation, axis, style->writing.mode,
                              sized.min_content, last);
        struct layout_unit_bool_pair max_group =
            baselines_in_axis(lines, parent->writing, parent->text_orientation, axis, style->writing.mode,
                              sized.max_content, last);
        bool end = min_group.second;
        struct layout_unit_x2 distances =
            end ? (struct layout_unit_x2){{layout_unit_sub_sub(sized.min_content, min_group.first),
                                           layout_unit_sub_sub(sized.max_content, max_group.first)}}
                : (struct layout_unit_x2){{min_group.first, max_group.first}};
        struct layout_unit_x2 shifted = {layout_unit_add_add(distances.at[0], margin.at[end]),
                                         layout_unit_add_add(distances.at[1], margin.at[end])};
        baseline = (struct bool_layout_unit_x2_pair_option){true, {end, shifted}};
    }
    bool specified_size = preferred.some || geometry_prefers_intrinsic_endpoint(style->size.at[child_axis]);
    bool automatic = !specified_size && style_box_style_automatic_content_minimum(style, child_axis);
    struct layout_unit explicit_minimum =
        (specified_size || (child_axis == 0 && length_value_is_intrinsic_keyword(style->min_size.at[0])))
            ? sized.min_content
            : min_bound;
    struct layout_unit minimum = automatic ? sized.min_content : explicit_minimum;
    struct contribution contribution = {
        .baseline = baseline,
        .specified_size = specified_size,
        .cap_automatic_minimum = automatic,
        .minimum = layout_unit_add_add(minimum, margins),
        .authored_minimum = layout_unit_add_add(min_bound, margins),
        .explicit_minimum = layout_unit_add_add(explicit_minimum, margins),
        .min_content = layout_unit_add_add(sized.min_content, margins),
        .max_content = layout_unit_add_add(sized.max_content, margins),
    };
    bool replaced = leaf_sizing_is_replaced(style->leaf_sizing);
    bool reads_row =
        replaced && geometry_block_reads_row(ctx->tree->style(ctx->tree->self, ctx->node), style, calc);
    if (reviews) {
        struct column_input input = self->inline_contributions.at[self->index].second.input;
        if (input.kind == COLUMN_INPUT_ORTHOGONAL && orthogonal_inline.some)
            self->inline_contributions.at[self->index].second.input = grid_frame_review_row_fit(
                self, item, input.orthogonal.first, input.orthogonal.second, orthogonal_inline.value);
        bool stretches = orthogonal || replaced;
        bool reads = orthogonal || !replaced || reads_row;
        grid_frame_revise_column(self, item, contribution, reads, stretches);
        self->index++;
        *out = (struct frame_step_option){};
        return true;
    }
    if (axis == 0 && !self->reviewed_columns) {
        struct column_input input;
        if (orthogonal) {
            self->column_review = (struct column_review_option){true, COLUMN_REVIEW_ROW_AREA};
            bool fits = orthogonal_inline.some && self->kind.kind != QUESTION_KIND_INTRINSIC
                        && geometry_orthogonal_fit_reads_edges(style, calc);
            input = fits ? (struct column_input){.kind = COLUMN_INPUT_ORTHOGONAL,
                                                 .orthogonal = {orthogonal_inline.value, {}}}
                         : (struct column_input){.kind = COLUMN_INPUT_REMEASURE};
        } else if (!column_ratio.some && grid_frame_has_fixed_rows(self, item)) {
            input = (struct column_input){.kind = COLUMN_INPUT_CONTENT, .content = content};
        } else if (reads_row || (replaced && style_box_style_uses_stretch(style, 1))) {
            if (!self->column_review.some)
                self->column_review = (struct column_review_option){true, COLUMN_REVIEW_REPLACED_ONLY};
            input = (struct column_input){.kind = COLUMN_INPUT_REMEASURE};
        } else if (!grid_frame_stacks_items(self) && geometry_holds_row_dependent(ctx, item)) {
            self->column_review = (struct column_review_option){true, COLUMN_REVIEW_ROW_AREA};
            input = (struct column_input){.kind = COLUMN_INPUT_REMEASURE};
        } else {
            if (column_ratio.some)
                self->column_review = (struct column_review_option){true, COLUMN_REVIEW_ROW_AREA};
            input = (struct column_input){.kind = COLUMN_INPUT_CONTENT, .content = content};
        }
        PUSH(&self->inline_contributions,
             ((struct size_inline_contribution_pair){index, {input, contribution, {}}}));
    }
    TRY(grid_frame_contribute_to(self, ctx, axis, item, contribution, error));
    *out = (struct frame_step_option){};
    return true;
}

// contribution.rs:540-553
// Add an item's contribution to the tracks by the rules of a grid or a table.
bool grid_frame_contribute_to(struct grid_frame *self, const struct step_context *ctx, size_t axis,
                              struct placement_item item, struct contribution contribution,
                              enum unit_diagnostic *error) {
    bool contributes = self->axes.at[axis].value.table == nullptr;
    if (!contributes)
        TRY(grid_frame_read_table_item(self, ctx, axis, item, contribution, &contributes, error));
    if (contributes)
        grid_frame_contribute(self, axis, item, grid_frame_range(self, item, axis), contribution);
    return true;
}

// contribution.rs:555-585
void grid_frame_revise_column(struct grid_frame *self, struct placement_item item,
                              struct contribution contribution, bool reads_row, bool stretches) {
    bool repeats = true, assumed = false;
    if (reads_row) {
        struct size_range span = grid_frame_range(self, item, 1);
        bool uses_content = grid_frame_column_uses_content(self, item);
        struct axis_sizing *rows = &self->axes.at[1].value;
        // Browsers size columns first as if rows had their fixed maximum (CSS Grid 2
        // §12.1), so rows of that size tell them nothing new.
        struct layout_unit_option fixed_maximum = axis_sizing_fixed_maximum(rows, span);
        struct layout_unit area = axis_sizing_area(rows, span).second;
        assumed = fixed_maximum.some && layout_unit_compare(fixed_maximum.value, area) == 0;
        if (uses_content) {
            // The column used the row even if its contribution stayed the same.
            rows->used_by_columns |= stretches && !assumed;
        } else if (axis_sizing_intrinsic_or_flexible(rows, span)) {
            // An explicit minimum that helped size the row it now depends on
            // changes only if another item repeats the columns.
            repeats = false;
        }
    }
    struct inline_contribution *stored = &self->inline_contributions.at[self->index].second;
    if (!contribution_equal(&contribution, &stored->initial)) {
        stored->revised =
            (struct bool_contribution_pair_option){true, {self->intrinsic_min.some, contribution}};
        self->repeat_columns |= repeats;
        self->axes.at[1].value.used_by_columns |= repeats && !assumed;
    }
}
