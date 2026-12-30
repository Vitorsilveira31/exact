// layout/flex/src/item/cross_fit.rs
#include "../layout-flex.h"

static bool item_item_width_reads_height(const struct item_item *self, struct layout_tree *tree);
static bool item_item_refits_ratio_minimum(const struct item_item *self, const struct style_box_style *s,
                                           const struct container *c, struct layout_tree *tree);

// A refit measures the combined width by layout. Only the first
// intrinsic query can supply the minimum for that fit.
// cross_fit.rs:14-25
bool item_item_keeps_column_minimum(const struct item_item *self, const struct style_box_style *s,
                                    const struct container *c, const struct calc_table *calc) {
    return c->main == 1 && c->inner.at[0].some && !item_item_definite_main(self, c)
           && natural_wraps_as_column(s)
           && (length_value_reads_basis(s->min_size.at[1], calc)
               || length_value_reads_basis(s->max_size.at[1], calc));
}

// cross_fit.rs:27-30
static bool item_item_width_reads_height(const struct item_item *self, struct layout_tree *tree) {
    return tree->deps(tree->self, self->node).available_block != 0
           || tree->hints(tree->self, self->node).intrinsic_depends_on_block != 0;
}

// cross_fit.rs:31-33
bool item_item_fits_column_at_height(const struct item_item *self) {
    return self->cross_limit.kind == CROSS_LIMIT_COLUMN_MINIMUM;
}

// Distribution can give descendants a block basis in a parallel
// column item or an orthogonal row item. Refit the item's inline size.
// cross_fit.rs:37-45
bool item_item_refits_inline_size(const struct item_item *self, const struct style_box_style *s,
                                  const struct container *c, struct layout_tree *tree) {
    return item_item_refits_ratio_minimum(self, s, c, tree)
           || (self->axis == 1 && self->cross.some
               && (item_item_definite_main(self, c) || item_item_fits_column_at_height(self))
               && (self->needs_inline_fit || (!self->stretch && !self->metrics.size.at[0].some))
               && !box_metrics_has_ratio(&self->metrics) && item_item_width_reads_height(self, tree));
}

// Whether the content's narrowest width, a minimum for the width the ratio gives, can change with
// the height the column distributes.
// cross_fit.rs:49-60
static bool item_item_refits_ratio_minimum(const struct item_item *self, const struct style_box_style *s,
                                           const struct container *c, struct layout_tree *tree) {
    return item_item_uses_inline_content_minimum(self, s) && c->main == 1 && c->inner.at[0].some
           && !self->stretch && !self->stretch_bound && box_metrics_has_ratio(&self->metrics)
           && !self->metrics.size.at[0].some && item_item_definite_main(self, c)
           && !leaf_sizing_is_replaced(s->leaf_sizing) && item_item_width_reads_height(self, tree);
}

// Whether the item's own height, once definite, can break a wrapping column in it that
// resolves a percentage, which changes the width found before.
// cross_fit.rs:64-68
bool item_item_refits_to_percentages(const struct item_item *self, const struct container *c,
                                     struct layout_tree *tree) {
    return item_item_definite_main(self, c)
           && tree->hints(tree->self, self->node).intrinsic_depends_on_block != 0
           && natural_may_read_basis(tree, self->node, 1);
}

// The hypothetical cross size of a flex item (Flexbox §9.4).
// cross_fit.rs:71-149
struct available_option item_item_cross_fit(const struct item_item *self, const struct style_box_style *style,
                                            const struct container *c, struct layout_tree *tree,
                                            const struct constraint_space *parent,
                                            struct question_kind *kind) {
    bool ratio_minimum = item_item_refits_ratio_minimum(self, style, c, tree);
    if (self->axis != 1 || (self->single_line && !item_item_refits_inline_size(self, style, c, tree)))
        return (struct available_option){};
    bool measure_stretch = self->stretch && kind->kind == QUESTION_KIND_MEASURE;
    if (kind->kind != QUESTION_KIND_MEASURE && kind->kind != QUESTION_KIND_LAYOUT)
        UNREACHABLE("internal error: entered unreachable code");
    struct constraint_space *space = kind->kind == QUESTION_KIND_MEASURE ? &kind->measure : &kind->layout;
    struct available offer;
    if (c->main == 1 && !c->inner.at[0].some && parent->available.at[0].kind == AVAILABLE_MAX_CONTENT
        && (item_item_fits_column_width(self, style, c)
            || length_value_is_intrinsic_keyword(style->size.at[0])
            || item_item_width_reads_height(self, tree))) {
        item_item_use_preferred_height(self, style, space);
        offer = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    } else if (item_leaf_fits_bounds(style, 0)) {
        return (struct available_option){};
    } else if (ratio_minimum
               || (!style->aspect_ratio.some
                   && (self->needs_inline_fit || item_item_fits_column_at_height(self)
                       || length_value_is_intrinsic_keyword(style->size.at[0])
                       || (length_value_is_auto(style->size.at[0])
                           // The widest item sizes its line before that line stretches it.
                           && (!self->stretch
                               || (!self->single_line && item_item_definite_main(self, c)
                                   && item_item_width_reads_height(self, tree))))))) {
        struct layout_unit_option room = item_item_cross_offer(self, c);
        if (room.some)
            offer = (struct available){.kind = AVAILABLE_DEFINITE, .definite = room.value};
        else if (c->main == 0 && item_item_fits_inline_bounds(self))
            offer = (struct available){.kind = AVAILABLE_MAX_CONTENT};
        else
            return (struct available_option){};
        space->ignore_own_size.at[0] = true;
        space->ignore_own_bounds.at[0] |= self->needs_inline_fit;
    } else if (measure_stretch && !space->fixed.at[0].some
               && space->available.at[0].kind == AVAILABLE_DEFINITE) {
        offer = space->available.at[0];
    } else {
        return (struct available_option){};
    }
    // A cyclic block limit can change the sum of the column widths.
    // Measure with the assigned height while keeping percentages indefinite.
    if (item_item_fits_column_at_height(self)) {
        space->fixed.at[0] = (struct layout_unit_definite_pair_option){};
        space->available.at[0] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
        kind->kind = QUESTION_KIND_MEASURE;
        kind->measure = *space;
        return (struct available_option){true, offer};
    }
    // An image is as wide as its flexed height makes it, whether or not that is definite.
    if (space->fixed.at[1].some)
        space->fixed.at[1].value.second.value |= leaf_sizing_is_replaced(style->leaf_sizing);
    // The intrinsic input drops indefinite assignments. Prevent the
    // preferred height they replaced from resolving percentages again.
    space->ignore_own_size.at[1] |= space->fixed.at[1].some && !space->fixed.at[1].value.second.value;
    // Keep the unconstrained fit for placement. The line can relax a
    // maximum that constrained this first measurement.
    space->ignore_own_bounds.at[0] |= self->stretch_bound;
    struct intrinsic_input input = item_intrinsic_input(tree, self->node, space);
    input.fits_nested_table = style->part.some && style->part.value == BOX_PART_NESTED_TABLE;
    kind->kind = QUESTION_KIND_INTRINSIC;
    kind->intrinsic = input;
    return (struct available_option){true, offer};
}

// cross_fit.rs:151-201
struct layout_unit item_item_read_cross_fit(struct item_item *self, const struct style_box_style *style,
                                            const struct container *c, const struct step_context *ctx,
                                            struct available offer, struct layout_unit height) {
    struct layout_unit narrowest = LAYOUT_UNIT_ZERO;
    struct min_max_sizes sizes;
    struct frame_answer answer = item_child_answer(ctx);
    if (answer.kind == FRAME_ANSWER_INTRINSIC) {
        narrowest = answer.intrinsic.min_content;
        sizes = item_item_column_sizes(self, style, c, answer.intrinsic);
    } else {
        if (self->cross_limit.kind != CROSS_LIMIT_COLUMN_MINIMUM)
            UNREACHABLE("internal error: entered unreachable code: only a column refit measures the cross "
                        "size by layout");
        struct layout_unit min_content = self->cross_limit.column_minimum;
        struct layout_unit width =
            types_logical_size(style->writing, fragment_arena_get(ctx->arena, answer.layout)->size).at[0];
        sizes = (struct min_max_sizes){min_content, MAX_OF(layout_unit_compare, width, min_content)};
    }
    struct layout_unit available = offer.kind == AVAILABLE_DEFINITE      ? offer.definite
                                   : offer.kind == AVAILABLE_MAX_CONTENT ? sizes.max_content
                                                                         : sizes.min_content;
    struct layout_unit preferred;
    if (item_item_refits_ratio_minimum(self, style, c, ctx->tree)) {
        struct layout_unit edged = layout_unit_add_add(height, self->metrics.edges.at[1]);
        struct layout_unit ratio = box_metrics_ratio(&self->metrics, style, 0, edged).value;
        preferred = MAX_OF(layout_unit_compare, ratio, narrowest);
    } else {
        preferred = item_item_cross_preference(self, style, available, sizes);
    }
    struct layout_unit fitted = box_metrics_clamp(&self->metrics, 0, preferred);
    // If the width stays the same, the original line still supplies
    // the height. Only a new fit needs to break at that height.
    if (item_item_fits_column_at_height(self) && self->cross.some && self->cross.value.value == fitted.value)
        self->cross_limit = (struct cross_limit){};
    if (!self->stretch)
        self->cross = (struct layout_unit_option){true, self->stretch_bound ? preferred : fitted};
    return fitted;
}
