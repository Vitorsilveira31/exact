// layout/flex/src/item.rs
#include "layout-flex.h"

// `a.min(b)`, `a.max(b)` and `limit.unwrap_or(U::MAX)` for layout units.
static struct layout_unit item_unit_min(struct layout_unit a, struct layout_unit b) {
    return MIN_OF(layout_unit_compare, a, b);
}

static struct layout_unit item_unit_max(struct layout_unit a, struct layout_unit b) {
    return MAX_OF(layout_unit_compare, a, b);
}

static struct layout_unit item_unit_or_max(struct layout_unit_option limit) {
    return limit.some ? limit.value : LAYOUT_UNIT_MAX;
}

// item.rs:13-30
struct layout_unit item_captions_height(const struct step_context *ctx, struct fragment_id table,
                                        const struct style_box_style *style) {
    const struct fragment *f = fragment_arena_borrow(ctx->arena, table);
    struct layout_unit width = types_logical_size(style->writing, f->size).at[0];
    struct layout_unit height = GEOMETRY_ZERO;
    struct placed_child_list children = child_list_iter(&f->children);
    EACH (child, children) {
        const struct fragment *child_fragment = fragment_arena_borrow(ctx->arena, child->fragment);
        const struct style_box_style *caption = ctx->tree->style(ctx->tree->self, child_fragment->node);
        struct layout_size size = child_fragment->size;
        if (!(caption->part.some && caption->part.value == BOX_PART_TABLE_CAPTION)
            || !natural_in_flow(caption))
            continue;
        struct layout_unit_x4 margin = {};
        enum unit_diagnostic error;
        struct layout_unit_option basis = {true, width};
        if (!resolve_signed_edges(&caption->margin, basis, ctx->tree->calc_table(ctx->tree->self), &margin,
                                  &error))
            margin = (struct layout_unit_x4){};
        struct size_x2 sides = writing_logical_sides(style->writing, 1);
        height = layout_unit_add_add(height, types_logical_size(style->writing, size).at[1]);
        height =
            layout_unit_add_add(layout_unit_add_add(height, margin.at[sides.at[0]]), margin.at[sides.at[1]]);
    }
    return height;
}

// item.rs:32-42
struct intrinsic_input item_intrinsic_input(struct layout_tree *tree, struct node_key node,
                                            const struct constraint_space *space) {
    struct intrinsic_input input = constraint_space_intrinsic_input(space, tree->epoch(tree->self, node));
    input.writing = tree->style(tree->self, node)->writing;
    input.ignore_inline_bounds = space->ignore_own_bounds.at[0] || space->orthogonal_flow;
    return input;
}

// item.rs:78-80
// A single column can stretch items to its fitted width before measuring
// their content. A row needs a definite height and wrapping needs line sizes.
struct layout_unit_option item_stretch_line(const struct container *c, bool stretch, bool single_line) {
    if (stretch && single_line && (c->main == 1 || c->definite.at[1]))
        return c->inner.at[1 - c->main];
    return (struct layout_unit_option){};
}

// item.rs:85-88
bool item_item_shares_baseline(const struct item_item *self, const struct container *c) {
    if (self->align != STYLE_ALIGN_ITEMS_BASELINE && self->align != STYLE_ALIGN_ITEMS_LAST_BASELINE)
        return false;
    struct size_x2 sides = container_sides(c, 1 - c->main);
    for (size_t i = 0; i < 2; i++)
        if (self->auto_.at[sides.at[i]])
            return false;
    return true;
}

// item.rs:91-258
bool item_item_new(struct node_key node, const struct style_box_style *parent,
                   const struct style_box_style *s, const struct container *c, const struct calc_table *calc,
                   bool empty_box, struct item_item *out, enum unit_diagnostic *error) {
    size_t swap = geometry_vertical(s->writing) != geometry_vertical(c->writing);
    size_t axis = c->main ^ swap;
    size_t other = 1 - axis;
    struct layout_unit_option_x2 basis = container_item_basis(c, swap != 0);
    // The gutter consumes part of the item after its CSS size is assigned.
    struct layout_unit_option_x2 metric_basis = {{basis.at[swap], basis.at[1 ^ swap]}};
    struct box_metrics metrics;
    if (!box_metrics_new(s, metric_basis, basis.at[0], calc, nullptr, &metrics, error))
        return false;
    bool content_basis =
        s->flex_basis.kind == LENGTH_VALUE_KEYWORD && s->flex_basis.keyword == SIZE_KEYWORD_CONTENT;
    bool stretch_basis =
        s->flex_basis.kind == LENGTH_VALUE_KEYWORD && s->flex_basis.keyword == SIZE_KEYWORD_STRETCH;
    struct layout_unit_option basis_length = {};
    if (stretch_basis) {
        if (!resolve_stretch(s, axis, basis.at[c->main], basis.at[0], metrics.edges.at[axis], calc,
                             &basis_length, error))
            return false;
    } else if (!content_basis) {
        if (!resolve_length(s->flex_basis, basis.at[c->main], calc, &basis_length, error))
            return false;
    }
    struct layout_unit_x4 margin;
    if (!resolve_signed_edges(&s->margin, basis.at[0], calc, &margin, error))
        return false;
    if (s->flex_outset) {
        // Keep automatic margins automatic. Their share of free space
        // can move the item away from an edge on a later resize.
        for (size_t i = 0; i < 4; i++)
            margin.at[i] = layout_unit_sub_sub(margin.at[i], s->flex_outset->by.at[i]);
        // Exclude the extension from the shrink weight, without making
        // it a second physical minimum when padding fills the band.
        struct layout_unit physical = metrics.edges.at[axis];
        struct layout_unit edge = layout_unit_add_add(physical, s->flex_outset->fixed);
        if (s->box_sizing == STYLE_BOX_SIZING_BORDER_BOX) {
            struct layout_unit_option limit = basis_length.some ? basis_length : metrics.size.at[axis];
            edge = item_unit_min(edge, item_unit_or_max(limit));
            edge = item_unit_min(edge, item_unit_or_max(metrics.max.at[axis]));
            edge = item_unit_max(edge, physical);
        }
        metrics.edges.at[axis] = edge;
        metrics.min.at[axis] = item_unit_max(metrics.min.at[axis], edge);
        if (metrics.size.at[axis].some)
            metrics.size.at[axis].value = item_unit_max(metrics.size.at[axis].value, edge);
    }
    struct bool_x4 auto_;
    for (size_t i = 0; i < 4; i++)
        auto_.at[i] = length_value_is_auto(s->margin.at[i]);
    struct style_align_items_bool_pair aligned = style_box_style_cross_alignment(s, parent, other);
    bool single_line = parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP;
    struct flex_item_keywords keywords = s->flex_item_keywords;
    for (size_t a = 0; a < 2; a++) {
        if (!flex_item_keywords_preferred(keywords, a).some) {
            struct size_keyword_option kw = length_value_intrinsic_keyword(s->size.at[a]);
            if (kw.some) {
                enum intrinsic_size_keyword mapped;
                switch (kw.value) {
                case SIZE_KEYWORD_MIN_CONTENT:
                    mapped = INTRINSIC_SIZE_KEYWORD_MIN_CONTENT;
                    break;
                case SIZE_KEYWORD_MAX_CONTENT:
                    mapped = INTRINSIC_SIZE_KEYWORD_MAX_CONTENT;
                    break;
                case SIZE_KEYWORD_FIT_CONTENT:
                    mapped = INTRINSIC_SIZE_KEYWORD_FIT_CONTENT;
                    break;
                default:
                    UNREACHABLE("entered unreachable code");
                }
                flex_item_keywords_set_preferred(&keywords, a,
                                                 (struct intrinsic_size_keyword_option){true, mapped});
            }
        }
    }
    // Stretch already fits the border box regardless of box-sizing.
    // The shrink weight uses only the content inside it (Flexbox §9.7).
    struct layout_unit_option explicit_basis = {};
    if (basis_length.some) {
        struct layout_unit length = basis_length.value;
        if (length_value_is_stretch(s->flex_basis) || s->box_sizing == STYLE_BOX_SIZING_BORDER_BOX)
            explicit_basis = (struct layout_unit_option){
                true, item_unit_max(layout_unit_sub_sub(length, metrics.edges.at[axis]), GEOMETRY_ZERO)};
        else
            explicit_basis = (struct layout_unit_option){true, item_unit_max(length, GEOMETRY_ZERO)};
    }
    struct layout_unit_option specified = {};
    if (metrics.size.at[axis].some)
        specified = (struct layout_unit_option){
            true, layout_unit_sub_sub(metrics.size.at[axis].value, metrics.edges.at[axis])};
    bool auto_basis = length_value_is_auto(s->flex_basis) && !flex_item_keywords_basis(keywords).some;
    struct layout_unit_option base = explicit_basis;
    if (!base.some && auto_basis)
        base = specified;
    bool measure_cross = item_leaf_fits_bounds(s, other);
    // A table's height does not cover its caption, or cells that need more.
    bool sizes_itself = other == 1 && s->display == STYLE_DISPLAY_TABLE;
    struct layout_unit_option cross = {};
    if (metrics.size.at[other].some && !measure_cross && !sizes_itself)
        cross = (struct layout_unit_option){true,
                                            box_metrics_clamp(&metrics, other, metrics.size.at[other].value)};
    struct layout_unit_option transfer_cross = cross;
    if (!transfer_cross.some) {
        struct layout_unit_option line = item_stretch_line(c, aligned.second && !measure_cross, single_line);
        if (line.some) {
            struct size_x2 sides = container_sides(c, 1 - c->main);
            struct layout_unit inner = layout_unit_sub_sub(line.value, margin.at[sides.at[0]]);
            inner = layout_unit_sub_sub(inner, margin.at[sides.at[1]]);
            transfer_cross = (struct layout_unit_option){true, box_metrics_clamp(&metrics, other, inner)};
        }
    }
    // The contained inner size can supply the flex basis while the
    // automatic main minimum stays zero (LLP 1186.000 S5.2).
    bool automatic =
        !style_box_style_size_containment(s).some && style_box_style_automatic_content_minimum(s, axis);
    bool no_ratio = !s->aspect_ratio.some && !leaf_sizing_is_replaced(s->leaf_sizing);
    // A table in a column is measured for its caption too.
    bool captioned = axis == 1 && s->display == STYLE_DISPLAY_TABLE;
    bool deferred = false;
    if (automatic && !captioned && base.some) {
        struct layout_unit b = base.value;
        deferred = (specified.some
                    && (layout_unit_equal(specified.value, b)
                        || (no_ratio && layout_unit_compare(specified.value, b) <= 0)))
                   || (no_ratio && metrics.max.at[axis].some
                       && layout_unit_compare(
                              layout_unit_sub_sub(metrics.max.at[axis].value, metrics.edges.at[axis]), b)
                              <= 0);
    }
    bool ratio_block =
        axis == 1 && box_metrics_has_ratio(&metrics) && !leaf_sizing_is_replaced(s->leaf_sizing);
    bool ratio_inline_bounds = ratio_block && style_box_style_has_intrinsic_bounds(s, 0);
    // Like an intrinsic height, a percentage without a basis uses the
    // fitted width to resolve the automatic minimum through the ratio.
    bool unresolved_height = flex_item_keywords_preferred(keywords, 1).some
                             || (!length_value_is_auto(s->size.at[1]) && !metrics.size.at[1].some);
    bool ratio_column = ratio_block && c->main == 1;
    bool transfer_main_limits =
        ratio_column && (style_box_style_has_intrinsic_bounds(s, 1) || unresolved_height);
    bool fit_cross =
        cross.some || (c->main == 1 && length_value_is_stretch(s->max_size.at[1]) && specified.some);
    bool fit_cross_bounds = axis == 1 && no_ratio && style_box_style_has_intrinsic_bounds(s, 0);
    bool needs_inline_fit =
        fit_cross_bounds || (ratio_block && !base.some && !transfer_cross.some)
        || (ratio_inline_bounds
            && (aligned.second || length_value_is_intrinsic_keyword(s->min_size.at[0]) || fit_cross))
        || (transfer_main_limits && (ratio_inline_bounds || !transfer_cross.some));
    bool measure_minimum =
        s->display == STYLE_DISPLAY_TABLE || length_value_is_intrinsic_keyword(s->min_size.at[axis]);
    struct layout_unit_option minimum = {};
    if (!automatic && !measure_minimum)
        minimum = (struct layout_unit_option){
            true, layout_unit_sub_sub(metrics.min.at[axis], metrics.edges.at[axis])};
    struct item_item item = {
        .node = node,
        .mode = s->writing.mode,
        .metrics = metrics,
        .keywords = keywords,
        .axis = axis,
        .margin = margin,
        .auto_ = auto_,
        .align = aligned.first,
        .stretch = aligned.second,
        .stretch_bound =
            length_value_is_stretch(s->min_size.at[other]) || length_value_is_stretch(s->max_size.at[other]),
        .single_line = single_line,
        .ratio_inline_bounds = ratio_inline_bounds,
        .unresolved_height = unresolved_height,
        .needs_inline_fit = needs_inline_fit,
        .base = base,
        .basis_from_length = explicit_basis.some,
        .basis_definite = base.some,
        .minimum = minimum,
        .deferred = deferred,
        .cross = cross,
        .cross_size_suggestion = transfer_cross,
        .cross_limit = {.kind = CROSS_LIMIT_NONE},
        .natural = GEOMETRY_ZERO,
        .relative = s->position == STYLE_POSITION_RELATIVE,
        .clips_overflow = s->overflow.at[0] != OVERFLOW_VISIBLE || s->overflow.at[1] != OVERFLOW_VISIBLE,
    };
    struct layout_unit_option orthogonal = item_item_fit_orthogonal_preference(&item, s, c, GEOMETRY_ZERO);
    if (transfer_cross.some && !base.some) {
        struct layout_unit cross_value = transfer_cross.value;
        struct layout_unit_option transferred = orthogonal;
        if (!transferred.some) {
            bool can_transfer = ratio_column
                                || (!flex_item_keywords_basis(keywords).some
                                    && (ratio_block || !flex_item_keywords_preferred(keywords, axis).some));
            if (!needs_inline_fit && can_transfer) {
                struct layout_unit_option size = box_metrics_ratio(&metrics, s, axis, cross_value);
                if (size.some)
                    transferred = (struct layout_unit_option){
                        true, item_unit_max(layout_unit_sub_sub(size.value, metrics.edges.at[axis]),
                                            GEOMETRY_ZERO)};
            }
        }
        item.base = transferred;
        item.basis_definite = item.base.some;
        item.deferred = item.basis_definite && automatic && empty_box;
    }
    item.deferred =
        item.deferred && !measure_minimum && !length_value_is_intrinsic_keyword(s->max_size.at[axis]);
    if (transfer_cross.some && transfer_main_limits && !ratio_inline_bounds)
        item_item_fit_block_limits(&item, s, transfer_cross.value);
    *out = item;
    return true;
}

// item.rs:262-264
// Whether a row's item has a height of its own, or one that stretching gives it before the
// row is laid out.
bool item_item_has_definite_height(const struct item_item *self) {
    return self->metrics.size.at[1].some || self->cross_size_suggestion.some;
}

// item.rs:266-269
struct layout_unit_option item_item_preferred_ratio_width(const struct item_item *self,
                                                          const struct style_box_style *s) {
    const struct box_metrics *m = &self->metrics;
    if (!m->size.at[1].some)
        return (struct layout_unit_option){};
    return box_metrics_ratio(m, s, 0, box_metrics_clamp(m, 1, m->size.at[1].value));
}

// item.rs:273-278
// The height and ratio of a row's item give it one width, which its content can raise to
// its narrowest (CSS Sizing 4 §5.1).
struct min_max_sizes item_item_ratio_sizes(const struct item_item *self, const struct style_box_style *s,
                                           struct min_max_sizes sizes) {
    if (!self->cross_size_suggestion.some || leaf_sizing_is_replaced(s->leaf_sizing))
        return sizes;
    struct layout_unit_option ratio =
        box_metrics_ratio(&self->metrics, s, 0, self->cross_size_suggestion.value);
    if (!ratio.some)
        return sizes;
    return min_max_sizes_fixed(item_unit_max(ratio.value, sizes.min_content));
}

// item.rs:282-293
// Fit the cross size to the bounds supplied by the orthogonal item's
// preferred block size before transferring it back to the main axis.
struct layout_unit_option item_item_fit_orthogonal_preference(struct item_item *self,
                                                              const struct style_box_style *s,
                                                              const struct container *c,
                                                              struct layout_unit floor) {
    if (self->axis != 1 || c->main != 0 || leaf_sizing_is_replaced(s->leaf_sizing))
        return (struct layout_unit_option){};
    struct layout_unit_option from_main_option = item_item_preferred_ratio_width(self, s);
    if (!from_main_option.some)
        return (struct layout_unit_option){};
    struct layout_unit from_main = from_main_option.value;
    struct layout_unit_x2 bounds = {{self->metrics.min.at[0], item_unit_or_max(self->metrics.max.at[0])}};
    struct layout_unit_x2 limits = min_max_sizes_inline_limits(min_max_sizes_fixed(from_main), s, bounds,
                                                               (struct layout_unit_option){}, false);
    struct layout_unit min = limits.at[0];
    struct layout_unit max = limits.at[1];
    struct layout_unit preferred =
        self->cross_size_suggestion.some ? self->cross_size_suggestion.value : from_main;
    struct layout_unit inline_size = item_unit_max(item_unit_min(item_unit_max(preferred, floor), max), min);
    self->cross_size_suggestion = (struct layout_unit_option){true, inline_size};
    return item_item_fit_block_limits(self, s, inline_size);
}

// item.rs:297-309
// Flex distribution takes a content minimum and basis. The maximum
// stays a border-box size until the item supplies its flex target.
struct layout_unit_option item_item_fit_block_limits(struct item_item *self, const struct style_box_style *s,
                                                     struct layout_unit inline_) {
    struct layout_unit_option ratio = box_metrics_ratio(&self->metrics, s, 1, inline_);
    if (!ratio.some)
        return (struct layout_unit_option){};
    struct layout_unit block = item_unit_max(ratio.value, self->metrics.edges.at[1]);
    struct layout_unit content = layout_unit_sub_sub(block, self->metrics.edges.at[1]);
    if (length_value_is_intrinsic_keyword(s->min_size.at[1])) {
        self->minimum = (struct layout_unit_option){true, content};
    } else if (!self->minimum.some && self->unresolved_height) {
        struct layout_unit clamped = box_metrics_clamp(&self->metrics, 1, block);
        self->minimum =
            (struct layout_unit_option){true, layout_unit_sub_sub(clamped, self->metrics.edges.at[1])};
    }
    if (length_value_is_intrinsic_keyword(s->max_size.at[1]))
        self->metrics.max.at[1] = (struct layout_unit_option){true, block};
    return (struct layout_unit_option){true, content};
}

// item.rs:312-314
// Non-replaced ratio items transfer their block limits from the fitted inline size.
bool item_item_measures_main_limits(const struct item_item *self, const struct style_box_style *style) {
    return self->axis == 0 || !box_metrics_has_ratio(&self->metrics)
           || leaf_sizing_is_replaced(style->leaf_sizing);
}

// item.rs:316-321
bool item_item_needs_base_measurement(const struct item_item *self, const struct style_box_style *style) {
    return !self->base.some || (!self->minimum.some && !self->deferred)
           || (length_value_is_intrinsic_keyword(style->max_size.at[self->axis])
               && item_item_measures_main_limits(self, style));
}

// item.rs:322-371
void item_item_supply_content(struct item_item *self, const struct style_box_style *s, struct layout_unit min,
                              struct layout_unit max) {
    size_t a = self->axis;
    struct layout_unit edges = self->metrics.edges.at[a];
    if (!self->base.some)
        self->base =
            (struct layout_unit_option){true, item_unit_max(layout_unit_sub_sub(max, edges), GEOMETRY_ZERO)};
    if (s->display == STYLE_DISPLAY_TABLE) {
        // A specified size or maximum cannot shrink the table below its cells.
        struct layout_unit floor = item_unit_max(min, self->metrics.min.at[a]);
        self->minimum = (struct layout_unit_option){
            true, item_unit_max(layout_unit_sub_sub(floor, edges), GEOMETRY_ZERO)};
    } else if (!self->minimum.some) {
        bool replaced = leaf_sizing_is_replaced(s->leaf_sizing);
        size_t cross = 1 - a;
        // A percentage width or maximum makes a replaced item's least contribution zero, and so
        // does a native view. Its automatic minimum is still its natural width.
        struct layout_unit suggestion = replaced && a == 0 ? max : min;
        struct layout_unit_option lower =
            box_metrics_ratio(&self->metrics, s, a, self->metrics.min.at[cross]);
        if (lower.some)
            suggestion = item_unit_max(suggestion, lower.value);
        // A replaced leaf already fitted its intrinsic cross limits.
        // Applying a numeric maximum again could undo its minimum.
        bool cross_max_caps_content = replaced ? !style_box_style_has_intrinsic_bounds(s, cross)
                                               : (a != 0 || !self->cross_size_suggestion.some);
        struct layout_unit_option fitted = {};
        if (self->cross_limit.kind == CROSS_LIMIT_RATIO_MAXIMUM)
            fitted = (struct layout_unit_option){true, self->cross_limit.ratio_maximum};
        struct layout_unit_option cap =
            self->metrics.max.at[cross].some ? self->metrics.max.at[cross] : fitted;
        if (cap.some && cross_max_caps_content) {
            struct layout_unit_option upper = box_metrics_ratio(
                &self->metrics, s, a, item_unit_max(cap.value, self->metrics.min.at[cross]));
            if (upper.some)
                suggestion = item_unit_min(suggestion, upper.value);
        }
        if (self->cross_size_suggestion.some) {
            struct layout_unit_option transferred =
                box_metrics_ratio(&self->metrics, s, a, self->cross_size_suggestion.value);
            if (transferred.some)
                suggestion = replaced ? item_unit_min(suggestion, transferred.value)
                                      : item_unit_max(suggestion, transferred.value);
        }
        suggestion = item_unit_min(suggestion, item_unit_or_max(self->metrics.size.at[a]));
        suggestion = item_unit_min(suggestion, item_unit_or_max(self->metrics.max.at[a]));
        self->minimum = (struct layout_unit_option){
            true, item_unit_max(layout_unit_sub_sub(suggestion, edges), GEOMETRY_ZERO)};
    }
}

// item.rs:372-380
struct flex_item item_item_target(const struct item_item *self, const struct style_box_style *s) {
    if (!self->base.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return (struct flex_item){
        .base = self->base.value,
        .min = self->minimum.some ? self->minimum.value : GEOMETRY_ZERO,
        .max = layout_unit_sub_sub(item_unit_or_max(self->metrics.max.at[self->axis]),
                                   self->metrics.edges.at[self->axis]),
        .grow = s->flex_grow,
        .shrink = s->flex_shrink,
    };
}

// item.rs:381-383
int64_t item_item_main_extras(const struct item_item *self, const struct container *c) {
    return item_item_margin_sum(self, c, c->main)
           + (int64_t)layout_unit_raw(self->metrics.edges.at[self->axis]);
}

// item.rs:385-387
int64_t item_item_outer(const struct item_item *self, const struct container *c,
                        const struct distribution_target *target) {
    return item_item_main_extras(self, c)
           + (int64_t)layout_unit_raw(distribution_target_hypothetical(target));
}
