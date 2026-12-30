// layout/grid/src/lib.rs
#include "layout-grid.h"

static bool grid_frame_minimum_pass(const struct grid_frame *self, size_t axis);
static bool grid_frame_start_placement(struct grid_frame *self, const struct step_context *ctx,
                                       struct layout_refusal *error);

// The constraint of a layout or measure question, or null for the other questions.
static const struct constraint_space *grid_frame_space(const struct grid_frame *self) {
    if (self->kind.kind == QUESTION_KIND_LAYOUT)
        return &self->kind.layout;
    if (self->kind.kind == QUESTION_KIND_MEASURE)
        return &self->kind.measure;
    return nullptr;
}

static bool measured_grid_factory(struct node_key node, const struct question_kind *kind,
                                  struct solver_frame **out, struct layout_refusal *error) {
    (void)node;
    (void)error;
    *out = BOX(grid_frame_as_solver_frame(BOX(grid_frame_with_children(kind, box_children_measured))));
    return true;
}

// lib.rs:45-52
void layout_grid_register_measured_grid(struct solver_registry *registry) {
    registry->grid = measured_grid_factory;
}

// lib.rs:82-100
void row_measured_retire(struct row_measured_option_list *rows, const struct fragment_arena *arena) {
    struct row_measured_option_list taken = TAKE(rows);
    if (taken.count <= 8) {
        EACH (row, taken)
            if (row->some)
                fragment_arena_release(arena, row->value.id);
        return;
    }
    // Longer lists are released by the arena, one reference a step, as Rust queues them.
    struct fragment_id_list ids = {};
    EACH (row, taken)
        if (row->some)
            PUSH(&ids, row->value.id);
    support_retire_fragments(arena, ids);
}

// lib.rs:126-132
struct size_size_pair layout_grid_sharing_edge(struct size_range span, bool end) {
    if (end)
        return (struct size_size_pair){1, span.end};
    return (struct size_size_pair){0, span.start};
}

// lib.rs:195-208
void grid_frame_drop(struct grid_frame *self) {
    if (!self->refs.arena.some)
        return;
    const struct fragment_arena *arena = &self->refs.arena.value;
    if (self->laid_out_held_from < self->laid_out.count) {
        struct laid_out_item_list items = TAKE(&self->laid_out);
        struct fragment_id_list held = {};
        for (size_t i = self->laid_out_held_from; i < items.count; i++)
            PUSH(&held, items.at[i].id);
        support_retire_fragments(arena, held);
    }
    row_measured_retire(&self->row_measured, arena);
    if (self->placement.some)
        placement_grid_placement_retire(&self->placement.value, arena);
}

// lib.rs:216-247
struct grid_frame grid_frame_with_children(const struct question_kind *kind,
                                           struct box_children (*children_of)(struct node_key)) {
    return (struct grid_frame){
        .children_of = children_of,
        .kind = question_kind_clone(kind),
        .phase = {LAYOUT_GRID_PHASE_INITIALIZE},
        .children = child_list_default(),
        .measured_block = true,
    };
}

// lib.rs:249-255
void grid_frame_start_layout(struct grid_frame *self) {
    if (self->placement.some)
        self->children =
            child_list_with_hint(self->placement.value.items.count + self->placement.value.out_of_flow.count);
    self->inline_cursor = 0;
    self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_LAYOUT};
}

// lib.rs:257-263
static bool grid_frame_minimum_pass(const struct grid_frame *self, size_t axis) {
    if (self->kind.kind == QUESTION_KIND_INTRINSIC)
        return axis == 0 && !self->intrinsic_min.some;
    return self->geometry.value.available.at[axis].kind == AVAILABLE_MIN_CONTENT;
}

// lib.rs:266-283
bool grid_frame_initialize(struct grid_frame *self, const struct step_context *ctx,
                           struct layout_refusal *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    self->scroll_content = style_box_style_is_scroll_container(style)
                               ? (struct scroll_content_option){true, scroll_content_default()}
                               : (struct scroll_content_option){};
    struct box_geometry geometry;
    enum unit_diagnostic diagnostic;
    if (!box_geometry_new(style, &self->kind, ctx->tree->calc_table(ctx->tree->self), &geometry,
                          &diagnostic)) {
        *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_INVALID_LENGTH, .invalid_length = diagnostic};
        return false;
    }
    self->geometry = (struct box_geometry_option){true, geometry};
    if (style_display_is_grid_lanes(style->display))
        self->lanes = BOX(lanes_new(lanes_grid_axis_for(style)));
    if (style->grid_container.auto_repeat.at[0].some || style->grid_container.auto_repeat.at[1].some) {
        self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_PREPARE_REPEAT, .prepare_repeat = 0};
        return true;
    }
    return grid_frame_start_placement(self, ctx, error);
}

// lib.rs:287-299
bool grid_frame_prepare_repeat(struct grid_frame *self, const struct step_context *ctx, size_t axis,
                               struct layout_refusal *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    bool done;
    if (!repeat_plan_step(&self->repeats.at[axis], style, axis, &self->geometry.value, calc, &done, error))
        return false;
    if (!done)
        return true;
    if (axis == 0) {
        self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_PREPARE_REPEAT, .prepare_repeat = 1};
        return true;
    }
    return grid_frame_start_placement(self, ctx, error);
}

// lib.rs:301-332
static bool grid_frame_start_placement(struct grid_frame *self, const struct step_context *ctx,
                                       struct layout_refusal *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    struct size_x2 explicit_ = {{style->grid.columns.count, style->grid.rows.count}};
    struct size_x2 counts;
    for (size_t axis = 0; axis < 2; axis++)
        counts.at[axis] = repeat_plan_count(&self->repeats.at[axis], explicit_.at[axis]);
    struct placement_grid_placement placement;
    if (!placement_grid_placement_new(ctx->tree, ctx->node, counts, self->children_of, &placement, error))
        return false;
    struct size_option stack = grid_frame_stack_axis(self);
    if (stack.some)
        placement = placement_grid_placement_for_lanes(placement, 1 - stack.value);
    // Reconstruct the rows used to fit the grid only when an orthogonal
    // item can resolve its sizing edges differently in the final column.
    const struct constraint_space *space = grid_frame_space(self);
    if (space) {
        bool fitted =
            length_value_is_auto(style->size.at[0])
            && (space->auto_inline == AUTO_INLINE_FIT_CONTENT || style->display == STYLE_DISPLAY_INLINE_GRID);
        if (!self->lanes && (fitted || style_box_style_uses_intrinsic_keyword(style, 0)))
            placement.intrinsic_grid_mode = (struct types_writing_mode_option){true, style->writing.mode};
    }
    for (size_t axis = 0; axis < 2; axis++) {
        const struct grid_auto_repeat_option *repeat = &style->grid_container.auto_repeat.at[axis];
        bool stacked = stack.some && stack.value == axis;
        placement.coverage.at[axis] =
            (struct i64_i64_map_option){repeat->some && repeat->value.fit && !stacked, {}};
    }
    self->placement = (struct placement_grid_placement_option){true, placement};
    self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_PLACE};
    return true;
}

// lib.rs:335-388
bool grid_frame_start_axis(struct grid_frame *self, const struct step_context *ctx, size_t axis,
                           struct layout_unit_option retry, enum unit_diagnostic *error) {
    struct size_option stack = grid_frame_stack_axis(self);
    if (stack.some && stack.value == axis)
        return grid_frame_start_stack(self, ctx, error);
    const struct placement_grid_placement *placement = &self->placement.value;
    const struct box_geometry *geometry = &self->geometry.value;
    bool intrinsic_columns = placement->measure_intrinsic_rows && axis == 0;
    struct layout_unit_option basis;
    struct layout_unit_x2 limits;
    if (intrinsic_columns) {
        basis = (struct layout_unit_option){};
        limits = (struct layout_unit_x2){{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_MAX}};
    } else if (retry.some) {
        basis = retry;
        limits = (struct layout_unit_x2){{retry.value, retry.value}};
    } else {
        basis = geometry->basis.at[axis];
        limits = geometry->limits.at[axis];
    }
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_unit gap;
    if (!layout_grid_geometry_used_gap(style->gap.at[axis], basis, calc, &gap, error))
        return false;
    struct axis_sizing sizing = axis_sizing_new(
        (struct i64_range){placement->first.at[axis], placement->end.at[axis]}, gap, basis, limits,
        !intrinsic_columns && !basis.some && grid_frame_minimum_pass(self, axis), geometry->align.at[axis]);
    sizing.fit.ratio_minimum = geometry->ratio_minimum.at[axis];
    // Cyclic percentages resolve against the size from the first
    // pass. The resolved tracks cannot change that size a second time.
    if (axis == 1 && !retry.some)
        sizing.fit.intrinsic_bounds = geometry_intrinsic_row_bounds(style, &self->kind);
    // GRIDMIN and the row minimums take precedence over the table's
    // preferred size and maximum (CSS Tables 3 §3.9–10).
    if (style->display == STYLE_DISPLAY_TABLE) {
        sizing.fit.intrinsic_bounds.at[0] |= axis == 1 || basis.some;
        sizing.table = table_tracks_new(axis, axis_sizing_count(&sizing), style, &self->kind);
    }
    const struct grid_auto_repeat_option *repeat = &style->grid_container.auto_repeat.at[axis];
    sizing.fit_range =
        repeat_plan_fit_range(&self->repeats.at[axis], repeat->some ? &repeat->value : nullptr);
    sizing.cyclic_percentages = !basis.some && length_value_reads_basis(style->gap.at[axis], calc);
    self->axes.at[axis] = (struct axis_sizing_option){true, sizing};
    if (axis == 0)
        self->inline_cursor = 0;
    else if (!retry.some)
        row_measured_retire(&self->row_measured, ctx->arena);
    self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_SIZE, .size = axis};
    return true;
}

// lib.rs:390-392
struct placement_item grid_frame_item(const struct grid_frame *self, size_t index) {
    return self->placement.value.items.at[index];
}

// lib.rs:394-396
struct size_range grid_frame_range(const struct grid_frame *self, struct placement_item item, size_t axis) {
    return placement_item_range(item, axis, self->placement.value.first.at[axis]);
}

// lib.rs:398-402
bool grid_frame_allows_baseline_sharing(const struct grid_frame *self, size_t axis,
                                        enum style_display display) {
    return axis == 0 || display == STYLE_DISPLAY_TABLE_CELL || !self->placement.value.has_table_cells;
}

// lib.rs:404-411
struct frame_step grid_frame_child_question(const struct step_context *ctx, struct node_key node,
                                            struct question_kind kind) {
    enum solver solver = style_display_child_solver(ctx->tree->style(ctx->tree->self, node)->display);
    return (struct frame_step){FRAME_STEP_ASK, .ask = {solver, node, kind}};
}

// lib.rs:414-481
bool grid_frame_ask_in_flow(struct grid_frame *self, const struct step_context *ctx, size_t index,
                            struct item_geometry geometry, bool measure, bool fitted_inline,
                            struct frame_step *out, enum unit_diagnostic *error) {
    struct node_key node = grid_frame_item(self, index).node;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    if (geometry.fit_inline && !measure && style->aspect_ratio.some) {
        struct writing parent = self->geometry.value.writing;
        if (!item_geometry_resolve_inline_fit(&geometry, style, parent, (struct min_max_sizes_option){}, calc,
                                              error))
            return false;
    }
    if (geometry.fit_inline) {
        struct intrinsic_input input =
            geometry_fit_content_input(&geometry.space, style, ctx->tree->epoch(ctx->tree->self, node));
        input.fits_nested_table = style->part.some && style->part.value == BOX_PART_NESTED_TABLE;
        struct question_kind kind = {QUESTION_KIND_INTRINSIC, .intrinsic = input};
        self->pending = (struct layout_grid_pending_option){
            true, {LAYOUT_GRID_PENDING_FIT_INLINE, .fit_inline = {index, geometry, measure}}};
        *out = grid_frame_child_question(ctx, node, kind);
        return true;
    }
    if (!item_geometry_fit_block(&geometry, style, calc, error))
        return false;
    struct question_kind kind;
    if (measure) {
        bool can_save = self->kind.kind != QUESTION_KIND_INTRINSIC
                        && (!self->column_review.some || self->reviewed_columns);
        struct row_measure_spec_option spec = {};
        if (can_save) {
            struct subtree_deps deps = ctx->tree->deps(ctx->tree->self, node);
            bool block_independent = natural_row_basis_independent(deps) && !style->aspect_ratio.some
                                     && !style_box_style_has_intrinsic_bounds(style, 1)
                                     && !style_box_style_establishes_columns(style)
                                     && !style_box_style_is_scroll_container(style)
                                     && style->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB;
            if (block_independent) {
                bool natural_ok = natural_grid_item(ctx->tree, ctx->arena, node, style);
                bool fixed_or_non_stretch =
                    deps.available_block == 0
                    && (!length_value_is_auto(style->size.at[1])
                        || !(geometry.align.at[1] == STYLE_ALIGN_SELF_NORMAL
                             || geometry.align.at[1] == STYLE_ALIGN_SELF_STRETCH)
                        || leaf_sizing_is_replaced(style->leaf_sizing)
                        || !(geometry.margin.at[1].at[0].some && geometry.margin.at[1].at[1].some));
                if (natural_ok || fixed_or_non_stretch)
                    spec =
                        (struct row_measure_spec_option){true, {geometry.space, !natural_ok, fitted_inline}};
            }
        }
        bool ask_layout = spec.some && self->kind.kind == QUESTION_KIND_LAYOUT;
        self->pending = (struct layout_grid_pending_option){
            true,
            {LAYOUT_GRID_PENDING_CONTRIBUTION,
             .contribution = {index, {CONTRIBUTION_PROBE_ROW, .row = spec}}}};
        if (ask_layout)
            kind = (struct question_kind){QUESTION_KIND_LAYOUT, .layout = geometry.space};
        else
            kind = (struct question_kind){QUESTION_KIND_MEASURE, .measure = geometry.space};
    } else {
        kind = (struct question_kind){QUESTION_KIND_LAYOUT, .layout = geometry.space};
        self->pending = (struct layout_grid_pending_option){
            true, {LAYOUT_GRID_PENDING_LAYOUT, .layout = {index, geometry}}};
    }
    *out = grid_frame_child_question(ctx, node, kind);
    return true;
}

// lib.rs:484-507
bool grid_frame_intrinsic_answer(struct grid_frame *self, const struct step_context *ctx,
                                 struct frame_answer_option *out, enum unit_diagnostic *error) {
    *out = (struct frame_answer_option){};
    struct layout_unit size =
        layout_unit_add_add(self->axes.at[0].value.fit.inner, self->geometry.value.edges.at[0]);
    if (self->intrinsic_min.some && self->kind.kind == QUESTION_KIND_INTRINSIC) {
        struct layout_unit min_content = self->intrinsic_min.value;
        struct min_max_sizes raw = {min_content, MAX_OF(layout_unit_compare, size, min_content)};
        const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        struct min_max_sizes widths;
        if (!box_geometry_intrinsic_widths(&self->geometry.value, style, &self->kind.intrinsic, raw, calc,
                                           &widths, error))
            return false;
        *out = (struct frame_answer_option){true, {FRAME_ANSWER_INTRINSIC, .intrinsic = widths}};
        return true;
    }
    self->intrinsic_min = (struct layout_unit_option){true, size};
    self->reviewed_columns = false;
    self->repeat_columns = false;
    return grid_frame_start_axis(self, ctx, 0, (struct layout_unit_option){}, error);
}

// lib.rs:510-606
bool grid_frame_finish_axis(struct grid_frame *self, const struct step_context *ctx, size_t axis,
                            struct frame_answer_option *out, enum unit_diagnostic *error) {
    *out = (struct frame_answer_option){};
    bool intrinsic = self->kind.kind == QUESTION_KIND_INTRINSIC;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    if (self->placement.value.measure_intrinsic_rows) {
        // The first orthogonal measurement prepared the row tracks.
        if (axis == 0 && self->axes.at[1].some)
            self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_SIZE, .size = 1};
        else
            self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_RECORD_INTRINSIC_ROWS,
                                                     .record_intrinsic_rows = 0};
        return true;
    }
    struct size_option stack = grid_frame_stack_axis(self);
    if (stack.some && stack.value == axis)
        grid_frame_fit_stack(self);
    // Lanes have no row that an item's column could depend on.
    bool review = self->column_review.some && !self->reviewed_columns && !self->lanes;
    struct axis_sizing *sizing = &self->axes.at[axis].value;
    const struct track_fit *fit = &sizing->fit;
    const struct box_geometry *geometry = &self->geometry.value;
    const struct constraint_space *space = grid_frame_space(self);
    bool refitted = space && space->ignore_own_bounds.at[1];
    bool shrunk = axis == 1 && !fit->basis.some
                  && box_geometry_shrinks_rows(geometry, fit->inner, track_fit_total(fit), refitted);
    // Review columns against the intrinsic rows before resolving
    // percentages that depend on the grid's own block size.
    if (axis == 1 && review) {
        self->index = 0;
        self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_REVIEW_INLINE};
        return true;
    }
    if (!(intrinsic && axis == 0) && (shrunk || axis_sizing_needs_definite_pass(sizing)))
        return grid_frame_start_axis(self, ctx, axis, (struct layout_unit_option){true, fit->inner}, error);
    if (axis == 0) {
        if (intrinsic && !review)
            return grid_frame_intrinsic_answer(self, ctx, out, error);
        struct size_option stack_now = grid_frame_stack_axis(self);
        struct box_geometry *mutable_geometry = &self->geometry.value;
        if (space) {
            const struct grid_auto_repeat_option_x2 *repeats = &style->grid_container.auto_repeat;
            bool columns = repeats->at[0].some && !mutable_geometry->basis.at[0].some;
            struct layout_unit_option block = mutable_geometry->basis.at[1];
            box_geometry_fit_ratio_block(mutable_geometry, style, space, fit->inner, false);
            bool rows =
                repeats->at[1].some && !layout_unit_option_equal(mutable_geometry->basis.at[1], block);
            if (!self->repeated_for_intrinsic && (columns || rows)) {
                // Freeze the used width so the new placement cannot
                // feed a different column contribution back into the count.
                self->repeated_for_intrinsic = true;
                mutable_geometry->basis.at[0] = (struct layout_unit_option){true, fit->inner};
                self->repeats = (struct repeat_plan_x2){};
                self->inline_contributions.count = 0;
                self->column_review = (struct column_review_option){};
                self->reviewed_columns = false;
                self->repeat_columns = false;
                self->axes = (struct axis_sizing_option_x2){};
                struct placement_grid_placement_option taken = TAKE(&self->placement);
                placement_grid_placement_retire(&taken.value, ctx->arena);
                self->phase =
                    (struct layout_grid_phase){LAYOUT_GRID_PHASE_PREPARE_REPEAT, .prepare_repeat = 0};
                return true;
            }
        }
        if (stack_now.some && stack_now.value == 0) {
            // The lanes' width is known, and with it what the items fit into.
            mutable_geometry->basis.at[0] = (struct layout_unit_option){true, fit->inner};
            return grid_frame_start_axis(self, ctx, 0, (struct layout_unit_option){}, error);
        }
        struct layout_unit_option resolved = {};
        if (self->axes.at[1].some && self->reviewed_columns)
            resolved = axis_sizing_reviewed_basis(&self->axes.at[1].value);
        if (self->axes.at[1].some
            && axis_sizing_prepared_for(&self->axes.at[1].value, mutable_geometry->basis.at[1])) {
            self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_SIZE, .size = 1};
            return true;
        }
        return grid_frame_start_axis(self, ctx, 1, resolved, error);
    }
    // Chromium gives the rows of grid lanes without items no height, after sizing
    // them for the absolute boxes.
    if (self->lanes && self->placement.value.items.count == 0) {
        struct track_fit *rows_fit = &self->axes.at[1].value.fit;
        struct layout_unit_option own = geometry->basis.at[1];
        own.some = own.some && !rows_fit->intrinsic_bounds.at[1];
        rows_fit->inner = own.some ? own.value : geometry->limits.at[1].at[0];
    }
    struct size_option stack_rows = grid_frame_stack_axis(self);
    if (stack_rows.some && stack_rows.value == 0 && !geometry->basis.at[0].some)
        return grid_frame_start_axis(self, ctx, 0, (struct layout_unit_option){}, error);
    grid_frame_start_layout(self);
    return true;
}
