// layout/flex/src/intrinsic.rs
#include "layout-flex.h"

static void intrinsic_accumulate(struct intrinsic *self, const struct step_context *ctx,
                                 struct item_item item, struct min_max_sizes sizes);

// `LengthValue::Keyword(SizeKeyword::FitContent)`.
static bool length_is_fit_content(struct length_value value) {
    return value.kind == LENGTH_VALUE_KEYWORD && value.keyword == SIZE_KEYWORD_FIT_CONTENT;
}

// intrinsic.rs:23-46
bool intrinsic_new(struct node_key node, struct intrinsic_input input, const struct step_context *ctx,
                   struct box_children children, struct intrinsic *out, enum unit_diagnostic *error) {
    struct constraint_space space = intrinsic_input_content_space(&input);
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, node);
    struct container c;
    if (!container_new(style, &space, ctx->tree->calc_table(ctx->tree->self), &c, error))
        return false;
    bool fits = c.main == 1 || style->flex_wrap == STYLE_FLEX_WRAP_NOWRAP
                || !natural_has_negative_margin(ctx->tree, ctx->tree->children(ctx->tree->self, node));
    input.max_content_only &= fits;
    *out = (struct intrinsic){
        .input = input,
        .c = c,
        .children = children,
        .pending = {},
        .sums = {.at = {LAYOUT_SUM_ZERO, LAYOUT_SUM_ZERO}},
        .count = 0,
        .measuring_columns = false,
        .has_baseline_item = false,
        .has_column_child = false,
    };
    return true;
}

// intrinsic.rs:47-138
static void intrinsic_accumulate(struct intrinsic *self, const struct step_context *ctx,
                                 struct item_item item, struct min_max_sizes sizes) {
    const struct container *c = &self->c;
    const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, item.node);
    bool replaced = leaf_sizing_is_replaced(s->leaf_sizing);
    bool orthogonal = item.axis != c->main;
    size_t child_inline_axis = orthogonal;
    // A ratio transfer supplies a content basis for distribution. Only a resolved basis
    // length, or the width that an automatic basis takes, can clamp the preferred
    // contribution (§9.9.3).
    bool sized = length_value_is_auto(s->flex_basis) && item.metrics.size.at[item.axis].some;
    struct layout_unit_option base = {};
    if (item.base.some && c->main == 0 && (item.basis_from_length || sized))
        base = (struct layout_unit_option){
            true, layout_unit_add_add(item.base.value, item.metrics.edges.at[item.axis])};
    bool reads_offer = length_is_fit_content(s->min_size.at[0]) || length_is_fit_content(s->max_size.at[0]);
    struct min_max_sizes contribution = sizes;
    if (c->main == 0 && !orthogonal) {
        if (!replaced && box_metrics_has_ratio(&item.metrics) && !item_item_has_definite_height(&item))
            sizes = min_max_sizes_constrained(sizes, box_metrics_ratio_inline_limits(&item.metrics, s),
                                              (struct size_keyword_option){}, (struct layout_unit_option){});
        struct min_max_sizes fitted = item_item_resolve_inline_keywords(&item, s, sizes.max_content, sizes);
        if (length_is_fit_content(s->min_size.at[0])) {
            // As in Chromium, only the narrowest fit holds the flex base size.
            struct layout_unit edges = item.metrics.edges.at[0];
            item.metrics.min.at[0] = MAX_OF(layout_unit_compare, fitted.min_content, edges);
            item.minimum =
                (struct layout_unit_option){true, layout_unit_sub_sub(item.metrics.min.at[0], edges)};
        }
        contribution =
            style_box_style_ratio_can_grow_to_content(s, 0) ? item_item_ratio_sizes(&item, s, sizes) : fitted;
    }
    if (c->main == 0)
        item_item_supply_content(&item, s, sizes.min_content, sizes.max_content);
    struct min_max_sizes column = item_item_column_sizes(&item, s, c, contribution);
    struct intrinsic_size_keyword_option pref_kw =
        flex_item_keywords_preferred(item.keywords, child_inline_axis);
    struct layout_unit gap = self->count == 0 ? LAYOUT_UNIT_ZERO : c->gap.at[0];
    struct layout_unit floor = layout_unit_add_add(item.minimum.some ? item.minimum.value : LAYOUT_UNIT_ZERO,
                                                   item.metrics.edges.at[item.axis]);
    struct layout_unit_layout_unit_pair_option basis = {};
    if (base.some)
        basis = (struct layout_unit_layout_unit_pair_option){
            true,
            {base.value, MAX_OF(layout_unit_compare,
                                box_metrics_clamp(&item.metrics, child_inline_axis, base.value), floor)}};
    bool fits_limits = !orthogonal && (c->main == 1 || reads_offer);
    // A percentage lets a replaced item shrink to its minimum (CSS Sizing 3 §5.2.2).
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    bool shrinks = replaced && !orthogonal
                   && (length_value_reads_basis(s->size.at[0], calc)
                       || length_value_reads_basis(s->max_size.at[0], calc));
    struct layout_unit parts[2] = {column.min_content, column.max_content};
    for (size_t i = 0; i < 2; i++) {
        struct layout_unit part = parts[i];
        struct layout_unit value;
        if (!pref_kw.some)
            value = item.metrics.size.at[child_inline_axis].some
                        ? item.metrics.size.at[child_inline_axis].value
                        : part;
        else if (pref_kw.value == INTRINSIC_SIZE_KEYWORD_MIN_CONTENT)
            value = shrinks ? column.max_content : column.min_content;
        else if (pref_kw.value == INTRINSIC_SIZE_KEYWORD_MAX_CONTENT)
            value = column.max_content;
        else
            value = part;
        bool sum = c->main == 0 && (i == 1 || parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP);
        if (fits_limits)
            item_item_fit_width_limits(&item, s, part, column);
        struct layout_unit border = box_metrics_clamp(&item.metrics, child_inline_axis, value);
        if (shrinks && i == 0)
            border = MAX_OF(layout_unit_compare, item.metrics.min.at[0], item.metrics.edges.at[0]);
        else if (c->main == 0)
            border = MAX_OF(layout_unit_compare, border, floor);
        if (c->main == 0) {
            if (sum && basis.some) {
                struct layout_unit base_size = basis.value.first;
                struct layout_unit hypothetical = basis.value.second;
                int order = layout_unit_compare(border, base_size);
                bool stays = (order > 0 && s->flex_grow == 0.0f) || (order < 0 && s->flex_shrink == 0.0f);
                if (stays)
                    border = hypothetical;
            }
        } else if (s->display == STYLE_DISPLAY_TABLE) {
            border = MAX_OF(layout_unit_compare, border, column.min_content);
        }
        int64_t outer = (int64_t)layout_unit_raw(border) + item_item_margin_sum(&item, c, 0);
        int64_t prev = layout_sum_raw(self->sums.at[i]);
        int64_t next = sum ? prev + outer + (int64_t)layout_unit_raw(gap) : (prev > outer ? prev : outer);
        self->sums.at[i] = layout_sum_from_raw(next);
    }
    self->has_baseline_item |=
        item.align == STYLE_ALIGN_ITEMS_BASELINE || item.align == STYLE_ALIGN_ITEMS_LAST_BASELINE;
    self->has_column_child |= style_box_style_establishes_columns(s);
    self->count += 1;
}

// intrinsic.rs:139-315
struct frame_step intrinsic_step(struct intrinsic *self, const struct step_context *ctx,
                                 struct job_budget *budget) {
    (void)budget;
    const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
    if (self->pending.some) {
        struct item_item item = self->pending.value;
        self->pending = (struct item_item_option){};
        const struct style_box_style *s = ctx->tree->style(ctx->tree->self, item.node);
        struct frame_answer answer = item_child_answer(ctx);
        struct min_max_sizes sizes;
        // A row needs the orthogonal item's fitted inline size to
        // know how many lines contribute to its block size.
        if (answer.kind == FRAME_ANSWER_INTRINSIC && item.axis != self->c.main) {
            struct layout_unit_option cross_offer = item_item_cross_offer(&item, &self->c);
            struct layout_unit offer = cross_offer.some ? cross_offer.value : LAYOUT_UNIT_MAX;
            struct layout_unit preferred = item_item_cross_preference(&item, s, offer, answer.intrinsic);
            item.cross = (struct layout_unit_option){true, box_metrics_clamp(&item.metrics, 0, preferred)};
            struct constraint_space space = item_item_base_space(&item, s, &self->c, self->input.env);
            struct job_question question = item_item_question(
                &item, s, (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space});
            self->pending = (struct item_item_option){true, item};
            return (struct frame_step){.kind = FRAME_STEP_ASK, .ask = question};
        }
        if (answer.kind == FRAME_ANSWER_INTRINSIC) {
            sizes = answer.intrinsic;
        } else {
            struct layout_size size = fragment_arena_borrow(ctx->arena, answer.layout)->size;
            struct layout_unit inline_sz = types_logical_size(self->c.writing, size).at[0];
            sizes = min_max_sizes_fixed(inline_sz);
        }
        intrinsic_accumulate(self, ctx, item, sizes);
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    struct node_key_option_option next = box_children_step(&self->children, ctx->tree);
    if (next.some) {
        if (next.value.some) {
            struct node_key node = next.value.value;
            const struct style_box_style *s = ctx->tree->style(ctx->tree->self, node);
            if (natural_in_flow(s)) {
                struct item_item item;
                enum unit_diagnostic error;
                if (!item_item_new(node, parent, s, &self->c, ctx->tree->calc_table(ctx->tree->self), false,
                                   &item, &error))
                    return frame_step_from_unit_diagnostic(error);
                bool orthogonal = item.axis != self->c.main;
                bool can_skip = item.metrics.size.at[0].some && s->display != STYLE_DISPLAY_TABLE
                                && !orthogonal && !item_item_has_keywords(&item, s, 0)
                                && !s->aspect_ratio.some && s->leaf_sizing.kind == LEAF_SIZING_INTRINSIC
                                && !ctx->tree->has_measured_leaf(ctx->tree->self, node)
                                && ctx->tree->hints(ctx->tree->self, node).intrinsic_depends_on_block == 0
                                && (self->c.main == 1 || (item.base.some && item.minimum.some));
                if (can_skip) {
                    intrinsic_accumulate(self, ctx, item, (struct min_max_sizes){});
                    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
                }
                // A keyword refers to the content, not to the item's own width.
                bool reads_content = !item.minimum.some || item_item_has_keywords(&item, s, 0);
                struct job_question question;
                if (!orthogonal && self->c.main == 0 && reads_content) {
                    question = item_item_content_question(&item, s, &self->c, ctx, self->input.env,
                                                          (struct layout_unit_option){});
                } else {
                    struct constraint_space space = item_item_base_space(&item, s, &self->c, self->input.env);
                    // The column's height is the room for the item's lines, as in the layout.
                    struct layout_unit_option height = container_orthogonal_room(&self->c);
                    if (height.some && orthogonal && self->c.main == 1) {
                        int64_t room =
                            (int64_t)layout_unit_raw(height.value) - item_item_margin_sum(&item, &self->c, 1);
                        space.available.at[0] = (struct available){
                            .kind = AVAILABLE_DEFINITE,
                            .definite = MAX_OF(layout_unit_compare, geometry_unit(room), LAYOUT_UNIT_ZERO)};
                    }
                    struct question_kind kind;
                    if (orthogonal && !item_item_fits_inline_bounds(&item)) {
                        kind = (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space};
                    } else {
                        item_item_use_preferred_height(&item, s, &space);
                        kind = (struct question_kind){.kind = QUESTION_KIND_INTRINSIC,
                                                      .intrinsic =
                                                          item_intrinsic_input(ctx->tree, node, &space)};
                    }
                    question = item_item_question(&item, s, kind);
                }
                // A lower bound for each minimum keeps the minimum sums lower bounds
                // and leaves the maximum sums exact. Only keywords read the minimum.
                if (question.kind.kind == QUESTION_KIND_INTRINSIC) {
                    struct intrinsic_input *input = &question.kind.intrinsic;
                    input->max_content_only = self->input.max_content_only
                                              && !style_box_style_uses_intrinsic_keyword(parent, 0)
                                              && item_item_max_content_suffices(&item, s, &self->c);
                }
                self->pending = (struct item_item_option){true, item};
                return (struct frame_step){.kind = FRAME_STEP_ASK, .ask = question};
            }
        }
        return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
    }
    struct layout_unit edges = self->c.metrics.edges.at[0];
    // Measure content before the parent transfers an orthogonal item's
    // main limits or uses this width to resolve intrinsic height limits.
    bool intrinsic_bound =
        !self->input.ignore_inline_bounds && style_box_style_has_intrinsic_bounds(parent, 0);
    bool content_only = self->input.ignore_preferred_inline_size
                        && (!self->input.definite_block.some || !natural_in_flow(parent) || intrinsic_bound
                            || length_value_is_intrinsic_keyword(parent->size.at[1])
                            || (style_box_style_has_intrinsic_bounds(parent, 1)
                                && !style_box_style_has_intrinsic_bounds(parent, 0))
                            || flex_item_keywords_preferred(parent->flex_item_keywords, 1).some);
    struct layout_unit_option transferred = {};
    if (!content_only && self->c.inner.at[1].some)
        transferred =
            box_metrics_ratio(&self->c.metrics, parent, 0,
                              layout_unit_add_add(self->c.inner.at[1].value, self->c.metrics.edges.at[1]));
    struct layout_unit sum_min =
        MAX_OF(layout_unit_compare, layout_sum_saturate_to_unit(self->sums.at[0]), LAYOUT_UNIT_ZERO);
    struct layout_unit min = MAX_OF(layout_unit_compare, layout_unit_add_add(sum_min, edges),
                                    transferred.some ? transferred.value : edges);
    struct layout_unit sum_max =
        MAX_OF(layout_unit_compare, layout_sum_saturate_to_unit(self->sums.at[1]), LAYOUT_UNIT_ZERO);
    struct layout_unit max = layout_unit_add_add(sum_max, edges);
    if (self->c.main == 1 && self->count > 1 && parent->flex_wrap != STYLE_FLEX_WRAP_NOWRAP
        && (self->c.inner.at[1].some || self->c.break_height.some
            || (self->has_baseline_item && !self->has_column_child))) {
        if (!self->measuring_columns) {
            struct constraint_space space = intrinsic_input_content_space(&self->input);
            self->measuring_columns = true;
            return (struct frame_step){.kind = FRAME_STEP_ASK,
                                       .ask = {.solver = SOLVER_FLEX,
                                               .node = ctx->node,
                                               .kind = {.kind = QUESTION_KIND_MEASURE, .measure = space}}};
        }
        struct frame_answer answer = item_child_answer(ctx);
        if (answer.kind != FRAME_ANSWER_LAYOUT)
            UNREACHABLE("expected column measurement");
        struct layout_size size = fragment_arena_borrow(ctx->arena, answer.layout)->size;
        max = types_logical_size(self->c.writing, size).at[0];
    }
    const struct box_metrics *metrics = &self->c.metrics;
    struct layout_unit_x2 limits = {
        .at = {metrics->min.at[0], metrics->max.at[0].some ? metrics->max.at[0].value : LAYOUT_UNIT_MAX}};
    struct min_max_sizes raw = {min, MAX_OF(layout_unit_compare, max, min)};
    if (!style_box_style_uses_intrinsic_keyword(parent, 0)) {
        if (!self->input.ignore_preferred_inline_size) {
            struct inline_transfer_option fit = container_inline_transfer(&self->c, parent);
            if (fit.some)
                raw = inline_transfer_apply(&fit.value, raw);
        }
        struct min_max_sizes sizes = min_max_sizes_constrained(raw, limits, (struct size_keyword_option){},
                                                               (struct layout_unit_option){});
        return (struct frame_step){.kind = FRAME_STEP_FINISH,
                                   .finish = {.kind = FRAME_ANSWER_INTRINSIC, .intrinsic = sizes}};
    }
    // A parent-assigned height sets a floor on the content range.
    // With a definite inline preference it supplies both intrinsic limits.
    struct layout_unit_option limit = {};
    if (transferred.some && self->input.ignore_preferred_inline_size
        && style_box_style_has_intrinsic_bounds(parent, 0) && self->c.metrics.size.at[0].some)
        limit = transferred;
    // With automatic height the block limits still constrain the range
    // used to resolve an intrinsic inline bound (CSS Sizing 4 §4.4).
    // Only the layout pass knows which margins reduce a stretch limit.
    if (limit.some) {
        raw = min_max_sizes_fixed(limit.value);
    } else if (!self->input.ignore_preferred_inline_size && !self->input.definite_block.some
               && !self->input.ignore_inline_bounds) {
        struct inline_transfer_option fit = container_inline_transfer(&self->c, parent);
        if (fit.some)
            raw = inline_transfer_apply(&fit.value, raw);
    } else if (!transferred.some && !content_only && self->input.ignore_inline_bounds
               && style_box_style_has_intrinsic_bounds(parent, 0)
               && !style_box_style_uses_stretch(parent, 1)) {
        raw = min_max_sizes_constrained(raw, box_metrics_ratio_inline_limits(metrics, parent),
                                        (struct size_keyword_option){}, (struct layout_unit_option){});
    }
    struct min_max_sizes out =
        intrinsic_input_inline_contribution(&self->input, parent, raw, limits, metrics->size.at[0]);
    return (struct frame_step){.kind = FRAME_STEP_FINISH,
                               .finish = {.kind = FRAME_ANSWER_INTRINSIC, .intrinsic = out}};
}
