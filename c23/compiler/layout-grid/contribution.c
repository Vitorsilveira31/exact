// layout/grid/src/contribution.rs
#include "layout-grid.h"

// A track breadth compared as Rust's derived `==` does: same variant, same payload.
static bool breadth_same(struct tracks_breadth a, struct tracks_breadth b) {
    if (a.kind != b.kind)
        return false;
    switch (a.kind) {
    case TRACKS_BREADTH_FIXED:
        return a.fixed.value == b.fixed.value;
    case TRACKS_BREADTH_FIT:
        return a.fit.value == b.fit.value;
    case TRACKS_BREADTH_FLEX:
        return a.flex == b.flex;
    default:
        return true;
    }
}

// contribution.rs:11-18
const struct inline_contribution *grid_frame_next_column(struct grid_frame *self, size_t index) {
    if (self->inline_cursor >= self->inline_contributions.count)
        return nullptr;
    struct size_inline_contribution_pair *pair = &self->inline_contributions.at[self->inline_cursor];
    if (pair->first != index)
        return nullptr;
    self->inline_cursor++;
    return &pair->second;
}

// contribution.rs:21-133
bool grid_frame_collect(struct grid_frame *self, const struct step_context *ctx, size_t axis, size_t index,
                        struct frame_step_option *out, enum unit_diagnostic *error) {
    struct size_option stack = grid_frame_stack_axis(self);
    bool fills_rows = stack.some && stack.value == 0;
    if (fills_rows && axis == 0)
        grid_frame_choose_lanes(self, index);
    struct placement_item item = grid_frame_item(self, index);
    bool has_prior = false;
    struct inline_contribution prior = {};
    if (axis == 0) {
        const struct inline_contribution *next = grid_frame_next_column(self, index);
        if (next) {
            has_prior = true;
            prior = *next;
        }
    }
    enum contribution_need need =
        axis_sizing_contribution_need(&self->axes.at[axis].value, grid_frame_sizing_range(self, item, axis));
    if (need == CONTRIBUTION_NEED_NONE && !grid_frame_moves_baseline(self, ctx, item, axis)) {
        out->some = false;
        return true;
    }
    if (axis == 1) {
        struct item_geometry geometry;
        if (!grid_frame_item_geometry(self, ctx, item, (struct size_option){true, 1}, &geometry, error))
            return false;
        const struct box_geometry *parent = &self->geometry.value;
        const struct style_box_style *child = ctx->tree->style(ctx->tree->self, item.node);
        if (types_writing_mode_is_vertical(parent->writing.mode)
            != types_writing_mode_is_vertical(child->writing.mode)) {
            // The column supplies the padding basis. Inline lengths
            // that depend on the row cannot size that row (Grid §11.5).
            const struct constraint_space *space = &geometry.space;
            struct question_kind kind = {
                QUESTION_KIND_INTRINSIC,
                {.intrinsic = geometry_inline_content(space, ctx->tree->epoch(ctx->tree->self, item.node))},
            };
            self->pending =
                (struct layout_grid_pending_option){true,
                                                    {.kind = LAYOUT_GRID_PENDING_CONTRIBUTION,
                                                     .contribution = {index, {CONTRIBUTION_PROBE_ROW}}}};
            out->some = true;
            out->value = grid_frame_child_question(ctx, item.node, kind);
            return true;
        }
        if (fills_rows && !parent->basis.at[0].some) {
            geometry.space.percent_basis.at[0] = (struct layout_unit_option){};
            geometry.space.available.at[0] =
                (struct available){AVAILABLE_DEFINITE, {.definite = LAYOUT_UNIT_MAX}};
            geometry.fit_inline |=
                !leaf_sizing_is_replaced(child->leaf_sizing)
                && length_value_reads_basis(child->size.at[0], ctx->tree->calc_table(ctx->tree->self));
        }
        const struct row_measured *saved = nullptr;
        if (index < self->row_measured.count && self->row_measured.at[index].some)
            saved = &self->row_measured.at[index].value;
        if (saved) {
            if (grid_frame_try_reuse_row_measured(self, ctx, saved, &geometry)) {
                struct fragment_id id = saved->id;
                return grid_frame_advance_contribution(
                    self, ctx, index, (struct contribution_probe){CONTRIBUTION_PROBE_ROW},
                    (struct frame_answer){FRAME_ANSWER_LAYOUT, {.layout = id}}, out, error);
            }
            struct row_measured_option old = TAKE(&self->row_measured.at[index]);
            if (old.some)
                fragment_arena_release(ctx->arena, old.value.id);
        }
        struct frame_step step;
        if (!grid_frame_ask_in_flow(self, ctx, index, geometry, true, false, &step, error))
            return false;
        out->some = true;
        out->value = step;
        return true;
    }
    const struct box_geometry *parent = &self->geometry.value;
    const struct style_box_style *child = ctx->tree->style(ctx->tree->self, item.node);
    if (has_prior) {
        struct contribution part = prior.initial;
        if (prior.revised.some && self->reviewed_columns
            && prior.revised.value.first == self->intrinsic_min.some)
            part = prior.revised.value.second;
        if (!grid_frame_contribute_to(self, ctx, axis, item, part, error))
            return false;
        out->some = false;
        return true;
    }
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    bool content_reads_block = ctx->tree->hints(ctx->tree->self, item.node).intrinsic_depends_on_block != 0;
    const struct style_box_style *grid = ctx->tree->style(ctx->tree->self, ctx->node);
    bool sized_rows = grid->grid.rows.count != 0 || grid->grid_container.auto_tracks.at[1].count != 0;
    bool needs_rows = false;
    if (!self->axes.at[1].some) {
        if (types_writing_mode_is_vertical(parent->writing.mode)
            != types_writing_mode_is_vertical(child->writing.mode))
            needs_rows = true;
        else if (content_reads_block && (geometry_block_reads_percentage(child, calc) || sized_rows))
            needs_rows = true;
        else {
            struct ratio_aspect_ratio_option ratio;
            if (!geometry_row_dependent_ratio(child, calc, &ratio, error))
                return false;
            needs_rows = ratio.some;
        }
    }
    if (needs_rows) {
        // An orthogonal, ratio or percentage contribution needs the row maxima.
        // Initialize their prefix once, then resume this column measurement.
        if (!grid_frame_start_axis(self, ctx, 1, (struct layout_unit_option){}, error))
            return false;
        self->phase = (struct layout_grid_phase){LAYOUT_GRID_PHASE_PREPARE_ROWS, {.prepare_rows = index}};
        out->some = false;
        return true;
    }
    struct layout_unit_option specified;
    if (!resolve_length(child->size.at[0], (struct layout_unit_option){}, calc, &specified, error))
        return false;
    struct layout_unit_option authored_min;
    if (!resolve_minimum(child->min_size.at[0], (struct layout_unit_option){}, calc, &authored_min, error))
        return false;
    bool min_only_skip =
        need == CONTRIBUTION_NEED_MIN_ONLY
        && (authored_min.some
            || (child->overflow.at[0] != OVERFLOW_VISIBLE && child->overflow.at[0] != OVERFLOW_CLIP));
    bool can_skip_intrinsic =
        writing_equal(child->writing, parent->writing) && child->display != STYLE_DISPLAY_TABLE
        && !(child->part.some && child->part.value == BOX_PART_TABLE_CELL) && !child->aspect_ratio.some
        && child->leaf_sizing.kind == LEAF_SIZING_INTRINSIC
        && !ctx->tree->has_measured_leaf(ctx->tree->self, item.node) && !content_reads_block
        && flex_item_keywords_equal(child->flex_item_keywords, (struct flex_item_keywords){})
        && !style_box_style_uses_intrinsic_keyword(child, 0) && (specified.some || min_only_skip);
    if (can_skip_intrinsic)
        return grid_frame_advance_contribution(
            self, ctx, index, (struct contribution_probe){CONTRIBUTION_PROBE_COLUMN},
            (struct frame_answer){FRAME_ANSWER_INTRINSIC, {.intrinsic = {}}}, out, error);
    struct frame_step step;
    if (!grid_frame_measure_column(self, ctx, index, &step, error))
        return false;
    out->some = true;
    out->value = step;
    return true;
}

// contribution.rs:136-138
bool grid_frame_stacks_items(const struct grid_frame *self) {
    return self->lanes && self->lanes->grid_axis == 0;
}

// contribution.rs:141-153
struct layout_unit_option grid_frame_known_area_height(const struct grid_frame *self,
                                                       struct placement_item item) {
    if (grid_frame_stacks_items(self))
        return self->geometry.value.basis.at[1];
    if (!self->axes.at[1].some)
        return (struct layout_unit_option){};
    const struct axis_sizing *rows = &self->axes.at[1].value;
    struct size_range span = grid_frame_range(self, item, 1);
    if (self->lanes)
        return (struct layout_unit_option){true, axis_sizing_area(rows, span).second};
    return axis_sizing_fixed_maximum(rows, span);
}

// contribution.rs:156-161
bool grid_frame_has_fixed_rows(const struct grid_frame *self, struct placement_item item) {
    if (!self->axes.at[1].some)
        return false;
    const struct axis_sizing *rows = &self->axes.at[1].value;
    struct size_range span = grid_frame_range(self, item, 1);
    for (size_t i = span.start; i < span.end; i++) {
        const struct tracks_track *t = &rows->tracks.at[i];
        if (!breadth_same(t->min, t->max) || t->max.kind != TRACKS_BREADTH_FIXED)
            return false;
    }
    return true;
}

// contribution.rs:163-228
bool grid_frame_measure_column(struct grid_frame *self, const struct step_context *ctx, size_t index,
                               struct frame_step *out, enum unit_diagnostic *error) {
    struct placement_item item = grid_frame_item(self, index);
    bool max_content_only = grid_frame_reads_max_content_alone(self, ctx, item);
    const struct box_geometry *parent = &self->geometry.value;
    const struct style_box_style *child = ctx->tree->style(ctx->tree->self, item.node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    if (types_writing_mode_is_vertical(parent->writing.mode)
        != types_writing_mode_is_vertical(child->writing.mode)) {
        struct contribution_probe_question_kind_pair orthogonal;
        if (!grid_frame_orthogonal_column(self, ctx, item, &orthogonal, error))
            return false;
        self->pending = (struct layout_grid_pending_option){
            true, {.kind = LAYOUT_GRID_PENDING_CONTRIBUTION, .contribution = {index, orthogonal.first}}};
        *out = grid_frame_child_question(ctx, item.node, orthogonal.second);
        return true;
    }
    struct ratio_aspect_ratio_option ratio;
    if (!geometry_row_dependent_ratio(child, calc, &ratio, error))
        return false;
    bool row_dependent = ratio.some;
    bool content_only =
        row_dependent
        || (child->part.some && child->part.value == BOX_PART_TABLE_CELL && geometry_has_inline_sizes(child));
    // A replaced item's ratio can come from its host. Measure the
    // leaf again once the rows supply the missing block constraint.
    bool reads_height = !(child->part.some && child->part.value == BOX_PART_TABLE_CELL);
    bool waits_for_rows =
        reads_height && !grid_frame_stacks_items(self)
        && (leaf_sizing_is_replaced(child->leaf_sizing) || geometry_holds_row_dependent(ctx, item));
    struct layout_unit_option block_basis = {};
    struct layout_unit_option definite_block = {};
    if (!waits_for_rows) {
        struct layout_unit_option known = grid_frame_known_area_height(self, item);
        if (reads_height && !row_dependent)
            block_basis = known;
    } else if (self->lanes || self->phase.kind == LAYOUT_GRID_PHASE_REVIEW_INLINE
               || grid_frame_known_area_height(self, item).some) {
        const struct axis_sizing *rows = &self->axes.at[1].value;
        struct item_geometry area;
        if (!grid_frame_item_geometry(self, ctx, item, (struct size_option){true, 0}, &area, error))
            return false;
        struct layout_unit_option fixed = {};
        if (area.space.fixed.at[1].some) {
            fixed.some = true;
            fixed.value = area.space.fixed.at[1].value.first;
        }
        bool layout = self->kind.kind != QUESTION_KIND_INTRINSIC;
        if (self->lanes || fixed.some
            || (self->column_review.some && self->column_review.value == COLUMN_REVIEW_ROW_AREA)
            || (layout && axis_sizing_depends_on_resolved_size(rows))
            || geometry_block_reads_percentage(child, calc)) {
            block_basis = (struct layout_unit_option){true, area.size.at[1]};
        } else {
            block_basis = axis_sizing_fixed_maximum(rows, grid_frame_range(self, item, 1));
        }
        definite_block = fixed;
    }
    struct intrinsic_input input = {
        .writing = child->writing,
        .epoch = ctx->tree->epoch(ctx->tree->self, item.node),
        .env = parent->env,
        .percent_basis = {.at = {{}, block_basis}},
        .definite_block = definite_block,
        .ignore_preferred_inline_size = content_only,
        .ignore_inline_bounds = content_only,
        .max_content_only = max_content_only,
    };
    self->pending = (struct layout_grid_pending_option){
        true,
        {.kind = LAYOUT_GRID_PENDING_CONTRIBUTION, .contribution = {index, {CONTRIBUTION_PROBE_COLUMN}}}};
    *out = grid_frame_child_question(ctx, item.node,
                                     (struct question_kind){QUESTION_KIND_INTRINSIC, {.intrinsic = input}});
    return true;
}

// contribution.rs:232-242
bool grid_frame_reads_max_content_alone(const struct grid_frame *self, const struct step_context *ctx,
                                        struct placement_item item) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    const struct style_box_style *child = ctx->tree->style(ctx->tree->self, item.node);
    const struct axis_sizing *columns = &self->axes.at[0].value;
    enum style_align_self align = geometry_item_alignment(style, child, 0).first;
    return axis_sizing_grows_from_length(columns, grid_frame_sizing_range(self, item, 0))
           && style_box_style_reads_max_content_alone(child)
           && types_writing_mode_is_vertical(child->writing.mode)
                  == types_writing_mode_is_vertical(style->writing.mode)
           && align != STYLE_ALIGN_SELF_BASELINE && align != STYLE_ALIGN_SELF_LAST_BASELINE;
}
