// layout/flex/src/layout/cold.rs
#include "../layout-flex.h"

static struct frame_step_option step_some(struct frame_step step) {
    return (struct frame_step_option){true, step};
}

static struct frame_step_option ask_step(struct job_question question) {
    return step_some((struct frame_step){.kind = FRAME_STEP_ASK, .ask = question});
}

// cold.rs:221-539
struct frame_step_option layout_step_cold_loop(struct layout *self, struct step_context *ctx,
                                               const struct style_box_style *parent,
                                               struct job_budget *budget, uint32_t *steps, uint32_t limit,
                                               uint32_t *before_scroll) {
    (void)before_scroll;
    size_t a = self->c.main;
    for (;;) {
        switch (self->phase.kind) {
        case LAYOUT_PHASE_COLLECT:
        case LAYOUT_PHASE_BASE:
        case LAYOUT_PHASE_BASE_ANSWER:
        case LAYOUT_PHASE_LINE:
        case LAYOUT_PHASE_RESOLVE:
        case LAYOUT_PHASE_CROSS:
        case LAYOUT_PHASE_CROSS_ANSWER:
        case LAYOUT_PHASE_PACK:
        case LAYOUT_PHASE_PLACE:
        case LAYOUT_PHASE_PLACE_ANSWER:
        case LAYOUT_PHASE_FINISH:
            return (struct frame_step_option){};
        default:
            break;
        }
        if (*steps >= limit || !job_budget_charge(budget, 1))
            return step_some((struct frame_step){.kind = FRAME_STEP_CONTINUE});
        *steps += 1;
        switch (self->phase.kind) {
        case LAYOUT_PHASE_CHECK_TEXT: {
            bool inline_size = self->phase.check_text.inline_size;
            struct bool_option scan = box_children_scan_text(&self->children, ctx->tree, ctx->node);
            if (scan.some) {
                if (scan.value) {
                    self->independent = false;
                    self->resume = nullptr;
                }
                bool empty = !scan.value && ctx->tree->children(ctx->tree->self, ctx->node).count == 0;
                self->phase = layout_first_phase(inline_size, empty, self->resume != nullptr);
            }
            break;
        }
        case LAYOUT_PHASE_REBREAK: {
            struct layout_refusal refusal;
            if (!layout_rebreak(self, ctx->tree, parent, &refusal))
                return step_some((struct frame_step){.kind = FRAME_STEP_REFUSE, .refuse = refusal});
            break;
        }
        case LAYOUT_PHASE_RESUME_CHECK: {
            self->fast = false;
            struct bool_option check =
                self->resume->check(self->resume->self, ctx, &self->c, &self->in_source_order);
            if (!check.some) {
                enum unit_diagnostic error;
                if (!layout_restart(self, ctx, parent, &error))
                    return step_some(frame_step_from_unit_diagnostic(error));
            } else if (check.value) {
                if (source_order_is_empty(&self->in_source_order))
                    self->phase = (struct layout_phase){LAYOUT_PHASE_FINISH};
                else
                    self->phase = (struct layout_phase){LAYOUT_PHASE_BASE};
            }
            break;
        }
        case LAYOUT_PHASE_INLINE_SIZE: {
            self->phase = (struct layout_phase){LAYOUT_PHASE_INLINE_SIZE_ANSWER};
            struct intrinsic_input input = item_intrinsic_input(ctx->tree, ctx->node, &self->space);
            input.ignore_inline_bounds |= self->space.stretch_fit.at[0].some;
            // Carry the fitted height into the probe so it cannot subtract margins again.
            if (self->space.stretch_fit.at[1].some && parent->aspect_ratio.some
                && !(self->c.ratio_axis.some && self->c.ratio_axis.value == 1) && self->c.definite.at[1]) {
                struct layout_unit_option inner = self->c.inner.at[1];
                input.definite_block =
                    inner.some
                        ? (struct layout_unit_option){true, layout_unit_add_add(inner.value,
                                                                                self->c.metrics.edges.at[1])}
                        : (struct layout_unit_option){};
            }
            if (style_box_style_uses_intrinsic_keyword(parent, 0)) {
                input.ignore_preferred_inline_size = true;
                input.ignore_inline_bounds = true;
            }
            struct job_question question = {
                .solver = SOLVER_FLEX,
                .node = ctx->node,
                .kind = {.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input},
            };
            return ask_step(question);
        }
        case LAYOUT_PHASE_INLINE_SIZE_ANSWER: {
            struct frame_answer answer = item_child_answer(ctx);
            if (answer.kind != FRAME_ANSWER_INTRINSIC)
                UNREACHABLE("expected intrinsic flex sizes");
            struct min_max_sizes sizes = answer.intrinsic;
            bool has_kw = style_box_style_uses_intrinsic_keyword(parent, 0);
            struct layout_unit border;
            bool was_kw_definite = false;
            if (!has_kw) {
                if (self->c.inner.at[0].some) {
                    // A transferred preferred inline size uses the min-content
                    // floor before line collection (CSS Sizing 4 §4.3).
                    struct layout_unit inline_size =
                        layout_unit_add_add(self->c.inner.at[0].value, self->c.metrics.edges.at[0]);
                    border = MAX_OF(layout_unit_compare, inline_size, sizes.min_content);
                } else {
                    border = min_max_sizes_fit(sizes, self->space.available.at[0]);
                }
            } else {
                struct layout_unit_option offer = constraint_space_inline_offer(&self->space);
                struct box_metrics metrics = self->c.metrics;
                struct inline_transfer_option transfer = container_inline_transfer(&self->c, parent);
                if (self->space.ignore_own_bounds.at[0])
                    transfer = (struct inline_transfer_option){};
                struct min_max_sizes_layout_unit_pair fitted =
                    constraint_space_fit_intrinsic_inline(&self->space, parent, sizes, transfer);
                sizes = fitted.first;
                struct layout_unit base = fitted.second;
                struct layout_unit_x2 bounds = {
                    {metrics.min.at[0], metrics.max.at[0].some ? metrics.max.at[0].value : LAYOUT_UNIT_MAX}};
                struct layout_unit_x2 limits = min_max_sizes_inline_limits(
                    sizes, parent, bounds, offer, self->space.ignore_own_bounds.at[0]);
                struct layout_unit min = limits.at[0];
                struct layout_unit max = limits.at[1];
                struct layout_unit_option preferred = {};
                if (!self->space.ignore_own_size.at[0]) {
                    struct size_keyword_option kw = length_value_intrinsic_keyword(parent->size.at[0]);
                    if (kw.some) {
                        struct layout_unit_option evaluated = size_keyword_evaluate(kw.value, sizes, offer);
                        preferred = (struct layout_unit_option){true, evaluated.some ? evaluated.value
                                                                                     : sizes.max_content};
                    } else {
                        preferred = metrics.size.at[0];
                    }
                }
                struct layout_unit width;
                if (self->c.inner.at[0].some) {
                    width = layout_unit_add_add(self->c.inner.at[0].value, metrics.edges.at[0]);
                    if (self->c.ratio_axis.some && self->c.ratio_axis.value == 0
                        && style_box_style_ratio_can_grow_to_content(parent, 0))
                        width = MAX_OF(layout_unit_compare, width, sizes.min_content);
                } else {
                    width = preferred.some ? preferred.value : base;
                }
                bool definite = preferred.some || (parent->display == STYLE_DISPLAY_FLEX && offer.some);
                self->c.metrics.min.at[0] = min;
                border = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, width, max), min);
                was_kw_definite = definite;
            }
            enum unit_diagnostic error;
            const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
            if (!container_set_intrinsic_inline(&self->c, parent, border, &self->space, calc, &error))
                return step_some(frame_step_from_unit_diagnostic(error));
            if (was_kw_definite) {
                self->c.definite.at[0] = true;
                self->space.available.at[0] = (struct available){AVAILABLE_DEFINITE, .definite = border};
            }
            // Re-resolve percentage bases on wrapped rows after determining
            // the used min-content width.
            if (a == 0 && parent->flex_wrap != STYLE_FLEX_WRAP_NOWRAP
                && self->space.available.at[0].kind == AVAILABLE_MIN_CONTENT) {
                if (!self->c.inner.at[0].some)
                    UNREACHABLE("called `Option::unwrap()` on a `None` value");
                struct layout_unit width = self->c.inner.at[0].value;
                self->c.definite.at[0] = true;
                self->space.available.at[0] = (struct available){
                    AVAILABLE_DEFINITE, .definite = layout_unit_add_add(width, self->c.metrics.edges.at[0])};
            }
            self->phase = (struct layout_phase){LAYOUT_PHASE_COLLECT};
            break;
        }
        case LAYOUT_PHASE_BASE_FIT_ANSWER: {
            struct layout_unit offer = self->phase.base_fit_answer.first;
            bool fitted_minimum = self->phase.base_fit_answer.second;
            bool max_first = self->phase.base_fit_answer.third;
            struct frame_answer answer = item_child_answer(ctx);
            if (answer.kind != FRAME_ANSWER_INTRINSIC)
                UNREACHABLE("expected the flex item's intrinsic inline sizes");
            struct min_max_sizes sizes = answer.intrinsic;
            if (self->items.count == 0)
                UNREACHABLE("called `Option::unwrap()` on a `None` value");
            struct item_item *item = &self->items.at[self->items.count - 1];
            const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item->node);
            if (max_first && layout_unit_compare(sizes.max_content, offer) > 0) {
                struct env_revision env = self->space.env;
                struct layout_unit_job_question_bool_triple_option fit =
                    item_item_fit_inline_question(item, style, &self->c, ctx, env, false);
                if (!fit.some)
                    UNREACHABLE("the fit question this phase asked");
                self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_BASE_FIT_ANSWER,
                                                    .base_fit_answer = {offer, fitted_minimum, false}};
                return ask_step(fit.value.second);
            }
            const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
            struct layout_unit inline_size;
            enum unit_diagnostic error;
            if (!item_item_resolve_inline_fit(item, style, offer, sizes, &self->c, calc, &inline_size,
                                              &error))
                return step_some(frame_step_from_unit_diagnostic(error));
            if (!fitted_minimum)
                item->cross = (struct layout_unit_option){true, inline_size};
            struct layout_unit_option fitted_inline = {};
            if (fitted_minimum)
                fitted_inline = (struct layout_unit_option){true, inline_size};
            struct job_question_option measured =
                layout_measure_base(self, ctx, parent, style, fitted_inline, 64);
            if (measured.some)
                return ask_step(measured.value);
            break;
        }
        case LAYOUT_PHASE_MINIMUM: {
            if (self->i == self->lines.at[self->line].end) {
                self->phase = (struct layout_phase){LAYOUT_PHASE_RESOLVE};
                break;
            }
            struct item_item *item = &self->items.at[self->i];
            // A height given to the row later is the image's, and by its ratio another
            // least width (CSS Flexbox 1 §4.5).
            self->proved &=
                (a != 0 || !item->stretch
                 || !leaf_sizing_is_replaced(ctx->tree->style(ctx->tree->self, item->node)->leaf_sizing));
            if (!item->minimum.some && self->targets.at[self->i].css.shrink > 0.) {
                const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item->node);
                struct env_revision env = self->space.env;
                struct layout_unit_job_question_bool_triple_option fit =
                    item_item_refit_question(item, style, &self->c, ctx, env);
                if (!fit.some)
                    fit = item_item_fit_inline_question(item, style, &self->c, ctx, env, true);
                if (fit.some) {
                    self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_MINIMUM_FIT_ANSWER,
                                                        .minimum_fit_answer = fit.value.first};
                    return ask_step(fit.value.second);
                }
                self->phase = (struct layout_phase){LAYOUT_PHASE_MINIMUM_ANSWER};
                return ask_step(item_item_content_question(item, style, &self->c, ctx, env,
                                                           (struct layout_unit_option){}));
            }
            self->i += 1;
            break;
        }
        case LAYOUT_PHASE_MINIMUM_FIT_ANSWER: {
            struct layout_unit offer = self->phase.minimum_fit_answer;
            struct frame_answer answer = item_child_answer(ctx);
            if (answer.kind != FRAME_ANSWER_INTRINSIC)
                UNREACHABLE("expected the flex item's intrinsic inline sizes");
            struct item_item *item = &self->items.at[self->i];
            const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item->node);
            const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
            struct layout_unit inline_size;
            enum unit_diagnostic error;
            if (!item_item_resolve_inline_fit(item, style, offer, answer.intrinsic, &self->c, calc,
                                              &inline_size, &error))
                return step_some(frame_step_from_unit_diagnostic(error));
            self->phase = (struct layout_phase){LAYOUT_PHASE_MINIMUM_ANSWER};
            return ask_step(item_item_content_question(item, style, &self->c, ctx, self->space.env,
                                                       (struct layout_unit_option){true, inline_size}));
        }
        case LAYOUT_PHASE_MINIMUM_ANSWER: {
            self->proved &=
                (a != 1 || !(ctx->child_proof.some && ctx->child_proof.value == HEIGHT_PROOF_UNPROVED));
            struct item_item *item = &self->items.at[self->i];
            item_item_read_content(item, ctx, self->space.available.at[a], &self->c);
            if (!item->minimum.some)
                UNREACHABLE("called `Option::unwrap()` on a `None` value");
            self->targets.at[self->i].css.min = item->minimum.value;
            self->i += 1;
            self->phase = (struct layout_phase){LAYOUT_PHASE_MINIMUM};
            break;
        }
        case LAYOUT_PHASE_CROSS_FIT_ANSWER: {
            struct available offer = self->phase.cross_fit_answer;
            struct item_item *item = &self->items.at[self->i];
            const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item->node);
            struct layout_unit fitted =
                item_item_read_cross_fit(item, style, &self->c, ctx, offer, self->targets.at[self->i].size);
            // The final line can still change a stretch size or limit.
            bool measure = item->stretch || item->stretch_bound;
            struct job_question question = item_item_layout_question(
                item, style, &self->c, self->space.env, self->targets.at[self->i].size,
                (struct layout_unit_bool_pair_option){}, measure,
                item_item_uses_ratio_content_floor(item, style)
                    && !leaf_sizing_is_replaced(style->leaf_sizing));
            struct constraint_space *space;
            if (question.kind.kind == QUESTION_KIND_MEASURE)
                space = &question.kind.measure;
            else if (question.kind.kind == QUESTION_KIND_LAYOUT)
                space = &question.kind.layout;
            else
                UNREACHABLE("internal error: entered unreachable code");
            space->fixed.at[0] = (struct layout_unit_definite_pair_option){true, {fitted, {true}}};
            space->available.at[0] = (struct available){AVAILABLE_DEFINITE, .definite = fitted};
            space->ignore_own_bounds.at[0] |= offer.kind == AVAILABLE_MAX_CONTENT;
            self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_CROSS_ANSWER, .cross_answer = measure};
            return ask_step(question);
        }
        case LAYOUT_PHASE_DESCENDANTS:
            if (!layout_forward_descendant(self, ctx)) {
                self->i += 1;
                self->phase = (struct layout_phase){LAYOUT_PHASE_PLACE};
            }
            break;
        case LAYOUT_PHASE_POSITIONED: {
            struct node_key_option node = {};
            if (self->extras && self->i < self->extras->positioned.count)
                node = (struct node_key_option){true, self->extras->positioned.at[self->i]};
            if (node.some)
                layout_position(self, node.value, ctx, parent);
            else
                self->phase = (struct layout_phase){LAYOUT_PHASE_RESOLVE_POSITIONED};
            break;
        }
        case LAYOUT_PHASE_RESOLVE_POSITIONED: {
            struct frame_step_option step = layout_resolve_positioned(self, ctx, parent);
            if (step.some)
                return step;
            break;
        }
        case LAYOUT_PHASE_POSITIONED_DESCENDANTS:
            if (!layout_forward_descendant(self, ctx))
                self->phase = (struct layout_phase){LAYOUT_PHASE_RESOLVE_POSITIONED};
            break;
        default:
            UNREACHABLE("internal error: entered unreachable code");
        }
    }
}

// cold.rs:545-584
struct frame_step_option layout_finish_resume(struct layout *self, struct step_context *ctx,
                                              const struct style_box_style *parent, struct job_budget *budget,
                                              uint32_t *steps, uint32_t limit, uint32_t *before_scroll) {
    (void)before_scroll;
    for (;;) {
        if (*steps >= limit || !job_budget_charge(budget, 1))
            return step_some((struct frame_step){.kind = FRAME_STEP_CONTINUE});
        *steps += 1;
        struct layout_flex_resume_resuming *resume = self->resume;
        if (!resume)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        struct bool_option placed = {};
        if (self->independent)
            placed = resume->place(resume->self, ctx, &self->c, &self->placed);
        if (placed.some && !placed.value)
            continue;
        struct child_list_layout_unit_baselines_triple_option finished = {};
        if (placed.some) {
            struct layout_flex_resume_resuming *taken = TAKE(&self->resume);
            if (taken)
                finished = taken->finish(taken->self, ctx, &self->c);
        }
        if (!finished.some) {
            enum unit_diagnostic error;
            if (layout_restart(self, ctx, parent, &error))
                return (struct frame_step_option){};
            return step_some(frame_step_from_unit_diagnostic(error));
        }
        self->main = finished.value.second;
        if (!self->c.inner.at[0].some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        self->cross = self->c.inner.at[0].value;
        self->baselines = finished.value.third;
        // The rows solved give way to the column's list.
        self->placed = finished.value.first;
        return step_some(layout_finish_fragment(self, ctx, parent));
    }
}

// cold.rs:586-599
bool layout_restart(struct layout *self, const struct step_context *ctx, const struct style_box_style *parent,
                    enum unit_diagnostic *error) {
    struct flex_scratch scratch = layout_take_scratch(self);
    struct layout fresh = {};
    if (!layout_new_with_scratch(ctx->node, parent, constraint_space_clone(&self->space), ctx, self->links,
                                 nullptr, box_children_restarted(&self->children, ctx->node), scratch, &fresh,
                                 error))
        return false;
    layout_drop(self);
    *self = fresh;
    return true;
}
