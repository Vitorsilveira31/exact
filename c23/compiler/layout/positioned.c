// layout/api/src/positioned.rs
#include "layout.h"

static bool grid_alignment_limits_overflow(struct grid_alignment self);
static struct layout_unit positioned_room(struct layout_unit available, struct layout_unit_x2 arg1);

// positioned.rs:8-8
const struct layout_unit POSITIONED_Z = {.value = 0};

// An `Option<LayoutUnit>` as its value, or zero when it is absent (`unwrap_or_default`).
static struct layout_unit positioned_unit_or_zero(struct layout_unit_option value) {
    return value.some ? value.value : (struct layout_unit){};
}

// The shift of one axis. `far` is measured from the far edge, and a reversed axis prefers it.
static struct layout_unit positioned_axis_shift(bool reversed, struct layout_unit_option near,
                                                struct layout_unit_option far) {
    if (far.some)
        far = (struct layout_unit_option){true, layout_unit_sub_sub(POSITIONED_Z, far.value)};
    struct layout_unit_option picked;
    if (reversed)
        picked = far.some ? far : near;
    else
        picked = near.some ? near : far;
    return picked.some ? picked.value : POSITIONED_Z;
}

// positioned.rs:12-34
bool positioned_relative_offset(struct length_value_x4 inset, struct layout_unit_option_x2 basis,
                                struct writing writing, const struct calc_table *calc,
                                struct layout_point *out, enum unit_diagnostic *error) {
    struct layout_unit_option width = basis.at[0];
    struct layout_unit_option height = basis.at[1];
    if (writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB) {
        width = basis.at[1];
        height = basis.at[0];
    }
    struct layout_unit_option_x4 physical_basis = {{height, width, height, width}};
    struct layout_unit_option_x4 edges;
    TRY(resolve_lengths_4(inset, physical_basis, calc, &edges, error));
    // The edges are top, right, bottom and left.
    struct bool_x2 reverse = writing_reversed_physical_axes(writing);
    struct layout_point point = {
        .x = positioned_axis_shift(reverse.at[0], edges.at[3], edges.at[1]),
        .y = positioned_axis_shift(reverse.at[1], edges.at[0], edges.at[2]),
    };
    *out = point;
    return true;
}

// positioned.rs:37-45
struct grid_alignment positioned_abspos_self_alignment(const struct style_box_style *style, size_t axis) {
    if (axis == 0)
        return style->grid_item.justify_self;
    if (!grid_alignment_equal(style->grid_item.align_self, grid_alignment_default()))
        return style->grid_item.align_self;
    return (struct grid_alignment){.kind = GRID_ALIGNMENT_STANDARD, .standard = style->align_self};
}

// positioned.rs:49-52
struct layout_unit_layout_unit_pair positioned_inset_modified_axis(struct layout_unit bound,
                                                                   struct layout_unit lo,
                                                                   struct layout_unit hi, bool reverse) {
    if (reverse)
        lo = MIN_OF(layout_unit_compare, lo, layout_unit_sub_sub(bound, hi));
    struct layout_unit extent = layout_unit_sub_sub(layout_unit_sub_sub(bound, lo), hi);
    return (struct layout_unit_layout_unit_pair){lo, MAX_OF(layout_unit_compare, extent, POSITIONED_Z)};
}

// positioned.rs:57-68
// Whether an absolute box that overflows the space between its insets moves back towards its
// containing block: any alignment but `normal`, unless it is `safe` or `unsafe`.
static bool grid_alignment_limits_overflow(struct grid_alignment self) {
    switch (self.kind) {
    case GRID_ALIGNMENT_STANDARD:
        return self.standard != STYLE_ALIGN_SELF_AUTO && self.standard != STYLE_ALIGN_SELF_NORMAL;
    case GRID_ALIGNMENT_SAFE:
    case GRID_ALIGNMENT_UNSAFE:
        return false;
    case GRID_ALIGNMENT_SELF_START:
        return !self.self_start.safe;
    case GRID_ALIGNMENT_SELF_END:
        return !self.self_end.safe;
    case GRID_ALIGNMENT_LEFT:
        return !self.left.safe;
    case GRID_ALIGNMENT_RIGHT:
        return !self.right.safe;
    }
    UNREACHABLE("grid alignment kind");
}

// The shift raised to the lowest position `first` when that bound applies.
static struct layout_unit abspos_at_least(struct layout_unit shift, bool has_first,
                                          struct layout_unit first) {
    return has_first ? MAX_OF(layout_unit_compare, shift, first) : shift;
}

// The shift lowered to the highest position `last` when that bound applies.
static struct layout_unit abspos_at_most(struct layout_unit shift, bool has_last, struct layout_unit last) {
    return has_last ? MIN_OF(layout_unit_compare, shift, last) : shift;
}

// positioned.rs:76-96
struct layout_unit positioned_abspos_overflow_shift(struct grid_alignment align, struct layout_unit shift,
                                                    struct layout_unit spare, struct layout_unit_x2 arg3,
                                                    bool reverse, struct bool_option scrolls) {
    struct layout_unit lo = arg3.at[0];
    struct layout_unit hi = arg3.at[1];
    if (layout_unit_compare(spare, POSITIONED_Z) >= 0 || !grid_alignment_limits_overflow(align))
        return shift;
    bool has_first = !scrolls.some || !scrolls.value;
    bool has_last = !scrolls.some || scrolls.value;
    struct layout_unit first = layout_unit_sub_sub(MIN_OF(layout_unit_compare, lo, POSITIONED_Z), lo);
    struct layout_unit last =
        layout_unit_sub_sub(spare, layout_unit_sub_sub(MIN_OF(layout_unit_compare, hi, POSITIONED_Z), hi));
    if (reverse)
        return abspos_at_most(abspos_at_least(shift, has_first, first), has_last, last);
    return abspos_at_least(abspos_at_most(shift, has_last, last), has_first, first);
}

// positioned.rs:101-108
struct layout_unit positioned_abspos_margin_share(struct layout_unit space, bool child_end) {
    struct layout_unit start = layout_unit_from_raw(layout_unit_raw(space) / 2);
    return child_end ? layout_unit_sub_sub(space, start) : start;
}

// positioned.rs:117-119
bool style_box_style_contains_positioned(const struct style_box_style *self, enum style_position child) {
    return self->contains_fixed || (child != STYLE_POSITION_FIXED && self->position != STYLE_POSITION_STATIC);
}

// One axis of an absolute box that a stretch or the automatic alignment can size directly.
static bool abspos_axis_sizes_simply(const struct style_box_style *self, size_t axis) {
    struct grid_alignment alignment = positioned_abspos_self_alignment(self, axis);
    if (alignment.kind != GRID_ALIGNMENT_STANDARD)
        return false;
    if (alignment.standard == STYLE_ALIGN_SELF_AUTO || alignment.standard == STYLE_ALIGN_SELF_NORMAL)
        return true;
    if (alignment.standard != STYLE_ALIGN_SELF_STRETCH)
        return false;
    // Between two insets, a stretched box can overflow and move.
    size_t low = axis == 0 ? 3 : 0;
    size_t high = axis == 0 ? 1 : 2;
    return length_value_is_auto(self->inset.at[low]) || length_value_is_auto(self->inset.at[high]);
}

// positioned.rs:123-136
bool style_box_style_has_simple_absolute_sizing(const struct style_box_style *self) {
    if (!style_box_style_is_simple_absolute_but_for_alignment(self))
        return false;
    for (size_t axis = 0; axis < 2; axis++) {
        if (!abspos_axis_sizes_simply(self, axis))
            return false;
    }
    return true;
}

// positioned.rs:140-146
bool style_box_style_is_simple_absolute_but_for_alignment(const struct style_box_style *self) {
    if (self->position != STYLE_POSITION_ABSOLUTE || !writing_equal(self->writing, (struct writing){}))
        return false;
    bool replaced_without_ratio =
        leaf_sizing_is_replaced(self->leaf_sizing) && !style_box_style_uses_ratio(self);
    if (self->aspect_ratio.some && !replaced_without_ratio)
        return false;
    if (self->block)
        return false;
    for (size_t axis = 0; axis < 2; axis++) {
        if (style_box_style_uses_stretch(self, axis) || style_box_style_uses_intrinsic_keyword(self, axis))
            return false;
    }
    return true;
}

// positioned.rs:150-166
bool style_box_style_positioned_insets(const struct style_box_style *self, struct layout_rect rect,
                                       struct layout_unit_x4 clearance, const struct calc_table *calc,
                                       struct layout_unit_option_x4 *out, enum unit_diagnostic *error) {
    struct layout_unit_option height = {true, rect.height};
    struct layout_unit_option width = {true, rect.width};
    struct layout_unit_option_x4 basis = {{height, width, height, width}};
    struct layout_unit_option_x4 insets;
    TRY(resolve_lengths_4(self->inset, basis, calc, &insets, error));
    if (self->inset_credit != 0) {
        for (size_t side = 0; side < 4; side++) {
            struct layout_unit amount = clearance.at[side];
            if ((self->inset_credit & (1u << side)) != 0 && layout_unit_compare(amount, POSITIONED_Z) > 0) {
                struct layout_unit_option *inset = &insets.at[side];
                if (inset->some)
                    inset->value =
                        MAX_OF(layout_unit_compare, layout_unit_sub_sub(inset->value, amount), POSITIONED_Z);
            }
        }
    }
    *out = insets;
    return true;
}

// positioned.rs:170-183
bool style_box_style_positioned_margins(const struct style_box_style *self,
                                        struct layout_unit containing_inline, struct layout_unit child_inline,
                                        const struct calc_table *calc, struct positioned_margins *out,
                                        enum unit_diagnostic *error) {
    struct layout_unit_option containing = {true, containing_inline};
    struct layout_unit_option_x4 bases = {{containing, containing, containing, containing}};
    struct layout_unit_option_x4 placement;
    TRY(resolve_lengths_4(self->margin, bases, calc, &placement, error));
    struct layout_unit_x4 sizing = {};
    if (leaf_sizing_is_replaced(self->leaf_sizing)
        && layout_unit_compare(containing_inline, child_inline) != 0) {
        struct layout_unit_option child = {true, child_inline};
        TRY(resolve_signed_edges(&self->margin, child, calc, &sizing, error));
    } else {
        for (size_t side = 0; side < 4; side++)
            sizing.at[side] = positioned_unit_or_zero(placement.at[side]);
    }
    *out = (struct positioned_margins){placement, sizing};
    return true;
}

// positioned.rs:203-205
// Crossed insets leave zero space before negative margins enlarge the box.
static struct layout_unit positioned_room(struct layout_unit available, struct layout_unit_x2 arg1) {
    struct layout_unit start = arg1.at[0];
    struct layout_unit end = arg1.at[1];
    struct layout_unit room = layout_unit_sub_sub(
        layout_unit_sub_sub(MAX_OF(layout_unit_compare, available, POSITIONED_Z), start), end);
    return MAX_OF(layout_unit_compare, room, POSITIONED_Z);
}

// positioned.rs:209-215
struct layout_unit_x2 positioned_simple_positioned_room(struct layout_rect cb,
                                                        struct layout_unit_option_x4 inset,
                                                        struct layout_unit_x4 margin) {
    struct layout_unit top = positioned_unit_or_zero(inset.at[0]);
    struct layout_unit right = positioned_unit_or_zero(inset.at[1]);
    struct layout_unit bottom = positioned_unit_or_zero(inset.at[2]);
    struct layout_unit left = positioned_unit_or_zero(inset.at[3]);
    struct layout_unit_x2 horizontal_margins = {{margin.at[3], margin.at[1]}};
    struct layout_unit_x2 vertical_margins = {{margin.at[0], margin.at[2]}};
    struct layout_unit horizontal = layout_unit_sub_sub(layout_unit_sub_sub(cb.width, left), right);
    struct layout_unit vertical = layout_unit_sub_sub(layout_unit_sub_sub(cb.height, top), bottom);
    return (struct layout_unit_x2){
        {positioned_room(horizontal, horizontal_margins), positioned_room(vertical, vertical_margins)}};
}

// positioned.rs:218-231
struct positioned_axis positioned_axis_new(struct layout_unit available, struct layout_unit_x2 margins,
                                           bool opposed, struct grid_alignment alignment) {
    enum auto_size auto_ = AUTO_SIZE_FIT_CONTENT;
    if (opposed && alignment.kind == GRID_ALIGNMENT_STANDARD) {
        if (alignment.standard == STYLE_ALIGN_SELF_STRETCH)
            auto_ = AUTO_SIZE_STRETCH;
        else if (alignment.standard == STYLE_ALIGN_SELF_NORMAL || alignment.standard == STYLE_ALIGN_SELF_AUTO)
            auto_ = AUTO_SIZE_NORMAL;
    }
    struct layout_unit clamped = MAX_OF(layout_unit_compare, available, POSITIONED_Z);
    struct layout_unit room = positioned_room(available, margins);
    return (struct positioned_axis){.available = clamped, .room = room, .auto_ = auto_};
}

// The intrinsic size of one keyword. It needs the child's sizes unless both ends of the range agree.
static struct layout_unit_option inline_bounds_intrinsic(const struct inline_bounds *self,
                                                         struct layout_unit offer,
                                                         struct min_max_sizes_option sizes,
                                                         enum size_keyword kw) {
    struct layout_unit lo = self->intrinsic.at[0];
    struct layout_unit hi = self->intrinsic.at[1];
    if (layout_unit_compare(lo, hi) == 0)
        return (struct layout_unit_option){true, lo};
    if (!sizes.some)
        return (struct layout_unit_option){};
    struct min_max_sizes constrained = min_max_sizes_constrained(
        sizes.value, self->intrinsic, (struct size_keyword_option){}, (struct layout_unit_option){});
    return size_keyword_evaluate(kw, constrained, (struct layout_unit_option){true, offer});
}

// positioned.rs:265-294
struct layout_unit_option inline_bounds_resolve(const struct inline_bounds *self,
                                                const struct style_box_style *style, struct layout_unit offer,
                                                struct min_max_sizes_option sizes) {
    struct layout_unit min = self->limits.at[0];
    struct size_keyword_option min_keyword = length_value_intrinsic_keyword(style->min_size.at[0]);
    if (min_keyword.some) {
        struct layout_unit_option intrinsic_min =
            inline_bounds_intrinsic(self, offer, sizes, min_keyword.value);
        if (!intrinsic_min.some)
            return (struct layout_unit_option){};
        min = MAX_OF(layout_unit_compare, self->limits.at[0], intrinsic_min.value);
    }
    struct layout_unit max = self->limits.at[1];
    struct size_keyword_option max_keyword = length_value_intrinsic_keyword(style->max_size.at[0]);
    if (max_keyword.some) {
        struct layout_unit_option value = inline_bounds_intrinsic(self, offer, sizes, max_keyword.value);
        if (!value.some)
            return (struct layout_unit_option){};
        max = value.value;
    }
    if (self->content_min) {
        if (!sizes.some)
            return (struct layout_unit_option){};
        struct layout_unit capped = MIN_OF(layout_unit_compare, sizes.value.min_content, max);
        min = MAX_OF(layout_unit_compare, min, capped);
    }
    struct layout_unit preferred;
    if (self->preferred.some) {
        preferred = self->preferred.value;
    } else {
        struct size_keyword_option size_kw = length_value_intrinsic_keyword(style->size.at[0]);
        enum size_keyword kw = size_kw.some ? size_kw.value : SIZE_KEYWORD_FIT_CONTENT;
        struct layout_unit_option value = inline_bounds_intrinsic(self, offer, sizes, kw);
        if (!value.some)
            return (struct layout_unit_option){};
        preferred = value.value;
    }
    struct layout_unit floor = self->transferred.at[0];
    struct layout_unit ceiling = self->transferred.at[1];
    struct layout_unit size = MIN_OF(layout_unit_compare, preferred, ceiling);
    size = MAX_OF(layout_unit_compare, size, floor);
    size = MIN_OF(layout_unit_compare, size, max);
    size = MAX_OF(layout_unit_compare, size, min);
    return (struct layout_unit_option){true, size};
}
