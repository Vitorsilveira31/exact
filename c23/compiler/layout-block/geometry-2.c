// layout/block/src/geometry.rs
#include "layout-block.h"

static bool geometry_metrics_fit_inline(const struct geometry_metrics *self,
                                        const struct style_box_style *style,
                                        const struct constraint_space *space, const struct calc_table *calc,
                                        struct min_max_sizes intrinsic, struct layout_unit_bool_pair *out,
                                        enum unit_diagnostic *error);
static void measured_block_frame_clear_float_run(struct measured_block_frame *self, enum clear_side clear,
                                                 enum types_direction dir);
static bool measured_block_frame_record_intrinsic_float(struct measured_block_frame *self,
                                                        const struct step_context *ctx, struct node_key n,
                                                        struct min_max_sizes v, struct layout_unit *out,
                                                        enum unit_diagnostic *error);

// Applies the upper bound, then the lower one: the lower bound wins when the bounds cross.
static struct layout_unit geometry_clamp_bounds(struct layout_unit v, struct layout_unit min,
                                                struct layout_unit max) {
    struct layout_unit low = MIN_OF(layout_unit_compare, v, max);
    return MAX_OF(layout_unit_compare, low, min);
}

// geometry.rs:377-397
struct layout_unit geometry_metrics_used(const struct geometry_metrics *self, size_t axis,
                                         struct layout_unit content) {
    // A contained automatic height changes the content contribution
    // without giving descendants a definite percentage basis.
    if (axis == 1 && self->contained_block.some)
        content = self->contained_block.value;
    struct layout_unit natural =
        geometry_metrics_clamp(self, axis, layout_unit_add_add(content, self->edges.at[axis]));
    struct layout_unit used = natural;
    if (self->size.at[axis].some) {
        used = self->grows.at[axis] ? MAX_OF(layout_unit_compare, self->size.at[axis].value, natural)
                                    : self->size.at[axis].value;
    }
    if (axis == 1)
        return content_block_limits_apply(self->content_limits, used,
                                          layout_unit_add_add(content, self->edges.at[1]), self->min.at[1]);
    return used;
}

// geometry.rs:398-402
bool geometry_metrics_inline_transfer(const struct geometry_metrics *self,
                                      const struct style_box_style *style, struct inline_transfer_option *out,
                                      enum unit_diagnostic *error) {
    struct ratio_aspect_ratio_option ratio = {};
    if (!style_box_style_preferred_ratio(style, &ratio, error))
        return false;
    *out = (struct inline_transfer_option){};
    if (ratio.some)
        *out = (struct inline_transfer_option){
            true, inline_transfer_new(style, ratio.value, self->edges, self->size.at[1],
                                      geometry_metrics_block_bounds(self))};
    return true;
}

// geometry.rs:403-440
bool geometry_metrics_inline_contribution_for(const struct geometry_metrics *self,
                                              const struct style_box_style *style,
                                              const struct constraint_space *space,
                                              const struct calc_table *calc, struct min_max_sizes content,
                                              struct min_max_sizes *out, enum unit_diagnostic *error) {
    if (!constraint_space_needs_intrinsic_inline(space, style)) {
        *out = geometry_metrics_inline_contribution(self, content);
        return true;
    }
    struct min_max_sizes content_border = {layout_unit_add_add(content.min_content, self->edges.at[0]),
                                           layout_unit_add_add(content.max_content, self->edges.at[0])};
    if (!(space->ignore_own_bounds.at[0] || space->ignore_own_size.at[0])) {
        struct inline_transfer_option transfer = {};
        if (!geometry_metrics_inline_transfer(self, style, &transfer, error))
            return false;
        if (transfer.some)
            content_border = inline_transfer_apply(&transfer.value, content_border);
    }
    struct size_keyword_option preferred = {};
    if (!space->ignore_own_size.at[0])
        preferred = length_value_intrinsic_keyword(style->size.at[0]);
    struct layout_unit_option specified = {};
    if (!(space->ignore_own_size.at[0] || preferred.some)) {
        if (!constraint_space_border_size(space, style, 0, style->size.at[0], self->edges.at[0], calc,
                                          &specified, error))
            return false;
    }
    *out = min_max_sizes_contribution(content_border, style,
                                      (struct layout_unit_x2){{self->min.at[0], self->max.at[0]}},
                                      space->ignore_own_bounds.at[0], preferred, specified);
    return true;
}

// geometry.rs:441-443
struct layout_unit_option geometry_metrics_width_without_content(const struct geometry_metrics *self) {
    if (self->grows.at[0])
        return (struct layout_unit_option){};
    return self->size.at[0];
}

// geometry.rs:445-463
bool geometry_metrics_resolve_natural_width(const struct geometry_metrics *self,
                                            const struct style_box_style *style,
                                            const struct constraint_space *space,
                                            const struct calc_table *calc, struct min_max_sizes intrinsic,
                                            struct layout_unit_bool_pair *out, enum unit_diagnostic *error) {
    if (!space->orthogonal_flow && !style_box_style_uses_intrinsic_keyword(style, 0)) {
        struct layout_unit w = space->available.at[0].kind == AVAILABLE_MIN_CONTENT ? intrinsic.min_content
                                                                                    : intrinsic.max_content;
        // Empty blocks supply their edges directly, without an intrinsic
        // measurement that would have applied the inline limits.
        *out = (struct layout_unit_bool_pair){geometry_metrics_clamp(self, 0, w), self->definite.at[0]};
        return true;
    }
    return geometry_metrics_fit_inline(self, style, space, calc, intrinsic, out, error);
}

// geometry.rs:466-477
bool geometry_metrics_fit_offer(const struct style_box_style *style, struct constraint_space space,
                                const struct calc_table *calc, struct min_max_sizes_option content,
                                struct layout_unit_bool_pair *out, enum unit_diagnostic *error) {
    struct constraint_space unoffered = space;
    unoffered.available.at[0] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    struct geometry_metrics metrics = {};
    if (!geometry_metrics_new(style, &unoffered, calc, &metrics, error))
        return false;
    struct min_max_sizes sizes = content.some ? content.value : min_max_sizes_fixed(metrics.edges.at[0]);
    return geometry_metrics_fit_inline(&metrics, style, &space, calc, sizes, out, error);
}

// geometry.rs:481-514
// Fit the intrinsic border-box range to the inline offer, preferred size and bounds. The input
// range excludes the box's own size constraints.
static bool geometry_metrics_fit_inline(const struct geometry_metrics *self,
                                        const struct style_box_style *style,
                                        const struct constraint_space *space, const struct calc_table *calc,
                                        struct min_max_sizes intrinsic, struct layout_unit_bool_pair *out,
                                        enum unit_diagnostic *error) {
    struct layout_unit_option offer = constraint_space_inline_offer(space);
    struct inline_transfer_option transfer = {};
    if (!geometry_metrics_inline_transfer(self, style, &transfer, error))
        return false;
    struct min_max_sizes_layout_unit_pair fit =
        constraint_space_fit_intrinsic_inline(space, style, intrinsic, transfer);
    intrinsic = fit.first;
    struct layout_unit base = fit.second;
    struct layout_unit_x2 limits = min_max_sizes_inline_limits(
        intrinsic, style, (struct layout_unit_x2){{self->min.at[0], self->max.at[0]}}, offer,
        space->ignore_own_bounds.at[0]);
    struct layout_unit min = limits.at[0];
    struct layout_unit max = limits.at[1];
    struct layout_unit_option preferred = {};
    if (!space->ignore_own_size.at[0]) {
        struct size_keyword_option keyword = length_value_intrinsic_keyword(style->size.at[0]);
        if (keyword.some)
            preferred = size_keyword_evaluate(keyword.value, intrinsic, offer);
        else if (!constraint_space_border_size(space, style, 0, style->size.at[0], self->edges.at[0], calc,
                                               &preferred, error))
            return false;
    }
    if (preferred.some) {
        *out = (struct layout_unit_bool_pair){geometry_clamp_bounds(preferred.value, min, max), true};
        return true;
    }
    struct layout_unit width = base;
    if (self->grows.at[0])
        width = MAX_OF(layout_unit_compare, base, intrinsic.min_content);
    *out = (struct layout_unit_bool_pair){geometry_clamp_bounds(width, min, max),
                                          self->definite.at[0] || offer.some};
    return true;
}

// geometry.rs:515-526
struct min_max_sizes geometry_metrics_inline_contribution(const struct geometry_metrics *self,
                                                          struct min_max_sizes content) {
    struct layout_unit min_content = geometry_metrics_used(self, 0, content.min_content);
    struct layout_unit max_content =
        self->size.at[0].some ? min_content : geometry_metrics_used(self, 0, content.max_content);
    return (struct min_max_sizes){min_content, max_content};
}

// geometry.rs:527-529
struct layout_unit_option geometry_metrics_inner(const struct geometry_metrics *self, size_t axis) {
    if (!self->size.at[axis].some)
        return (struct layout_unit_option){};
    struct layout_unit inner = layout_unit_sub_sub(self->size.at[axis].value, self->edges.at[axis]);
    return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, inner, LAYOUT_UNIT_ZERO)};
}

// geometry.rs:533-537
struct layout_unit_option geometry_metrics_child_block_basis(const struct geometry_metrics *self,
                                                             const struct constraint_space *space) {
    struct layout_unit_option target = constraint_space_block_measurement_target(space);
    if (target.some) {
        struct layout_unit rest = layout_unit_sub_sub(target.value, self->edges.at[1]);
        return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, rest, LAYOUT_UNIT_ZERO)};
    }
    struct layout_unit_option inner = geometry_metrics_inner(self, 1);
    if (inner.some && self->definite.at[1])
        return inner;
    return (struct layout_unit_option){};
}

// geometry.rs:540-548
struct layout_unit_option geometry_metrics_flow_block_fit(const struct geometry_metrics *self,
                                                          struct layout_unit_option basis,
                                                          struct layout_unit start, struct layout_unit end) {
    if (layout_unit_equal(self->start.y, LAYOUT_UNIT_ZERO))
        start = LAYOUT_UNIT_ZERO;
    if (layout_unit_equal(self->edges.at[1], self->start.y))
        end = LAYOUT_UNIT_ZERO;
    if (!basis.some)
        return (struct layout_unit_option){};
    struct layout_unit rest = layout_unit_sub_sub(layout_unit_sub_sub(basis.value, start), end);
    return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, rest, LAYOUT_UNIT_ZERO)};
}

// geometry.rs:549-551
bool geometry_metrics_can_collapse_end(const struct geometry_metrics *self) {
    return layout_unit_equal(self->edges.at[1], self->start.y) && !self->size.at[1].some;
}

// geometry.rs:553-555
bool geometry_metrics_ends_at(const struct geometry_metrics *self, struct layout_unit height,
                              struct layout_sum cursor) {
    struct layout_unit end =
        MAX_OF(layout_unit_compare, layout_sum_saturate_to_unit(cursor), self->edges.at[1]);
    return layout_unit_equal(height, end);
}

// geometry.rs:558-561
bool geometry_metrics_measures_end_margin(const struct geometry_metrics *self) {
    return !layout_unit_equal(self->edges.at[1], self->start.y)
           || (self->size.at[1].some && !content_block_limits_any(self->content_limits)
               && !self->grows.at[1]);
}

// geometry.rs:562-564
bool geometry_metrics_empty(const struct geometry_metrics *self) {
    return layout_unit_equal(self->edges.at[1], LAYOUT_UNIT_ZERO)
           && layout_unit_equal(geometry_metrics_used(self, 1, LAYOUT_UNIT_ZERO), LAYOUT_UNIT_ZERO);
}

// geometry.rs:568-586
static void measured_block_frame_clear_float_run(struct measured_block_frame *self, enum clear_side clear,
                                                 enum types_direction dir) {
    bool clear_left = geometry_clears(clear, true, dir);
    bool clear_right = geometry_clears(clear, false, dir);
    bool left_run = layout_unit_compare(self->float_run.at[0], LAYOUT_UNIT_ZERO) > 0;
    bool right_run = layout_unit_compare(self->float_run.at[1], LAYOUT_UNIT_ZERO) > 0;
    if ((clear_left && left_run) || (clear_right && right_run)) {
        struct layout_unit sum = layout_unit_add_add(self->float_run.at[0], self->float_run.at[1]);
        self->intrinsics.max_content = MAX_OF(layout_unit_compare, self->intrinsics.max_content, sum);
        if (clear_left)
            self->float_run.at[0] = LAYOUT_UNIT_ZERO;
        if (clear_right)
            self->float_run.at[1] = LAYOUT_UNIT_ZERO;
        bool run_empty = layout_unit_equal(self->float_run.at[0], LAYOUT_UNIT_ZERO)
                         && layout_unit_equal(self->float_run.at[1], LAYOUT_UNIT_ZERO);
        if (run_empty && clear_left && clear_right)
            self->float_run_peak = LAYOUT_UNIT_ZERO;
        else
            self->float_run_peak = MAX_OF(layout_unit_compare, self->float_run_peak, sum);
    }
}

// geometry.rs:588-606
static bool measured_block_frame_record_intrinsic_float(struct measured_block_frame *self,
                                                        const struct step_context *ctx, struct node_key n,
                                                        struct min_max_sizes v, struct layout_unit *out,
                                                        enum unit_diagnostic *error) {
    struct min_max_sizes outer = {};
    if (!measured_block_frame_intrinsic_child_contribution(self, ctx, n, v, &outer, error))
        return false;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, n);
    self->intrinsics.min_content =
        MAX_OF(layout_unit_compare, self->intrinsics.min_content, outer.min_content);
    enum types_direction dir = ctx->tree->style(ctx->tree->self, ctx->node)->writing.direction;
    measured_block_frame_clear_float_run(self, style->clear, dir);
    // A float pulled out by its margin leaves the boxes beside it their width.
    size_t side = !geometry_left(style->float_, dir);
    struct layout_unit beside = MAX_OF(layout_unit_compare, outer.max_content, LAYOUT_UNIT_ZERO);
    self->float_run.at[side] = layout_unit_add_add(self->float_run.at[side], beside);
    struct layout_unit sum = layout_unit_add_add(self->float_run.at[0], self->float_run.at[1]);
    self->intrinsics.max_content = MAX_OF(layout_unit_compare, self->intrinsics.max_content, sum);
    self->float_run_peak = MAX_OF(layout_unit_compare, self->float_run_peak, sum);
    *out = self->float_run_peak;
    return true;
}

// geometry.rs:608-641
bool measured_block_frame_intrinsic_child_contribution(const struct measured_block_frame *self,
                                                       const struct step_context *ctx, struct node_key n,
                                                       struct min_max_sizes v, struct min_max_sizes *out,
                                                       enum unit_diagnostic *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, n);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct writing parent_writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    struct layout_sides m = {};
    if (!geometry_sides(style->margin, measured_block_frame_inline_basis(self), calc, &m, error))
        return false;
    struct layout_unit_x2_x2 physical = logical_physical_axis_sides(parent_writing, m);
    struct layout_unit_x2 m_inline = physical.at[0];
    // Reapplying the preferred width loses a replaced leaf's cyclic
    // maximum or a table's column minimums.
    struct min_max_sizes contribution = v;
    bool reapply = !(leaf_sizing_is_replaced(style->leaf_sizing) || style->display == STYLE_DISPLAY_TABLE
                     || logical_is_orthogonal(parent_writing, style->writing)
                     || style_box_style_uses_intrinsic_keyword(style, 0));
    if (reapply) {
        struct constraint_space space = measured_block_frame_child_space(self, ctx, n);
        space.available =
            (struct available_x2){{{.kind = AVAILABLE_MAX_CONTENT}, {.kind = AVAILABLE_MAX_CONTENT}}};
        struct geometry_metrics metrics = {};
        if (!geometry_metrics_new(style, &space, calc, &metrics, error))
            return false;
        struct min_max_sizes inner = {layout_unit_sub_sub(v.min_content, metrics.edges.at[0]),
                                      layout_unit_sub_sub(v.max_content, metrics.edges.at[0])};
        contribution = geometry_metrics_inline_contribution(&metrics, inner);
    }
    struct layout_unit margins = layout_unit_add_add(m_inline.at[0], m_inline.at[1]);
    *out = (struct min_max_sizes){layout_unit_add_add(contribution.min_content, margins),
                                  layout_unit_add_add(contribution.max_content, margins)};
    return true;
}

// geometry.rs:643-684
bool measured_block_frame_record_intrinsic_child(struct measured_block_frame *self,
                                                 const struct step_context *ctx, struct node_key n,
                                                 struct min_max_sizes v, enum unit_diagnostic *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, n);
    if (style->float_ != FLOAT_SIDE_NONE) {
        struct layout_unit ignored = {};
        return measured_block_frame_record_intrinsic_float(self, ctx, n, v, &ignored, error);
    }
    struct min_max_sizes outer = {};
    if (!measured_block_frame_intrinsic_child_contribution(self, ctx, n, v, &outer, error))
        return false;
    const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
    if (style->part.some && style->part.value == BOX_PART_RENDERED_LEGEND && !self->metrics.size.at[0].some) {
        // The anonymous content box measures percentage padding against
        // zero. Only the legend uses the fieldset's resolved padding.
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        struct layout_unit_x2 edges = {};
        if (!resolve_box_edges(parent, (struct layout_unit_option){true, LAYOUT_UNIT_ZERO}, calc, &edges,
                               error))
            return false;
        struct layout_unit fixed_edges = edges.at[0];
        if (constraint_space_padding_basis(&self->space).some) {
            struct layout_unit extra = layout_unit_sub_sub(self->metrics.edges.at[0], fixed_edges);
            outer.min_content = layout_unit_add_add(outer.min_content, extra);
            outer.max_content = layout_unit_add_add(outer.max_content, extra);
        }
        self->metrics.edges.at[0] = fixed_edges;
    }
    self->intrinsics.min_content =
        MAX_OF(layout_unit_compare, self->intrinsics.min_content, outer.min_content);
    if (geometry_separate(style)) {
        measured_block_frame_clear_float_run(self, style->clear, parent->writing.direction);
        struct layout_unit runs = layout_unit_add_add(self->float_run.at[0], self->float_run.at[1]);
        struct layout_unit sum = layout_unit_add_add(runs, outer.max_content);
        self->intrinsics.max_content = MAX_OF(layout_unit_compare, self->intrinsics.max_content, sum);
    } else {
        struct layout_unit runs = layout_unit_add_add(self->float_run.at[0], self->float_run.at[1]);
        struct layout_unit reached = MAX_OF(layout_unit_compare, self->intrinsics.max_content, runs);
        self->intrinsics.max_content = MAX_OF(layout_unit_compare, reached, outer.max_content);
    }
    self->float_run = (struct layout_unit_x2){{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
    self->float_run_peak = LAYOUT_UNIT_ZERO;
    return true;
}

// geometry.rs:687-738
struct frame_answer_layout_refusal_result_option geometry_try_answer_empty_block(
    const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    if (kind->kind != QUESTION_KIND_LAYOUT && kind->kind != QUESTION_KIND_MEASURE)
        return (struct frame_answer_layout_refusal_result_option){};
    const struct constraint_space *sp = kind->kind == QUESTION_KIND_LAYOUT ? &kind->layout : &kind->measure;
    if (!sp->new_formatting_context || sp->fragmentainer.some || sp->incoming_break.some
        || sp->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB)
        return (struct frame_answer_layout_refusal_result_option){};
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, ctx->node);
    if (s->display != STYLE_DISPLAY_BLOCK || style_box_style_uses_ratio(s) || s->block
        || style_box_style_is_scroll_container(s) || style_box_style_uses_intrinsic_keyword(s, 0)
        || ctx->tree->children(ctx->tree->self, ctx->node).count
        || ctx->tree->text(ctx->tree->self, ctx->node).length)
        return (struct frame_answer_layout_refusal_result_option){};
    job_budget_charge(budget, 1);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct geometry_metrics metrics = {};
    enum unit_diagnostic error = {};
    if (!geometry_metrics_new(s, sp, calc, &metrics, &error))
        return (struct frame_answer_layout_refusal_result_option){
            .some = true, .value = {.ok = false, .error = layout_refusal_from_unit_diagnostic(error)}};
    struct layout_unit width = geometry_metrics_used(&metrics, 0, LAYOUT_UNIT_ZERO);
    struct layout_unit height = geometry_metrics_used(&metrics, 1, LAYOUT_UNIT_ZERO);
    struct layout_size size = {width, height};
    struct layout_unit bfc_offset = sp->margin_strut.positive;
    bfc_offset = layout_unit_add_add(bfc_offset, sp->margin_strut.negative);
    if (sp->bfc_offset.some)
        bfc_offset = sp->bfc_offset.value.y;
    struct fragment f = fragment_default();
    f.node = ctx->node;
    f.key = ctx->key.value;
    f.size = size;
    f.padding = metrics.padding;
    f.border = s->border;
    f.overflow = cold_child_border_box(size);
    f.bfc_block_offset = (struct layout_unit_option){true, bfc_offset};
    f.proof = geometry_metrics_block_proof(&metrics, height);
    f.provisional = ctx->provisional;
    struct fragment_id id = fragment_arena_insert(ctx->arena, f);
    return (struct frame_answer_layout_refusal_result_option){
        .some = true, .value = {.ok = true, .value = {.kind = FRAME_ANSWER_LAYOUT, .layout = id}}};
}
