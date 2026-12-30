// layout/flex/src/geometry.rs
#include "layout-flex.h"

static struct layout_unit_option_option geometry_resolve_border_length(struct length_value value,
                                                                       struct layout_unit_option basis,
                                                                       enum style_box_sizing box_sizing,
                                                                       struct layout_unit edge,
                                                                       const struct calc_table *calc);

// geometry.rs:8-8
const struct layout_unit GEOMETRY_ZERO = {};

// geometry.rs:11-13
struct layout_unit geometry_unit(int64_t raw) {
    return layout_sum_saturate_to_unit(layout_sum_from_raw(raw));
}

// geometry.rs:16-18
bool geometry_vertical(struct writing w) {
    return w.mode != TYPES_WRITING_MODE_HORIZONTAL_TB;
}

// geometry.rs:21-23
size_t geometry_physical(size_t axis, struct writing w) {
    return axis ^ (size_t)geometry_vertical(w);
}

// geometry.rs:27-37
bool layout_flex_geometry_used_gap(struct length_value gap, struct layout_unit_option basis,
                                   const struct calc_table *calc, struct layout_unit *out,
                                   enum unit_diagnostic *error) {
    if (length_value_is_zero_px(gap)) {
        *out = GEOMETRY_ZERO;
        return true;
    }
    struct layout_unit_option resolved = {};
    struct layout_unit_option authored =
        basis.some ? basis : (struct layout_unit_option){true, GEOMETRY_ZERO};
    if (!resolve_length(gap, authored, calc, &resolved, error))
        return false;
    *out = resolved.some ? MAX_OF(layout_unit_compare, resolved.value, GEOMETRY_ZERO) : GEOMETRY_ZERO;
    return true;
}

// geometry.rs:40-42
struct layout_unit_x4 geometry_side_array(struct layout_sides s) {
    return (struct layout_unit_x4){.at = {s.top, s.right, s.bottom, s.left}};
}

// geometry.rs:47-58
struct layout_unit_option_option geometry_resolve_border_axis(struct length_value value,
                                                              struct layout_unit_option basis,
                                                              enum style_box_sizing box_sizing,
                                                              struct layout_unit edge,
                                                              const struct calc_table *calc) {
    if (length_value_is_auto(value))
        return (struct layout_unit_option_option){true};
    return geometry_resolve_border_length(value, basis, box_sizing, edge, calc);
}

// geometry.rs:61-73
static struct layout_unit_option_option geometry_resolve_border_length(struct length_value value,
                                                                       struct layout_unit_option basis,
                                                                       enum style_box_sizing box_sizing,
                                                                       struct layout_unit edge,
                                                                       const struct calc_table *calc) {
    if (value.kind == LENGTH_VALUE_KEYWORD)
        return (struct layout_unit_option_option){};
    struct layout_unit_option resolved = {};
    enum unit_diagnostic ignored = {};
    if (!resolve_length(value, basis, calc, &resolved, &ignored))
        return (struct layout_unit_option_option){};
    struct layout_unit_option border = {};
    if (resolved.some)
        border =
            (struct layout_unit_option){true, style_box_sizing_border_size(box_sizing, resolved.value, edge)};
    return (struct layout_unit_option_option){true, border};
}

// The closure of `BoxMetrics::new` that resolves one size, bound or padding of an axis.
struct box_metrics_resolve_context {
    const struct style_box_style *style;
    const struct constraint_space *container;
    const struct calc_table *calc;
    struct layout_unit_option inline_basis;
    struct layout_unit_x2 edges;
    struct layout_unit_x2 authored_edges;
};

static bool box_metrics_resolve_axis(const struct box_metrics_resolve_context *c, size_t axis,
                                     struct length_value value, struct layout_unit_option basis,
                                     struct layout_unit_option *out, enum unit_diagnostic *error) {
    if (length_value_is_stretch(value)) {
        if (c->container)
            return constraint_space_border_size(c->container, c->style, axis, value, c->edges.at[axis],
                                                c->calc, out, error);
        return resolve_stretch(c->style, axis, basis, c->inline_basis, c->edges.at[axis], c->calc, out,
                               error);
    }
    struct layout_unit_option resolved = {};
    if (!resolve_length(value, basis, c->calc, &resolved, error))
        return false;
    *out = (struct layout_unit_option){};
    if (resolved.some) {
        struct layout_unit border =
            style_box_sizing_border_size(c->style->box_sizing, resolved.value, c->authored_edges.at[axis]);
        *out = (struct layout_unit_option){true, MAX_OF(layout_unit_compare, border, c->edges.at[axis])};
    }
    return true;
}

// geometry.rs:89-158
bool box_metrics_new(const struct style_box_style *s, struct layout_unit_option_x2 basis,
                     struct layout_unit_option inline_basis, const struct calc_table *calc,
                     const struct constraint_space *container, struct box_metrics *out,
                     enum unit_diagnostic *error) {
    bool include_gutter = container != nullptr;
    struct layout_sides padding_edge = include_gutter ? style_box_style_padding_edge_inset(s) : s->border;
    struct layout_unit_x4 padding = {};
    struct layout_unit_x2 edges = {};
    bool padded = !resolve_all_zero_edges(&s->padding);
    if (padded && !resolve_nonneg_edges(&s->padding, inline_basis, calc, &padding, error))
        return false;
    if (padded || !layout_sides_equal(padding_edge, (struct layout_sides){}))
        edges = resolve_edge_extents(s->writing, padding, padding_edge);
    struct layout_unit_x2 authored_edges = edges;
    if (include_gutter && style_box_style_is_scroll_container(s)) {
        for (size_t a = 0; a < 2; a++)
            authored_edges.at[a] = layout_unit_sub_sub(edges.at[a], style_box_style_gutter_extent(s, a));
    }
    struct box_metrics_resolve_context c = {s, container, calc, inline_basis, edges, authored_edges};
    struct layout_unit_x2 minimum = edges;
    struct layout_unit_option_x2 sizes = {};
    struct layout_unit_option_x2 maximum = {};
    for (size_t a = 0; a < 2; a++) {
        if (!length_value_is_auto(s->min_size.at[a]) && !length_value_is_zero_px(s->min_size.at[a])) {
            struct length_value value = s->min_size.at[a];
            struct layout_unit_option axis_basis = basis.at[a];
            if (!axis_basis.some && !length_value_is_stretch(value))
                axis_basis = (struct layout_unit_option){true, GEOMETRY_ZERO};
            struct layout_unit_option resolved = {};
            if (!box_metrics_resolve_axis(&c, a, value, axis_basis, &resolved, error))
                return false;
            minimum.at[a] = resolved.some ? resolved.value : edges.at[a];
        }
        if (!length_value_is_auto(s->size.at[a])) {
            if (!box_metrics_resolve_axis(&c, a, s->size.at[a], basis.at[a], &sizes.at[a], error))
                return false;
        }
        if (!length_value_is_auto(s->max_size.at[a])) {
            if (!box_metrics_resolve_axis(&c, a, s->max_size.at[a], basis.at[a], &maximum.at[a], error))
                return false;
        }
    }
    struct ratio_aspect_ratio_option ratio = {};
    if (!style_box_style_preferred_ratio(s, &ratio, error))
        return false;
    bool content_ratio = ratio.some && style_box_style_ratio_box_sizing(s) == STYLE_BOX_SIZING_CONTENT_BOX;
    *out = (struct box_metrics){
        .padding = types_physical_sides(padding),
        .border = padding_edge,
        .edges = edges,
        .ratio = ratio,
        .ratio_edges = content_ratio ? authored_edges : (struct layout_unit_x2){},
        .size = sizes,
        .min = minimum,
        .max = maximum,
    };
    return true;
}

// geometry.rs:160-162
struct layout_unit box_metrics_clamp(const struct box_metrics *self, size_t axis, struct layout_unit v) {
    struct layout_unit upper = self->max.at[axis].some ? self->max.at[axis].value : LAYOUT_UNIT_MAX;
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, v, upper), self->min.at[axis]);
}

// The transferred ratio of the block size, for `fit_inner_block`'s closure.
struct fit_block_context {
    const struct box_metrics *self;
    const struct style_box_style *style;
    struct layout_unit_option inline_size;
    struct layout_unit inline_edge;
    struct layout_unit block;
};

static struct layout_unit_option fit_block_transfer(void *context) {
    struct fit_block_context *c = context;
    if (!c->inline_size.some)
        return (struct layout_unit_option){};
    struct layout_unit_option ratio =
        box_metrics_ratio(c->self, c->style, 1, layout_unit_add_add(c->inline_size.value, c->inline_edge));
    if (!ratio.some)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_unit_sub_sub(ratio.value, c->block)};
}

// geometry.rs:163-177
struct layout_unit_option box_metrics_fit_inner_block(const struct box_metrics *self,
                                                      const struct style_box_style *style,
                                                      const struct constraint_space *space,
                                                      struct layout_unit_option_x2 size) {
    struct layout_unit inline_edge = self->edges.at[0];
    struct layout_unit block = self->edges.at[1];
    struct layout_unit_x2 limits = {
        .at = {
            layout_unit_sub_sub(self->min.at[1], block),
            self->max.at[1].some ? layout_unit_sub_sub(self->max.at[1].value, block) : LAYOUT_UNIT_MAX,
        }};
    struct fit_block_context context = {self, style, size.at[0], inline_edge, block};
    return constraint_space_fit_ratio_block(space, style, size.at[1], limits, fit_block_transfer, &context);
}

// geometry.rs:178-180
bool box_metrics_has_ratio(const struct box_metrics *self) {
    return self->ratio.some;
}

// geometry.rs:181-185
struct layout_unit_option box_metrics_ratio(const struct box_metrics *self, const struct style_box_style *s,
                                            size_t to, struct layout_unit from) {
    if (!self->ratio.some)
        return (struct layout_unit_option){};
    bool width = geometry_physical(to, s->writing) == 0;
    struct layout_unit transferred = ratio_aspect_ratio_transfer(
        self->ratio.value, layout_unit_sub_sub(from, self->ratio_edges.at[1 - to]), width);
    return (struct layout_unit_option){true, layout_unit_add_add(transferred, self->ratio_edges.at[to])};
}

// geometry.rs:186-190
struct layout_unit_x2 box_metrics_ratio_inline_limits(const struct box_metrics *self,
                                                      const struct style_box_style *style) {
    struct layout_unit_option low = box_metrics_ratio(self, style, 0, self->min.at[1]);
    struct layout_unit_option high = {};
    if (self->max.at[1].some)
        high = box_metrics_ratio(self, style, 0,
                                 MAX_OF(layout_unit_compare, self->max.at[1].value, self->min.at[1]));
    return (struct layout_unit_x2){.at = {
                                       low.some ? low.value : LAYOUT_UNIT_MIN,
                                       high.some ? high.value : LAYOUT_UNIT_MAX,
                                   }};
}

// geometry.rs:191-194
struct layout_unit box_metrics_constrain_ratio_inline(const struct box_metrics *self,
                                                      const struct style_box_style *style,
                                                      struct layout_unit size) {
    struct layout_unit_x2 limits = box_metrics_ratio_inline_limits(self, style);
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, size, limits.at[1]), limits.at[0]);
}

// geometry.rs:221-233
bool geometry_gaps(const struct style_box_style *style, struct layout_unit_option_x2 basis,
                   const struct calc_table *calc, struct layout_unit_x2 *out, enum unit_diagnostic *error) {
    if (length_value_is_zero_px(style->gap.at[0]) && length_value_is_zero_px(style->gap.at[1])) {
        *out = (struct layout_unit_x2){};
        return true;
    }
    struct layout_unit first = {}, second = {};
    if (!layout_flex_geometry_used_gap(style->gap.at[0], basis.at[0], calc, &first, error))
        return false;
    if (!layout_flex_geometry_used_gap(style->gap.at[1], basis.at[1], calc, &second, error))
        return false;
    *out = (struct layout_unit_x2){.at = {first, second}};
    return true;
}

// geometry.rs:238-242
struct layout_unit_option container_orthogonal_room(const struct container *self) {
    if (self->inner.at[1].some && self->definite.at[1])
        return self->inner.at[1];
    return self->height_limit;
}

// A size or bound of the flex container resolves unless it reads the basis while the content is measured.
static bool container_resolves(bool measuring, struct length_value value, const struct calc_table *calc) {
    return !measuring || !length_value_reads_basis(value, calc);
}

// geometry.rs:244-364
bool container_new(const struct style_box_style *s, const struct constraint_space *space,
                   const struct calc_table *calc, struct container *out, enum unit_diagnostic *error) {
    struct box_metrics metrics = {};
    if (!box_metrics_new(s, space->percent_basis, constraint_space_padding_basis(space), calc, space,
                         &metrics, error))
        return false;
    // A percentage does not resolve while the content is measured.
    bool measuring = space->ignore_own_size.at[1] || space->ignore_own_bounds.at[1];
    struct box_metrics bounded = metrics;
    for (size_t a = 0; a < 2; a++) {
        if (space->ignore_own_bounds.at[a]) {
            metrics.min.at[a] = metrics.edges.at[a];
            metrics.max.at[a] = (struct layout_unit_option){};
        }
    }
    bool intrinsic_inline = constraint_space_needs_intrinsic_inline(space, s);
    struct bool_x2 definite = {};
    struct size_option ratio_axis = {};
    struct layout_unit_option_x2 inner = {};
    for (size_t a = 0; a < 2; a++) {
        if (a == 0 && !space->fixed.at[0].some && intrinsic_inline)
            continue;
        struct layout_unit_option specified = metrics.size.at[a];
        if (space->ignore_own_size.at[a])
            specified = (struct layout_unit_option){};
        struct layout_unit_option used = {};
        if (space->fixed.at[a].some)
            used = (struct layout_unit_option){true, space->fixed.at[a].value.first};
        else if (specified.some)
            used = (struct layout_unit_option){true, box_metrics_clamp(&metrics, a, specified.value)};
        if (!used.some)
            continue;
        definite.at[a] = !space->fixed.at[a].some || space->fixed.at[a].value.second.value;
        inner.at[a] = (struct layout_unit_option){
            true,
            MAX_OF(layout_unit_compare, layout_unit_sub_sub(used.value, metrics.edges.at[a]), GEOMETRY_ZERO)};
    }
    for (size_t a = 0; a < 2; a++) {
        if (inner.at[a].some || space->ignore_own_size.at[a] || (a == 0 && intrinsic_inline))
            continue;
        struct layout_unit_option ratio = {};
        if (inner.at[1 - a].some)
            ratio = box_metrics_ratio(&metrics, s, a,
                                      layout_unit_add_add(inner.at[1 - a].value, metrics.edges.at[1 - a]));
        if (ratio.some) {
            inner.at[a] = (struct layout_unit_option){
                true, layout_unit_sub_sub(box_metrics_clamp(&metrics, a, ratio.value), metrics.edges.at[a])};
            // A parent can fit the inline size without making the flex
            // basis definite. The ratio still gives items a block basis.
            definite.at[a] = a == 1 || definite.at[1 - a];
            ratio_axis = (struct size_option){true, a};
        } else if (a == 0 && s->display == STYLE_DISPLAY_FLEX && !space->orthogonal_flow) {
            if (space->available.at[a].kind == AVAILABLE_DEFINITE) {
                struct layout_unit offer = space->available.at[a].definite;
                struct layout_unit fitted = space->ignore_own_size.at[1]
                                                ? offer
                                                : box_metrics_constrain_ratio_inline(&metrics, s, offer);
                inner.at[a] = (struct layout_unit_option){
                    true, layout_unit_sub_sub(box_metrics_clamp(&metrics, a, fitted), metrics.edges.at[a])};
                definite.at[a] = true;
            }
        }
    }
    struct layout_unit_option break_height = {};
    if (metrics.size.at[1].some && container_resolves(measuring, s->size.at[1], calc))
        break_height = metrics.size.at[1];
    else if (inner.at[0].some)
        break_height =
            box_metrics_ratio(&metrics, s, 1, layout_unit_add_add(inner.at[0].value, metrics.edges.at[0]));
    if (!break_height.some && bounded.max.at[1].some
        && container_resolves(measuring, s->max_size.at[1], calc))
        break_height = bounded.max.at[1];
    if (break_height.some)
        break_height = (struct layout_unit_option){true, box_metrics_clamp(&bounded, 1, break_height.value)};
    struct layout_unit_option fitted_block = box_metrics_fit_inner_block(&metrics, s, space, inner);
    if (fitted_block.some) {
        inner.at[1] = fitted_block;
        definite.at[1] = definite.at[1] || definite.at[0];
    }
    size_t main_axis = (size_t)style_flex_direction_is_column(s->flex_direction);
    // Browsers take no percentage as a bound here.
    struct layout_unit_option height_limit = {};
    if (bounded.max.at[1].some && !length_value_reads_basis(s->max_size.at[1], calc)) {
        struct layout_unit_option min_limit = {};
        if (!length_value_reads_basis(s->min_size.at[1], calc))
            min_limit = (struct layout_unit_option){true, bounded.min.at[1]};
        struct layout_unit floor_size = min_limit.some ? min_limit.value : GEOMETRY_ZERO;
        struct layout_unit top = MAX_OF(layout_unit_compare, bounded.max.at[1].value, floor_size);
        height_limit = (struct layout_unit_option){
            true, MAX_OF(layout_unit_compare, layout_unit_sub_sub(top, bounded.edges.at[1]), GEOMETRY_ZERO)};
    }
    struct content_block_limits content_limits = constraint_space_content_block_limits(space, s);
    // Descendants resolve percentages against the offer even when
    // the flex container contributes the extent of its wrapped lines.
    struct layout_unit_option offer = {};
    struct layout_unit_option target = constraint_space_block_measurement_target(space);
    if (target.some)
        offer = (struct layout_unit_option){
            true, MAX_OF(layout_unit_compare, layout_unit_sub_sub(target.value, metrics.edges.at[1]),
                         GEOMETRY_ZERO)};
    struct layout_unit_option block_basis = definite.at[1] && inner.at[1].some ? inner.at[1] : offer;
    if (offer.some && style_box_style_has_content_block_limits(s)) {
        inner.at[1] = offer;
        definite.at[1] = true;
        // The line needs the definite target, but its measured extent
        // supplies the contribution for either intrinsic limit.
        content_limits = (struct content_block_limits){true, true};
    }
    struct bool_x2 flex_reverse = {};
    flex_reverse.at[main_axis] = s->flex_direction == STYLE_FLEX_DIRECTION_ROW_REVERSE
                                 || s->flex_direction == STYLE_FLEX_DIRECTION_COLUMN_REVERSE;
    flex_reverse.at[1 - main_axis] = style_flex_wrap_is_reverse(s->flex_wrap);
    struct bool_x2 reverse = {};
    reverse.at[0] = flex_reverse.at[0] != (s->writing.direction == TYPES_DIRECTION_RTL);
    reverse.at[1] = flex_reverse.at[1] != (s->writing.mode == TYPES_WRITING_MODE_VERTICAL_RL);
    // A fitted width resolves a column gap even when the flex basis is indefinite.
    struct layout_unit_x2 gap = {};
    if (!geometry_gaps(s, (struct layout_unit_option_x2){.at = {inner.at[0], block_basis}}, calc, &gap,
                       error))
        return false;
    *out = (struct container){
        .metrics = metrics,
        .content_limits = content_limits,
        .block_basis = block_basis,
        .inner = inner,
        .definite = definite,
        .break_height = break_height,
        .height_limit = height_limit,
        .ratio_axis = ratio_axis,
        .main = main_axis,
        .reverse = reverse,
        .flex_reverse = flex_reverse,
        .gap = gap,
        .writing = s->writing,
        .text_orientation = s->text_orientation,
    };
    return true;
}
