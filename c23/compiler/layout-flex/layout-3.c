// layout/flex/src/layout.rs
#include "layout-flex.h"

static struct frame_step layout_ask_cross(struct layout *self, const struct step_context *ctx,
                                          const struct style_box_style *parent);

static const struct frame_step CONTINUE_STEP = {.kind = FRAME_STEP_CONTINUE};

// Charges one unit of work and counts the step. False when the budget or the step limit is spent.
static bool layout_step_charge(uint32_t *steps, uint32_t limit, struct job_budget *budget) {
    if (*steps >= limit || !job_budget_charge(budget, 1))
        return false;
    *steps += 1;
    return true;
}

// layout.rs:871-1349
struct frame_step layout_step(struct layout *self, struct step_context *ctx,
                              const struct style_box_style *parent, struct job_budget *budget,
                              uint32_t limit) {
    uint32_t steps = 0;
    size_t a = self->c.main;
    size_t b = 1 - a;

    // Handle resuming from a child answer or a cold phase without a full jump table.
    switch (self->phase.kind) {
    case LAYOUT_PHASE_BASE_ANSWER: {
        bool natural = self->phase.base_answer;
        if (!layout_step_charge(&steps, limit, budget))
            return CONTINUE_STEP;
        size_t last = self->items.count - 1;
        const struct style_box_style *style = ctx->tree->style(ctx->tree->self, self->items.at[last].node);
        if (natural) {
            struct frame_answer answer = item_child_answer(ctx);
            if (answer.kind != FRAME_ANSWER_LAYOUT)
                UNREACHABLE("entered unreachable code");
            struct fragment_id id = answer.layout;
            layout_hold_final(self, ctx->arena, last, id);
            bool stretches = self->items.at[last].stretch && !layout_knows_row_height(self, parent);
            struct item_item *item = &self->items.at[last];
            if (a == 0) {
                struct layout_unit size =
                    types_logical_size(style->writing, fragment_arena_get(ctx->arena, id)->size)
                        .at[item->axis];
                item->base = (struct layout_unit_option){
                    true,
                    MAX_OF(layout_unit_compare, layout_unit_sub_sub(size, item->metrics.edges.at[item->axis]),
                           LAYOUT_UNIT_ZERO)};
                item->deferred |= !item->minimum.some;
                item->natural_cross = stretches;
            } else {
                item->natural_cross = item->stretch && !self->c.definite.at[0];
            }
        }
        if (!natural || a == 1) {
            self->proved &=
                a != 1 || !(ctx->child_proof.some && ctx->child_proof.value == HEIGHT_PROOF_UNPROVED);
            item_item_read_content(&self->items.at[last], ctx, self->space.available.at[a], &self->c);
        }
        layout_collect_target(self, parent, style);
        self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_BASE};
        break;
    }
    case LAYOUT_PHASE_CROSS_ANSWER: {
        bool measure = self->phase.cross_answer;
        if (!layout_step_charge(&steps, limit, budget))
            return CONTINUE_STEP;
        struct frame_answer answer = item_child_answer(ctx);
        if (answer.kind != FRAME_ANSWER_LAYOUT)
            UNREACHABLE("entered unreachable code");
        layout_collect_cross(self, ctx, answer.layout, !measure, budget);
        break;
    }
    case LAYOUT_PHASE_PLACE_ANSWER: {
        if (!layout_step_charge(&steps, limit, budget))
            return CONTINUE_STEP;
        struct frame_answer answer = item_child_answer(ctx);
        if (answer.kind != FRAME_ANSWER_LAYOUT)
            UNREACHABLE("expected stretched fragment");
        enum unit_diagnostic error;
        if (!layout_place(self, ctx, parent, answer.layout, false, &error))
            return frame_step_from_unit_diagnostic(error);
        if (self->phase.kind != LAYOUT_PHASE_PLACE) {
            struct frame_step_option cold =
                layout_step_cold_loop(self, ctx, parent, budget, &steps, limit, nullptr);
            if (cold.some)
                return cold.value;
        }
        break;
    }
    case LAYOUT_PHASE_COLLECT:
    case LAYOUT_PHASE_BASE:
    case LAYOUT_PHASE_LINE:
    case LAYOUT_PHASE_RESOLVE:
    case LAYOUT_PHASE_CROSS:
    case LAYOUT_PHASE_PACK:
    case LAYOUT_PHASE_PLACE:
    case LAYOUT_PHASE_FINISH:
        break;
    default: {
        struct frame_step_option cold =
            layout_step_cold_loop(self, ctx, parent, budget, &steps, limit, nullptr);
        if (cold.some)
            return cold.value;
        break;
    }
    }

    if (self->phase.kind == LAYOUT_PHASE_COLLECT) {
        for (;;) {
            if (!layout_step_charge(&steps, limit, budget))
                return CONTINUE_STEP;
            struct node_key_option_option next = box_children_step(&self->children, ctx->tree);
            if (!next.some) {
                self->fast &= !fast_path_admission_finish(self->admission, ctx->node).some;
                self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_BASE};
                break;
            }
            if (!next.value.some)
                continue;
            struct node_key node = next.value.value;
            const struct style_box_style *s = ctx->tree->style(ctx->tree->self, node);
            struct node_key_option node_parent = ctx->tree->parent(ctx->tree->self, node);
            self->independent = self->independent && node_parent.some
                                && node_key_equal(node_parent.value, ctx->node) && resume_item(s, parent);
            if (natural_in_flow(s)) {
                if (s->flex_grow > 0.0f || s->flex_shrink > 0.0f) {
                    if (self->flex_count < UINT8_MAX)
                        self->flex_count += 1;
                    if (self->flex_count == 1)
                        self->sole_flex = (struct node_key_option){true, node};
                    else
                        self->sole_flex = (struct node_key_option){};
                }
                if (self->fast && !self->admission.exit.some) {
                    enum unit_diagnostic error;
                    if (!fast_path_admission_item(&self->admission, node, parent, s, &self->c,
                                                  ctx->tree->calc_table(ctx->tree->self), &error))
                        return frame_step_from_unit_diagnostic(error);
                }
                if (s->order == 0) {
                    source_order_push_back(&self->in_source_order, node,
                                           ctx->tree->children(ctx->tree->self, ctx->node).count);
                } else {
                    struct flex_extras *extras = layout_extras(self);
                    size_t len = extras->ordered.count;
                    i32_size_pair_node_key_map_put(&extras->ordered, (struct i32_size_pair){s->order, len},
                                                   node);
                }
            } else {
                struct flex_extras *extras = layout_extras(self);
                PUSH(&extras->positioned, node);
            }
        }
    }

    if (self->phase.kind == LAYOUT_PHASE_BASE) {
        for (;;) {
            if (!layout_step_charge(&steps, limit, budget))
                return CONTINUE_STEP;
            struct node_key_option next = !self->extras ? source_order_pop_front(&self->in_source_order)
                                                        : layout_pop_next_ordered_item(self);
            if (!next.some) {
                layout_finish_base(self, parent);
                if (self->phase.kind == LAYOUT_PHASE_REBREAK) {
                    struct frame_step_option cold =
                        layout_step_cold_loop(self, ctx, parent, budget, &steps, limit, nullptr);
                    if (cold.some)
                        return cold.value;
                }
                break;
            }
            struct node_key node = next.value;
            const struct style_box_style *s = ctx->tree->style(ctx->tree->self, node);
            bool empty_box = ctx->tree->children(ctx->tree->self, node).count == 0
                             && ctx->tree->text(ctx->tree->self, node).length == 0
                             && !ctx->tree->has_measured_leaf(ctx->tree->self, node) && !s->block
                             && (s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_FLEX);
            struct item_item item;
            enum unit_diagnostic error;
            if (!item_item_new(node, parent, s, &self->c, ctx->tree->calc_table(ctx->tree->self), empty_box,
                               &item, &error))
                return frame_step_from_unit_diagnostic(error);
            // Sole flexible item theorem (CSS Flexbox §9.7): on a single-line
            // container with definite main size, if one item is the sole item
            // with grow > 0 or shrink > 0, has grow >= 1 and shrink >= 1, and
            // has a known minimum (not auto), its final main size is
            // clamp(remaining, min, max) independent of its intrinsic base size.
            if (self->flex_count == 1 && self->sole_flex.some && node_key_equal(self->sole_flex.value, node)
                && !item.base.some && item.minimum.some && self->c.inner.at[a].some && self->c.definite.at[a]
                && !(self->c.ratio_axis.some && self->c.ratio_axis.value == a)
                && !(a == 1 && content_block_limits_any(self->c.content_limits))
                && parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP && !self->space.fragmentainer.some
                && s->flex_grow >= 1.0f && s->flex_shrink >= 1.0f && !item_item_has_keywords(&item, s, a)
                && !s->aspect_ratio.some && !leaf_sizing_is_replaced(s->leaf_sizing) && item.axis == a) {
                item.base = item.minimum;
            }
            struct layout_unit_job_question_bool_triple_option fit =
                item_item_fit_inline_question(&item, s, &self->c, ctx, self->space.env, false);
            bool max_first = fit.some && !fit.value.third
                             && item_item_fit_reads_max_content_first(&item, s, &self->c,
                                                                      ctx->tree->calc_table(ctx->tree->self));
            PUSH(&self->items, item);
            if (fit.some) {
                struct job_question question = fit.value.second;
                if (max_first && question.kind.kind == QUESTION_KIND_INTRINSIC)
                    question.kind.intrinsic.max_content_only = true;
                self->phase =
                    (struct layout_phase){.kind = LAYOUT_PHASE_BASE_FIT_ANSWER,
                                          .base_fit_answer = {fit.value.first, fit.value.third, max_first}};
                return (struct frame_step){.kind = FRAME_STEP_ASK, .ask = question};
            }
            uint16_t walk_budget = (ctx->prior.some || budget->remaining < 4096) ? 64 : 4096;
            struct job_question_option q =
                layout_measure_base(self, ctx, parent, s, (struct layout_unit_option){}, walk_budget);
            if (q.some)
                return (struct frame_step){.kind = FRAME_STEP_ASK, .ask = q.value};
        }
    }

    while (self->phase.kind == LAYOUT_PHASE_LINE || self->phase.kind == LAYOUT_PHASE_RESOLVE
           || self->phase.kind == LAYOUT_PHASE_CROSS) {
        if (self->phase.kind == LAYOUT_PHASE_LINE) {
            if (!layout_step_charge(&steps, limit, budget))
                return CONTINUE_STEP;
            if (self->line == self->lines.count) {
                int64_t adjustment = self->extras ? self->extras->column_adjustment : 0;
                self->cross = layout_used_inner(self, b, geometry_unit(self->cross_sum + adjustment));
                if (b == 1 && parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP && self->lines.count != 0
                    && !box_metrics_has_ratio(&self->c.metrics)
                    && !style_box_style_has_intrinsic_bounds(parent, 1)) {
                    struct layout_unit_option height =
                        constraint_space_block_measurement_target(&self->space);
                    if (height.some)
                        self->cross = MAX_OF(layout_unit_compare,
                                             layout_unit_sub_sub(height.value, self->c.metrics.edges.at[1]),
                                             LAYOUT_UNIT_ZERO);
                }
                self->line = 0;
                layout_next_line(self);
                break;
            }
            struct layout_line *l = &self->lines.at[self->line];
            int64_t capacity = (int64_t)layout_unit_raw(self->main) - l->extras;
            self->fast &= !bases_exit(&l->bases, capacity, layout_sum_raw(l->hypothetical) - l->extras).some;
            self->i = l->start;
            bool growing = layout_sum_raw(l->hypothetical) < (int64_t)layout_unit_raw(self->main);
            self->resolution = (struct layout_lengths_option){
                true, self->fast ? (struct layout_lengths){.kind = LAYOUT_LENGTHS_STACK,
                                                           .stack = fast_path_stack_new(
                                                               capacity, &l->bases,
                                                               SUBLIST(self->targets, l->start, l->end))}
                                 : (struct layout_lengths){
                                       .kind = LAYOUT_LENGTHS_GENERAL,
                                       .general = distribution_resolution_new(capacity, growing)}};
            if (!growing && l->bases.shrink.some
                && layout_sum_raw(l->hypothetical) > (int64_t)layout_unit_raw(self->main)) {
                self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_MINIMUM};
                struct frame_step_option cold =
                    layout_step_cold_loop(self, ctx, parent, budget, &steps, limit, nullptr);
                if (cold.some)
                    return cold.value;
                continue;
            }
            self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_RESOLVE};
        }

        if (self->phase.kind == LAYOUT_PHASE_RESOLVE) {
            struct layout_line *l = &self->lines.at[self->line];
            struct distribution_target_list targets = SUBLIST(self->targets, l->start, l->end);
            struct layout_lengths *lengths = &self->resolution.value;
            if (lengths->kind == LAYOUT_LENGTHS_STACK) {
                for (;;) {
                    if (!layout_step_charge(&steps, limit, budget))
                        return CONTINUE_STEP;
                    if (fast_path_stack_step(&lengths->stack, &targets))
                        break;
                }
            } else {
                for (;;) {
                    if (!layout_step_charge(&steps, limit, budget))
                        return CONTINUE_STEP;
                    if (distribution_resolution_step(&lengths->general, &targets))
                        break;
                }
            }
            layout_begin_cross(self);
        }

        if (self->phase.kind == LAYOUT_PHASE_CROSS) {
            bool grows = layout_cross_grows(self);
            bool skip_cross = parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP && self->c.inner.at[b].some
                              && !grows && !self->lines.at[self->line].has_baseline;
            for (;;) {
                if (!layout_step_charge(&steps, limit, budget))
                    return CONTINUE_STEP;
                struct layout_line *l = &self->lines.at[self->line];
                if (self->i == l->end) {
                    // A single column takes its intrinsic inline size
                    // from the largest outer contribution (Flexbox §9.9.2).
                    if (a == 0 || parent->flex_wrap != STYLE_FLEX_WRAP_NOWRAP) {
                        struct layout_unit outer = l->cross;
                        l->cross = baseline_groups_extent(&l->groups, outer);
                        if (self->extras) {
                            struct baseline_groups_option groups = TAKE(&self->extras->column_baselines);
                            if (groups.some)
                                self->extras->column_adjustment +=
                                    (int64_t)layout_unit_raw(baseline_groups_extent(&groups.value, outer))
                                    - (int64_t)layout_unit_raw(l->cross);
                        }
                    }
                    self->cross_sum += layout_unit_raw(l->cross);
                    if (self->line > 0)
                        self->cross_sum += layout_unit_raw(self->c.gap.at[b]);
                    self->line += 1;
                    self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_LINE};
                    break;
                }
                const struct style_box_style *style =
                    ctx->tree->style(ctx->tree->self, self->items.at[self->i].node);
                bool item_skip =
                    skip_cross
                    && !item_item_refits_inline_size(&self->items.at[self->i], style, &self->c, ctx->tree);
                if (item_skip)
                    l->main_used += layout_unit_raw(self->targets.at[self->i].size);
                if (self->items.at[self->i].final_id.some) {
                    const struct item_item *item = &self->items.at[self->i];
                    struct fragment_id natural = item->final_id.value;
                    struct layout_unit target = layout_unit_add_add(self->targets.at[self->i].size,
                                                                    item->metrics.edges.at[item->axis]);
                    const struct style_box_style *item_style = ctx->tree->style(ctx->tree->self, item->node);
                    if (!item_natural_fragment_matches(ctx->arena, natural, a, target, item_style)) {
                        struct fragment_id_option old = layout_take_final(self, self->i);
                        fragment_arena_release(ctx->arena, old.value);
                        self->items.at[self->i].natural_cross = false;
                    }
                }
                if (item_skip) {
                    self->i += 1;
                } else if (self->items.at[self->i].final_id.some) {
                    // Placement compares its height with the line's again.
                    struct fragment_id natural = self->items.at[self->i].final_id.value;
                    self->items.at[self->i].natural_cross |= grows && self->items.at[self->i].stretch;
                    layout_collect_cross(self, ctx, natural, false, budget);
                } else {
                    return layout_ask_cross(self, ctx, parent);
                }
            }
        }
    }

    while (self->phase.kind == LAYOUT_PHASE_PACK || self->phase.kind == LAYOUT_PHASE_PLACE) {
        if (self->phase.kind == LAYOUT_PHASE_PACK) {
            if (!layout_step_charge(&steps, limit, budget))
                return CONTINUE_STEP;
            layout_pack(self, parent);
        }
        if (self->phase.kind == LAYOUT_PHASE_PLACE) {
            for (;;) {
                if (!layout_step_charge(&steps, limit, budget))
                    return CONTINUE_STEP;
                size_t end = self->lines.at[self->line].end;
                struct layout_unit line_cross = self->lines.at[self->line].cross;
                if (self->i == end) {
                    self->line += 1;
                    layout_next_line(self);
                    break;
                }
                if (self->items.at[self->i].natural_cross) {
                    bool keep = false;
                    if (self->items.at[self->i].final_id.some) {
                        struct fragment_id id = self->items.at[self->i].final_id.value;
                        struct layout_unit target =
                            item_item_stretched(&self->items.at[self->i], &self->c, line_cross);
                        const struct style_box_style *style =
                            ctx->tree->style(ctx->tree->self, self->items.at[self->i].node);
                        keep = item_natural_fragment_matches(ctx->arena, id, b, target, style);
                    }
                    if (!keep) {
                        struct fragment_id_option old = layout_take_final(self, self->i);
                        if (old.some)
                            fragment_arena_release(ctx->arena, old.value);
                    }
                }
                struct fragment_id_option id = layout_take_final(self, self->i);
                if (id.some) {
                    enum unit_diagnostic error;
                    if (!layout_place(self, ctx, parent, id.value, true, &error))
                        return frame_step_from_unit_diagnostic(error);
                    if (self->phase.kind != LAYOUT_PHASE_PLACE) {
                        struct frame_step_option cold =
                            layout_step_cold_loop(self, ctx, parent, budget, &steps, limit, nullptr);
                        if (cold.some)
                            return cold.value;
                    }
                } else {
                    return layout_ask_place(self, ctx, parent, line_cross);
                }
            }
        }
    }

    if (self->phase.kind == LAYOUT_PHASE_POSITIONED || self->phase.kind == LAYOUT_PHASE_RESOLVE_POSITIONED
        || self->phase.kind == LAYOUT_PHASE_POSITIONED_DESCENDANTS) {
        struct frame_step_option cold =
            layout_step_cold_loop(self, ctx, parent, budget, &steps, limit, nullptr);
        if (cold.some)
            return cold.value;
    }

    if (self->phase.kind == LAYOUT_PHASE_FINISH) {
        if (self->resume) {
            struct frame_step_option cold =
                layout_finish_resume(self, ctx, parent, budget, &steps, limit, nullptr);
            if (cold.some)
                return cold.value;
            return layout_step(self, ctx, parent, budget, limit - steps);
        }
        if (steps >= limit || !job_budget_charge(budget, 1))
            return CONTINUE_STEP;
        self->independent &=
            child_list_len(&self->placed) == ctx->tree->children(ctx->tree->self, ctx->node).count
            && layout_unit_compare(self->main,
                                   layout_unit_sub_sub(LAYOUT_UNIT_MAX, self->c.metrics.edges.at[1]))
                   < 0
            && self->proved;
        return layout_finish_fragment(self, ctx, parent);
    }

    return CONTINUE_STEP;
}

// layout.rs:1352-1403
static struct frame_step layout_ask_cross(struct layout *self, const struct step_context *ctx,
                                          const struct style_box_style *parent) {
    bool growing_cross = layout_cross_grows(self);
    const struct container *c = &self->c;
    size_t b = 1 - c->main;
    struct item_item *item = &self->items.at[self->i];
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item->node);
    struct layout_unit_option known =
        parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP ? c->inner.at[b] : (struct layout_unit_option){};
    bool definite = container_stretches_definitely(c, b);
    struct layout_unit_bool_pair_option stretch =
        known.some && item->stretch ? (struct layout_unit_bool_pair_option){true, {known.value, definite}}
                                    : (struct layout_unit_bool_pair_option){};
    item->quirks_bound =
        self->links->mode == LAYOUT_FLEX_FLEX_MODE_QUIRKS && b == 1 && item->axis == 0
        && c->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB
        && (parent->flex_wrap != STYLE_FLEX_WRAP_NOWRAP || !container_item_basis(c, false).at[1].some)
        && leaf_sizing_is_replaced(style->leaf_sizing)
        && (length_value_is_percentage(style->min_size.at[1])
            || length_value_is_percentage(style->max_size.at[1]));
    bool measure = item->quirks_bound || (item->stretch && (growing_cross || (!stretch.some && !self->fast)))
                   || (item->stretch_bound && (growing_cross || !known.some || !c->definite.at[b]));
    bool natural_cross = measure && !item->quirks_bound && !item->stretch_bound && b == 1 && item->axis == 0
                         && !growing_cross && !stretch.some && !self->space.fragmentainer.some
                         && !item->cross.some
                         && natural_height_item(ctx->tree, ctx->arena, item->node, style);
    if (natural_cross) {
        measure = false;
        item->natural_cross = true;
    }
    self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_CROSS_ANSWER, .cross_answer = measure};
    struct job_question question = item_item_layout_question(
        item, style, c, self->space.env, self->targets.at[self->i].size, stretch, measure,
        item_item_uses_ratio_content_floor(item, style) && !leaf_sizing_is_replaced(style->leaf_sizing));
    struct available_option offer =
        item_item_cross_fit(item, style, c, ctx->tree, &self->space, &question.kind);
    if (offer.some)
        self->phase =
            (struct layout_phase){.kind = LAYOUT_PHASE_CROSS_FIT_ANSWER, .cross_fit_answer = offer.value};
    return (struct frame_step){.kind = FRAME_STEP_ASK, .ask = question};
}
