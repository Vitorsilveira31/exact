// layout/block/src/flow.rs
#include "layout-block.h"

enum : uint8_t { FLOAT_SIDES = 3 };
enum : uint8_t { CLEARED_START = 4 };

// `unwrap_or` of a layout unit option.
static struct layout_unit flow_unit_or(struct layout_unit_option x, struct layout_unit fallback) {
    return x.some ? x.value : fallback;
}

// `Ord` of an option of a layout unit: `None` is below every `Some`.
static int flow_option_compare(struct layout_unit_option a, struct layout_unit_option b) {
    if (a.some != b.some)
        return a.some ? 1 : -1;
    if (!a.some)
        return 0;
    return layout_unit_compare(a.value, b.value);
}

// `Option::max` of two layout unit options.
static struct layout_unit_option flow_option_max(struct layout_unit_option a, struct layout_unit_option b) {
    return flow_option_compare(a, b) > 0 ? a : b;
}

// `width_answer` of the step: `ctx.child.unwrap().unwrap()`, which must be an intrinsic answer.
static struct min_max_sizes flow_intrinsic_answer(const struct step_context *ctx) {
    if (!ctx->child.some || !ctx->child.value.ok)
        UNREACHABLE("an intrinsic width query waits for its answer");
    struct frame_answer answer = ctx->child.value.value;
    if (answer.kind != FRAME_ANSWER_INTRINSIC)
        UNREACHABLE("an intrinsic width query returns the content range");
    return answer.intrinsic;
}

// flow.rs:481-501
static void flow_offer_width(struct layout_block_flow_child *self, const struct style_box_style *child,
                             const struct style_box_style *parent, struct layout_unit width) {
    if (!self->space.orthogonal_flow) {
        if (self->float_ || self->space.available.at[0].kind == AVAILABLE_DEFINITE) {
            self->space.available.at[0] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = width};
            if (self->inline_fit.kind == FLOW_INLINE_FIT_STRETCH) {
                struct layout_unit min = self->inline_limits.at[0];
                struct layout_unit max = self->inline_limits.at[1];
                self->space.fixed.at[0] = (struct layout_unit_definite_pair_option){
                    true,
                    {MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, width, max), min), {true}}};
            }
        }
        return;
    }
    if (self->float_ || !length_value_is_auto(child->size.at[1]))
        return;
    struct grid_alignment align = flow_resolved_alignment(child, parent);
    if (align.kind != GRID_ALIGNMENT_STANDARD || align.standard != STYLE_ALIGN_SELF_STRETCH)
        return;
    struct size_x2 sides = writing_axis_sides(parent->writing, 0);
    for (size_t i = 0; i < 2; i++) {
        if (length_value_is_auto(child->margin.at[sides.at[i]]))
            return;
    }
    self->space.fixed.at[1] = (struct layout_unit_definite_pair_option){true, {width, {true}}};
}

// flow.rs:614-630
// The border box must avoid floats, but its margins may overlap them.
static struct layout_unit_x3 flow_band_offer(const struct layout_block_flow_child *self,
                                             const struct measured_block_frame *f,
                                             struct logical_margins lm) {
    struct layout_unit low = lm.inline_low;
    struct layout_unit high = lm.inline_high;
    if (!self->float_ && self->next.some) {
        struct layout_unit start = f->metrics.start.x;
        struct layout_unit end =
            layout_unit_add_add(start, flow_unit_or(geometry_metrics_inner(&f->metrics, 0), LAYOUT_UNIT_MAX));
        low =
            MAX_OF(layout_unit_compare,
                   layout_unit_sub_sub(lm.inline_low, layout_unit_sub_sub(self->l, start)), LAYOUT_UNIT_ZERO);
        high =
            MAX_OF(layout_unit_compare,
                   layout_unit_sub_sub(lm.inline_high, layout_unit_sub_sub(end, self->r)), LAYOUT_UNIT_ZERO);
    }
    // Floor the available margin box before removing the signed margins.
    struct layout_unit span =
        layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(self->r, self->l), low), high);
    struct layout_unit zero_floor =
        layout_unit_sub_sub(layout_unit_sub_sub(LAYOUT_UNIT_ZERO, lm.inline_low), lm.inline_high);
    struct layout_unit available =
        MAX_OF(layout_unit_compare, MAX_OF(layout_unit_compare, span, zero_floor), LAYOUT_UNIT_ZERO);
    return (struct layout_unit_x3){{low, high, available}};
}

// A descendant that drops below a float loses its adjoining margin. The first margin probe
// therefore needs the same inline origin as layout.
// flow.rs:682-719
static struct frame_step flow_probe_margin(struct layout_block_flow_child *self,
                                           const struct measured_block_frame *f,
                                           const struct step_context *ctx,
                                           struct min_max_sizes_option content) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, self->node);
    struct writing parent = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    struct layout_unit x = self->x;
    if (justify_uses_width(self->justify, f, style, parent)) {
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        struct geometry_metrics metrics = {};
        enum unit_diagnostic error = {};
        if (!geometry_metrics_new(style, &self->space, calc, &metrics, &error))
            return frame_step_from_unit_diagnostic(error);
        struct layout_unit width;
        struct layout_unit_option without = geometry_metrics_width_without_content(&metrics);
        if (without.some) {
            width = without.value;
        } else if (content.some) {
            struct layout_unit_bool_pair resolved = {};
            if (!geometry_metrics_resolve_natural_width(&metrics, style, &self->space, calc, content.value,
                                                        &resolved, &error))
                return frame_step_from_unit_diagnostic(error);
            width = resolved.first;
        } else {
            self->stage = STAGE_MARGIN_WIDTH;
            return measured_block_frame_natural_width_question(ctx, self->node, &self->space, &metrics);
        }
        x = layout_block_flow_child_inline_offset(self, f, ctx, width);
    }
    self->space.bfc_offset = (struct layout_point_option){
        true, geometry_translate(measured_block_frame_origin(f), geometry_point(x, self->y))};
    self->stage = STAGE_LAYOUT;
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}

// flow.rs:1056-1269
struct frame_step layout_block_flow_child_step(struct layout_block_flow_child *self,
                                               struct measured_block_frame *f,
                                               const struct step_context *ctx) {
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, self->node);
    struct writing parent_writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    struct logical_margins lm = logical_margins_from_physical(parent_writing, self->m);
    struct layout_point origin = measured_block_frame_origin(f);
    switch (self->stage) {
    case STAGE_CLEAR: {
        if (self->inline_fit.kind == FLOW_INLINE_FIT_MEASURE_ALIGNMENT) {
            self->stage = STAGE_INTRINSIC;
            struct constraint_space probe = self->space;
            probe.ignore_own_size.at[0] = true;
            probe.ignore_own_bounds.at[0] = true;
            return measured_block_frame_intrinsic_question(ctx, self->node, &probe);
        }
        if (!self->float_ && !justify_fits_content(self->justify)
            && measured_block_frame_rects(f).count == 0) {
            self->l = f->metrics.start.x;
            self->r = layout_unit_add_add(
                self->l, flow_unit_or(geometry_metrics_inner(&f->metrics, 0), LAYOUT_UNIT_MAX));
            struct layout_unit available = MAX_OF(
                layout_unit_compare,
                layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(self->r, self->l), lm.inline_low),
                                    lm.inline_high),
                LAYOUT_UNIT_ZERO);
            flow_offer_width(self, s, ctx->tree->style(ctx->tree->self, ctx->node), available);
            self->x = layout_unit_add_add(self->l, lm.inline_low);
            if (!self->bfc) {
                self->space.exclusions = measured_block_frame_exclusion_id(f, ctx);
                self->space.margin_strut = self->strut;
            }
            self->stage = STAGE_RECEIVE;
            return measured_block_frame_ask_box(f, ctx, self->node, self->space);
        }
        struct block_extras *ex = f->extras;
        if (ex && s->clear != CLEAR_SIDE_NONE) {
            struct layout_unit_option bottom = f->space.clearance_floor;
            bool local = false;
            for (size_t i = 0; i < 2; i++) {
                struct layout_unit_option edge = ex->clear_bottom.at[i];
                if (geometry_clears(s->clear, i == 0, parent_writing.direction)) {
                    bottom = flow_option_max(bottom, edge);
                    local = local || (f->adjoins && (ex->adjoining_floats & (1 << i)) != 0);
                }
            }
            if (bottom.some) {
                struct layout_unit bottom_edge = bottom.value;
                // Even a zero-height float moves with its adjoining margin.
                self->separates = local || (!self->bfc && !f->adjoins);
                // Defer the floor only while a float on the other
                // side can still move with the adjoining margins.
                if (!self->bfc && (self->separates || (ex->adjoining_floats & FLOAT_SIDES) == 0))
                    self->space.clearance_floor = (struct layout_unit_option){true, bottom_edge};
                // Once the parent's start clears its float, a child
                // with a negative margin tests its own clearance.
                bool parent_fits = f->space.clearance_floor.some
                                   && layout_unit_compare(layout_unit_add_add(f->space.margin_origin,
                                                                              geometry_sum(f->leading)),
                                                          f->space.clearance_floor.value)
                                          >= 0;
                if (!self->bfc && f->adjoins && !local
                    && (!measured_block_frame_hypothetical(f) || parent_fits)) {
                    self->inherited_bottom = (struct layout_unit_option){true, bottom_edge};
                } else if (local
                           || (!measured_block_frame_hypothetical(f)
                               && layout_unit_compare(bottom_edge, layout_unit_add_add(origin.y, self->y))
                                      > 0)) {
                    self->y = layout_unit_sub_sub(bottom_edge, origin.y);
                    self->clearance = (struct layout_unit_option){true, self->y};
                }
            }
        }
        if (self->float_) {
            struct layout_unit_option float_top =
                f->extras ? f->extras->float_top : (struct layout_unit_option){};
            struct layout_unit top =
                layout_unit_add_add(self->base, f->adjoins ? LAYOUT_UNIT_ZERO : geometry_sum(f->pending));
            top = MAX_OF(layout_unit_compare, top, flow_unit_or(self->clearance, LAYOUT_UNIT_MIN));
            top = MAX_OF(layout_unit_compare, top, flow_unit_or(float_top, LAYOUT_UNIT_MIN));
            self->y = layout_unit_add_add(top, lm.block_start);
        }
        if (self->inline_fit.kind == FLOW_INLINE_FIT_MEASURE) {
            struct layout_unit_option block = self->inline_fit.measure;
            self->stage = STAGE_INTRINSIC;
            struct constraint_space probe = self->space;
            probe.fixed.at[1] = block.some
                                    ? (struct layout_unit_definite_pair_option){true, {block.value, {true}}}
                                    : (struct layout_unit_definite_pair_option){};
            probe.ignore_own_bounds.at[0] = !self->float_
                                            && (style_box_style_uses_stretch(s, 0)
                                                || (style_box_style_uses_stretch(s, 1) && s->aspect_ratio.some
                                                    && !leaf_sizing_is_replaced(s->leaf_sizing)));
            return measured_block_frame_intrinsic_question(ctx, self->node, &probe);
        }
        layout_block_flow_child_reset_band(self, f);
        break;
    }
    case STAGE_MARGIN_WIDTH:
        return flow_probe_margin(self, f, ctx,
                                 (struct min_max_sizes_option){true, flow_intrinsic_answer(ctx)});
    case STAGE_INTRINSIC: {
        struct min_max_sizes v = flow_intrinsic_answer(ctx);
        if (self->inline_fit.kind == FLOW_INLINE_FIT_MEASURE_ALIGNMENT) {
            enum unit_diagnostic error = {};
            if (!layout_block_flow_child_align_ratio(self, ctx, (struct min_max_sizes_option){true, v},
                                                     &error))
                return frame_step_from_unit_diagnostic(error);
            self->stage = STAGE_CLEAR;
            return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
        }
        struct layout_unit min = self->inline_limits.at[0];
        struct layout_unit max = self->inline_limits.at[1];
        self->required = MAX_OF(layout_unit_compare, self->required,
                                CLAMP_OF(layout_unit_compare, v.min_content, min, max));
        bool measured = self->inline_fit.kind == FLOW_INLINE_FIT_MEASURE && self->inline_fit.measure.some;
        self->inline_fit = (struct flow_inline_fit){
            .kind = FLOW_INLINE_FIT_FIT_CONTENT,
            .fit_content =
                measured ? self->required : CLAMP_OF(layout_unit_compare, v.max_content, min, max)};
        layout_block_flow_child_reset_band(self, f);
        break;
    }
    case STAGE_BAND: {
        if (self->bfc && measured_block_frame_rects(f).count) {
            if (block_extras_index_floats(measured_block_frame_extras(f)))
                return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
            layout_block_flow_child_fit_band(self, f, lm, parent_writing);
        }
        struct layout_unit_x3 band = flow_band_offer(self, f, lm);
        struct layout_unit low = band.at[0];
        struct layout_unit high = band.at[1];
        struct layout_unit available = band.at[2];
        size_t axis = self->space.orthogonal_flow ? 1 : 0;
        if (!self->float_ && style_box_style_uses_stretch(s, axis))
            self->space.stretch_fit.at[axis] = self->next.some ? (struct layout_unit_option){true, available}
                                                               : (struct layout_unit_option){};
        struct layout_unit required = self->required;
        if (!self->float_ && self->inline_fit.kind == FLOW_INLINE_FIT_FIT_CONTENT
            && self->space.auto_inline == AUTO_INLINE_FIT_CONTENT) {
            if (length_value_is_stretch(s->max_size.at[0]))
                required = MIN_OF(layout_unit_compare, required,
                                  MAX_OF(layout_unit_compare, available, self->inline_limits.at[0]));
            if (length_value_is_stretch(s->min_size.at[0]))
                required = MAX_OF(layout_unit_compare, required, available);
        }
        if (self->band_closed
            || layout_unit_compare(required, layout_block_flow_child_band_capacity(self, lm)) > 0) {
            if (self->next.some) {
                layout_block_flow_child_reject_band(self, f, self->next.value, self->required);
                return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
            }
        }
        // Earlier floats narrow the space for placing a float,
        // while its width still resolves against the containing block.
        struct layout_unit offer = available;
        if (self->float_) {
            struct layout_unit inner = flow_unit_or(geometry_metrics_inner(&f->metrics, 0), LAYOUT_UNIT_MAX);
            offer = MAX_OF(layout_unit_compare, layout_unit_sub_sub(layout_unit_sub_sub(inner, low), high),
                           LAYOUT_UNIT_ZERO);
        }
        struct layout_unit width = offer;
        if (self->inline_fit.kind == FLOW_INLINE_FIT_FIT_CONTENT) {
            struct layout_unit preferred = self->inline_fit.fit_content;
            width = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, preferred, offer), required);
        }
        if (self->inline_fit.kind == FLOW_INLINE_FIT_FIT_CONTENT && length_value_is_auto(s->size.at[0])) {
            if (style_display_is_grid_like(s->display))
                self->space.auto_inline = AUTO_INLINE_FIT_CONTENT;
            self->space.fixed.at[0] = (struct layout_unit_definite_pair_option){
                true, {MAX_OF(layout_unit_compare, width, self->inline_limits.at[0]), {true}}};
        }
        flow_offer_width(self, s, ctx->tree->style(ctx->tree->self, ctx->node), width);
        self->x = layout_unit_add_add(self->l, low);
        if (!self->bfc) {
            self->space.margin_strut = self->strut;
            if (measured_block_frame_rects(f).count && flow_has_children(ctx, self->node)) {
                self->space.exclusions = measured_block_frame_exclusion_id(f, ctx);
                self->space.leading_margin_only = true;
                uint8_t sides = measured_block_frame_extras(f)->adjoining_floats;
                if (!f->adjoins) {
                    self->space.margin_origin = layout_unit_add_add(origin.y, self->base);
                } else if (!self->clearance.some) {
                    self->space.margin_origin = f->space.margin_origin;
                    self->space.adjoining_floats = sides;
                } else {
                    // Clearing a moving float fixes the edge for
                    // the whole chain, including empty descendants.
                    self->space.margin_origin = MIN_OF(layout_unit_compare, f->space.margin_origin, origin.y);
                    self->space.adjoining_floats = (sides & FLOAT_SIDES) != 0 ? CLEARED_START : 0;
                }
                // Clearing one side can leave a taller float on the
                // other. Test the adjoining margin before fixing the
                // origin, since that margin can clear both floats.
                struct layout_unit_option_x2 clear_bottom = measured_block_frame_extras(f)->clear_bottom;
                bool past_floats =
                    self->clearance.some
                    && flow_option_compare(flow_option_max(clear_bottom.at[0], clear_bottom.at[1]),
                                           (struct layout_unit_option){
                                               true, layout_unit_add_add(origin.y, self->clearance.value)})
                           <= 0;
                if (!measured_block_frame_hypothetical(f) && (f->adjoins || past_floats))
                    return flow_probe_margin(self, f, ctx, (struct min_max_sizes_option){});
            } else if (self->clearance.some) {
                self->space.margin_strut = geometry_margin((struct margin_strut){}, lm.block_start);
            }
        }
        self->stage = STAGE_LAYOUT;
        break;
    }
    case STAGE_LAYOUT:
        self->stage = STAGE_RECEIVE;
        return measured_block_frame_ask_box(f, ctx, self->node, self->space);
    case STAGE_RECEIVE:
        return layout_block_flow_child_answer(self, f, ctx);
    case STAGE_EXPORT: {
        if (self->scan < self->exports.count) {
            struct exclusion_rect e = self->exports.at[self->scan];
            self->scan++;
            if (!self->space.exclusions.some) {
                struct layout_point p = self->export_origin;
                e.rect.x = layout_unit_add_add(e.rect.x, p.x);
                e.rect.y = layout_unit_add_add(e.rect.y, p.y);
            }
            block_extras_add_float(measured_block_frame_extras(f), e, origin.y);
        } else {
            f->phase = (struct layout_block_phase){.kind = LAYOUT_BLOCK_PHASE_CHILDREN};
        }
        break;
    }
    }
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}
