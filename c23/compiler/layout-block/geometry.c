// layout/block/src/geometry.rs
#include "layout-block.h"

static bool geometry_unaligned(struct grid_alignment a);
static void geometry_metrics_fill_available_inline(struct geometry_metrics *self,
                                                   const struct constraint_space *space);
static bool geometry_metrics_apply_aspect_ratio(struct geometry_metrics *self,
                                                const struct style_box_style *s,
                                                const struct constraint_space *sp,
                                                enum unit_diagnostic *error);

// geometry.rs:7-7
const struct layout_unit GEOMETRY_Z = {.value = 0};

// geometry.rs:9-18
bool geometry_sides(struct length_value_x4 values, struct layout_unit_option basis,
                    const struct calc_table *calc, struct layout_sides *out, enum unit_diagnostic *error) {
    if (resolve_all_zero_edges(&values)) {
        *out = (struct layout_sides){};
        return true;
    }
    struct layout_unit_x4 resolved;
    TRY(resolve_signed_edges(&values, basis, calc, &resolved, error));
    *out = types_physical_sides(resolved);
    return true;
}

// geometry.rs:21-27
bool geometry_paddings(const struct style_box_style *style, struct layout_unit_option basis,
                       const struct calc_table *calc, struct layout_sides *out, enum unit_diagnostic *error) {
    struct layout_unit_x4 resolved;
    TRY(resolve_nonneg_edges(&style->padding, basis, calc, &resolved, error));
    *out = types_physical_sides(resolved);
    return true;
}

// geometry.rs:29-38
bool geometry_block_margins(const struct style_box_style *style, struct layout_unit_option basis,
                            const struct calc_table *calc, struct layout_sides *out,
                            enum unit_diagnostic *error) {
    if (resolve_all_zero_edges(&style->margin)) {
        *out = (struct layout_sides){};
        return true;
    }
    struct layout_unit_x4 resolved;
    TRY(resolve_margins(style, basis, calc, &resolved, error));
    *out = types_physical_sides(resolved);
    return true;
}

// geometry.rs:42-52
struct layout_unit geometry_margin_start(const struct style_box_style *s, struct layout_sides m,
                                         struct layout_unit inner, struct layout_unit width) {
    if (!length_value_is_auto(s->margin.at[3]))
        return m.left;
    struct layout_unit room = MAX_OF(layout_unit_compare, layout_unit_sub_sub(inner, m.right), GEOMETRY_Z);
    struct layout_unit spare = MAX_OF(layout_unit_compare, layout_unit_sub_sub(room, width), GEOMETRY_Z);
    if (length_value_is_auto(s->margin.at[1]))
        return layout_unit_from_raw(layout_unit_raw(spare) / 2);
    return spare;
}

// geometry.rs:54-59
bool geometry_plain_align(struct grid_alignment a) {
    return a.kind == GRID_ALIGNMENT_STANDARD
           && (a.standard == STYLE_ALIGN_SELF_AUTO || a.standard == STYLE_ALIGN_SELF_NORMAL
               || a.standard == STYLE_ALIGN_SELF_STRETCH);
}

// Unlike `normal`, `stretch` fixes the width of a box with a ratio, which only the general solver
// does.
static bool geometry_unaligned(struct grid_alignment a) {
    return a.kind == GRID_ALIGNMENT_STANDARD
           && (a.standard == STYLE_ALIGN_SELF_AUTO || a.standard == STYLE_ALIGN_SELF_NORMAL);
}

// geometry.rs:71-73
bool geometry_plain_justify_items(const struct style_box_style *s) {
    return !s->grid_container.legacy_text_align && geometry_unaligned(s->grid_container.justify_items);
}

// geometry.rs:77-83
bool geometry_plain_placement(const struct style_box_style *s) {
    return !(s->part.some && s->part.value == BOX_PART_RENDERED_LEGEND) && s->float_ == FLOAT_SIDE_NONE
           && s->clear == CLEAR_SIDE_NONE && writing_equal(s->writing, (struct writing){})
           && geometry_unaligned(s->grid_item.justify_self);
}

// geometry.rs:85-90
struct margin_strut geometry_join(struct margin_strut a, struct margin_strut b) {
    return (struct margin_strut){
        .positive = MAX_OF(layout_unit_compare, a.positive, b.positive),
        .negative = MIN_OF(layout_unit_compare, a.negative, b.negative),
    };
}

// geometry.rs:91-99
struct margin_strut geometry_margin(struct margin_strut a, struct layout_unit b) {
    return geometry_join(a, (struct margin_strut){
                                .positive = MAX_OF(layout_unit_compare, b, GEOMETRY_Z),
                                .negative = MIN_OF(layout_unit_compare, b, GEOMETRY_Z),
                            });
}

// geometry.rs:100-102
struct layout_unit geometry_sum(struct margin_strut s) {
    return layout_unit_add_add(s.positive, s.negative);
}

// geometry.rs:103-105
bool geometry_positioned(const struct style_box_style *s) {
    return s->position == STYLE_POSITION_ABSOLUTE || s->position == STYLE_POSITION_FIXED;
}

// geometry.rs:108-122
bool geometry_separate(const struct style_box_style *s) {
    return geometry_positioned(s) || (s->part.some && s->part.value == BOX_PART_RENDERED_LEGEND)
           || s->float_ != FLOAT_SIDE_NONE
           // CSS Box Alignment 3 §5.1: a block container with content
           // alignment establishes an independent formatting context.
           || s->align_content != STYLE_ALIGN_CONTENT_NORMAL || style_display_is_flex_or_grid(s->display)
           || s->display == STYLE_DISPLAY_FLOW_ROOT || s->display == STYLE_DISPLAY_INLINE_BLOCK
           || s->display == STYLE_DISPLAY_TABLE || s->display == STYLE_DISPLAY_TABLE_CELL
           || style_box_style_is_scroll_container(s) || style_box_style_establishes_columns(s);
}

// geometry.rs:123-125
enum solver layout_block_geometry_solver(const struct style_box_style *s) {
    return style_display_child_solver(s->display);
}

// geometry.rs:126-138
bool geometry_is_inline(const struct style_box_style *s) {
    return !geometry_positioned(s) && s->float_ == FLOAT_SIDE_NONE
           && !(s->display == STYLE_DISPLAY_INLINE && s->clear != CLEAR_SIDE_NONE)
           && (s->display == STYLE_DISPLAY_INLINE || s->display == STYLE_DISPLAY_INLINE_BLOCK
               || s->display == STYLE_DISPLAY_INLINE_GRID || s->display == STYLE_DISPLAY_INLINE_GRID_LANES
               || s->display == STYLE_DISPLAY_INLINE_FLEX);
}

// geometry.rs:139-141
struct layout_point geometry_point(struct layout_unit x, struct layout_unit y) {
    return (struct layout_point){.x = x, .y = y};
}

// geometry.rs:142-144
struct layout_point geometry_translate(struct layout_point p, struct layout_point d) {
    return geometry_point(layout_unit_add_add(p.x, d.x), layout_unit_add_add(p.y, d.y));
}

// geometry.rs:146-158
void geometry_extend_overflow(struct layout_rect *acc, struct layout_rect r, struct layout_point offset) {
    struct layout_unit left = layout_unit_add_add(offset.x, r.x);
    struct layout_unit top = layout_unit_add_add(offset.y, r.y);
    struct layout_rect before = *acc;
    struct layout_unit x = MIN_OF(layout_unit_compare, before.x, left);
    struct layout_unit y = MIN_OF(layout_unit_compare, before.y, top);
    *acc = (struct layout_rect){
        .x = x,
        .y = y,
        .width = layout_unit_sub_sub(MAX_OF(layout_unit_compare, layout_unit_add_add(before.x, before.width),
                                            layout_unit_add_add(left, r.width)),
                                     x),
        .height =
            layout_unit_sub_sub(MAX_OF(layout_unit_compare, layout_unit_add_add(before.y, before.height),
                                       layout_unit_add_add(top, r.height)),
                                y),
    };
}

// geometry.rs:160-167
bool geometry_left(enum float_side side, enum types_direction dir) {
    return side == FLOAT_SIDE_LEFT || (side == FLOAT_SIDE_INLINE_START && dir == TYPES_DIRECTION_LTR)
           || (side == FLOAT_SIDE_INLINE_END && dir == TYPES_DIRECTION_RTL);
}

// geometry.rs:168-177
bool geometry_clears(enum clear_side clear, bool on_left, enum types_direction dir) {
    switch (clear) {
    case CLEAR_SIDE_NONE:
        return false;
    case CLEAR_SIDE_BOTH:
        return true;
    case CLEAR_SIDE_LEFT:
        return on_left;
    case CLEAR_SIDE_RIGHT:
        return !on_left;
    case CLEAR_SIDE_INLINE_START:
        return on_left == (dir == TYPES_DIRECTION_LTR);
    case CLEAR_SIDE_INLINE_END:
        return on_left == (dir == TYPES_DIRECTION_RTL);
    }
    UNREACHABLE("clear side");
}

// geometry.rs:197-203
enum height_proof geometry_metrics_block_proof(const struct geometry_metrics *self,
                                               struct layout_unit height) {
    if (self->definite.at[1] && self->size.at[1].some && layout_unit_equal(self->size.at[1].value, height))
        return HEIGHT_PROOF_DEFINITE;
    return HEIGHT_PROOF_MEASURED;
}

// geometry.rs:208-224
struct layout_unit_option geometry_metrics_cell_basis(const struct geometry_metrics *self,
                                                      const struct style_box_style *cell,
                                                      const struct style_box_style *child,
                                                      struct layout_unit_option inner,
                                                      const struct calc_table *calc) {
    struct layout_unit_option own = geometry_metrics_cell_height(self, cell, calc);
    if (!own.some)
        return inner;
    if (leaf_sizing_is_replaced(child->leaf_sizing))
        return (struct layout_unit_option){true, own.value};
    bool scrolls = (child->overflow.at[1] == OVERFLOW_AUTO || child->overflow.at[1] == OVERFLOW_SCROLL)
                   && length_value_reads_basis(child->size.at[1], calc);
    if (inner.some)
        return inner;
    if (scrolls)
        return (struct layout_unit_option){true, GEOMETRY_Z};
    return (struct layout_unit_option){};
}

// geometry.rs:228-231
struct layout_unit_option geometry_metrics_cell_height(const struct geometry_metrics *self,
                                                       const struct style_box_style *cell,
                                                       const struct calc_table *calc) {
    if (layout_unit_compare(self->min.at[1], self->edges.at[1]) > 0
        && style_box_style_has_cell_height(cell, calc))
        return (struct layout_unit_option){true, layout_unit_sub_sub(self->min.at[1], self->edges.at[1])};
    return (struct layout_unit_option){};
}

// geometry.rs:233-235
struct layout_unit_x2 geometry_metrics_block_bounds(const struct geometry_metrics *self) {
    return (struct layout_unit_x2){.at = {self->min.at[1], self->max.at[1]}};
}

// geometry.rs:239-247
struct layout_unit_layout_unit_pair geometry_metrics_reserve_legend(struct geometry_metrics *self,
                                                                    struct layout_unit border,
                                                                    struct layout_unit legend) {
    struct layout_unit inset = layout_unit_from_raw(
        layout_unit_raw(MAX_OF(layout_unit_compare, layout_unit_sub_sub(border, legend), GEOMETRY_Z)) / 2);
    struct layout_unit excess = MAX_OF(layout_unit_compare, layout_unit_sub_sub(legend, border), GEOMETRY_Z);
    self->start.y = layout_unit_add_add(self->start.y, excess);
    self->edges.at[1] = layout_unit_add_add(self->edges.at[1], excess);
    self->min.at[1] = MAX_OF(layout_unit_compare, self->min.at[1], self->edges.at[1]);
    if (self->size.at[1].some)
        self->size.at[1].value = MAX_OF(layout_unit_compare, self->size.at[1].value, self->edges.at[1]);
    return (struct layout_unit_layout_unit_pair){inset, excess};
}

// geometry.rs:248-255
struct geometry_metrics geometry_metrics_column_content(struct layout_unit width) {
    return (struct geometry_metrics){
        .size = {.at = {{true, width}}},
        .definite = {.at = {true}},
        .max = {.at = {LAYOUT_UNIT_MAX, LAYOUT_UNIT_MAX}},
    };
}

// geometry.rs:256-266
static void geometry_metrics_fill_available_inline(struct geometry_metrics *self,
                                                   const struct constraint_space *space) {
    // An orthogonal offer limits the content fit. Only a fixed
    // assignment can stretch the box before measuring its content.
    if (space->orthogonal_flow)
        return;
    if (!self->size.at[0].some && space->available.at[0].kind == AVAILABLE_DEFINITE) {
        self->size.at[0] = (struct layout_unit_option){
            true, geometry_metrics_clamp(self, 0, space->available.at[0].definite)};
        self->definite.at[0] = true;
    }
}

// The transfer of a block size through the preferred ratio, for the closure that `fit_ratio_block`
// calls with the inline size it was given.
struct ratio_transfer {
    const struct style_box_style *style;
    struct ratio_aspect_ratio ratio;
    struct layout_unit_x2 edges;
    struct layout_unit_option width;
};

static struct layout_unit_option geometry_ratio_block(void *context) {
    const struct ratio_transfer *t = context;
    if (!t->width.some)
        return (struct layout_unit_option){};
    struct layout_unit block =
        style_box_style_transfer_border_size(t->style, t->ratio, t->edges, 1, t->width.value);
    return (struct layout_unit_option){true, block};
}

// geometry.rs:270-305
static bool geometry_metrics_apply_aspect_ratio(struct geometry_metrics *self,
                                                const struct style_box_style *s,
                                                const struct constraint_space *sp,
                                                enum unit_diagnostic *error) {
    struct ratio_aspect_ratio_option preferred = {};
    TRY(style_box_style_preferred_ratio(s, &preferred, error));
    if (!preferred.some)
        return true;
    struct ratio_aspect_ratio ratio = preferred.value;
    struct layout_unit_x2 edges = self->edges;
    if (!self->size.at[0].some && self->size.at[1].some) {
        if (!sp->ignore_own_size.at[0]) {
            struct layout_unit h = self->size.at[1].value;
            struct layout_unit transferred = style_box_style_transfer_border_size(s, ratio, edges, 0, h);
            self->size.at[0] =
                (struct layout_unit_option){true, geometry_metrics_clamp(self, 0, transferred)};
            self->definite.at[0] = self->definite.at[1];
            self->grows.at[0] = style_box_style_automatic_content_minimum(s, 0);
        }
    } else if (!self->size.at[0].some && !self->size.at[1].some && !sp->ignore_own_size.at[0]) {
        // The least height is the box's own edges, also where no minimum is set.
        struct layout_unit low = style_box_style_transfer_border_size(s, ratio, edges, 0, self->min.at[1]);
        self->min.at[0] = geometry_metrics_clamp(self, 0, low);
        if (!layout_unit_equal(self->max.at[1], LAYOUT_UNIT_MAX)) {
            struct layout_unit high =
                style_box_style_transfer_border_size(s, ratio, edges, 0, self->max.at[1]);
            self->max.at[0] = MIN_OF(layout_unit_compare, self->max.at[0],
                                     MAX_OF(layout_unit_compare, high, self->min.at[0]));
        }
    }
    geometry_metrics_fill_available_inline(self, sp);
    struct ratio_transfer transfer = {s, ratio, edges, self->size.at[0]};
    struct layout_unit_option block = constraint_space_fit_ratio_block(
        sp, s, self->size.at[1], geometry_metrics_block_bounds(self), geometry_ratio_block, &transfer);
    if (block.some) {
        self->size.at[1] = block;
        self->definite.at[1] = self->definite.at[1] || self->definite.at[0];
    } else if (self->size.at[0].some && !self->size.at[1].some && !sp->ignore_own_size.at[1]) {
        struct layout_unit w = self->size.at[0].value;
        struct layout_unit transferred = style_box_style_transfer_border_size(s, ratio, edges, 1, w);
        self->size.at[1] = (struct layout_unit_option){true, geometry_metrics_clamp(self, 1, transferred)};
        self->definite.at[1] = self->definite.at[0];
        self->grows.at[1] = constraint_space_ratio_block_grows_to_content(sp, s);
    }
    return true;
}

// geometry.rs:308-373
bool geometry_metrics_new(const struct style_box_style *s, const struct constraint_space *sp,
                          const struct calc_table *calc, struct geometry_metrics *out,
                          enum unit_diagnostic *error) {
    struct layout_sides inset = style_box_style_padding_edge_inset(s);
    struct layout_unit_x2_x2 brd = {
        .at = {{.at = {GEOMETRY_Z, GEOMETRY_Z}}, {.at = {GEOMETRY_Z, GEOMETRY_Z}}}};
    // Logical inline-low and block-start insets from the container's own edges.
    struct layout_point start = {};
    struct layout_unit_x2 edges = {.at = {GEOMETRY_Z, GEOMETRY_Z}};
    if (!layout_sides_equal(inset, (struct layout_sides){})) {
        brd = logical_physical_axis_sides(s->writing, inset);
        start = geometry_point(brd.at[0].at[0], brd.at[1].at[0]);
        edges = (struct layout_unit_x2){.at = {
                                            layout_unit_add_add(start.x, brd.at[0].at[1]),
                                            layout_unit_add_add(start.y, brd.at[1].at[1]),
                                        }};
    }
    struct layout_sides padding = {};
    if (!resolve_all_zero_edges(&s->padding)) {
        TRY(geometry_paddings(s, constraint_space_padding_basis(sp), calc, &padding, error));
        struct layout_unit_x2_x2 pad = logical_physical_axis_sides(s->writing, padding);
        start = geometry_point(layout_unit_add_add(pad.at[0].at[0], brd.at[0].at[0]),
                               layout_unit_add_add(pad.at[1].at[0], brd.at[1].at[0]));
        edges = (struct layout_unit_x2){
            .at = {
                layout_unit_add_add(layout_unit_add_add(start.x, pad.at[0].at[1]), brd.at[0].at[1]),
                layout_unit_add_add(layout_unit_add_add(start.y, pad.at[1].at[1]), brd.at[1].at[1]),
            }};
    }
    struct size_containment_option containment = style_box_style_size_containment(s);
    struct layout_unit_option contained = {};
    if (containment.some)
        contained = (struct layout_unit_option){
            true, containment.value.block.some ? containment.value.block.value : GEOMETRY_Z};
    struct geometry_metrics metrics = {
        .padding = padding,
        .start = start,
        .edges = edges,
        .min = edges,
        .max = {.at = {LAYOUT_UNIT_MAX, LAYOUT_UNIT_MAX}},
        .content_limits = constraint_space_content_block_limits(sp, s),
        .contained_block = contained,
    };
    for (size_t a = 0; a < 2; a++) {
        if (!sp->ignore_own_bounds.at[a]
            && (!length_value_is_auto(s->min_size.at[a]) || !length_value_is_auto(s->max_size.at[a]))) {
            struct layout_unit_x2 limits = {};
            TRY(constraint_space_border_limits(sp, s, a, edges.at[a], calc, &limits, error));
            metrics.min.at[a] = limits.at[0];
            metrics.max.at[a] = limits.at[1];
        }
        if (sp->fixed.at[a].some) {
            metrics.size.at[a] = (struct layout_unit_option){true, sp->fixed.at[a].value.first};
            metrics.definite.at[a] = sp->fixed.at[a].value.second.value;
        } else if (!sp->ignore_own_size.at[a] && !length_value_is_auto(s->size.at[a])) {
            struct layout_unit_option specified = {};
            TRY(constraint_space_border_size(sp, s, a, s->size.at[a], edges.at[a], calc, &specified, error));
            if (a == 0 && !specified.some && length_value_is_stretch(s->size.at[a])
                && sp->available.at[0].kind == AVAILABLE_DEFINITE) {
                struct layout_unit_option width = {true, sp->available.at[0].definite};
                TRY(resolve_stretch(s, a, width, (struct layout_unit_option){}, edges.at[a], calc, &specified,
                                    error));
            }
            metrics.size.at[a] =
                specified.some
                    ? (struct layout_unit_option){true, geometry_metrics_clamp(&metrics, a, specified.value)}
                    : (struct layout_unit_option){};
            metrics.definite.at[a] = specified.some;
        }
    }
    if (!sp->fixed.at[0].some && constraint_space_needs_intrinsic_inline(sp, s)) {
        // Keep the independent block size until the content range is known.
        metrics.size.at[0] = (struct layout_unit_option){};
        metrics.definite.at[0] = false;
    } else if (s->aspect_ratio.some) {
        TRY(geometry_metrics_apply_aspect_ratio(&metrics, s, sp, error));
    } else {
        geometry_metrics_fill_available_inline(&metrics, sp);
    }
    *out = metrics;
    return true;
}

// geometry.rs:374-376
struct layout_unit geometry_metrics_clamp(const struct geometry_metrics *self, size_t axis,
                                          struct layout_unit border) {
    return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, border, self->max.at[axis]),
                  self->min.at[axis]);
}
