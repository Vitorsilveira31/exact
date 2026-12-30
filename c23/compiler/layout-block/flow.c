// layout/block/src/flow.rs
#include "layout-block.h"

static struct static_position_rect_option flow_static_rectangle(const struct style_box_style *child,
                                                                const struct style_box_style *parent,
                                                                struct layout_unit width);
static bool flow_legacy_alignment(struct grid_alignment alignment, const struct style_box_style *parent);
static enum self_position flow_text_position(enum style_text_align align, enum types_direction direction);
static struct justify flow_block_justify(const struct step_context *ctx, const struct style_box_style *child,
                                         const struct style_box_style *parent);

// flow.rs:75-81
struct self_position_bool_pair_option justify_position(struct justify self) {
    switch (self.kind) {
    case JUSTIFY_NORMAL:
        return (struct self_position_bool_pair_option){};
    case JUSTIFY_LEGACY:
        return (struct self_position_bool_pair_option){true, {self.legacy, true}};
    case JUSTIFY_FIT:
        return (struct self_position_bool_pair_option){true, {self.fit.first, self.fit.second}};
    }
    UNREACHABLE("justify kind");
}

// flow.rs:83-85
bool justify_fits_content(struct justify self) {
    return self.kind == JUSTIFY_FIT;
}

// flow.rs:88-95
// Plain left-to-right placement starts at the margin edge at any width.
bool justify_uses_width(struct justify self, const struct measured_block_frame *f,
                        const struct style_box_style *child, struct writing parent) {
    if (justify_position(self).some || measured_block_frame_rtl_placement(f, parent))
        return true;
    struct size_x2 sides = writing_axis_sides(parent, 0);
    for (size_t i = 0; i < 2; i++)
        if (length_value_is_auto(child->margin.at[sides.at[i]]))
            return true;
    return false;
}

// flow.rs:111-114
const struct flow_alignment ALIGNMENT = {flow_block_justify, flow_static_rectangle};

// The alignment of the inline axis that an edge places a box at.
static enum static_alignment flow_inline_align(enum self_position edge, bool reversed, bool safe,
                                               enum static_alignment current) {
    switch (edge) {
    case SELF_POSITION_CENTER:
        if (!safe)
            return STATIC_ALIGNMENT_CENTER;
        return reversed ? STATIC_ALIGNMENT_SAFE_CENTER_FAR : STATIC_ALIGNMENT_SAFE_CENTER_NEAR;
    case SELF_POSITION_START:
        return current;
    case SELF_POSITION_END:
        if (safe)
            return reversed ? STATIC_ALIGNMENT_SAFE_NEAR : STATIC_ALIGNMENT_SAFE_FAR;
        return reversed ? STATIC_ALIGNMENT_NEAR : STATIC_ALIGNMENT_FAR;
    }
    UNREACHABLE("self position");
}

// flow.rs:116-171
// The inline span is the parent's content box. The block position is a
// point. Only the containing block knows the space on either side of it.
static struct static_position_rect_option flow_static_rectangle(const struct style_box_style *child,
                                                                const struct style_box_style *parent,
                                                                struct layout_unit width) {
    struct writing writing = parent->writing;
    size_t inline_axis = types_writing_mode_is_vertical(writing.mode);
    size_t block_axis = 1 - inline_axis;
    struct grid_alignment resolved = flow_resolved_alignment(child, parent);
    struct self_position_bool_pair_option justify = {};
    if (resolved.kind == GRID_ALIGNMENT_LEFT)
        justify = (struct self_position_bool_pair_option){true, {SELF_POSITION_START, resolved.left.safe}};
    else if (resolved.kind == GRID_ALIGNMENT_RIGHT)
        justify = (struct self_position_bool_pair_option){true, {SELF_POSITION_END, resolved.right.safe}};
    else
        justify = flow_self_position(resolved, inline_axis, writing, child->writing);
    struct self_position_bool_pair_option position =
        flow_self_position(positioned_abspos_self_alignment(child, 1), block_axis, writing, child->writing);
    if (!justify.some && !position.some)
        return (struct static_position_rect_option){};
    // Positions follow the parent. Overflow safety follows the child's own
    // axes and excludes a safe value supplied by justify-items.
    bool inline_safe = !grid_alignment_equal(child->grid_item.justify_self, grid_alignment_default())
                       && justify.some && justify.value.second;
    bool block_safe = position.some && position.value.second;
    if (logical_is_orthogonal(writing, child->writing))
        SWAP(&inline_safe, &block_safe);
    struct bool_x2 reverse = writing_reversed_physical_axes(writing);
    struct static_alignment_x2 align = {};
    for (size_t axis = 0; axis < 2; axis++)
        align.at[axis] = reverse.at[axis] ? STATIC_ALIGNMENT_FAR : STATIC_ALIGNMENT_NEAR;
    if (justify.some)
        align.at[inline_axis] = flow_inline_align(justify.value.first, reverse.at[inline_axis], inline_safe,
                                                  align.at[inline_axis]);
    if (position.some) {
        enum self_position edge = position.value.first;
        if (edge == SELF_POSITION_CENTER)
            align.at[block_axis] =
                block_safe ? STATIC_ALIGNMENT_SAFE_SPACE_CENTER : STATIC_ALIGNMENT_SPACE_CENTER;
        else if (edge == SELF_POSITION_END)
            align.at[block_axis] = block_safe ? STATIC_ALIGNMENT_SAFE_SPACE_END : STATIC_ALIGNMENT_SPACE_END;
        else if (edge == SELF_POSITION_START && block_safe)
            align.at[block_axis] = STATIC_ALIGNMENT_SAFE_SPACE_START;
    }
    struct static_position_rect rect = {
        types_physical_size(writing, (struct layout_unit_x2){{width, LAYOUT_UNIT_ZERO}}),
        align,
    };
    return (struct static_position_rect_option){true, rect};
}

// flow.rs:173-180
struct layout_unit flow_alignment_offset(struct self_position_bool_pair arg0, struct layout_unit spare) {
    if (arg0.second && layout_unit_compare(spare, LAYOUT_UNIT_ZERO) < 0)
        return LAYOUT_UNIT_ZERO;
    switch (arg0.first) {
    case SELF_POSITION_START:
        return LAYOUT_UNIT_ZERO;
    case SELF_POSITION_CENTER:
        return layout_unit_from_raw(layout_unit_raw(spare) / 2);
    case SELF_POSITION_END:
        return spare;
    }
    UNREACHABLE("self position");
}

// flow.rs:187-196
// A frame without alignment rules refuses a box that requests an inline position or a positioned
// box that requests a block-axis position. At `display: contents`, link the parent's rule when
// scanning DOM edges. The wrapper's `float` and `position` have no effect on its children.
bool flow_requests_alignment(const struct style_box_style *child, const struct style_box_style *parent) {
    bool legacy = parent->grid_container.legacy_text_align
                  && (child->display == STYLE_DISPLAY_CONTENTS
                      || (flow_in_flow(child)
                          && flow_legacy_alignment(flow_resolved_alignment(child, parent), parent)));
    return (!child->part.some || child->part.value != BOX_PART_RENDERED_LEGEND)
           && (!geometry_plain_align(child->grid_item.justify_self)
               || !geometry_plain_align(parent->grid_container.justify_items) || legacy
               || (geometry_positioned(child) && !geometry_plain_align(child->grid_item.align_self)));
}

// flow.rs:198-200
bool flow_in_flow(const struct style_box_style *child) {
    return !geometry_positioned(child) && child->float_ == FLOAT_SIDE_NONE;
}

// flow.rs:202-208
static bool flow_legacy_alignment(struct grid_alignment alignment, const struct style_box_style *parent) {
    return parent->grid_container.legacy_text_align && alignment.kind == GRID_ALIGNMENT_STANDARD
           && (alignment.standard == STYLE_ALIGN_SELF_AUTO || alignment.standard == STYLE_ALIGN_SELF_NORMAL);
}

// flow.rs:210-217
static enum self_position flow_text_position(enum style_text_align align, enum types_direction direction) {
    switch (align) {
    case STYLE_TEXT_ALIGN_CENTER:
        return SELF_POSITION_CENTER;
    case STYLE_TEXT_ALIGN_RIGHT:
        if (direction == TYPES_DIRECTION_LTR)
            return SELF_POSITION_END;
        break;
    case STYLE_TEXT_ALIGN_LEFT:
        if (direction == TYPES_DIRECTION_RTL)
            return SELF_POSITION_END;
        break;
    default:
        break;
    }
    return SELF_POSITION_START;
}

// flow.rs:219-237
static struct justify flow_block_justify(const struct step_context *ctx, const struct style_box_style *child,
                                         const struct style_box_style *parent) {
    if (!flow_in_flow(child))
        return (struct justify){};
    struct grid_alignment alignment = flow_resolved_alignment(child, parent);
    if (flow_legacy_alignment(alignment, parent)) {
        enum style_text_align text_align = ctx->tree->text_style(ctx->tree->self, ctx->node)->text_align;
        return (struct justify){.kind = JUSTIFY_LEGACY,
                                .legacy = flow_text_position(text_align, parent->writing.direction)};
    }
    struct self_position_bool_pair_option position = flow_self_position(
        alignment, types_writing_mode_is_vertical(parent->writing.mode), parent->writing, child->writing);
    if (!position.some)
        return (struct justify){};
    return (struct justify){.kind = JUSTIFY_FIT, .fit = {position.value.first, position.value.second}};
}

// The edge that an aligned value of `Standard`, `Safe` or `Unsafe` places a box at, if any.
static bool flow_align_self_edge(enum style_align_self a, enum self_position *edge) {
    switch (a) {
    case STYLE_ALIGN_SELF_START:
    case STYLE_ALIGN_SELF_FLEX_START:
    case STYLE_ALIGN_SELF_BASELINE:
        *edge = SELF_POSITION_START;
        return true;
    case STYLE_ALIGN_SELF_END:
    case STYLE_ALIGN_SELF_FLEX_END:
    case STYLE_ALIGN_SELF_LAST_BASELINE:
        *edge = SELF_POSITION_END;
        return true;
    case STYLE_ALIGN_SELF_CENTER:
        *edge = SELF_POSITION_CENTER;
        return true;
    default:
        return false;
    }
}

// flow.rs:239-266
struct self_position_bool_pair_option flow_self_position(struct grid_alignment alignment, size_t physical,
                                                         struct writing parent, struct writing child) {
    bool parent_rev = writing_reversed_physical_axes(parent).at[physical];
    bool child_rev = writing_reversed_physical_axes(child).at[physical];
    bool same = parent_rev == child_rev;
    switch (alignment.kind) {
    case GRID_ALIGNMENT_STANDARD:
    case GRID_ALIGNMENT_SAFE:
    case GRID_ALIGNMENT_UNSAFE: {
        enum style_align_self a = alignment.kind == GRID_ALIGNMENT_SAFE     ? alignment.safe
                                  : alignment.kind == GRID_ALIGNMENT_UNSAFE ? alignment.unsafe
                                                                            : alignment.standard;
        enum self_position edge;
        if (!flow_align_self_edge(a, &edge))
            return (struct self_position_bool_pair_option){};
        return (struct self_position_bool_pair_option){true, {edge, alignment.kind == GRID_ALIGNMENT_SAFE}};
    }
    case GRID_ALIGNMENT_SELF_START:
        return (struct self_position_bool_pair_option){
            true, {same ? SELF_POSITION_START : SELF_POSITION_END, alignment.self_start.safe}};
    case GRID_ALIGNMENT_SELF_END:
        return (struct self_position_bool_pair_option){
            true, {same ? SELF_POSITION_END : SELF_POSITION_START, alignment.self_end.safe}};
    case GRID_ALIGNMENT_LEFT:
        return (struct self_position_bool_pair_option){
            true, {parent_rev ? SELF_POSITION_END : SELF_POSITION_START, alignment.left.safe}};
    case GRID_ALIGNMENT_RIGHT:
        return (struct self_position_bool_pair_option){
            true, {parent_rev ? SELF_POSITION_START : SELF_POSITION_END, alignment.right.safe}};
    }
    UNREACHABLE("grid alignment kind");
}

// flow.rs:267-274
struct grid_alignment flow_resolved_alignment(const struct style_box_style *child,
                                              const struct style_box_style *parent) {
    struct grid_alignment own = child->grid_item.justify_self;
    if (own.kind == GRID_ALIGNMENT_STANDARD && own.standard == STYLE_ALIGN_SELF_AUTO)
        return parent->grid_container.justify_items;
    return own;
}

// flow.rs:279-283
// Whether a block carries an alignment: its own or its parent's inline alignment, a block-axis
// `align-self` or a `text-align` other than start. Read only by a development frame that leaves
// out the rule that such a block's margins adjoin as any block's do.
bool flow_aligned(const struct style_box_style *s, const struct style_text_style *text,
                  struct justify justify) {
    return justify_position(justify).some || !geometry_plain_align(s->grid_item.align_self)
           || text->text_align != STYLE_TEXT_ALIGN_START;
}

// flow.rs:284-286
bool flow_has_children(const struct step_context *ctx, struct node_key node) {
    return ctx->tree->children(ctx->tree->self, node).count != 0
           || ctx->tree->text(ctx->tree->self, node).length != 0;
}

// flow.rs:288-290
bool measured_block_frame_rtl_placement(const struct measured_block_frame *self, struct writing writing) {
    return writing.direction == TYPES_DIRECTION_RTL
           && measured_block_frame_applies(self,
                                           (struct block_rule){.kind = BLOCK_RULE_RIGHT_TO_LEFT_PLACEMENT});
}

// flow.rs:292-294
bool measured_block_frame_margin_probe(const struct measured_block_frame *self) {
    return self->space.leading_margin_only && self->kind == QUESTION_TAG_MEASURE;
}

// flow.rs:295-297
bool measured_block_frame_hypothetical(const struct measured_block_frame *self) {
    return measured_block_frame_margin_probe(self) && !self->space.bfc_offset.some;
}

// flow.rs:300-457
bool layout_block_flow_child_new(struct measured_block_frame *f, const struct step_context *ctx,
                                 struct node_key node, struct layout_block_flow_child *out,
                                 enum unit_diagnostic *error) {
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, node);
    struct constraint_space space = measured_block_frame_child_space(f, ctx, node);
    const struct style_box_style *parent_style = ctx->tree->style(ctx->tree->self, ctx->node);
    struct writing parent_writing = parent_style->writing;
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_sides m = {};
    TRY(geometry_block_margins(s, constraint_space_padding_basis(&space), calc, &m, error));
    struct logical_margins lm = logical_margins_from_physical(parent_writing, m);
    bool is_float = s->float_ != FLOAT_SIDE_NONE;
    struct margin_strut strut = {};
    if (!is_float)
        strut = geometry_margin(f->pending, lm.block_start);
    struct layout_unit base = measured_block_frame_cursor(f);
    // A float's margins do not collapse, but it starts after the margin before it.
    struct margin_strut before = is_float ? f->pending : strut;
    struct layout_unit y = f->adjoins ? base : layout_unit_add_add(base, geometry_sum(before));
    struct justify justify = {};
    if (s->part.some && s->part.value == BOX_PART_RENDERED_LEGEND) {
        // Only unprefixed left, right and center move the rendered
        // legend. Its justify-self and the fieldset's justify-items
        // have no effect (LLP 1186.000 S4.4).
        enum self_position edge =
            s->grid_container.legacy_text_align
                ? SELF_POSITION_START
                : flow_text_position(ctx->tree->text_style(ctx->tree->self, node)->text_align,
                                     parent_writing.direction);
        justify = (struct justify){.kind = JUSTIFY_FIT, .fit = {edge, true}};
    } else if (f->justify) {
        justify = f->justify->block(ctx, s, parent_style);
    }
    bool orthogonal = space.orthogonal_flow;
    size_t block = !orthogonal;
    if (!is_float && !f->separate && style_box_style_uses_stretch(s, block))
        space.stretch_fit.at[block] = geometry_metrics_flow_block_fit(
            &f->metrics, space.percent_basis.at[block], lm.block_start, lm.block_end);
    // Replaced elements, orthogonal flows, and measured controls have an independent flow box.
    bool bfc =
        geometry_separate(s) || orthogonal || ctx->tree->has_measured_leaf(ctx->tree->self, node)
        || (!measured_block_frame_applies(f, (struct block_rule){.kind = BLOCK_RULE_ALIGNED_BLOCK_MARGINS})
            && flow_aligned(s, ctx->tree->text_style(ctx->tree->self, node), justify));
    space.new_formatting_context = bfc;
    if (!bfc)
        space.clearance_floor = f->space.clearance_floor;
    // A replaced box fits itself: without a natural size it takes the offer.
    bool shrink = is_float || (justify_fits_content(justify) && !leaf_sizing_is_replaced(s->leaf_sizing));
    bool band =
        bfc && !is_float && measured_block_frame_rects(f).count != 0 && style_box_style_uses_stretch(s, 0);
    bool automatic = !orthogonal && length_value_is_auto(s->size.at[0]);
    bool stretch = automatic && !shrink
                   && (band || style_box_style_has_intrinsic_bounds(s, 0) || s->aspect_ratio.some
                       || leaf_sizing_is_replaced(s->leaf_sizing))
                   && grid_alignment_equal(flow_resolved_alignment(s, parent_style),
                                           (struct grid_alignment){.kind = GRID_ALIGNMENT_STANDARD,
                                                                   .standard = STYLE_ALIGN_SELF_STRETCH});
    if (automatic && (style_box_style_has_intrinsic_bounds(s, 0) || band)) {
        if (shrink)
            space.auto_inline = AUTO_INLINE_FIT_CONTENT;
        else if (stretch)
            space.auto_inline = AUTO_INLINE_STRETCH;
    }
    // An orthogonal child or one with intrinsic keywords fits its own
    // limits. Its raw content size cannot rule out a float band.
    bool need_metrics = (shrink || (bfc && measured_block_frame_rects(f).count != 0)) && !orthogonal
                        && !style_box_style_uses_intrinsic_keyword(s, 0);
    struct layout_unit required;
    struct flow_inline_fit inline_fit;
    struct layout_unit_x2 inline_limits;
    struct layout_unit probe_height;
    if (stretch && (!style_box_style_has_intrinsic_bounds(s, 0) || leaf_sizing_is_replaced(s->leaf_sizing))) {
        // Explicit alignment fills the band before ratio transfer. A stretch
        // minimum takes the whole offer even when a maximum is smaller.
        struct layout_unit_x2 box = {};
        TRY(resolve_box_edges(s, constraint_space_padding_basis(&space), calc, &box, error));
        struct layout_unit edges = box.at[0];
        struct layout_unit_x2 limits = {};
        TRY(constraint_space_border_limits(&space, s, 0, edges, calc, &limits, error));
        if (length_value_is_stretch(s->min_size.at[0]))
            limits = (struct layout_unit_x2){{edges, LAYOUT_UNIT_MAX}};
        else if (length_value_is_stretch(s->max_size.at[0]))
            limits.at[1] = LAYOUT_UNIT_MAX;
        required = limits.at[0];
        inline_fit = (struct flow_inline_fit){.kind = FLOW_INLINE_FIT_STRETCH};
        inline_limits = limits;
        probe_height = LAYOUT_UNIT_ZERO;
    } else if (!bfc && space.stretch_fit.at[1].some
               && (!layout_unit_equal(lm.block_start, LAYOUT_UNIT_ZERO)
                   || !layout_unit_equal(lm.block_end, LAYOUT_UNIT_ZERO))
               && s->aspect_ratio.some && length_value_is_auto_or_intrinsic(s->size.at[0])
               && justify_uses_width(justify, f, s, parent_writing)) {
        required = LAYOUT_UNIT_ZERO;
        inline_fit = (struct flow_inline_fit){.kind = FLOW_INLINE_FIT_MEASURE_ALIGNMENT};
        inline_limits = (struct layout_unit_x2){{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_MAX}};
        probe_height = LAYOUT_UNIT_ZERO;
    } else if (need_metrics) {
        struct constraint_space measure = constraint_space_clone(&space);
        measure.available.at[0] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
        bool fit_band = band && space.auto_inline == AUTO_INLINE_FIT_CONTENT;
        if (band) {
            // An aligned box needs its content range before the band
            // supplies a maximum. Only an independent minimum can reject it.
            bool unbounded = fit_band && !length_value_is_stretch(s->min_size.at[0]);
            measure.stretch_fit.at[0] =
                (struct layout_unit_option){true, unbounded ? LAYOUT_UNIT_MAX : LAYOUT_UNIT_ZERO};
        }
        struct geometry_metrics metrics = {};
        TRY(geometry_metrics_new(s, &measure, calc, &metrics, error));
        struct flow_inline_fit fit = {};
        if (!shrink) {
            fit.kind = FLOW_INLINE_FIT_CHILD;
        } else if (!is_float && metrics.grows.at[0]
                   && (flow_has_children(ctx, node) || ctx->tree->has_measured_leaf(ctx->tree->self, node))) {
            fit = (struct flow_inline_fit){.kind = FLOW_INLINE_FIT_MEASURE, .measure = metrics.size.at[1]};
        } else if (metrics.size.at[0].some && (!fit_band || !metrics.grows.at[0])) {
            fit = (struct flow_inline_fit){.kind = FLOW_INLINE_FIT_FIT_CONTENT,
                                           .fit_content = metrics.size.at[0].value};
        } else {
            fit = (struct flow_inline_fit){.kind = FLOW_INLINE_FIT_MEASURE, .measure = {}};
        }
        required = metrics.size.at[0].some ? metrics.size.at[0].value : metrics.min.at[0];
        inline_fit = fit;
        inline_limits = (struct layout_unit_x2){{geometry_metrics_clamp(&metrics, 0, LAYOUT_UNIT_MIN),
                                                 geometry_metrics_clamp(&metrics, 0, LAYOUT_UNIT_MAX)}};
        probe_height = metrics.size.at[1].some ? metrics.size.at[1].value : LAYOUT_UNIT_ZERO;
    } else {
        required = LAYOUT_UNIT_ZERO;
        inline_fit = (struct flow_inline_fit){.kind = FLOW_INLINE_FIT_CHILD};
        inline_limits = (struct layout_unit_x2){{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_MAX}};
        probe_height = LAYOUT_UNIT_ZERO;
    }
    if (f->extras && f->extras->float_index)
        f->extras->float_index->search = (struct gap_search){};
    struct layout_block_flow_child child = layout_block_flow_child_default();
    child.node = node;
    child.space = space;
    child.m = m;
    child.strut = strut;
    child.bfc = bfc;
    child.float_ = is_float;
    child.base = base;
    child.y = y;
    child.required = required;
    child.inline_fit = inline_fit;
    child.inline_limits = inline_limits;
    child.probe_height = probe_height;
    child.justify = justify;
    if (child.inline_fit.kind == FLOW_INLINE_FIT_MEASURE_ALIGNMENT && !flow_has_children(ctx, node))
        TRY(layout_block_flow_child_align_ratio(&child, ctx, (struct min_max_sizes_option){}, error));
    *out = child;
    return true;
}
