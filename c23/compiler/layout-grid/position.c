// layout/grid/src/position.rs
#include "layout-grid.h"

// position.rs:7-7
const struct layout_unit POSITION_ZERO = {.value = 0};

static struct layout_unit position_or_zero(struct layout_unit_option option) {
    return option.some ? option.value : (struct layout_unit){};
}

// position.rs:29-32
struct layout_unit position_axis_available(struct position_axis self) {
    struct layout_unit start = position_or_zero(self.inset.at[0]);
    struct layout_unit end = position_or_zero(self.inset.at[1]);
    return positioned_inset_modified_axis(self.bounds, start, end, false).second;
}

// position.rs:34-73
struct layout_unit position_axis_offset(struct position_axis self, size_t axis, struct layout_unit extent) {
    struct layout_unit before = position_or_zero(self.margin.at[0]);
    struct layout_unit after = position_or_zero(self.margin.at[1]);
    if (self.inset.at[0].some && self.inset.at[1].some) {
        struct layout_unit lo = self.inset.at[0].value;
        struct layout_unit free = layout_unit_sub_sub(
            layout_unit_sub_sub(layout_unit_sub_sub(position_axis_available(self), before), after), extent);
        bool margin_start = self.margin.at[0].some, margin_end = self.margin.at[1].some;
        struct layout_unit shift = POSITION_ZERO;
        if (!margin_start && !margin_end) {
            if (axis == 1 || layout_unit_compare(free, POSITION_ZERO) >= 0)
                shift = positioned_abspos_margin_share(free, self.start_is_child_end);
        } else if (!margin_start && margin_end) {
            shift = free;
        } else if (margin_start && margin_end) {
            if (self.safe && layout_unit_compare(free, POSITION_ZERO) < 0)
                return layout_unit_add_add(layout_unit_add_add(self.origin, lo), before);
            switch (self.align) {
            case STYLE_ALIGN_SELF_END:
            case STYLE_ALIGN_SELF_FLEX_END:
            case STYLE_ALIGN_SELF_LAST_BASELINE:
                shift = free;
                break;
            case STYLE_ALIGN_SELF_CENTER:
                shift = layout_unit_from_raw(layout_unit_raw(free) / 2);
                break;
            default:
                shift = POSITION_ZERO;
                break;
            }
            struct layout_unit hi =
                layout_unit_sub_sub(layout_unit_sub_sub(self.bounds, lo), position_axis_available(self));
            struct layout_unit_x2 outside = {
                {layout_unit_add_add(lo, self.beyond.at[0]), layout_unit_add_add(hi, self.beyond.at[1])}};
            shift =
                positioned_abspos_overflow_shift(self.authored, shift, free, outside, false, self.scrolls);
        }
        return layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(self.origin, lo), before), shift);
    }
    if (self.inset.at[0].some) {
        struct layout_unit lo = self.inset.at[0].value;
        return layout_unit_add_add(layout_unit_add_add(self.origin, lo), before);
    }
    if (self.inset.at[1].some) {
        struct layout_unit hi = self.inset.at[1].value;
        return layout_unit_sub_sub(
            layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_add_add(self.origin, self.bounds), hi),
                                extent),
            after);
    }
    return self.static_start;
}

// position.rs:91-251
bool positioned_new(const struct step_context *ctx, const struct box_geometry *parent,
                    struct layout_unit_x2 size, struct node_key node, struct out_of_flow_option inherited,
                    bool establishes, struct layout_unit_option_x2_x2 track_edges, struct positioned *out,
                    enum unit_diagnostic *error) {
    const struct style_box_style *container = ctx->tree->style(ctx->tree->self, ctx->node);
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct positioning_container_option cb =
        inherited.some ? inherited.value.containing_block : (struct positioning_container_option){};

    struct writing writing;
    struct layout_point parent_offset;
    struct layout_unit_x2_x2 borders;
    if (cb.some) {
        struct layout_rect r = cb.value.padding_box;
        writing = cb.value.writing;
        size = types_logical_size(writing, (struct layout_size){r.width, r.height});
        parent_offset = (struct layout_point){r.x, r.y};
        borders = (struct layout_unit_x2_x2){};
    } else {
        writing = parent->writing;
        parent_offset = (struct layout_point){};
        borders = geometry_logical_sides(parent->writing, parent->border);
    }
    struct layout_sides cl_sides = cb.some ? (struct layout_sides){} : container->absolute_clearance;
    struct layout_unit_x2_x2 cl_logical = geometry_logical_sides(writing, cl_sides);
    struct layout_unit_x2_x2 outer;
    for (size_t a = 0; a < 2; a++) {
        struct layout_unit start = layout_unit_add_add(borders.at[a].at[0], cl_logical.at[a].at[0]);
        struct layout_unit end =
            layout_unit_sub_sub(layout_unit_sub_sub(size.at[a], borders.at[a].at[1]), cl_logical.at[a].at[1]);
        outer.at[a] = (struct layout_unit_x2){{start, end}};
    }
    struct layout_unit_x2 origins, ends, bounds;
    for (size_t a = 0; a < 2; a++) {
        origins.at[a] = track_edges.at[a].at[0].some ? track_edges.at[a].at[0].value : outer.at[a].at[0];
        ends.at[a] = track_edges.at[a].at[1].some ? track_edges.at[a].at[1].value : outer.at[a].at[1];
    }
    for (size_t a = 0; a < 2; a++)
        bounds.at[a] =
            MAX_OF(layout_unit_compare, layout_unit_sub_sub(ends.at[a], origins.at[a]), POSITION_ZERO);
    struct layout_size physical_bounds = types_physical_size(writing, bounds);
    struct layout_point area = geometry_physical_offset(
        writing, size, bounds,
        (struct i64_x2){{layout_unit_raw(origins.at[0]), layout_unit_raw(origins.at[1])}});
    struct positioning_container containing;
    containing.padding_box = (struct layout_rect){
        .x = layout_unit_add_add(area.x, parent_offset.x),
        .y = layout_unit_add_add(area.y, parent_offset.y),
        .width = physical_bounds.width,
        .height = physical_bounds.height,
    };
    containing.writing = writing;
    containing.scrolls = cb.some ? cb.value.scrolls : style_box_style_scrolls_to_low_edge(container);

    // An explicit grid line replaces the padding edge on that side.
    struct layout_unit_x4 clearance = {};
    if (style->inset_credit != 0 && writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB) {
        for (size_t axis = 0; axis < 2; axis++) {
            struct size_x2 sides = writing_logical_sides(writing, axis);
            for (size_t edge = 0; edge < 2; edge++)
                if (!track_edges.at[axis].at[edge].some)
                    clearance.at[sides.at[edge]] = cl_logical.at[axis].at[edge];
        }
    }
    struct layout_unit_option_x4 phys_insets;
    TRY(style_box_style_positioned_insets(style, containing.padding_box, clearance, calc, &phys_insets,
                                          error));
    struct layout_unit_option_x2_x2 inset = geometry_logical_edges_layout_unit_option(writing, phys_insets);
    bool orthogonal =
        types_writing_mode_is_vertical(writing.mode) != types_writing_mode_is_vertical(style->writing.mode);
    struct layout_unit inline_basis = bounds.at[orthogonal];
    struct positioned_margins margins;
    TRY(style_box_style_positioned_margins(style, bounds.at[0], inline_basis, calc, &margins, error));
    struct layout_unit_x4 placement;
    for (size_t i = 0; i < 4; i++)
        placement.at[i] = position_or_zero(margins.placement.at[i]);
    struct layout_sides physical_margins = types_physical_sides(placement);
    struct layout_unit_option_x2_x2 margin =
        geometry_logical_edges_layout_unit_option(writing, margins.placement);
    struct layout_unit_x2_x2 sizing = geometry_logical_edges_layout_unit(writing, margins.sizing);

    struct position_axis_x2 axes;
    for (size_t axis = 0; axis < 2; axis++) {
        struct style_align_self_bool_pair alignment;
        if (!inset.at[axis].at[0].some && !inset.at[axis].at[1].some && !inherited.some)
            alignment = geometry_item_alignment(container, style, axis);
        else
            alignment = style_resolve_alignment(positioned_abspos_self_alignment(style, axis),
                                                STYLE_ALIGN_SELF_NORMAL, axis, writing, style->writing);
        // CSS Position 3 §3.5.2: a grid that establishes the containing block also supplies the
        // positioned grid area's static rectangle.
        bool static_grid_area = establishes && !inherited.some;
        size_t physical = axis ^ (size_t)types_writing_mode_is_vertical(writing.mode);
        struct bool_x2 reversed = writing_reversed_physical_axes(writing);
        struct bool_x2 child_reversed = writing_reversed_physical_axes(style->writing);
        struct bool_option scrolls = {};
        if (containing.scrolls.some)
            scrolls =
                (struct bool_option){true, containing.scrolls.value.at[physical] != reversed.at[physical]};
        axes.at[axis] = (struct position_axis){
            .scrolls = scrolls,
            .start_is_child_end = reversed.at[physical] != child_reversed.at[physical],
            .bounds = bounds.at[axis],
            .origin = origins.at[axis],
            .beyond = {{layout_unit_sub_sub(origins.at[axis], outer.at[axis].at[0]),
                        layout_unit_sub_sub(outer.at[axis].at[1], ends.at[axis])}},
            .inset = inset.at[axis],
            .margin = margin.at[axis],
            .static_start = static_grid_area ? origins.at[axis] : parent->start.at[axis],
            .static_size = static_grid_area ? bounds.at[axis]
                                            : layout_unit_sub_sub(size.at[axis], parent->edges.at[axis]),
            .align = alignment.first,
            .safe = alignment.second,
            .authored = positioned_abspos_self_alignment(style, axis),
        };
    }

    struct constraint_space space = constraint_space_default();
    space.writing = style->writing;
    space.orthogonal_flow = orthogonal;
    for (size_t axis = 0; axis < 2; axis++)
        space.percent_basis.at[axis] =
            (struct layout_unit_option){true, bounds.at[axis ^ (size_t)orthogonal]};
    space.env = parent->env;
    space.new_formatting_context = true;

    struct positioned_axis_x2 offers;
    for (size_t child_axis = 0; child_axis < 2; child_axis++) {
        size_t grid_axis = child_axis ^ (size_t)orthogonal;
        struct position_axis a = axes.at[grid_axis];
        struct layout_unit available = position_axis_available(a);
        if (inherited.some && !a.inset.at[0].some && !a.inset.at[1].some) {
            // A forwarded box with both insets automatic fits the space its static position, or its
            // static rectangle, leaves in the containing block (CSS Position 3 §4, CSS Flexbox 1 §4.1).
            size_t physical_axis = grid_axis ^ (size_t)types_writing_mode_is_vertical(writing.mode);
            struct layout_rect r = containing.padding_box;
            struct layout_unit origin = physical_axis ? r.y : r.x;
            struct layout_unit bound = physical_axis ? r.height : r.width;
            available = out_of_flow_static_offer(inherited.value, physical_axis, origin, bound);
        }
        bool opposed = a.inset.at[0].some && a.inset.at[1].some;
        offers.at[child_axis] = positioned_axis_new(available, sizing.at[grid_axis], opposed,
                                                    positioned_abspos_self_alignment(style, grid_axis));
    }

    struct positioned_fit fit;
    TRY(constraint_space_size_positioned(space, style, offers, calc, &fit, error));
    *out = (struct positioned){
        .node = node,
        .fit = fit,
        .axes = axes,
        .writing = writing,
        .parent_size = size,
        .parent_offset = parent_offset,
        .physical_margins = physical_margins,
        .inherited = inherited,
        .containing = containing,
    };
    return true;
}

// position.rs:259-291
struct out_of_flow positioned_static_entry(const struct positioned *self) {
    struct layout_unit_x2 size, start_raw;
    for (size_t axis = 0; axis < 2; axis++) {
        size.at[axis] = self->axes.at[axis].static_size;
        start_raw.at[axis] = self->axes.at[axis].static_start;
    }
    struct i64_x2 start = {{layout_unit_raw(start_raw.at[0]), layout_unit_raw(start_raw.at[1])}};
    size_t inline_axis = self->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB;
    struct bool_x2 reversed = writing_reversed_physical_axes(self->writing);
    struct static_alignment_x2 align = {};
    for (size_t axis = 0; axis < 2; axis++) {
        const struct position_axis *a = &self->axes.at[axis];
        size_t physical = axis ^ inline_axis;
        enum static_alignment alignment;
        switch (a->align) {
        case STYLE_ALIGN_SELF_END:
        case STYLE_ALIGN_SELF_FLEX_END:
        case STYLE_ALIGN_SELF_LAST_BASELINE:
            alignment = a->safe ? STATIC_ALIGNMENT_SAFE_SPACE_END : STATIC_ALIGNMENT_SPACE_END;
            break;
        case STYLE_ALIGN_SELF_CENTER:
            alignment = a->safe ? STATIC_ALIGNMENT_SAFE_SPACE_CENTER : STATIC_ALIGNMENT_SPACE_CENTER;
            break;
        case STYLE_ALIGN_SELF_START:
        case STYLE_ALIGN_SELF_FLEX_START:
            if (a->safe) {
                alignment = STATIC_ALIGNMENT_SAFE_SPACE_START;
                break;
            }
            alignment = reversed.at[physical] ? STATIC_ALIGNMENT_FAR : STATIC_ALIGNMENT_NEAR;
            break;
        default:
            alignment = reversed.at[physical] ? STATIC_ALIGNMENT_FAR : STATIC_ALIGNMENT_NEAR;
            break;
        }
        align.at[physical] = alignment;
    }
    return (struct out_of_flow){
        .node = self->node,
        .static_position = geometry_physical_offset(self->writing, self->parent_size, size, start),
        .static_writing = self->writing,
        .containing_block = {},
        .static_rect = {true, {.size = types_physical_size(self->writing, size), .align = align}},
    };
}

// position.rs:293-316
struct layout_point positioned_offset(const struct positioned *self, struct layout_size physical) {
    struct layout_unit_x2 size = types_logical_size(self->writing, physical);
    struct i64_x2 offset;
    for (size_t axis = 0; axis < 2; axis++)
        offset.at[axis] = layout_unit_raw(position_axis_offset(self->axes.at[axis], axis, size.at[axis]));
    struct layout_point p = geometry_physical_offset(self->writing, self->parent_size, size, offset);
    p.x = layout_unit_add_add(p.x, self->parent_offset.x);
    p.y = layout_unit_add_add(p.y, self->parent_offset.y);
    // A static position is resolved in the containing block by one rule (`OutOfFlow::static_offset`),
    // whichever box exported it: this grid's own child states its entry here.
    struct out_of_flow entry = self->inherited.some ? self->inherited.value : positioned_static_entry(self);
    size_t inline_axis = self->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB;
    struct layout_sides margins = self->physical_margins;
    for (size_t axis = 0; axis < 2; axis++) {
        const struct position_axis *a = &self->axes.at[axis];
        if (a->inset.at[0].some || a->inset.at[1].some)
            continue;
        if ((axis ^ inline_axis) == 0)
            p.x = out_of_flow_static_offset(entry, 0, physical.width, margins, self->containing);
        else
            p.y = out_of_flow_static_offset(entry, 1, physical.height, margins, self->containing);
    }
    return p;
}
