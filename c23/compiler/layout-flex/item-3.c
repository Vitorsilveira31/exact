// layout/flex/src/item.rs
#include "layout-flex.h"

static struct min_max_sizes item_item_ratio_widths(const struct item_item *self,
                                                   const struct style_box_style *s,
                                                   struct min_max_sizes sizes, bool column);
static bool item_item_reads_sizes_alone(const struct item_item *self, const struct style_box_style *s);
static struct layout_unit_option item_item_replaced_line_height(struct item_item *self,
                                                                const struct style_box_style *s,
                                                                const struct container *c);

// The closure `dependent` of resolve_inline_fit.
static bool resolve_inline_fit_dependent(struct length_value v, const struct calc_table *calc) {
    return length_value_is_stretch(v) || length_value_reads_basis(v, calc);
}

// item.rs:680-782
bool item_item_resolve_inline_fit(struct item_item *self, const struct style_box_style *s,
                                  struct layout_unit available, struct min_max_sizes sizes,
                                  const struct container *c, const struct calc_table *calc,
                                  struct layout_unit *out, enum unit_diagnostic *error) {
    if (item_item_orthogonal_main_keyword(self, s, c)) {
        struct min_max_sizes fitted_sizes = item_item_fit_to_ratio_limits(self, s, sizes, &self->metrics);
        struct layout_unit preferred = item_item_inline_preference(self, available, fitted_sizes);
        struct layout_unit inline_size = box_metrics_clamp(&self->metrics, 0, preferred);
        struct layout_unit_option block = box_metrics_ratio(&self->metrics, s, 1, inline_size);
        if (block.some)
            item_item_supply_content(self, s, block.value, block.value);
        // Distribution can change the transfer. Keep the original content floor.
        self->cross_size_suggestion = (struct layout_unit_option){true, sizes.min_content};
        *out = item_item_inline_preference(self, available, sizes);
        return true;
    }
    if (!box_metrics_has_ratio(&self->metrics)) {
        if (item_item_keeps_column_minimum(self, s, c, calc))
            self->cross_limit =
                (struct cross_limit){.kind = CROSS_LIMIT_COLUMN_MINIMUM, .column_minimum = sizes.min_content};
        struct layout_unit width = item_item_cross_preference(self, s, available, sizes);
        *out = box_metrics_clamp(&self->metrics, 0, width);
        return true;
    }
    bool intrinsic_height = length_value_is_intrinsic_keyword(s->min_size.at[1]);
    if (!c->inner.at[0].some) {
        sizes = item_item_column_sizes(self, s, c, sizes);
    } else if (c->main == 1 && !intrinsic_height && !leaf_sizing_is_replaced(s->leaf_sizing)) {
        // For the content basis, a cyclic percentage resolves against
        // zero in a minimum and cancels the whole maximum (Sizing 3 §5.2.1).
        struct box_metrics m = self->metrics;
        if (resolve_inline_fit_dependent(s->min_size.at[1], calc)) {
            struct layout_unit_option min_length = {};
            TRY(resolve_length(s->min_size.at[1], (struct layout_unit_option){true, LAYOUT_UNIT_ZERO}, calc,
                               &min_length, error));
            struct layout_unit min = min_length.some ? min_length.value : LAYOUT_UNIT_ZERO;
            m.min.at[1] = style_box_sizing_border_size(s->box_sizing, min, m.edges.at[1]);
        }
        if (resolve_inline_fit_dependent(s->max_size.at[1], calc))
            m.max.at[1] = (struct layout_unit_option){};
        sizes = item_item_fit_to_ratio_limits(self, s, sizes, &m);
    }
    sizes = item_item_ratio_widths(self, s, sizes, c->main == 1);
    const struct box_metrics *m = &self->metrics;
    struct layout_unit_x2 limits = {{m->min.at[0], m->max.at[0].some ? m->max.at[0].value : LAYOUT_UNIT_MAX}};
    struct layout_unit_x2 bounds =
        min_max_sizes_inline_limits(sizes, s, limits, (struct layout_unit_option){true, available}, false);
    struct layout_unit min = bounds.at[0];
    struct layout_unit max = bounds.at[1];
    struct layout_unit inline_size =
        box_metrics_clamp(m, 0, item_item_inline_preference(self, available, sizes));
    struct layout_unit floor = LAYOUT_UNIT_ZERO;
    if (!self->stretch && style_box_style_automatic_content_minimum(s, 0))
        floor = sizes.min_content;
    struct layout_unit_option content = item_item_fit_orthogonal_preference(self, s, c, floor);
    if (content.some) {
        // Transfer the fitted cross size for the basis. Measure the automatic
        // minimum at the content's own fit.
        if (!self->base.some)
            self->base = content;
        *out = inline_size;
        return true;
    }
    m = &self->metrics;
    // A fitted inline size can supply both the basis and the automatic
    // minimum even when only the maximum is intrinsic.
    if (self->needs_inline_fit || (!m->size.at[0].some && !leaf_sizing_is_replaced(s->leaf_sizing))) {
        if (intrinsic_height && !resolve_inline_fit_dependent(s->max_size.at[1], calc)) {
            // A definite block maximum caps the content measurement
            // before a wider definite or stretched width is applied.
            min = box_metrics_constrain_ratio_inline(m, s, min);
            if (c->main == 1 && length_value_is_intrinsic_keyword(s->max_size.at[0]))
                max = box_metrics_constrain_ratio_inline(m, s, max);
            inline_size = box_metrics_constrain_ratio_inline(m, s, inline_size);
        }
        if (length_value_is_intrinsic_keyword(s->max_size.at[0]))
            self->cross_limit = (struct cross_limit){.kind = CROSS_LIMIT_RATIO_MAXIMUM, .ratio_maximum = max};
        if (self->cross_size_suggestion.some) {
            struct layout_unit cross = self->cross_size_suggestion.value;
            inline_size = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, cross, max), min);
            self->basis_definite =
                self->basis_definite || (!self->base.some && !flex_item_keywords_basis(self->keywords).some);
            self->cross_size_suggestion = (struct layout_unit_option){true, inline_size};
        } else {
            inline_size = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, inline_size, max), min);
            // A wrapping column can fit several lines across the offer.
            // Their combined width transfers to its automatic minimum.
            struct layout_unit transferred;
            if (c->main == 1 && natural_wraps_as_column(s))
                transferred = inline_size;
            else if (item_item_transfers_inline_minimum(self, s))
                transferred = min;
            else
                transferred =
                    MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, sizes.min_content, max), min);
            self->cross_size_suggestion = (struct layout_unit_option){true, transferred};
        }
        struct layout_unit_option block = item_item_fit_block_limits(self, s, inline_size);
        if (block.some) {
            // A ratio can give descendants a definite height even
            // when the column's own height is automatic.
            self->basis_definite = self->basis_definite || c->main == 1;
            if (!self->base.some)
                self->base = block;
        }
    }
    *out = inline_size;
    return true;
}

// item.rs:784-807
static struct min_max_sizes item_item_ratio_widths(const struct item_item *self,
                                                   const struct style_box_style *s,
                                                   struct min_max_sizes sizes, bool column) {
    const struct box_metrics *m = &self->metrics;
    if (!box_metrics_has_ratio(m) || leaf_sizing_is_replaced(s->leaf_sizing))
        return sizes;
    bool intrinsic = flex_item_keywords_preferred(self->keywords, 0).some && !m->size.at[1].some;
    if (self->axis == 0 || (intrinsic && !column)) {
        struct layout_unit_option transferred = {};
        if (self->axis == 0 && self->cross_size_suggestion.some)
            transferred = box_metrics_ratio(m, s, 0, self->cross_size_suggestion.value);
        if (transferred.some)
            sizes = min_max_sizes_fixed(MAX_OF(layout_unit_compare, transferred.value, m->edges.at[0]));
        else
            sizes = item_item_fit_to_ratio_limits(self, s, sizes, m);
    }
    // Even when the main limit needs this fit, its border and padding
    // are independent. Apply their transfer before the inline limits.
    if (intrinsic) {
        struct layout_unit_option ratio_floor = box_metrics_ratio(m, s, 0, m->edges.at[1]);
        struct layout_unit floor = ratio_floor.some ? ratio_floor.value : LAYOUT_UNIT_ZERO;
        sizes = min_max_sizes_constrained(sizes, (struct layout_unit_x2){{floor, LAYOUT_UNIT_MAX}},
                                          (struct size_keyword_option){}, (struct layout_unit_option){});
    }
    return sizes;
}

// item.rs:811-842
// Return the fitted range for the flex basis. The automatic minimum
// still needs the original content measurement.
struct min_max_sizes item_item_resolve_inline_keywords(struct item_item *self,
                                                       const struct style_box_style *s,
                                                       struct layout_unit offer, struct min_max_sizes sizes) {
    if (!box_metrics_has_ratio(&self->metrics) && !item_item_has_keywords(self, s, 0))
        return sizes;
    sizes = item_item_ratio_widths(self, s, sizes, false);
    item_item_fit_width_limits(self, s, offer, sizes);
    if (length_value_is_intrinsic_keyword(s->min_size.at[0])) {
        struct layout_unit free_min = layout_unit_sub_sub(self->metrics.min.at[0], self->metrics.edges.at[0]);
        self->minimum =
            (struct layout_unit_option){true, MAX_OF(layout_unit_compare, free_min, LAYOUT_UNIT_ZERO)};
    }
    struct intrinsic_size_keyword_option preferred_keyword = flex_item_keywords_preferred(self->keywords, 0);
    struct layout_unit_option preferred = {};
    if (preferred_keyword.some)
        preferred =
            (struct layout_unit_option){true, item_keyword_size(preferred_keyword.value, offer, sizes)};
    if (preferred.some)
        self->metrics.size.at[0] = preferred;
    struct intrinsic_size_keyword_option basis_keyword = flex_item_keywords_basis(self->keywords);
    struct layout_unit_option basis = {};
    if (basis_keyword.some)
        basis = (struct layout_unit_option){true, item_keyword_size(basis_keyword.value, offer, sizes)};
    else if (length_value_is_auto(s->flex_basis))
        basis = preferred;
    if (basis.some) {
        struct layout_unit flex_basis = layout_unit_sub_sub(basis.value, self->metrics.edges.at[0]);
        self->base =
            (struct layout_unit_option){true, MAX_OF(layout_unit_compare, flex_basis, LAYOUT_UNIT_ZERO)};
    }
    return sizes;
}

// item.rs:843-895
struct job_question item_item_content_question(const struct item_item *self, const struct style_box_style *s,
                                               const struct container *c, const struct step_context *ctx,
                                               struct env_revision env,
                                               struct layout_unit_option fitted_inline) {
    struct constraint_space space = item_item_base_space(self, s, c, env);
    // A maximum that reaches a replaced item through its ratio and back can lose 1/64 px.
    space.ignore_own_bounds.at[self->axis] = (!self->base.some || leaf_sizing_is_replaced(s->leaf_sizing))
                                             && (!length_value_is_auto(s->min_size.at[self->axis])
                                                 || !length_value_is_auto(s->max_size.at[self->axis]));
    if (fitted_inline.some) {
        space.fixed.at[0] = (struct layout_unit_definite_pair_option){true, {fitted_inline.value, {true}}};
        space.available.at[0] =
            (struct available){.kind = AVAILABLE_DEFINITE, .definite = fitted_inline.value};
    }
    struct question_kind kind = {};
    if (self->axis == 0) {
        space.ignore_own_size.at[0] = space.orthogonal_flow || self->metrics.size.at[0].some
                                      || length_value_is_intrinsic_keyword(s->size.at[0]);
        space.ignore_own_bounds.at[0] =
            space.ignore_own_bounds.at[0] || style_box_style_has_intrinsic_bounds(s, 0);
        // A replaced item without a natural size fills the row, for its content basis
        // and for its automatic minimum (CSS Flexbox 1 §4.5, §9.2 step 3E).
        if (c->inner.at[0].some && c->main == 0 && c->definite.at[0]
            && leaf_sizing_is_replaced(s->leaf_sizing) && !style_box_style_has_intrinsic_bounds(s, 0)) {
            struct layout_unit offer = geometry_unit((int64_t)layout_unit_raw(c->inner.at[0].value)
                                                     - item_item_margin_sum(self, c, 0));
            space.available.at[0] = (struct available){
                .kind = AVAILABLE_DEFINITE, .definite = MAX_OF(layout_unit_compare, offer, LAYOUT_UNIT_ZERO)};
            kind = (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space};
        } else {
            kind = (struct question_kind){.kind = QUESTION_KIND_INTRINSIC,
                                          .intrinsic = item_intrinsic_input(ctx->tree, self->node, &space)};
        }
    } else {
        // A smaller maximum must not cap the width that supplies
        // the leaf's intrinsic block minimum through its ratio.
        space.ignore_own_bounds.at[1] = space.ignore_own_bounds.at[1] || item_leaf_fits_bounds(s, 1);
        space.ignore_own_size.at[1] = true;
        // A definite basis can still need the content minimum.
        // Break its lines before the parent applies percentage limits.
        if (c->main == 1 && natural_wraps_as_column(s)) {
            space.percent_basis.at[1] = (struct layout_unit_option){};
        } else if (c->main == 0 && self->metrics.size.at[1].some) {
            struct layout_unit clamped = box_metrics_clamp(&self->metrics, 1, self->metrics.size.at[1].value);
            space.available.at[1] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = clamped};
        }
        kind = (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space};
    }
    return item_item_question(self, s, kind);
}

// item.rs:899-901
// Whether this item's max-content contribution reads nothing of its content but
// its max-content size: no keyword, ratio, table or definite flex basis can raise
// its minimum above it. A max-content-only question then supplies it.
bool item_item_max_content_suffices(const struct item_item *self, const struct style_box_style *s,
                                    const struct container *c) {
    return (c->main == 1 || (self->axis == 0 && !self->base.some)) && item_item_reads_sizes_alone(self, s);
}

// item.rs:903-912
// Whether the fit can defer min-content until max-content overflows the offer.
bool item_item_fit_reads_max_content_first(const struct item_item *self, const struct style_box_style *s,
                                           const struct container *c, const struct calc_table *calc) {
    return !self->needs_inline_fit && item_item_reads_sizes_alone(self, s)
           && !item_item_keeps_column_minimum(self, s, c, calc);
}

// item.rs:913-919
static bool item_item_reads_sizes_alone(const struct item_item *self, const struct style_box_style *s) {
    return !box_metrics_has_ratio(&self->metrics) && !item_item_has_keywords(self, s, 0)
           && !s->aspect_ratio.some && s->display != STYLE_DISPLAY_TABLE
           && !leaf_sizing_is_replaced(s->leaf_sizing);
}

// item.rs:920-922
bool item_item_has_keywords(const struct item_item *self, const struct style_box_style *s, size_t axis) {
    return !flex_item_keywords_equal(self->keywords, (struct flex_item_keywords){})
           || style_box_style_has_intrinsic_bounds(s, axis);
}

// item.rs:926-939
// A wrapping column collects lines at the fitted preferred width.
// The final layout can give the same leaf its natural content basis.
static struct layout_unit_option item_item_replaced_line_height(struct item_item *self,
                                                                const struct style_box_style *s,
                                                                const struct container *c) {
    if (self->axis != 1 || c->main != 1 || self->single_line || c->inner.at[0].some
        || !leaf_sizing_is_replaced(s->leaf_sizing))
        return (struct layout_unit_option){};
    struct layout_unit_option width_option = item_item_preferred_ratio_width(self, s);
    if (!width_option.some)
        return (struct layout_unit_option){};
    struct layout_unit width = width_option.value;
    item_item_fit_width_limits(self, s, width, min_max_sizes_fixed(width));
    const struct box_metrics *m = &self->metrics;
    struct layout_unit preferred = m->size.at[0].some ? m->size.at[0].value : width;
    return box_metrics_ratio(m, s, 1, box_metrics_clamp(m, 0, preferred));
}

// item.rs:941-999
void item_item_read_content(struct item_item *self, const struct step_context *ctx, struct available offer,
                            const struct container *c) {
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, self->node);
    struct frame_answer answer = item_child_answer(ctx);
    if (answer.kind == FRAME_ANSWER_INTRINSIC && TAKE(&self->max_content_only)) {
        struct min_max_sizes sizes = answer.intrinsic;
        struct layout_unit edges = self->metrics.edges.at[self->axis];
        if (!self->base.some)
            self->base = (struct layout_unit_option){
                true,
                MAX_OF(layout_unit_compare, layout_unit_sub_sub(sizes.max_content, edges), LAYOUT_UNIT_ZERO)};
        self->deferred = true;
    } else if (answer.kind == FRAME_ANSWER_INTRINSIC) {
        struct min_max_sizes sizes = answer.intrinsic;
        struct layout_unit room = sizes.max_content;
        if (c->inner.at[c->main].some)
            room = geometry_unit((int64_t)layout_unit_raw(c->inner.at[c->main].value)
                                 - item_item_margin_sum(self, c, c->main));
        struct min_max_sizes basis = item_item_resolve_inline_keywords(self, s, room, sizes);
        struct layout_unit max = offer.kind == AVAILABLE_MIN_CONTENT ? basis.min_content : basis.max_content;
        item_item_supply_content(self, s, sizes.min_content, max);
    } else {
        size_t a = self->axis;
        struct fragment_id id = answer.layout;
        struct layout_unit_x2 border =
            types_logical_size(s->writing, fragment_arena_borrow(ctx->arena, id)->size);
        struct layout_unit measured = border.at[a];
        if (a == 1 && !leaf_sizing_is_replaced(s->leaf_sizing)) {
            // The item was measured without the height its ratio gives.
            struct layout_unit_option transferred = box_metrics_ratio(&self->metrics, s, 1, border.at[0]);
            measured = MAX_OF(layout_unit_compare, measured,
                              transferred.some ? transferred.value : LAYOUT_UNIT_ZERO);
        }
        struct layout_unit size = measured;
        if (self->base.some && a == 1 && s->display == STYLE_DISPLAY_TABLE)
            self->base.value = MAX_OF(layout_unit_compare,
                                      layout_unit_add_add(self->base.value, item_captions_height(ctx, id, s)),
                                      LAYOUT_UNIT_ZERO);
        if (item_item_measures_main_limits(self, s)) {
            struct box_metrics *m = &self->metrics;
            // Keep the target the descendants read before the content
            // limit replaces the independent bound.
            if (a == 1 && c->main == 0 && style_box_style_has_content_block_limits(s)) {
                if (m->size.at[1].some)
                    m->size.at[1].value = box_metrics_clamp(m, 1, m->size.at[1].value);
            }
            if (length_value_is_intrinsic_keyword(s->max_size.at[a])) {
                if (m->max.at[a].some)
                    m->max.at[a].value = MIN_OF(layout_unit_compare, m->max.at[a].value, size);
                else
                    m->max.at[a] = (struct layout_unit_option){true, size};
            }
            struct layout_unit_option line_height = item_item_replaced_line_height(self, s, c);
            if (line_height.some)
                size = line_height.value;
            if (length_value_is_intrinsic_keyword(s->min_size.at[a])) {
                m = &self->metrics;
                m->min.at[a] =
                    MAX_OF(layout_unit_compare, MAX_OF(layout_unit_compare, m->min.at[a], measured), size);
                self->minimum =
                    (struct layout_unit_option){true, layout_unit_sub_sub(m->min.at[a], m->edges.at[a])};
            }
        }
        item_item_supply_content(self, s, size, size);
    }
}

// item.rs:1000-1004
bool item_item_definite_main(const struct item_item *self, const struct container *c) {
    // Even a shrink-to-fit row has assigned its inline size by now.
    // An orthogonal item uses its share as a block percentage basis.
    return c->definite.at[c->main] || self->basis_definite || (c->main == 0 && self->axis == 1);
}
