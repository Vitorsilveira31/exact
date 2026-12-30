// layout/grid/src/geometry.rs
#include "layout-grid.h"

// geometry.rs:6-8
struct layout_unit_x2_x2 geometry_logical_sides(struct writing writing, struct layout_sides s) {
    return geometry_logical_edges_layout_unit(writing,
                                              (struct layout_unit_x4){{s.top, s.right, s.bottom, s.left}});
}

// geometry.rs:10-12
struct layout_unit_x2_x2 geometry_logical_edges_layout_unit(struct writing writing,
                                                            struct layout_unit_x4 edges) {
    struct layout_unit_x2_x2 out;
    for (size_t axis = 0; axis < 2; axis++) {
        struct size_x2 sides = writing_logical_sides(writing, axis);
        for (size_t k = 0; k < 2; k++)
            out.at[axis].at[k] = edges.at[sides.at[k]];
    }
    return out;
}

// geometry.rs:10-12
struct layout_unit_option_x2_x2 geometry_logical_edges_layout_unit_option(
    struct writing writing, struct layout_unit_option_x4 edges) {
    struct layout_unit_option_x2_x2 out;
    for (size_t axis = 0; axis < 2; axis++) {
        struct size_x2 sides = writing_logical_sides(writing, axis);
        for (size_t k = 0; k < 2; k++)
            out.at[axis].at[k] = edges.at[sides.at[k]];
    }
    return out;
}

// geometry.rs:10-12
struct length_value_x2_x2 geometry_logical_edges_length_value(struct writing writing,
                                                              struct length_value_x4 edges) {
    struct length_value_x2_x2 out;
    for (size_t axis = 0; axis < 2; axis++) {
        struct size_x2 sides = writing_logical_sides(writing, axis);
        for (size_t k = 0; k < 2; k++)
            out.at[axis].at[k] = edges.at[sides.at[k]];
    }
    return out;
}

// geometry.rs:14-31
struct layout_point geometry_physical_offset(struct writing writing, struct layout_unit_x2 parent,
                                             struct layout_unit_x2 child, struct i64_x2 arg3) {
    int64_t inline_ = arg3.at[0];
    int64_t block = arg3.at[1];
    if (writing.direction == TYPES_DIRECTION_RTL)
        inline_ = (int64_t)layout_unit_raw(parent.at[0]) - inline_ - (int64_t)layout_unit_raw(child.at[0]);
    if (writing.mode == TYPES_WRITING_MODE_VERTICAL_RL)
        block = (int64_t)layout_unit_raw(parent.at[1]) - block - (int64_t)layout_unit_raw(child.at[1]);
    struct layout_size size =
        types_physical_size(writing, (struct layout_unit_x2){{tracks_unit(inline_), tracks_unit(block)}});
    return (struct layout_point){size.width, size.height};
}

// geometry.rs:33-49
struct layout_rect geometry_union(struct layout_rect a, struct layout_rect b, struct layout_point offset) {
    if (!scroll_has_scrollable_area(b))
        return a;
    int64_t ax = layout_unit_raw(a.x);
    int64_t ay = layout_unit_raw(a.y);
    int64_t bx = (int64_t)layout_unit_raw(b.x) + layout_unit_raw(offset.x);
    int64_t by = (int64_t)layout_unit_raw(b.y) + layout_unit_raw(offset.y);
    int64_t x = ax < bx ? ax : bx;
    int64_t y = ay < by ? ay : by;
    int64_t right = ax + layout_unit_raw(a.width);
    int64_t right_b = bx + layout_unit_raw(b.width);
    int64_t bottom = ay + layout_unit_raw(a.height);
    int64_t bottom_b = by + layout_unit_raw(b.height);
    return (struct layout_rect){
        .x = tracks_unit(x),
        .y = tracks_unit(y),
        .width = tracks_unit((right > right_b ? right : right_b) - x),
        .height = tracks_unit((bottom > bottom_b ? bottom : bottom_b) - y),
    };
}

// geometry.rs:53-60
// A percentage of an indefinite size counts as zero in a gap, also inside `calc()` (CSS
// Align 3 §8.3).
bool layout_grid_geometry_used_gap(struct length_value gap, struct layout_unit_option basis,
                                   const struct calc_table *calc, struct layout_unit *out,
                                   enum unit_diagnostic *error) {
    struct layout_unit_option basis_or = {true, basis.some ? basis.value : (struct layout_unit){}};
    struct layout_unit_option resolved;
    if (!resolve_length(gap, basis_or, calc, &resolved, error))
        return false;
    struct layout_unit value = resolved.some ? resolved.value : (struct layout_unit){};
    *out = MAX_OF(layout_unit_compare, value, LAYOUT_UNIT_ZERO);
    return true;
}

// geometry.rs:62-71
struct bool_x2 geometry_intrinsic_row_bounds(const struct style_box_style *style,
                                             const struct question_kind *kind) {
    if (kind->kind == QUESTION_KIND_INTRINSIC)
        return (struct bool_x2){};
    const struct constraint_space *space =
        kind->kind == QUESTION_KIND_MEASURE ? &kind->measure : &kind->layout;
    if (kind->kind == QUESTION_KIND_MEASURE && constraint_space_block_measurement_target(space).some)
        return (struct bool_x2){{true, true}};
    struct content_block_limits limits = constraint_space_content_block_limits(space, style);
    return (struct bool_x2){{limits.minimum, limits.maximum}};
}

// geometry.rs:98-102
// Whether a flex column of automatic height gives the grid an `inner` height below the `rows`.
// They are then sized in that height, but keep their sizes at the grid's own maximum height, as
// in the pinned browser, unless they are `refitted` to a new width.
bool box_geometry_shrinks_rows(const struct box_geometry *self, struct layout_unit inner, int64_t rows,
                               bool refitted) {
    return layout_unit_equal(self->limits.at[1].at[0], inner)
           && layout_unit_equal(self->limits.at[1].at[1], inner)
           && (refitted || layout_unit_compare(inner, self->repeat_limits.at[1].at[1]) < 0)
           && layout_unit_compare(tracks_unit(rows), inner) > 0;
}

// geometry.rs:105-107
// Whether nothing keeps the block size below the content's.
bool box_geometry_block_holds_content(const struct box_geometry *self) {
    return !self->basis.at[1].some && layout_unit_equal(self->limits.at[1].at[1], LAYOUT_UNIT_MAX);
}

// geometry.rs:110-112
// The content size of an axis, where a percentage of an item can resolve against it.
struct layout_unit_option box_geometry_definite(const struct box_geometry *self, size_t axis) {
    struct layout_unit_option basis = self->basis.at[axis];
    if (basis.some && (axis == 0 || self->definite_block))
        return basis;
    return (struct layout_unit_option){};
}

// geometry.rs:114-124
struct inline_transfer_option box_geometry_inline_transfer(const struct box_geometry *self,
                                                           const struct style_box_style *style) {
    if (!self->ratio.some)
        return (struct inline_transfer_option){};
    struct layout_unit_option block = {};
    if (self->basis.at[1].some)
        block = (struct layout_unit_option){true,
                                            layout_unit_add_add(self->basis.at[1].value, self->edges.at[1])};
    struct layout_unit_x2 limits;
    for (size_t k = 0; k < 2; k++)
        limits.at[k] = layout_unit_add_add(self->limits.at[1].at[k], self->edges.at[1]);
    return (struct inline_transfer_option){
        true, inline_transfer_new(style, self->ratio.value, self->box_edges, block, limits)};
}

// The width range that a height range gives through the ratio. An unbounded height keeps the
// width unbounded.
static struct layout_unit_x2 box_geometry_new_transfer(const struct box_geometry *geometry,
                                                       struct layout_unit_x2 range) {
    struct layout_unit_option max_width = {};
    if (!layout_unit_equal(range.at[1], LAYOUT_UNIT_MAX))
        max_width = box_geometry_transfer(geometry, 0, range.at[1]);
    struct layout_unit_option min_width = box_geometry_transfer(geometry, 0, range.at[0]);
    return (struct layout_unit_x2){{min_width.some ? min_width.value : LAYOUT_UNIT_ZERO,
                                    max_width.some ? max_width.value : LAYOUT_UNIT_MAX}};
}

// geometry.rs:126-167
bool box_geometry_intrinsic_widths(const struct box_geometry *self, const struct style_box_style *style,
                                   const struct intrinsic_input *input, struct min_max_sizes raw,
                                   const struct calc_table *calc, struct min_max_sizes *out,
                                   enum unit_diagnostic *error) {
    struct min_max_sizes sizes = raw;
    struct constraint_space space = intrinsic_input_constraint_space(input);
    // The columns were measured without the grid's own bounds.
    struct layout_unit_x2 limits;
    if (input->ignore_inline_bounds) {
        for (size_t k = 0; k < 2; k++)
            limits.at[k] = layout_unit_add_add(self->limits.at[0].at[k], self->edges.at[0]);
    } else if (!constraint_space_border_limits(&space, style, 0, self->box_edges.at[0], calc, &limits,
                                               error)) {
        return false;
    }
    struct layout_unit_option specified;
    if (!constraint_space_border_size(&space, style, 0, style->size.at[0], self->box_edges.at[0], calc,
                                      &specified, error))
        return false;
    if (style->display == STYLE_DISPLAY_TABLE) {
        struct layout_unit floor = raw.min_content;
        if (!input->ignore_inline_bounds) {
            struct inline_transfer_option fit = box_geometry_inline_transfer(self, style);
            if (fit.some) {
                // A definite height supplies a preferred width. Otherwise
                // the block limits constrain the contribution of the columns.
                if (!fit.value.size.some) {
                    sizes = inline_transfer_apply(&fit.value, raw);
                    floor = sizes.min_content;
                } else if (!specified.some && !input->ignore_preferred_inline_size) {
                    sizes = inline_transfer_apply(&fit.value, raw);
                }
            }
        }
        limits.at[0] = MAX_OF(layout_unit_compare, limits.at[0], floor);
    } else if (!input->ignore_preferred_inline_size
               && (!input->ignore_inline_bounds
                   || (!style_box_style_uses_intrinsic_keyword(style, 0)
                       && !flex_item_keywords_preferred(style->flex_item_keywords, 0).some))) {
        struct inline_transfer_option fit = box_geometry_inline_transfer(self, style);
        if (fit.some)
            sizes = inline_transfer_apply(&fit.value, raw);
    }
    *out = intrinsic_input_inline_contribution(input, style, sizes, limits, specified);
    return true;
}

// Whether a limit of `axis` counts the complete repeats of the grid (CSS Grid 2 §7.2.3.2): a
// constrained axis always counts them, and otherwise a limit counts unless it reads the basis.
static bool box_geometry_new_counts(bool constrain, size_t axis, struct length_value limit,
                                    const struct calc_table *calc) {
    return constrain || axis == 0 || !length_value_reads_basis(limit, calc);
}

// A size of `value` on `axis`, less the box's own `edge` of that axis, never below zero.
static bool box_geometry_new_resolve(const struct constraint_space *space,
                                     const struct style_box_style *style, size_t axis,
                                     struct length_value value, struct layout_unit box_edge,
                                     struct layout_unit edge, const struct calc_table *calc,
                                     struct layout_unit_option *out, enum unit_diagnostic *error) {
    struct layout_unit_option size;
    if (!constraint_space_border_size(space, style, axis, value, box_edge, calc, &size, error))
        return false;
    out->some = size.some;
    out->value = size.some
                     ? MAX_OF(layout_unit_compare, layout_unit_sub_sub(size.value, edge), LAYOUT_UNIT_ZERO)
                     : (struct layout_unit){};
    return true;
}

// geometry.rs:169-341
bool box_geometry_new(const struct style_box_style *style, const struct question_kind *kind,
                      const struct calc_table *calc, struct box_geometry *out, enum unit_diagnostic *error) {
    struct constraint_space space;
    if (kind->kind == QUESTION_KIND_INTRINSIC)
        space = intrinsic_input_content_space(&kind->intrinsic);
    else
        space = kind->kind == QUESTION_KIND_MEASURE ? kind->measure : kind->layout;
    struct layout_unit_option target = constraint_space_block_measurement_target(&space);
    if (target.some) {
        space.fixed.at[1] = (struct layout_unit_definite_pair_option){true, {target.value, {true}}};
        if (kind->kind == QUESTION_KIND_LAYOUT)
            space.ignore_own_size.at[1] = false;
    }
    struct writing writing = space.writing;
    struct layout_unit_x4 padding_values;
    if (!resolve_nonneg_edges(&style->padding, constraint_space_padding_basis(&space), calc, &padding_values,
                              error))
        return false;
    struct layout_sides padding = types_physical_sides(padding_values);
    struct layout_sides border = style_box_style_padding_edge_inset(style);
    struct layout_unit_x2_x2 padding_sides = geometry_logical_sides(writing, padding);
    struct layout_unit_x2_x2 border_sides = geometry_logical_sides(writing, border);
    struct layout_unit_x2 start;
    for (size_t a = 0; a < 2; a++)
        start.at[a] = layout_unit_add_add(padding_sides.at[a].at[0], border_sides.at[a].at[0]);
    struct layout_unit_x2 box_edges;
    for (size_t a = 0; a < 2; a++)
        box_edges.at[a] = layout_unit_add_add(layout_unit_add_add(start.at[a], padding_sides.at[a].at[1]),
                                              border_sides.at[a].at[1]);
    struct layout_unit_x2 edges = box_edges;
    if (style->display == STYLE_DISPLAY_TABLE && style->grid.columns.count) {
        for (size_t a = 0; a < 2; a++) {
            struct layout_unit gap;
            if (!layout_grid_geometry_used_gap(style->gap.at[a], (struct layout_unit_option){}, calc, &gap,
                                               error))
                return false;
            start.at[a] = layout_unit_add_add(start.at[a], gap);
            edges.at[a] = layout_unit_add_add(layout_unit_add_add(edges.at[a], gap), gap);
        }
    }
    struct layout_unit_x2_x2 limits;
    for (size_t a = 0; a < 2; a++)
        limits.at[a] = (struct layout_unit_x2){{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_MAX}};
    struct layout_unit_x2_x2 repeat_limits = limits;
    struct layout_unit_option_x2 basis = {};
    struct bool_x2 definite = {};
    for (size_t axis = 0; axis < 2; axis++) {
        // Even an unclamped intrinsic contribution counts complete
        // repeats against definite limits (CSS Grid 2 §7.2.3.2), also
        // those of the other axis through a ratio. A percentage of a
        // height is none.
        bool constrain = !space.ignore_own_size.at[axis] && !space.ignore_own_bounds.at[axis];
        if (constrain || style->grid_container.auto_repeat.at[0].some
            || style->grid_container.auto_repeat.at[1].some) {
            struct layout_unit_option border_minimum;
            if (!constraint_space_border_minimum(&space, style, axis, box_edges.at[axis], calc,
                                                 &border_minimum, error))
                return false;
            struct layout_unit min_limit = LAYOUT_UNIT_ZERO;
            if (border_minimum.some
                && box_geometry_new_counts(constrain, axis, style->min_size.at[axis], calc))
                min_limit =
                    MAX_OF(layout_unit_compare, layout_unit_sub_sub(border_minimum.value, edges.at[axis]),
                           LAYOUT_UNIT_ZERO);
            struct layout_unit_option max_size;
            if (!box_geometry_new_resolve(&space, style, axis, style->max_size.at[axis], box_edges.at[axis],
                                          edges.at[axis], calc, &max_size, error))
                return false;
            struct layout_unit max_limit = LAYOUT_UNIT_MAX;
            if (max_size.some && box_geometry_new_counts(constrain, axis, style->max_size.at[axis], calc))
                max_limit = max_size.value;
            repeat_limits.at[axis] =
                (struct layout_unit_x2){{min_limit, MAX_OF(layout_unit_compare, max_limit, min_limit)}};
            if (constrain)
                limits.at[axis] = repeat_limits.at[axis];
        }
        struct layout_unit_option size = {};
        if (space.fixed.at[axis].some) {
            definite.at[axis] = space.fixed.at[axis].value.second.value;
            struct layout_unit fixed_size = MAX_OF(
                layout_unit_compare, layout_unit_sub_sub(space.fixed.at[axis].value.first, edges.at[axis]),
                LAYOUT_UNIT_ZERO);
            // A height that a flex container assigns without a definite height of its own
            // leaves the rows to size to their items first (CSS Flexbox 1 §9.8).
            if (axis == 1 && !space.fixed.at[axis].value.second.value) {
                limits.at[1] = (struct layout_unit_x2){{fixed_size, fixed_size}};
            } else {
                size = (struct layout_unit_option){true, fixed_size};
            }
        } else if (!space.ignore_own_size.at[axis]) {
            if (!box_geometry_new_resolve(&space, style, axis, style->size.at[axis], box_edges.at[axis],
                                          edges.at[axis], calc, &size, error))
                return false;
            definite.at[axis] = size.some;
        }
        struct layout_unit_x2 bounds = limits.at[axis];
        if (size.some)
            basis.at[axis] = (struct layout_unit_option){
                true, MIN_OF(layout_unit_compare, MAX_OF(layout_unit_compare, size.value, bounds.at[0]),
                             bounds.at[1])};
    }
    struct ratio_aspect_ratio_option ratio;
    if (!ratio_aspect_ratio_preferred(style->aspect_ratio, &ratio, error))
        return false;
    // Gutters and outer spacing are inside the content box for ratio transfer.
    struct layout_unit_x2 ratio_edges = edges;
    if (style_box_style_ratio_box_sizing(style) != STYLE_BOX_SIZING_BORDER_BOX) {
        for (size_t a = 0; a < 2; a++)
            ratio_edges.at[a] = layout_unit_add_add(style_box_style_gutter_extent(style, a),
                                                    layout_unit_sub_sub(edges.at[a], box_edges.at[a]));
    }
    struct box_geometry geometry = {
        .writing = writing,
        .text_orientation = style->text_orientation,
        .padding = padding,
        .border = border,
        .start = start,
        .edges = edges,
        .box_edges = box_edges,
        .basis = basis,
        .definite_block = definite.at[1],
        .ratio = ratio,
        .ratio_edges = ratio_edges,
        .limits = limits,
        .repeat_limits = repeat_limits,
        .available = space.available,
        .env = space.env,
        .align = {{content_align_from_style_justify_content(style->justify_content),
                   content_align_from_style_align_content(style->align_content)}},
    };
    // The width limits that height limits give through the ratio.
    struct layout_unit_x2 transferred = box_geometry_new_transfer(&geometry, limits.at[1]);
    // Chromium does not count the columns of a `max-content` width against them.
    if (geometry.ratio.some && length_value_is_auto(style->size.at[0])) {
        struct layout_unit_x2 least_most = box_geometry_new_transfer(&geometry, repeat_limits.at[1]);
        struct layout_unit least = least_most.at[0];
        struct layout_unit most = least_most.at[1];
        struct layout_unit *lo = &geometry.repeat_limits.at[0].at[0];
        struct layout_unit *hi = &geometry.repeat_limits.at[0].at[1];
        *hi = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, most, *hi), *lo);
        *lo = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, least, *hi), *lo);
    }
    bool inline_kw = !space.ignore_own_size.at[0] && length_value_is_intrinsic_keyword(style->size.at[0]);
    bool inline_bound_kw = !space.ignore_own_bounds.at[0] && style_box_style_has_intrinsic_bounds(style, 0);
    if (!space.ignore_own_size.at[0] && !geometry.basis.at[0].some && !inline_kw && !inline_bound_kw) {
        if (geometry.ratio.some && geometry.basis.at[1].some) {
            struct layout_unit_option width = box_geometry_transfer(&geometry, 0, geometry.basis.at[1].value);
            if (width.some) {
                geometry.ratio_minimum.at[0] = style_box_style_automatic_content_minimum(style, 0);
                geometry.basis.at[0] =
                    (struct layout_unit_option){true, box_geometry_clamp(&geometry, 0, width.value)};
            }
        }
        // An orthogonal grid fits its columns to the offer instead of filling it.
        if (!geometry.basis.at[0].some && !space.orthogonal_flow
            && (style->display == STYLE_DISPLAY_GRID || style->display == STYLE_DISPLAY_GRID_LANES)) {
            if (space.available.at[0].kind == AVAILABLE_DEFINITE) {
                struct layout_unit width = MAX_OF(
                    layout_unit_compare, layout_unit_sub_sub(space.available.at[0].definite, edges.at[0]),
                    LAYOUT_UNIT_ZERO);
                width = MIN_OF(layout_unit_compare, MAX_OF(layout_unit_compare, width, transferred.at[0]),
                               transferred.at[1]);
                geometry.basis.at[0] =
                    (struct layout_unit_option){true, box_geometry_clamp(&geometry, 0, width)};
                definite.at[0] = true;
            }
        }
    } else if (inline_bound_kw && !space.fixed.at[0].some) {
        geometry.basis.at[0] = (struct layout_unit_option){};
    }
    // Propagate inline intrinsic keyword intent to available[0] when not already fixed.
    if (!space.fixed.at[0].some && inline_kw) {
        struct size_keyword_option keyword = length_value_intrinsic_keyword(style->size.at[0]);
        if (keyword.some && keyword.value == SIZE_KEYWORD_MIN_CONTENT)
            geometry.available.at[0] = (struct available){.kind = AVAILABLE_MIN_CONTENT};
        else if (keyword.some && keyword.value == SIZE_KEYWORD_MAX_CONTENT)
            geometry.available.at[0] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    }
    // Only a table's finished columns establish the width to transfer.
    if (geometry.ratio.some && geometry.basis.at[0].some && style->display != STYLE_DISPLAY_TABLE)
        box_geometry_fit_ratio_block(&geometry, style, &space, geometry.basis.at[0].value, definite.at[0]);
    *out = geometry;
    return true;
}

// geometry.rs:345-359
// Whether the grid is laid out the same once its content height `inner` is given. At its maximum
// the rows would share that height, and lanes align in it at their minimum too.
enum height_proof box_geometry_height_proof(const struct box_geometry *self, struct layout_unit inner,
                                            bool measured, bool lanes) {
    struct layout_unit min = self->limits.at[1].at[0];
    struct layout_unit max = self->limits.at[1].at[1];
    if (self->definite_block && self->basis.at[1].some && layout_unit_equal(self->basis.at[1].value, inner))
        return HEIGHT_PROOF_DEFINITE;
    if (measured && layout_unit_compare(inner, max) < 0
        && !(lanes && layout_unit_compare(LAYOUT_UNIT_ZERO, min) < 0 && layout_unit_equal(inner, min)))
        return HEIGHT_PROOF_MEASURED;
    return HEIGHT_PROOF_UNPROVED;
}
