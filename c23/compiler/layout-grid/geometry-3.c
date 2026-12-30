// layout/grid/src/geometry.rs
#include "layout-grid.h"

static bool item_geometry_ratio_block_sizes(const struct item_geometry *self,
                                            const struct style_box_style *style, struct layout_unit edges,
                                            size_t axis, const struct calc_table *calc,
                                            struct layout_unit_option_layout_unit_x2_pair *out,
                                            enum unit_diagnostic *error);

// Clamps a value to `[limits[0], limits[1]]`: `value.min(upper).max(lower)`.
static struct layout_unit item_limit_to(struct layout_unit value, struct layout_unit_x2 limits) {
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, value, limits.at[1]), limits.at[0]);
}

// The preferred size of `axis` on its border box, from the size the style gives that axis.
static bool item_geometry_preferred_border(const struct constraint_space *space,
                                           const struct style_box_style *style, size_t axis,
                                           struct layout_unit_x2 edges, const struct calc_table *calc,
                                           struct layout_unit_option *out, enum unit_diagnostic *error) {
    return constraint_space_border_size(space, style, axis, style->size.at[axis], edges.at[axis], calc, out,
                                        error);
}

// geometry.rs:714-724
bool item_geometry_inline_transfer(const struct item_geometry *self, const struct style_box_style *style,
                                   struct ratio_aspect_ratio ratio, struct layout_unit_x2 edges,
                                   size_t block_axis, const struct calc_table *calc,
                                   struct inline_transfer *out, enum unit_diagnostic *error) {
    struct layout_unit_option_layout_unit_x2_pair block;
    TRY(item_geometry_ratio_block_sizes(self, style, edges.at[1], block_axis, calc, &block, error));
    *out = inline_transfer_new(style, ratio, edges, block.first, block.second);
    return true;
}

// geometry.rs:728-781
bool item_geometry_resolve_inline_fit(struct item_geometry *self, const struct style_box_style *style,
                                      struct writing parent, struct min_max_sizes_option sizes,
                                      const struct calc_table *calc, enum unit_diagnostic *error) {
    const struct constraint_space *space = &self->space;
    if (space->available.at[0].kind != AVAILABLE_DEFINITE)
        UNREACHABLE("fit-content question has a definite offer");
    struct layout_unit offer = space->available.at[0].definite;
    struct layout_unit_x2 edges;
    TRY(resolve_box_edges(style, constraint_space_padding_basis(space), calc, &edges, error));
    struct ratio_aspect_ratio_option ratio;
    TRY(ratio_aspect_ratio_preferred(style->aspect_ratio, &ratio, error));
    size_t axis = (size_t)(types_writing_mode_is_vertical(parent.mode)
                           != types_writing_mode_is_vertical(style->writing.mode));
    bool aligned = self->margin.at[axis].at[0].some && self->margin.at[axis].at[1].some;
    struct layout_unit_option automatic = {};
    if (aligned
        && (self->align.at[axis] == STYLE_ALIGN_SELF_STRETCH
            || (self->align.at[axis] == STYLE_ALIGN_SELF_NORMAL && !ratio.some)))
        automatic = (struct layout_unit_option){true, offer};
    if (ratio.some) {
        struct inline_transfer fit;
        TRY(item_geometry_inline_transfer(self, style, ratio.value, edges, 1 - axis, calc, &fit, error));
        fit.content_minimum = fit.content_minimum && length_value_is_auto_or_intrinsic(style->size.at[0])
                              && (!length_value_is_auto(style->size.at[1]) || space->fixed.at[1].some);
        if (!sizes.some && (!fit.size.some || fit.content_minimum))
            return true;
        struct min_max_sizes base = sizes.some ? sizes.value : (struct min_max_sizes){};
        sizes = (struct min_max_sizes_option){true, inline_transfer_apply(&fit, base)};
        if (aligned && self->align.at[axis] == STYLE_ALIGN_SELF_NORMAL
            && (!fit.size.some || length_value_is_auto_or_intrinsic(style->size.at[1]))
            && !space->fixed.at[1].some)
            automatic = (struct layout_unit_option){true, item_limit_to(offer, fit.limits)};
    }
    if (!sizes.some)
        return true;
    struct min_max_sizes fit_sizes = sizes.value;
    struct layout_unit fallback =
        automatic.some
            ? automatic.value
            : MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, fit_sizes.max_content, offer),
                     fit_sizes.min_content);
    struct layout_unit width;
    TRY(geometry_fitted_inline_size(space, style, edges.at[0], fit_sizes,
                                    (struct layout_unit_option){true, offer}, fallback, calc, &width, error));
    // Incremental placement recovers the column from the original
    // offer. Only the fixed size describes the fitted item.
    self->space.fixed.at[0] = (struct layout_unit_definite_pair_option){true, {width, {true}}};
    if (ratio.some || style_box_style_uses_intrinsic_keyword(style, 0)) {
        // The fit already applied both bounds. Applying the numeric
        // maximum again could undo an intrinsic minimum.
        self->space.ignore_own_size.at[0] = true;
        self->space.ignore_own_bounds.at[0] = true;
    }
    self->fit_inline = false;
    return true;
}

// geometry.rs:785-820
bool item_geometry_fit_block(struct item_geometry *self, const struct style_box_style *style,
                             const struct calc_table *calc, enum unit_diagnostic *error) {
    struct constraint_space *space = &self->space;
    if (!style_box_style_has_intrinsic_bounds(style, 1) || leaf_sizing_is_replaced(style->leaf_sizing)
        || space->ignore_own_bounds.at[1])
        return true;
    struct layout_unit_x2 edges;
    TRY(resolve_box_edges(style, constraint_space_padding_basis(space), calc, &edges, error));
    struct layout_unit_option target;
    if (space->fixed.at[1].some)
        target = (struct layout_unit_option){true, space->fixed.at[1].value.first};
    else
        TRY(item_geometry_preferred_border(space, style, 1, edges, calc, &target, error));
    struct layout_unit_x2 limits;
    TRY(constraint_space_border_limits(space, style, 1, edges.at[1], calc, &limits, error));
    struct ratio_aspect_ratio_option preferred;
    TRY(ratio_aspect_ratio_preferred(style->aspect_ratio, &preferred, error));
    if (!preferred.some) {
        if (target.some)
            space->fixed.at[1] = (struct layout_unit_definite_pair_option){
                true, {item_limit_to(target.value, limits), {true}}};
        else
            space->fixed.at[1] = (struct layout_unit_definite_pair_option){};
        return true;
    }
    struct ratio_aspect_ratio ratio = preferred.value;
    if (!target.some && !length_value_is_auto_or_intrinsic(style->size.at[1]))
        return true;
    struct layout_unit inline_size;
    if (space->fixed.at[0].some) {
        inline_size = space->fixed.at[0].value.first;
    } else {
        struct layout_unit_option width;
        TRY(item_geometry_preferred_border(space, style, 0, edges, calc, &width, error));
        if (!width.some)
            return true;
        struct layout_unit_x2 bounds;
        TRY(constraint_space_border_limits(space, style, 0, edges.at[0], calc, &bounds, error));
        inline_size = item_limit_to(width.value, bounds);
    }
    struct layout_unit block = style_box_style_transfer_border_size(style, ratio, edges, 1, inline_size);
    block_fit_apply((struct block_fit){target, limits}, space, style, block);
    return true;
}

// geometry.rs:822-848
static bool item_geometry_ratio_block_sizes(const struct item_geometry *self,
                                            const struct style_box_style *style, struct layout_unit edges,
                                            size_t axis, const struct calc_table *calc,
                                            struct layout_unit_option_layout_unit_x2_pair *out,
                                            enum unit_diagnostic *error) {
    struct layout_unit_x2 limits;
    TRY(constraint_space_border_limits(&self->space, style, 1, edges, calc, &limits, error));
    if (self->space.fixed.at[1].some) {
        *out = (struct layout_unit_option_layout_unit_x2_pair){{true, self->space.fixed.at[1].value.first},
                                                               limits};
        return true;
    }
    struct layout_unit_option specified;
    TRY(constraint_space_border_size(&self->space, style, 1, style->size.at[1], edges, calc, &specified,
                                     error));
    struct layout_unit_option size = specified;
    if (!size.some && self->space.available.at[1].kind == AVAILABLE_DEFINITE
        && length_value_is_auto(style->size.at[1]) && self->align.at[axis] == STYLE_ALIGN_SELF_NORMAL
        && self->margin.at[axis].at[0].some && self->margin.at[axis].at[1].some)
        size = (struct layout_unit_option){true, self->space.available.at[1].definite};
    if (size.some)
        size.value = item_limit_to(size.value, limits);
    *out = (struct layout_unit_option_layout_unit_x2_pair){size, limits};
    return true;
}

// geometry.rs:850-859
struct bool_option item_geometry_baseline_preference(const struct item_geometry *self, size_t axis) {
    if (!self->margin.at[axis].at[0].some || !self->margin.at[axis].at[1].some)
        return (struct bool_option){};
    switch (self->align.at[axis]) {
    case STYLE_ALIGN_SELF_BASELINE:
        return (struct bool_option){true, false};
    case STYLE_ALIGN_SELF_LAST_BASELINE:
        return (struct bool_option){true, true};
    default:
        return (struct bool_option){};
    }
}

// geometry.rs:863-879
struct layout_unit_bool_pair_option item_geometry_baseline(const struct item_geometry *self,
                                                           const struct box_geometry *parent, size_t axis,
                                                           struct layout_unit size, struct baselines lines) {
    struct bool_option last = item_geometry_baseline_preference(self, axis);
    if (!last.some)
        return (struct layout_unit_bool_pair_option){};
    struct layout_unit_bool_pair pair = baselines_in_axis(lines, parent->writing, parent->text_orientation,
                                                          axis, self->space.writing.mode, size, last.value);
    return (struct layout_unit_bool_pair_option){true, pair};
}

// geometry.rs:881-890
int64_t item_geometry_offset(const struct item_geometry *self, size_t axis, struct layout_unit child_size) {
    return geometry_axis_offset(self->align.at[axis], self->safe.at[axis], self->margin.at[axis],
                                self->origin.at[axis], self->size.at[axis], child_size);
}

// geometry.rs:894-920
int64_t geometry_axis_offset(enum style_align_self align, bool safe, struct layout_unit_option_x2 margin,
                             int64_t origin, struct layout_unit area_size, struct layout_unit child_size) {
    struct layout_unit_option before = margin.at[0], after = margin.at[1];
    int64_t before_raw = layout_unit_raw(before.some ? before.value : LAYOUT_UNIT_ZERO);
    int64_t after_raw = layout_unit_raw(after.some ? after.value : LAYOUT_UNIT_ZERO);
    int64_t free_space =
        (int64_t)layout_unit_raw(area_size) - (int64_t)layout_unit_raw(child_size) - before_raw - after_raw;
    int64_t adjust;
    if (!before.some && !after.some)
        adjust = (free_space > 0 ? free_space : 0) / 2;
    else if (!before.some)
        adjust = free_space > 0 ? free_space : 0;
    else if (!after.some)
        adjust = 0;
    else if (safe && free_space < 0)
        adjust = 0;
    else
        switch (align) {
        case STYLE_ALIGN_SELF_END:
        case STYLE_ALIGN_SELF_FLEX_END:
        case STYLE_ALIGN_SELF_LAST_BASELINE:
            adjust = free_space;
            break;
        case STYLE_ALIGN_SELF_CENTER:
            adjust = free_space / 2;
            break;
        default:
            adjust = 0;
            break;
        }
    return origin + before_raw + adjust;
}

// geometry.rs:922-932
bool geometry_ratio_column_inline(const struct style_box_style *style, const struct constraint_space *space,
                                  struct min_max_sizes sizes, struct layout_unit_x2 edges,
                                  const struct calc_table *calc, struct layout_unit *out,
                                  enum unit_diagnostic *error) {
    struct layout_unit_option offer = constraint_space_inline_offer(space);
    struct layout_unit fallback =
        space->fixed.at[0].some ? space->fixed.at[0].value.first : sizes.max_content;
    return geometry_fitted_inline_size(space, style, edges.at[0], sizes, offer, fallback, calc, out, error);
}

// geometry.rs:936-943
struct intrinsic_input geometry_inline_content(const struct constraint_space *space, struct epoch epoch) {
    struct intrinsic_input input = constraint_space_intrinsic_input(space, epoch);
    input.definite_block = space->fixed.at[1].some
                               ? (struct layout_unit_option){true, space->fixed.at[1].value.first}
                               : (struct layout_unit_option){};
    input.ignore_preferred_inline_size = true;
    input.ignore_inline_bounds = true;
    return input;
}

// geometry.rs:946-958
struct intrinsic_input geometry_fit_content_input(const struct constraint_space *space,
                                                  const struct style_box_style *style, struct epoch epoch) {
    bool has_kw = style_box_style_uses_intrinsic_keyword(style, 0);
    struct intrinsic_input input = geometry_inline_content(space, epoch);
    input.ignore_preferred_inline_size = has_kw;
    input.ignore_inline_bounds = has_kw || space->orthogonal_flow;
    bool fixed_definite = space->fixed.at[1].some && space->fixed.at[1].value.second.value;
    input.definite_block = fixed_definite ? (struct layout_unit_option){true, space->fixed.at[1].value.first}
                                          : (struct layout_unit_option){};
    return input;
}

// geometry.rs:968-985
struct intrinsic_input_option grid_frame_container_probe(const struct grid_frame *self,
                                                         const struct step_context *ctx) {
    if (self->kind.kind != QUESTION_KIND_MEASURE && self->kind.kind != QUESTION_KIND_LAYOUT)
        return (struct intrinsic_input_option){};
    const struct constraint_space *space =
        self->kind.kind == QUESTION_KIND_MEASURE ? &self->kind.measure : &self->kind.layout;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    if (space->fixed.at[0].some || space->ignore_own_size.at[0] || space->ignore_own_bounds.at[0])
        return (struct intrinsic_input_option){};
    bool wanted = style_box_style_uses_intrinsic_keyword(style, 0);
    if (!wanted) {
        if (!self->geometry.some)
            return (struct intrinsic_input_option){};
        wanted = self->geometry.value.ratio_minimum.at[0]
                 || (style->display == STYLE_DISPLAY_TABLE && length_value_is_auto(style->size.at[0])
                     && constraint_space_inline_offer(space).some);
    }
    if (!wanted)
        return (struct intrinsic_input_option){};
    struct intrinsic_input input =
        geometry_inline_content(space, ctx->tree->epoch(ctx->tree->self, ctx->node));
    input.fits_nested_table = style->part.some && style->part.value == BOX_PART_NESTED_TABLE;
    return (struct intrinsic_input_option){true, input};
}

// geometry.rs:989-1025
bool grid_frame_fit_container(struct grid_frame *self, const struct step_context *ctx,
                              struct min_max_sizes sizes, enum unit_diagnostic *error) {
    if (self->kind.kind != QUESTION_KIND_MEASURE && self->kind.kind != QUESTION_KIND_LAYOUT)
        UNREACHABLE("only measure and layout requests fit the grid to its intrinsic sizes");
    const struct constraint_space *space =
        self->kind.kind == QUESTION_KIND_MEASURE ? &self->kind.measure : &self->kind.layout;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    if (!self->geometry.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    struct box_geometry *geom = &self->geometry.value;
    struct layout_unit_option offer = constraint_space_inline_offer(space);
    struct inline_transfer_option transfer = box_geometry_inline_transfer(geom, style);
    if (transfer.some && style->display == STYLE_DISPLAY_TABLE
        && length_value_is_intrinsic_keyword(style->size.at[0]) && !transfer.value.size.some)
        transfer.some = false;
    struct min_max_sizes_layout_unit_pair fit =
        constraint_space_fit_intrinsic_inline(space, style, sizes, transfer);
    struct min_max_sizes fitted = fit.first;
    struct layout_unit fallback = fit.second;
    if (geom->ratio_minimum.at[0])
        fallback = MAX_OF(layout_unit_compare, fallback, fitted.min_content);
    struct layout_unit width;
    TRY(geometry_fitted_inline_size(space, style, geom->box_edges.at[0], fitted, offer, fallback,
                                    ctx->tree->calc_table(ctx->tree->self), &width, error));
    struct layout_unit inner =
        MAX_OF(layout_unit_compare, layout_unit_sub_sub(width, geom->edges.at[0]), LAYOUT_UNIT_ZERO);
    geom->basis.at[0] = (struct layout_unit_option){true, inner};
    geom->limits.at[0] = (struct layout_unit_x2){{inner, inner}};
    if (style->display != STYLE_DISPLAY_TABLE)
        box_geometry_fit_ratio_block(geom, style, space, inner, true);
    return true;
}

// geometry.rs:1028-1064
bool grid_frame_item_geometry(const struct grid_frame *self, const struct step_context *ctx,
                              struct placement_item item, struct size_option sizing_axis,
                              struct item_geometry *out, enum unit_diagnostic *error) {
    if (!self->geometry.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    const struct box_geometry *parent = &self->geometry.value;
    const struct style_box_style *child = ctx->tree->style(ctx->tree->self, item.node);
    struct i64_layout_unit_pair_x2 areas;
    for (size_t axis = 0; axis < 2; axis++) {
        // The track being sized cannot supply its own percentage
        // padding or margins (CSS Sizing 3 §5.2.1).
        if (sizing_axis.some && sizing_axis.value == axis) {
            areas.at[axis] = (struct i64_layout_unit_pair){0, LAYOUT_UNIT_ZERO};
            continue;
        }
        if (!self->axes.at[axis].some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        const struct axis_sizing *sizing = &self->axes.at[axis].value;
        struct size_range range = grid_frame_range(self, item, axis);
        struct i64_layout_unit_pair area = axis_sizing_area(sizing, range);
        int64_t offset = area.first;
        struct layout_unit size = area.second;
        if (self->phase.kind == LAYOUT_GRID_PHASE_REVIEW_INLINE) {
            size = axis_sizing_review_extent(sizing, range);
        } else if (sizing_axis.some && sizing_axis.value == 0) {
            // The columns come first, and rows of a fixed size count with it.
            struct layout_unit_option maximum = axis_sizing_fixed_maximum(sizing, range);
            if (maximum.some)
                size = maximum.value;
        }
        if (child->part.some && child->part.value == BOX_PART_TABLE_CAPTION) {
            areas.at[axis] = (struct i64_layout_unit_pair){
                offset, layout_unit_add_add(size, grid_frame_caption_extra(self, item, axis))};
            continue;
        }
        areas.at[axis] =
            (struct i64_layout_unit_pair){offset + layout_unit_raw(parent->start.at[axis]), size};
    }
    return item_geometry_new(
        (struct box_geometry_ref_style_box_style_ref_pair){parent,
                                                           ctx->tree->style(ctx->tree->self, ctx->node)},
        (struct style_box_style_ref_bool_pair){child,
                                               ctx->tree->has_measured_leaf(ctx->tree->self, item.node)},
        areas, sizing_axis.some && sizing_axis.value == 1, ctx->tree->calc_table(ctx->tree->self), out,
        error);
}
