// layout/flex/src/item.rs
#include "layout-flex.h"

static struct layout_unit_job_question_bool_triple_option item_item_ask_inline_fit(
    const struct item_item *self, const struct style_box_style *s, const struct container *c,
    const struct step_context *ctx, struct env_revision env, struct bool_x3 arg5);
static bool item_item_widens_before_line(const struct item_item *self, const struct container *c,
                                         struct layout_tree *tree);
static bool item_item_has_automatic_width(const struct item_item *self, const struct style_box_style *s);
static struct layout_unit item_unit_max(struct layout_unit a, struct layout_unit b);

// Ord::max of a layout unit.
static struct layout_unit item_unit_max(struct layout_unit a, struct layout_unit b) {
    return a.value >= b.value ? a : b;
}

// item.rs:389-392
int64_t item_item_margin_sum(const struct item_item *self, const struct container *c, size_t a) {
    struct size_x2 sides = container_sides(c, a);
    return (int64_t)layout_unit_raw(self->margin.at[sides.at[0]])
           + (int64_t)layout_unit_raw(self->margin.at[sides.at[1]]);
}

// item.rs:393-398
struct layout_unit item_item_stretched(const struct item_item *self, const struct container *c,
                                       struct layout_unit line) {
    struct layout_unit used =
        geometry_unit((int64_t)layout_unit_raw(line) - item_item_margin_sum(self, c, 1 - c->main));
    return box_metrics_clamp(&self->metrics, 1 - self->axis, used);
}

// item.rs:401-415
// The line can be larger than the container used to measure the item.
// Reapply its limits to the preferred size before placing it on that line.
struct layout_unit item_item_fit_line_limits(struct item_item *self, const struct style_box_style *style,
                                             const struct container *c, struct layout_unit line) {
    size_t b = 1 - self->axis;
    struct layout_unit room = item_unit_max(
        geometry_unit((int64_t)layout_unit_raw(line) - item_item_margin_sum(self, c, 1 - c->main)),
        self->metrics.edges.at[b]);
    if (length_value_is_stretch(style->min_size.at[b]))
        self->metrics.min.at[b] = room;
    if (length_value_is_stretch(style->max_size.at[b]))
        self->metrics.max.at[b] = (struct layout_unit_option){true, room};
    struct layout_unit_option fallback =
        self->metrics.size.at[b].some ? self->metrics.size.at[b] : self->cross;
    self->cross = (struct layout_unit_option){};
    if (fallback.some)
        self->cross = (struct layout_unit_option){true, box_metrics_clamp(&self->metrics, b, fallback.value)};
    return room;
}

// item.rs:418-425
// The fit-content offer in the cross axis, whatever an earlier probe fixed. A row whose
// height comes from its content offers none.
struct layout_unit_option item_item_cross_offer(const struct item_item *self, const struct container *c) {
    struct layout_unit_option room;
    if (self->axis == 1 && c->main == 0) {
        room = container_orthogonal_room(c);
    } else {
        room = c->inner.at[1 - c->main];
        if (c->main != 1 && !c->definite.at[1])
            room = (struct layout_unit_option){};
    }
    if (!room.some)
        return (struct layout_unit_option){};
    int64_t margins = item_item_margin_sum(self, c, 1 - c->main);
    return (struct layout_unit_option){true, geometry_unit((int64_t)layout_unit_raw(room.value) - margins)};
}

// item.rs:426-454
struct constraint_space item_item_base_space(const struct item_item *self, const struct style_box_style *s,
                                             const struct container *c, struct env_revision env) {
    size_t swap = geometry_vertical(s->writing) != geometry_vertical(c->writing);
    struct layout_unit_option_x2 item_basis = container_item_basis(c, swap != 0);
    struct constraint_space space = constraint_space_default();
    space.writing = s->writing;
    space.env = env;
    space.new_formatting_context = true;
    space.percent_basis.at[0] = item_basis.at[swap];
    space.percent_basis.at[1] = item_basis.at[1 ^ swap];
    space.orthogonal_flow = swap != 0;
    size_t b = 1 - self->axis;
    if (self->stretch_bound && c->definite.at[1 - c->main])
        space.stretch_fit.at[b] = item_item_cross_offer(self, c);
    struct layout_unit_option cross = self->cross;
    if (!cross.some) {
        struct layout_unit_option line = item_stretch_line(c, self->stretch, self->single_line);
        if (line.some)
            cross = (struct layout_unit_option){true, item_item_stretched(self, c, line.value)};
    }
    if (cross.some) {
        space.fixed.at[b] = (struct layout_unit_definite_pair_option){true, {cross.value, {true}}};
        space.available.at[b] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = cross.value};
        // A numeric maximum cannot undo the fitted intrinsic minimum.
        space.ignore_own_bounds.at[b] = item_item_fits_inline_bounds(self);
    } else {
        struct layout_unit_option offer = item_item_cross_offer(self, c);
        if (offer.some) {
            space.ignore_own_size.at[b] = b == 0 && !leaf_sizing_is_replaced(s->leaf_sizing);
            space.available.at[b] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = offer.value};
        }
    }
    return space;
}

// item.rs:455-457
bool item_item_fits_inline_bounds(const struct item_item *self) {
    return self->needs_inline_fit && !box_metrics_has_ratio(&self->metrics);
}

// item.rs:458-464
struct job_question item_item_question(const struct item_item *self, const struct style_box_style *style,
                                       struct question_kind kind) {
    return (struct job_question){
        .solver = layout_flex_geometry_solver(style), .node = self->node, .kind = kind};
}

// item.rs:466-505
struct layout_unit_job_question_bool_triple_option item_item_fit_inline_question(
    const struct item_item *self, const struct style_box_style *s, const struct container *c,
    const struct step_context *ctx, struct env_revision env, bool minimum_only) {
    // A replaced leaf fits its own width, which can follow its flexed height.
    if (self->axis != 1 || leaf_sizing_is_replaced(s->leaf_sizing))
        return (struct layout_unit_job_question_bool_triple_option){};
    bool fixed = self->cross.some || item_stretch_line(c, self->stretch, self->single_line).some;
    if (fixed && c->main == 0 && self->metrics.size.at[1].some && box_metrics_has_ratio(&self->metrics))
        return (struct layout_unit_job_question_bool_triple_option){};
    bool intrinsic_main = item_item_orthogonal_main_keyword(self, s, c);
    bool fit = self->needs_inline_fit;
    bool probe = !intrinsic_main && box_metrics_has_ratio(&self->metrics)
                 && (self->metrics.size.at[1].some || (fit && (fixed || self->stretch)));
    if (!intrinsic_main && !fit && (fixed || (self->stretch && self->single_line && !probe)))
        return (struct layout_unit_job_question_bool_triple_option){};
    // A definite main preference still needs a content measurement
    // when either flex limit depends on it.
    if (probe) {
        bool needed = minimum_only || (c->main == 1 && fit) || style_box_style_has_intrinsic_bounds(s, 1)
                      || item_item_needs_base_measurement(self, s);
        if (!needed)
            return (struct layout_unit_job_question_bool_triple_option){};
    } else if (minimum_only) {
        return (struct layout_unit_job_question_bool_triple_option){};
    }
    return item_item_ask_inline_fit(self, s, c, ctx, env,
                                    (struct bool_x3){{intrinsic_main, probe, minimum_only}});
}

// item.rs:508-531
// The widths a column's item fits for its content minimum, if the width it has was fitted
// with its own height, which that minimum does not read (CSS Flexbox 1 §4.5).
struct layout_unit_job_question_bool_triple_option item_item_refit_question(const struct item_item *self,
                                                                            const struct style_box_style *s,
                                                                            const struct container *c,
                                                                            const struct step_context *ctx,
                                                                            struct env_revision env) {
    if (c->main == 0 || self->axis == 0 || !self->cross.some || self->metrics.size.at[0].some
        || box_metrics_has_ratio(&self->metrics) || style_box_style_has_intrinsic_bounds(s, 0)
        || leaf_sizing_is_replaced(s->leaf_sizing)
        || ctx->tree->hints(ctx->tree->self, self->node).intrinsic_depends_on_block == 0)
        return (struct layout_unit_job_question_bool_triple_option){};
    struct constraint_space space = item_item_base_space(self, s, c, env);
    space.ignore_own_size = (struct bool_x2){{true, true}};
    struct intrinsic_input input = item_intrinsic_input(ctx->tree, self->node, &space);
    struct job_question question = item_item_question(
        self, s, (struct question_kind){.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input});
    struct layout_unit_option offer = item_item_cross_offer(self, c);
    return (struct layout_unit_job_question_bool_triple_option){
        true, {offer.some ? offer.value : LAYOUT_UNIT_MAX, question, false}};
}

// item.rs:534-575
static struct layout_unit_job_question_bool_triple_option item_item_ask_inline_fit(
    const struct item_item *self, const struct style_box_style *s, const struct container *c,
    const struct step_context *ctx, struct env_revision env, struct bool_x3 arg5) {
    bool intrinsic_main = arg5.at[0];
    bool probe = arg5.at[1];
    bool minimum_only = arg5.at[2];
    struct constraint_space space = item_item_base_space(self, s, c, env);
    bool measure_minimum =
        box_metrics_has_ratio(&self->metrics) && item_item_uses_inline_content_minimum(self, s);
    space.ignore_own_size.at[0] = intrinsic_main || probe || self->needs_inline_fit || measure_minimum;
    // The preferred height can cap the automatic minimum, but cannot
    // size the content used to measure that minimum or the basis.
    space.ignore_own_size.at[1] = c->main == 1 && (minimum_only || item_item_needs_base_measurement(self, s));
    // A deferred minimum needs the same line breaks as a content basis.
    if (c->main == 1 && (!self->base.some || probe) && natural_wraps_as_column(s))
        space.percent_basis.at[1] = (struct layout_unit_option){};
    space.ignore_own_bounds.at[0] = measure_minimum || self->needs_inline_fit;
    // A fit-content bound uses the cross space between the item's
    // margins even when the item has a fixed inline size.
    struct layout_unit offer;
    if (item_item_fits_column_width(self, s, c) || item_item_fits_inline_bounds(self)) {
        struct layout_unit_option cross_offer = item_item_cross_offer(self, c);
        offer = cross_offer.some ? cross_offer.value : LAYOUT_UNIT_MAX;
    } else {
        struct available available = space.available.at[0];
        if (available.kind == AVAILABLE_DEFINITE) {
            offer = available.definite;
        } else if (available.kind == AVAILABLE_MAX_CONTENT
                   && (intrinsic_main || item_item_widens_before_line(self, c, ctx->tree))) {
            offer = LAYOUT_UNIT_MAX;
        } else {
            return (struct layout_unit_job_question_bool_triple_option){};
        }
    }
    struct intrinsic_input input = item_intrinsic_input(ctx->tree, self->node, &space);
    input.fits_nested_table =
        !intrinsic_main && c->main == 1 && s->part.some && s->part.value == BOX_PART_NESTED_TABLE;
    struct job_question question = item_item_question(
        self, s, (struct question_kind){.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input});
    return (struct layout_unit_job_question_bool_triple_option){true, {offer, question, probe}};
}

// item.rs:576-582
struct layout_unit item_item_inline_preference(const struct item_item *self, struct layout_unit available,
                                               struct min_max_sizes sizes) {
    struct intrinsic_size_keyword_option keyword = flex_item_keywords_preferred(self->keywords, 0);
    enum intrinsic_size_keyword kind = keyword.some ? keyword.value : INTRINSIC_SIZE_KEYWORD_FIT_CONTENT;
    return item_keyword_size(kind, available, sizes);
}

// item.rs:583-594
void item_item_fit_width_limits(struct item_item *self, const struct style_box_style *s,
                                struct layout_unit offer, struct min_max_sizes sizes) {
    // A descendant can change either bound when the item flexes.
    // Start each fit with the edges, keeping numeric limits intact.
    struct layout_unit_x2 edges = {{self->metrics.edges.at[0], LAYOUT_UNIT_MAX}};
    struct layout_unit_x2 limits =
        min_max_sizes_inline_limits(sizes, s, edges, (struct layout_unit_option){true, offer}, false);
    if (length_value_is_intrinsic_keyword(s->min_size.at[0]))
        self->metrics.min.at[0] = limits.at[0];
    if (length_value_is_intrinsic_keyword(s->max_size.at[0]))
        self->metrics.max.at[0] = (struct layout_unit_option){true, limits.at[1]};
}

// item.rs:595-603
struct layout_unit item_item_cross_preference(struct item_item *self, const struct style_box_style *s,
                                              struct layout_unit offer, struct min_max_sizes sizes) {
    item_item_fit_width_limits(self, s, offer, sizes);
    if (item_item_fits_inline_bounds(self) && self->cross_size_suggestion.some)
        return self->cross_size_suggestion.value;
    if (self->metrics.size.at[0].some)
        return self->metrics.size.at[0].value;
    return item_item_inline_preference(self, offer, sizes);
}

// item.rs:607-613
// Whether a wrapping column that finds its max-content width lays this item out at the item's own
// (CSS Flexbox 1 §9.9.2): its height reads its width through a maximum or a percentage.
static bool item_item_widens_before_line(const struct item_item *self, const struct container *c,
                                         struct layout_tree *tree) {
    return c->main == 1 && !self->single_line && !c->inner.at[0].some && !self->metrics.size.at[0].some
           && (self->metrics.max.at[0].some
               || subtree_deps_reads_basis(tree->deps(tree->self, self->node), 0, false));
}

// item.rs:614-622
bool item_item_orthogonal_main_keyword(const struct item_item *self, const struct style_box_style *s,
                                       const struct container *c) {
    return self->axis == 1 && c->main == 0 && (!self->stretch || !self->single_line)
           && box_metrics_has_ratio(&self->metrics) && flex_item_keywords_preferred(self->keywords, 1).some
           && !self->metrics.size.at[0].some && !leaf_sizing_is_replaced(s->leaf_sizing);
}

// item.rs:625-627
// An unresolved non-auto preference preserves the content floor
// before the main limits transfer through the ratio.
bool item_item_uses_inline_content_minimum(const struct item_item *self, const struct style_box_style *s) {
    return self->axis == 1 && self->unresolved_height && style_box_style_ratio_can_grow_to_content(s, 0);
}

// item.rs:628-633
bool item_item_fits_column_width(const struct item_item *self, const struct style_box_style *s,
                                 const struct container *c) {
    return c->main == 1 && self->axis == 1
           && (style_box_style_has_intrinsic_bounds(s, 0)
               || (box_metrics_has_ratio(&self->metrics) && item_item_has_automatic_width(self, s)));
}

// item.rs:635-637
// A percentage that nothing resolves behaves as `auto` (CSS Sizing 3 §5.2.1).
static bool item_item_has_automatic_width(const struct item_item *self, const struct style_box_style *s) {
    return !self->metrics.size.at[0].some && s->size.at[0].kind != LENGTH_VALUE_KEYWORD;
}

// item.rs:640-647
// A column's intrinsic width precedes distribution. Measure the content at the preferred height
// before fitting the item's width to its bounds.
void item_item_use_preferred_height(const struct item_item *self, const struct style_box_style *s,
                                    struct constraint_space *space) {
    if (self->axis == 1) {
        bool raw = style_box_style_has_intrinsic_bounds(s, 0) && !leaf_sizing_is_replaced(s->leaf_sizing);
        space->fixed.at[1] = (struct layout_unit_definite_pair_option){};
        space->ignore_own_size.at[0] = raw;
        space->ignore_own_bounds.at[0] = raw;
    }
}

// item.rs:650-670
// Transfer height limits before sizing each line. An item's content can overflow its contribution
// once the column has a definite width.
struct min_max_sizes item_item_column_sizes(const struct item_item *self, const struct style_box_style *s,
                                            const struct container *c, struct min_max_sizes sizes) {
    if (!item_item_fits_column_width(self, s, c) || leaf_sizing_is_replaced(s->leaf_sizing))
        return sizes;
    bool intrinsic = !c->inner.at[0].some;
    if (intrinsic) {
        struct layout_unit_option width = item_item_preferred_ratio_width(self, s);
        if (width.some) {
            bool automatic =
                item_item_has_automatic_width(self, s) && style_box_style_ratio_can_grow_to_content(s, 0);
            struct layout_unit floor = automatic ? sizes.min_content : LAYOUT_UNIT_ZERO;
            sizes = min_max_sizes_fixed(item_unit_max(width.value, floor));
        }
    }
    if (!box_metrics_has_ratio(&self->metrics) || self->metrics.size.at[1].some)
        return sizes;
    if (intrinsic || self->single_line || self->stretch_bound) {
        return min_max_sizes_constrained(sizes, box_metrics_ratio_inline_limits(&self->metrics, s),
                                         (struct size_keyword_option){}, (struct layout_unit_option){});
    }
    return item_item_fit_to_ratio_limits(self, s, sizes, &self->metrics);
}

// item.rs:671-679
struct min_max_sizes item_item_fit_to_ratio_limits(const struct item_item *self,
                                                   const struct style_box_style *s,
                                                   struct min_max_sizes sizes, const struct box_metrics *m) {
    struct layout_unit_x2 inline_limits = box_metrics_ratio_inline_limits(m, s);
    struct layout_unit floor =
        item_item_uses_inline_content_minimum(self, s) ? sizes.min_content : m->edges.at[0];
    struct layout_unit_x2 bounds = {{item_unit_max(inline_limits.at[0], floor), inline_limits.at[1]}};
    return min_max_sizes_constrained(sizes, bounds, (struct size_keyword_option){},
                                     (struct layout_unit_option){});
}
