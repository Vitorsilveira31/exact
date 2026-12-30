// layout/grid/src/geometry.rs
#include "layout-grid.h"

// What the closure of `fit_ratio_block` captures: the box, and the inline size it transfers from.
struct geometry_block_transfer {
    const struct box_geometry *self;
    struct layout_unit inline_;
};

// `unwrap_or_default` of an optional LayoutUnit.
static struct layout_unit geometry_or_zero(struct layout_unit_option value) {
    return value.some ? value.value : LAYOUT_UNIT_ZERO;
}

// `value.min(hi).max(lo)`
static struct layout_unit geometry_fit_to(struct layout_unit value, struct layout_unit lo,
                                          struct layout_unit hi) {
    value = MIN_OF(layout_unit_compare, value, hi);
    return MAX_OF(layout_unit_compare, value, lo);
}

// Both margins of an axis are known: `!margin.contains(&None)`.
static bool geometry_margins_set(struct layout_unit_option_x2 margin) {
    return margin.at[0].some && margin.at[1].some;
}

// `inherit` of the grid alignments: the fallback when the item leaves its alignment automatic.
static struct grid_alignment geometry_inherit(struct grid_alignment own, struct grid_alignment inherited) {
    return grid_alignment_equal(own, grid_alignment_default()) ? inherited : own;
}

// geometry.rs:361-364
struct layout_unit box_geometry_clamp(const struct box_geometry *self, size_t axis,
                                      struct layout_unit value) {
    struct layout_unit lo = self->limits.at[axis].at[0];
    struct layout_unit hi = self->limits.at[axis].at[1];
    value = MAX_OF(layout_unit_compare, value, lo);
    return MIN_OF(layout_unit_compare, value, hi);
}

// geometry.rs:366-370
struct layout_unit_option box_geometry_transfer(const struct box_geometry *self, size_t to,
                                                struct layout_unit from) {
    struct layout_unit size = layout_unit_add_add(from, self->ratio_edges.at[1 - to]);
    bool width = (to == 0) == (self->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB);
    if (!self->ratio.some)
        return (struct layout_unit_option){};
    struct layout_unit transferred = ratio_aspect_ratio_transfer(self->ratio.value, size, width);
    return (struct layout_unit_option){true, layout_unit_sub_sub(transferred, self->ratio_edges.at[to])};
}

// The closure of `fit_ratio_block`: the block size that the inline size transfers to.
static struct layout_unit_option box_geometry_block_from_inline(void *context) {
    const struct geometry_block_transfer *t = context;
    return box_geometry_transfer(t->self, 1, t->inline_);
}

// geometry.rs:374-395
// A known inline size constrains the row count before placement.
// An automatic inline size can first become known after sizing columns.
void box_geometry_fit_ratio_block(struct box_geometry *self, const struct style_box_style *style,
                                  const struct constraint_space *space, struct layout_unit inline_,
                                  bool definite) {
    bool from_inline = !self->basis.at[1].some && definite;
    struct geometry_block_transfer transfer = {self, inline_};
    struct layout_unit_option block = constraint_space_fit_ratio_block(
        space, style, self->basis.at[1], self->limits.at[1], box_geometry_block_from_inline, &transfer);
    if (block.some) {
        self->basis.at[1] = block;
        // The transferred minimum can exceed the numeric maximum.
        self->limits.at[1] = (struct layout_unit_x2){{block.value, block.value}};
        self->ratio_minimum.at[1] = false;
    } else if (!self->basis.at[1].some && !space->ignore_own_size.at[1]) {
        struct layout_unit_option transferred = box_geometry_transfer(self, 1, inline_);
        if (transferred.some)
            transferred.value = box_geometry_clamp(self, 1, transferred.value);
        self->basis.at[1] = transferred;
        self->ratio_minimum.at[1] =
            self->basis.at[1].some && constraint_space_ratio_block_grows_to_content(space, style);
    }
    self->definite_block |= from_inline && self->basis.at[1].some;
}

// geometry.rs:398-400
bool geometry_depends_on_area(struct length_value value, const struct calc_table *calc) {
    return length_value_is_stretch(value) || length_value_reads_basis(value, calc);
}

// geometry.rs:402-409
struct style_align_self_bool_pair_x2 geometry_default_item_alignment(const struct style_box_style *parent) {
    const struct grid_container_style *container = &parent->grid_container;
    struct writing w = parent->writing;
    return (struct style_align_self_bool_pair_x2){{
        style_resolve_alignment(container->justify_items, STYLE_ALIGN_SELF_NORMAL, 0, w, w),
        style_resolve_alignment(container->align_items, style_as_self(parent->align_items), 1, w, w),
    }};
}

// geometry.rs:411-434
struct style_align_self_bool_pair geometry_item_alignment(const struct style_box_style *parent,
                                                          const struct style_box_style *child, size_t axis) {
    const struct grid_container_style *container = &parent->grid_container;
    const struct grid_item_style *item = &child->grid_item;
    struct grid_alignment value;
    enum style_align_self fallback;
    if (axis == 0) {
        value = geometry_inherit(item->justify_self, container->justify_items);
        fallback = STYLE_ALIGN_SELF_NORMAL;
    } else if (grid_alignment_equal(item->align_self, grid_alignment_default())
               && child->align_self != STYLE_ALIGN_SELF_AUTO) {
        value = (struct grid_alignment){.kind = GRID_ALIGNMENT_STANDARD, .standard = child->align_self};
        fallback = STYLE_ALIGN_SELF_NORMAL;
    } else {
        value = geometry_inherit(item->align_self, container->align_items);
        fallback = style_as_self(parent->align_items);
    }
    return style_resolve_alignment(value, fallback, axis, parent->writing, child->writing);
}

// geometry.rs:436-441
bool geometry_prefers_intrinsic_endpoint(struct length_value size) {
    struct size_keyword_option keyword = length_value_intrinsic_keyword(size);
    return keyword.some
           && (keyword.value == SIZE_KEYWORD_MIN_CONTENT || keyword.value == SIZE_KEYWORD_MAX_CONTENT);
}

// geometry.rs:445-471
// Use a definite row maximum for the first transfer and the allocated
// row for review. Both passes defer the column percentage basis.
bool geometry_ratio_column_sizes(const struct style_box_style *style, struct ratio_aspect_ratio ratio,
                                 struct layout_unit_x2 edges, struct min_max_sizes content,
                                 const struct item_geometry *area, const struct calc_table *calc,
                                 struct min_max_sizes *out, enum unit_diagnostic *error) {
    struct constraint_space indefinite = constraint_space_default();
    struct inline_transfer fit;
    if (area) {
        TRY(item_geometry_inline_transfer(area, style, ratio, edges, 1, calc, &fit, error));
    } else {
        struct layout_unit_x2 limits;
        TRY(constraint_space_border_limits(&indefinite, style, 1, edges.at[1], calc, &limits, error));
        struct layout_unit_option block;
        TRY(constraint_space_border_size(&indefinite, style, 1, style->size.at[1], edges.at[1], calc, &block,
                                         error));
        if (block.some)
            block.value = geometry_fit_to(block.value, limits.at[0], limits.at[1]);
        fit = inline_transfer_new(style, ratio, edges, block, limits);
    }
    struct min_max_sizes sizes = inline_transfer_apply(&fit, content);
    struct layout_unit_option preferred;
    TRY(constraint_space_border_size(&indefinite, style, 0, style->size.at[0], edges.at[0], calc, &preferred,
                                     error));
    struct layout_unit_x2 bounds;
    TRY(constraint_space_border_limits(&indefinite, style, 0, edges.at[0], calc, &bounds, error));
    bounds = min_max_sizes_inline_limits(sizes, style, bounds, (struct layout_unit_option){}, false);
    if (style->display == STYLE_DISPLAY_TABLE)
        bounds.at[0] = MAX_OF(layout_unit_compare, bounds.at[0], content.min_content);
    *out = min_max_sizes_constrained(sizes, bounds, length_value_intrinsic_keyword(style->size.at[0]),
                                     preferred);
    return true;
}

// geometry.rs:473-489
bool geometry_fitted_inline_size(const struct constraint_space *space, const struct style_box_style *style,
                                 struct layout_unit edges, struct min_max_sizes sizes,
                                 struct layout_unit_option offer, struct layout_unit fallback,
                                 const struct calc_table *calc, struct layout_unit *out,
                                 enum unit_diagnostic *error) {
    struct layout_unit_x2 limits;
    TRY(constraint_space_border_limits(space, style, 0, edges, calc, &limits, error));
    struct layout_unit_x2 bounds = min_max_sizes_inline_limits(sizes, style, limits, offer, false);
    struct layout_unit_option preferred;
    TRY(constraint_space_border_size(space, style, 0, style->size.at[0], edges, calc, &preferred, error));
    if (!preferred.some) {
        struct size_keyword_option keyword = length_value_intrinsic_keyword(style->size.at[0]);
        if (keyword.some)
            preferred = size_keyword_evaluate(keyword.value, sizes, offer);
    }
    struct layout_unit value = preferred.some ? preferred.value : fallback;
    *out = geometry_fit_to(value, bounds.at[0], bounds.at[1]);
    return true;
}

// geometry.rs:501-510
bool geometry_orthogonal_fit_reads_edges(const struct style_box_style *style, const struct calc_table *calc) {
    if (style_box_style_uses_intrinsic_keyword(style, 0) || style_box_style_uses_stretch(style, 1)
        || geometry_block_reads_percentage(style, calc))
        return false;
    for (size_t i = 0; i < 4; i++) {
        if (length_value_reads_basis(style->padding.at[i], calc))
            return true;
    }
    for (size_t i = 0; i < 4; i++) {
        if (length_value_reads_basis(style->margin.at[i], calc))
            return true;
    }
    return false;
}

// geometry.rs:512-514
bool geometry_has_inline_sizes(const struct style_box_style *style) {
    return !length_value_is_auto(style->size.at[0]) || !length_value_is_auto(style->min_size.at[0])
           || !length_value_is_auto(style->max_size.at[0]);
}

// geometry.rs:516-520
bool geometry_orthogonal_stretch(const struct style_box_style *child, enum style_align_self align,
                                 struct layout_unit_option_x2 margin) {
    return geometry_margins_set(margin)
           && (align == STYLE_ALIGN_SELF_STRETCH
               || (align == STYLE_ALIGN_SELF_NORMAL && !leaf_sizing_is_replaced(child->leaf_sizing)));
}

// geometry.rs:523-534
bool item_geometry_new(struct box_geometry_ref_style_box_style_ref_pair parent,
                       struct style_box_style_ref_bool_pair item, struct i64_layout_unit_pair_x2 area,
                       bool measure, const struct calc_table *calc, struct item_geometry *out,
                       enum unit_diagnostic *error) {
    // A caption is a block outside the rows (CSS Tables 3 §3.3), so its height is automatic.
    bool caption = item.first->part.some && item.first->part.value == BOX_PART_TABLE_CAPTION;
    struct layout_unit_option block_basis = {!measure && !caption, area.at[1].second};
    return item_geometry_with_block_basis(parent, item, area, measure, block_basis, calc, out, error);
}

// geometry.rs:537-663
// `block_basis` is what percentages in the block axis resolve against.
bool item_geometry_with_block_basis(struct box_geometry_ref_style_box_style_ref_pair parent,
                                    struct style_box_style_ref_bool_pair item,
                                    struct i64_layout_unit_pair_x2 area, bool measure,
                                    struct layout_unit_option block_basis, const struct calc_table *calc,
                                    struct item_geometry *out, enum unit_diagnostic *error) {
    const struct box_geometry *geometry = parent.first;
    const struct style_box_style *parent_style = parent.second;
    const struct style_box_style *style = item.first;
    bool measured = item.second;
    struct ratio_aspect_ratio_option ratio;
    if (!ratio_aspect_ratio_preferred(style->aspect_ratio, &ratio, error))
        return false;
    bool orthogonal = types_writing_mode_is_vertical(geometry->writing.mode)
                      != types_writing_mode_is_vertical(style->writing.mode);
    bool caption = style->part.some && style->part.value == BOX_PART_TABLE_CAPTION;
    struct style_align_self_x2 align;
    struct bool_x2 safe;
    for (size_t axis = 0; axis < 2; axis++) {
        struct style_align_self_bool_pair alignment = geometry_item_alignment(parent_style, style, axis);
        align.at[axis] = alignment.first;
        safe.at[axis] = alignment.second;
    }
    // Row lanes stack their items along the inline axis, where one only fills the space
    // past it once the lanes are full.
    if ((align.at[0] == STYLE_ALIGN_SELF_NORMAL || align.at[0] == STYLE_ALIGN_SELF_STRETCH)
        && style_display_is_grid_lanes(parent_style->display) && lanes_grid_axis_for(parent_style) == 1)
        align.at[0] = STYLE_ALIGN_SELF_START;
    struct layout_unit_option_x2_x2 margin;
    if (resolve_all_zero_edges(&style->margin)) {
        for (size_t axis = 0; axis < 2; axis++) {
            for (size_t side = 0; side < 2; side++)
                margin.at[axis].at[side] = (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
        }
    } else {
        struct layout_unit_option first = {true, area.at[0].second};
        struct layout_unit_option_x4 bases = {{first, first, first, first}};
        struct layout_unit_option_x4 values;
        TRY(resolve_lengths_4(style->margin, bases, calc, &values, error));
        margin = geometry_logical_edges_layout_unit_option(geometry->writing, values);
    }
    struct layout_unit_x2 size;
    for (size_t axis = 0; axis < 2; axis++)
        size.at[axis] = area.at[axis].second;
    struct layout_unit_option_x2 parent_basis = {{{true, size.at[0]}, block_basis}};
    struct layout_unit_option_x2 child_basis =
        orthogonal ? (struct layout_unit_option_x2){{parent_basis.at[1], parent_basis.at[0]}} : parent_basis;
    struct constraint_space space = constraint_space_default();
    for (size_t axis = 0; axis < 2; axis++)
        space.available.at[axis] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    space.orthogonal_flow = orthogonal;
    space.percent_basis = child_basis;
    space.new_formatting_context = true;
    space.writing = style->writing;
    space.env = geometry->env;
    size_t axes = measure ? 1 : 2;
    for (size_t grid_axis = 0; grid_axis < axes; grid_axis++) {
        size_t child_axis = grid_axis ^ (size_t)orthogonal;
        struct layout_unit available_size = layout_unit_sub_sub(
            layout_unit_sub_sub(size.at[grid_axis], geometry_or_zero(margin.at[grid_axis].at[0])),
            geometry_or_zero(margin.at[grid_axis].at[1]));
        available_size = MAX_OF(layout_unit_compare, available_size, LAYOUT_UNIT_ZERO);
        // Orthogonal items cannot recover these margins from their
        // own inline percentage basis (CSS Grid 2 §6.4).
        if (orthogonal && style_box_style_uses_stretch(style, child_axis))
            space.stretch_fit.at[child_axis] = (struct layout_unit_option){true, available_size};
        // CSS Grid 2 §6.2 uses block sizing under normal alignment
        // for a ratio box. Flow solvers already size an automatic
        // inline axis from its offer. Supply it to host leaves and
        // to shrink-wrapping tables while the row is unresolved.
        bool normal_inline = false;
        if (!orthogonal && grid_axis == 0
            && ((measured && (measure || align.at[1] != STYLE_ALIGN_SELF_STRETCH))
                || (measure && style->display == STYLE_DISPLAY_TABLE))) {
            struct layout_unit_option inline_size;
            TRY(resolve_length(style->size.at[1], child_basis.at[1], calc, &inline_size, error));
            normal_inline = !inline_size.some;
        }
        // A replaced leaf fits intrinsic limits to an explicit stretch
        // target itself. Normal alignment keeps its natural dimensions.
        bool stretch;
        if (leaf_sizing_is_replaced(style->leaf_sizing)) {
            stretch = measured && align.at[grid_axis] == STYLE_ALIGN_SELF_STRETCH;
        } else {
            stretch =
                (child_axis == 1 || !style_box_style_has_intrinsic_bounds(style, 0))
                && (align.at[grid_axis] == STYLE_ALIGN_SELF_STRETCH
                    || (align.at[grid_axis] == STYLE_ALIGN_SELF_NORMAL && (!ratio.some || normal_inline)));
        }
        if (grid_axis == 0 && style->part.some && style->part.value == BOX_PART_TABLE_CELL) {
            space.fixed.at[child_axis] =
                (struct layout_unit_definite_pair_option){true, {available_size, {true}}};
            bool sized = geometry_has_inline_sizes(style);
            space.ignore_own_size.at[child_axis] = sized;
            space.ignore_own_bounds.at[child_axis] = sized;
        } else if (stretch && ((caption && grid_axis == 0) || geometry_margins_set(margin.at[grid_axis]))
                   && length_value_is_auto(style->size.at[child_axis])) {
            struct layout_unit_x2 edges;
            TRY(resolve_box_edges(style, constraint_space_padding_basis(&space), calc, &edges, error));
            struct layout_unit_x2 limits;
            TRY(constraint_space_border_limits(&space, style, child_axis, edges.at[child_axis], calc, &limits,
                                               error));
            struct layout_unit fill = available_size;
            if (normal_inline && align.at[grid_axis] == STYLE_ALIGN_SELF_NORMAL && ratio.some) {
                struct layout_unit_option upper;
                TRY(constraint_space_border_size(&space, style, 1, style->max_size.at[1], edges.at[1], calc,
                                                 &upper, error));
                if (upper.some) {
                    struct layout_unit cap =
                        style_box_style_transfer_border_size(style, ratio.value, edges, 0, upper.value);
                    fill = MIN_OF(layout_unit_compare, fill, cap);
                }
                struct layout_unit_option lower;
                TRY(constraint_space_border_size(&space, style, 1, style->min_size.at[1], edges.at[1], calc,
                                                 &lower, error));
                if (lower.some) {
                    struct layout_unit floor =
                        style_box_style_transfer_border_size(style, ratio.value, edges, 0, lower.value);
                    fill = MAX_OF(layout_unit_compare, fill, floor);
                }
            }
            bool definite = child_axis == 0
                            || (!caption
                                && (!(style->part.some && style->part.value == BOX_PART_TABLE_CELL)
                                    || style_box_style_has_cell_height(style, calc)));
            space.fixed.at[child_axis] = (struct layout_unit_definite_pair_option){
                true, {geometry_fit_to(fill, limits.at[0], limits.at[1]), {definite}}};
        }
        space.available.at[child_axis] =
            (struct available){.kind = AVAILABLE_DEFINITE, .definite = available_size};
    }
    // While sizing rows, a normally aligned ratio item can use the
    // column offer directly. At placement it can also read the row size.
    size_t inline_axis = (size_t)orthogonal;
    bool automatic_inline = length_value_is_auto(style->size.at[0])
                            && (!measure || !ratio.some || !geometry_margins_set(margin.at[inline_axis])
                                || !(align.at[inline_axis] == STYLE_ALIGN_SELF_NORMAL
                                     || align.at[inline_axis] == STYLE_ALIGN_SELF_STRETCH));
    bool fit_inline = !space.fixed.at[0].some && space.available.at[0].kind == AVAILABLE_DEFINITE
                      && !leaf_sizing_is_replaced(style->leaf_sizing)
                      && (style_box_style_uses_intrinsic_keyword(style, 0) || automatic_inline);
    *out = (struct item_geometry){
        .align = align,
        .safe = safe,
        .margin = margin,
        .space = space,
        .origin = {{area.at[0].first, area.at[1].first}},
        .size = size,
        .fit_inline = fit_inline,
    };
    return true;
}

// geometry.rs:665-712
bool item_geometry_keep_review_fit(struct item_geometry *self, const struct style_box_style *child,
                                   struct layout_unit inline_, const struct calc_table *calc,
                                   enum unit_diagnostic *error) {
    if (geometry_orthogonal_stretch(child, self->align.at[0], self->margin.at[0])
        && (length_value_is_auto(child->size.at[1]) || length_value_is_auto(child->min_size.at[1])))
        return true;
    // A definite block preference supplies an automatic inline size
    // through the ratio unless the row sets a minimum.
    bool automatic = length_value_is_auto(child->size.at[0]);
    if (automatic && self->align.at[1] == STYLE_ALIGN_SELF_NORMAL) {
        struct ratio_aspect_ratio_option ratio;
        TRY(ratio_aspect_ratio_preferred(child->aspect_ratio, &ratio, error));
        if (ratio.some && !length_value_is_auto_or_intrinsic(child->size.at[1])
            && !geometry_depends_on_area(child->min_size.at[0], calc))
            return true;
    }
    if (!geometry_orthogonal_stretch(child, self->align.at[1], self->margin.at[1])) {
        if (automatic)
            return true;
        struct layout_unit_x2 edges;
        TRY(resolve_box_edges(child, constraint_space_padding_basis(&self->space), calc, &edges, error));
        struct layout_unit fit;
        TRY(geometry_fitted_inline_size(&self->space, child, edges.at[0], min_max_sizes_fixed(inline_),
                                        (struct layout_unit_option){true, self->size.at[1]}, inline_, calc,
                                        &fit, error));
        if (layout_unit_compare(fit, inline_) != 0)
            return true;
    }
    // Placement uses the finished column for offsets, but the fitted
    // border box and its padding still belong to the column measurement.
    self->space.percent_basis.at[1] = (struct layout_unit_option){};
    self->space.stretch_fit.at[0] = (struct layout_unit_option){};
    self->space.fixed.at[0] = (struct layout_unit_definite_pair_option){true, {inline_, {true}}};
    self->fit_inline = false;
    return true;
}
