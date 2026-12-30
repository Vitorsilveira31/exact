// layout/api/src/style/resolve.rs
#include "../layout.h"

static bool style_box_style_has_unread_ratio(const struct style_box_style *self);

static bool has_default_writing(const struct style_box_style *self) {
    return writing_equal(self->writing, (struct writing){});
}

static bool has_default_flex_item_keywords(const struct style_box_style *self) {
    return flex_item_keywords_equal(self->flex_item_keywords, (struct flex_item_keywords){});
}

static bool is_keyword(struct length_value value) {
    return value.kind == LENGTH_VALUE_KEYWORD;
}

// resolve.rs:8-11
// A parent can read the host's ratio before it measures the leaf. Size containment suppresses that
// ratio at both reads (CSS Containment 2 §3.1).
bool style_box_style_preferred_ratio(const struct style_box_style *self,
                                     struct ratio_aspect_ratio_option *out, enum unit_diagnostic *error) {
    struct ratio_aspect_ratio_option preferred = {};
    TRY(ratio_aspect_ratio_preferred(self->aspect_ratio, &preferred, error));
    if (preferred.some && leaf_sizing_ratio_from_host(self->leaf_sizing)
        && style_box_style_size_containment(self).some)
        preferred = (struct ratio_aspect_ratio_option){};
    *out = preferred;
    return true;
}

// resolve.rs:16-18
bool style_box_style_uses_ratio(const struct style_box_style *self) {
    return self->aspect_ratio.some && !style_box_style_has_unread_ratio(self);
}

// resolve.rs:21-24
bool style_box_style_has_given_sizes(const struct style_box_style *self) {
    for (size_t axis = 0; axis < 2; axis++)
        if (!length_value_is_nonneg_finite_px(self->size.at[axis]))
            return false;
    for (size_t axis = 0; axis < 2; axis++)
        if (!length_value_is_auto(self->min_size.at[axis]) || !length_value_is_auto(self->max_size.at[axis]))
            return false;
    return true;
}

// resolve.rs:26-31
static bool style_box_style_has_unread_ratio(const struct style_box_style *self) {
    struct ratio_aspect_ratio_option preferred = {};
    enum unit_diagnostic error = {};
    return style_box_style_has_given_sizes(self)
           && (length_value_is_auto(self->flex_basis) || length_value_is_nonneg_finite_px(self->flex_basis))
           && has_default_flex_item_keywords(self)
           && ratio_aspect_ratio_preferred(self->aspect_ratio, &preferred, &error);
}

// resolve.rs:35-49
// Transfer a border-box size through the preferred ratio in the authored sizing box. A posted gutter
// lies inside that box.
struct layout_unit style_box_style_transfer_border_size(const struct style_box_style *self,
                                                        struct ratio_aspect_ratio ratio,
                                                        struct layout_unit_x2 edges, size_t to,
                                                        struct layout_unit from) {
    struct layout_unit_x2 e = {.at = {LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
    if (style_box_style_ratio_box_sizing(self) == STYLE_BOX_SIZING_CONTENT_BOX)
        for (size_t a = 0; a < 2; a++)
            e.at[a] = layout_unit_sub_sub(edges.at[a], style_box_style_gutter_extent(self, a));
    bool width = (to == 0) != types_writing_mode_is_vertical(self->writing.mode);
    struct layout_unit transferred =
        ratio_aspect_ratio_transfer(ratio, layout_unit_sub_sub(from, e.at[1 - to]), width);
    return layout_unit_add_add(transferred, e.at[to]);
}

// resolve.rs:53-55
// A non-scrollable axis can use its content for an automatic minimum. The formatting context decides
// when that minimum applies.
bool style_box_style_automatic_content_minimum(const struct style_box_style *self, size_t axis) {
    return length_value_is_auto(self->min_size.at[axis]) && !overflow_is_scrollable(self->overflow.at[axis]);
}

// resolve.rs:59-61
// An intrinsic maximum caps the automatic minimum at the size transferred through the preferred ratio.
bool style_box_style_ratio_can_grow_to_content(const struct style_box_style *self, size_t axis) {
    return style_box_style_automatic_content_minimum(self, axis)
           && !length_value_is_intrinsic_keyword(self->max_size.at[axis]);
}

// resolve.rs:65-71
bool style_box_style_fits_content(const struct style_box_style *self) {
    return is_keyword(self->size.at[0])
           && (self->size.at[0].keyword == SIZE_KEYWORD_MAX_CONTENT
               || self->size.at[0].keyword == SIZE_KEYWORD_FIT_CONTENT)
           && self->display == STYLE_DISPLAY_FLEX && !self->aspect_ratio.some;
}

// resolve.rs:75-83
bool style_box_style_hides_content_width(const struct style_box_style *self) {
    if (self->position == STYLE_POSITION_ABSOLUTE || self->position == STYLE_POSITION_FIXED)
        return true;
    return length_value_is_nonneg_finite_px(self->size.at[0])
           && (self->display == STYLE_DISPLAY_BLOCK || self->display == STYLE_DISPLAY_FLEX)
           && length_value_is_auto(self->flex_basis) && !style_box_style_has_intrinsic_bounds(self, 0)
           && !self->aspect_ratio.some && has_default_writing(self);
}

// resolve.rs:86-96
bool style_box_style_has_fixed_columns(const struct style_box_style *self) {
    const struct grid_container_style *grid = &self->grid_container;
    if (self->display != STYLE_DISPLAY_GRID || grid->auto_flow.axis != GRID_FLOW_AXIS_ROW
        || grid->auto_repeat.at[0].some || grid->projected_subgrid || !has_default_writing(self)
        || !self->grid.columns.count)
        return false;
    EACH (column, self->grid.columns)
        if (column->kind != GRID_TRACK_SIZE_LENGTH || !length_value_is_nonneg_finite_px(column->length))
            return false;
    return true;
}

// resolve.rs:98-100
bool style_box_style_uses_intrinsic_keyword(const struct style_box_style *self, size_t axis) {
    return length_value_is_intrinsic_keyword(self->size.at[axis])
           || style_box_style_has_intrinsic_bounds(self, axis);
}

// resolve.rs:102-104
bool style_box_style_has_intrinsic_bounds(const struct style_box_style *self, size_t axis) {
    return length_value_is_intrinsic_keyword(self->min_size.at[axis])
           || length_value_is_intrinsic_keyword(self->max_size.at[axis]);
}

// resolve.rs:109-115
bool style_box_style_reads_max_content_alone(const struct style_box_style *self) {
    return !style_box_style_uses_intrinsic_keyword(self, 0) && !self->aspect_ratio.some
           && self->display != STYLE_DISPLAY_TABLE && !self->part.some
           && !leaf_sizing_is_replaced(self->leaf_sizing);
}

// resolve.rs:117-121
bool style_box_style_has_content_block_limits(const struct style_box_style *self) {
    if (!style_box_style_has_intrinsic_bounds(self, 1) || leaf_sizing_is_replaced(self->leaf_sizing))
        return false;
    struct ratio_aspect_ratio_option preferred = {};
    enum unit_diagnostic error = {};
    return ratio_aspect_ratio_preferred(self->aspect_ratio, &preferred, &error) && !preferred.some;
}

// resolve.rs:123-125
bool style_box_style_has_stretch_size(const struct style_box_style *self) {
    return style_box_style_uses_stretch(self, 0) || style_box_style_uses_stretch(self, 1);
}

// resolve.rs:127-131
bool style_box_style_uses_stretch(const struct style_box_style *self, size_t axis) {
    return length_value_is_stretch(self->size.at[axis]) || length_value_is_stretch(self->min_size.at[axis])
           || length_value_is_stretch(self->max_size.at[axis]);
}

// resolve.rs:135-139
bool style_box_style_has_item_keywords(const struct style_box_style *self) {
    return !has_default_flex_item_keywords(self) || style_box_style_uses_intrinsic_keyword(self, 0)
           || length_value_is_intrinsic_keyword(self->size.at[1]);
}

// resolve.rs:142-149
bool style_box_style_needs_general_sizing(const struct style_box_style *self) {
    // An intrinsic block limit can depend on the distributed main size.
    return style_box_style_uses_stretch(self, 0) || length_value_is_stretch(self->size.at[1])
           || is_keyword(self->min_size.at[1]) || is_keyword(self->max_size.at[1])
           || is_keyword(self->flex_basis);
}

// resolve.rs:153-156
bool style_box_style_has_no_gutter(const struct style_box_style *self) {
    return !style_box_style_is_scroll_container(self)
           || (!style_box_style_has_gutter(self) && self->align_items != STYLE_ALIGN_ITEMS_BASELINE);
}

// resolve.rs:159-161
bool style_box_style_is_simple_flex(const struct style_box_style *self) {
    return !length_value_is_intrinsic_keyword(self->size.at[0])
           && style_box_style_is_simple_flex_of_width(self);
}

// resolve.rs:164-172
bool style_box_style_is_simple_flex_of_width(const struct style_box_style *self) {
    return self->display == STYLE_DISPLAY_FLEX && has_default_writing(self)
           && (self->flex_wrap == STYLE_FLEX_WRAP_NOWRAP || self->flex_wrap == STYLE_FLEX_WRAP_WRAP)
           && style_box_style_has_no_gutter(self) && !self->block
           && !style_box_style_has_intrinsic_bounds(self, 0) && !style_box_style_needs_general_sizing(self);
}

// resolve.rs:175-177
bool style_box_style_is_plain_item(const struct style_box_style *self) {
    return self->order == 0 && style_box_style_is_plain_once_ordered(self);
}

// resolve.rs:181-191
bool style_box_style_is_plain_once_ordered(const struct style_box_style *self) {
    return (self->position == STYLE_POSITION_STATIC || self->position == STYLE_POSITION_RELATIVE)
           && self->float_ == FLOAT_SIDE_NONE && has_default_writing(self) && !self->block
           && has_default_flex_item_keywords(self) && !style_box_style_has_intrinsic_bounds(self, 0)
           && (!length_value_is_intrinsic_keyword(self->size.at[0]) || style_box_style_fits_content(self))
           && !length_value_is_intrinsic_keyword(self->size.at[1])
           && !style_box_style_needs_general_sizing(self);
}

// resolve.rs:196-217
uint8_t style_box_style_cold_flex_flags(const struct style_box_style *self) {
    bool keywords = is_keyword(self->size.at[0]) || is_keyword(self->size.at[1])
                    || is_keyword(self->min_size.at[0]) || is_keyword(self->min_size.at[1])
                    || is_keyword(self->max_size.at[0]) || is_keyword(self->max_size.at[1])
                    || is_keyword(self->flex_basis);
    if (keywords || self->block || !has_default_writing(self))
        return 0;
    bool flex = self->display == STYLE_DISPLAY_FLEX
                && (self->flex_wrap == STYLE_FLEX_WRAP_NOWRAP || self->flex_wrap == STYLE_FLEX_WRAP_WRAP)
                && style_box_style_has_no_gutter(self);
    bool item = (self->position == STYLE_POSITION_STATIC || self->position == STYLE_POSITION_RELATIVE)
                && self->order == 0 && self->float_ == FLOAT_SIDE_NONE
                && has_default_flex_item_keywords(self);
    return (uint8_t)((flex ? SUBTREE_HINTS_NODE_SIMPLE_FLEX : 0)
                     | (item ? SUBTREE_HINTS_NODE_PLAIN_ITEM : 0));
}

// resolve.rs:220-225
bool resolve_min_block_is_zero_or_unresolved(const struct style_box_style *style,
                                             const struct calc_table *calc) {
    struct layout_unit_option minimum = {};
    enum unit_diagnostic error = {};
    if (!resolve_minimum(style->min_size.at[1], (struct layout_unit_option){}, calc, &minimum, &error))
        return false;
    return !minimum.some || layout_unit_equal(minimum.value, LAYOUT_UNIT_ZERO);
}

// resolve.rs:229-235
bool resolve_non_scrolling_overflow(const struct style_box_style *style) {
    for (size_t axis = 0; axis < 2; axis++) {
        enum overflow value = style->overflow.at[axis];
        if (value != OVERFLOW_VISIBLE && value != OVERFLOW_CLIP && value != OVERFLOW_HIDDEN)
            return false;
    }
    return !style_box_style_has_gutter(style);
}

// resolve.rs:238-243
struct min_max_sizes min_max_sizes_fixed(struct layout_unit size) {
    return (struct min_max_sizes){.min_content = size, .max_content = size};
}

// resolve.rs:246-252
struct layout_unit min_max_sizes_fit(struct min_max_sizes self, struct available offer) {
    switch (offer.kind) {
    case AVAILABLE_MIN_CONTENT:
        return self.min_content;
    case AVAILABLE_MAX_CONTENT:
        return self.max_content;
    case AVAILABLE_DEFINITE: {
        struct layout_unit capped = MIN_OF(layout_unit_compare, offer.definite, self.max_content);
        return MAX_OF(layout_unit_compare, capped, self.min_content);
    }
    }
    UNREACHABLE("min_max_sizes_fit: no other kind of available space");
}

// The limit of an intrinsic keyword, evaluated against the sizes; none for other limits.
static struct layout_unit_option min_max_sizes_limit_bound(struct min_max_sizes sizes,
                                                           struct length_value limit,
                                                           struct layout_unit_option offer) {
    struct size_keyword_option keyword = length_value_intrinsic_keyword(limit);
    return keyword.some ? size_keyword_evaluate(keyword.value, sizes, offer) : (struct layout_unit_option){};
}

// resolve.rs:256-271
struct layout_unit_x2 min_max_sizes_inline_limits(struct min_max_sizes self,
                                                  const struct style_box_style *style,
                                                  struct layout_unit_x2 arg2, struct layout_unit_option offer,
                                                  bool ignore_bounds) {
    struct layout_unit min = arg2.at[0];
    struct layout_unit max = arg2.at[1];
    if (ignore_bounds)
        return arg2;
    struct layout_unit_option low = min_max_sizes_limit_bound(self, style->min_size.at[0], offer);
    struct layout_unit_option high = min_max_sizes_limit_bound(self, style->max_size.at[0], offer);
    return (struct layout_unit_x2){.at = {MAX_OF(layout_unit_compare, min, low.some ? low.value : min),
                                          MIN_OF(layout_unit_compare, max, high.some ? high.value : max)}};
}

// resolve.rs:275-291
struct min_max_sizes min_max_sizes_contribution(struct min_max_sizes self,
                                                const struct style_box_style *style,
                                                struct layout_unit_x2 limits, bool ignore_bounds,
                                                struct size_keyword_option preferred,
                                                struct layout_unit_option specified) {
    struct layout_unit_x2 min_limits = min_max_sizes_inline_limits(
        self, style, limits, (struct layout_unit_option){true, self.min_content}, ignore_bounds);
    struct min_max_sizes at_min = min_max_sizes_constrained(self, min_limits, preferred, specified);
    struct layout_unit_x2 max_limits = min_max_sizes_inline_limits(
        self, style, limits, (struct layout_unit_option){true, self.max_content}, ignore_bounds);
    struct min_max_sizes at_max = min_max_sizes_constrained(self, max_limits, preferred, specified);
    return (struct min_max_sizes){.min_content = at_min.min_content, .max_content = at_max.max_content};
}

// resolve.rs:295-312
struct min_max_sizes min_max_sizes_constrained(struct min_max_sizes self, struct layout_unit_x2 arg1,
                                               struct size_keyword_option preferred,
                                               struct layout_unit_option specified) {
    struct layout_unit min = arg1.at[0];
    struct layout_unit max = arg1.at[1];
    struct layout_unit_option fixed = specified;
    if (preferred.some) {
        fixed = (struct layout_unit_option){};
        if (preferred.value == SIZE_KEYWORD_MIN_CONTENT)
            fixed = (struct layout_unit_option){true, self.min_content};
        else if (preferred.value == SIZE_KEYWORD_MAX_CONTENT)
            fixed = (struct layout_unit_option){true, self.max_content};
    }
    struct layout_unit min_content = fixed.some ? fixed.value : self.min_content;
    struct layout_unit max_content = fixed.some ? fixed.value : self.max_content;
    return (struct min_max_sizes){
        .min_content = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, min_content, max), min),
        .max_content = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, max_content, max), min),
    };
}

// resolve.rs:316-335
struct min_max_sizes intrinsic_input_inline_contribution(const struct intrinsic_input *self,
                                                         const struct style_box_style *style,
                                                         struct min_max_sizes sizes,
                                                         struct layout_unit_x2 limits,
                                                         struct layout_unit_option specified) {
    struct size_keyword_option preferred = {};
    if (self->ignore_preferred_inline_size)
        specified = (struct layout_unit_option){};
    else
        preferred = length_value_intrinsic_keyword(style->size.at[0]);
    return min_max_sizes_contribution(sizes, style, limits, self->ignore_inline_bounds, preferred, specified);
}

// resolve.rs:340-351
bool resolve_box_edges(const struct style_box_style *style, struct layout_unit_option inline_,
                       const struct calc_table *calc, struct layout_unit_x2 *out,
                       enum unit_diagnostic *error) {
    struct layout_unit_x4 padding = {};
    TRY(resolve_nonneg_edges(&style->padding, inline_, calc, &padding, error));
    *out = resolve_edge_extents(style->writing, padding, style_box_style_padding_edge_inset(style));
    return true;
}

// resolve.rs:355-367
struct layout_unit_x2 resolve_edge_extents(struct writing writing, struct layout_unit_x4 arg1,
                                           struct layout_sides inset) {
    struct layout_unit top = arg1.at[0];
    struct layout_unit right = arg1.at[1];
    struct layout_unit bottom = arg1.at[2];
    struct layout_unit left = arg1.at[3];
    // Saturating sums are not associative, so the Rust order of the additions is kept.
    struct layout_size size = {
        .width = layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(left, right), inset.left),
                                     inset.right),
        .height = layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(top, bottom), inset.top),
                                      inset.bottom),
    };
    return types_logical_size(writing, size);
}

// The transfer of a border-box size, never below the first edge.
static struct layout_unit inline_transfer_border(const struct style_box_style *style,
                                                 struct ratio_aspect_ratio ratio, struct layout_unit_x2 edges,
                                                 struct layout_unit v) {
    struct layout_unit transferred = style_box_style_transfer_border_size(style, ratio, edges, 0, v);
    return MAX_OF(layout_unit_compare, transferred, edges.at[0]);
}

// resolve.rs:378-396
struct inline_transfer inline_transfer_new(const struct style_box_style *style,
                                           struct ratio_aspect_ratio ratio, struct layout_unit_x2 edges,
                                           struct layout_unit_option block, struct layout_unit_x2 arg4) {
    struct layout_unit lo = arg4.at[0];
    struct layout_unit hi = arg4.at[1];
    struct layout_unit upper =
        layout_unit_equal(hi, LAYOUT_UNIT_MAX) ? hi : inline_transfer_border(style, ratio, edges, hi);
    struct inline_transfer out = {};
    if (block.some)
        out.size =
            (struct layout_unit_option){true, inline_transfer_border(style, ratio, edges, block.value)};
    out.limits = (struct layout_unit_x2){.at = {inline_transfer_border(style, ratio, edges, lo), upper}};
    out.content_minimum = style_box_style_ratio_can_grow_to_content(style, 0);
    return out;
}

// resolve.rs:398-407
struct min_max_sizes inline_transfer_apply(const struct inline_transfer *self, struct min_max_sizes content) {
    if (self->size.some) {
        struct layout_unit size = self->size.value;
        if (self->content_minimum)
            size = MAX_OF(layout_unit_compare, size, content.min_content);
        return min_max_sizes_fixed(size);
    }
    return min_max_sizes_constrained(content, self->limits, (struct size_keyword_option){},
                                     (struct layout_unit_option){});
}

// resolve.rs:419-423
struct layout_unit block_fit_resolve(struct block_fit self, const struct style_box_style *style,
                                     struct layout_unit content) {
    struct layout_unit min = self.limits.at[0];
    struct layout_unit max = self.limits.at[1];
    struct layout_unit target = self.target.some ? self.target.value : content;
    target = MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, target, max), min);
    return content_block_limits_apply(content_block_limits_from_style(style), target, content, min);
}

// resolve.rs:425-428
void block_fit_apply(struct block_fit self, struct constraint_space *space,
                     const struct style_box_style *style, struct layout_unit content) {
    space->fixed.at[1] =
        (struct layout_unit_definite_pair_option){true, {block_fit_resolve(self, style, content), {true}}};
    space->ignore_own_bounds.at[1] = true;
}

// resolve.rs:440-445
struct content_block_limits content_block_limits_from_style(const struct style_box_style *style) {
    return (struct content_block_limits){
        .minimum = length_value_is_intrinsic_keyword(style->min_size.at[1]),
        .maximum = length_value_is_intrinsic_keyword(style->max_size.at[1]),
    };
}

// resolve.rs:447-449
bool content_block_limits_any(struct content_block_limits self) {
    return self.minimum || self.maximum;
}

// resolve.rs:453-461
// Supply the target, measured extent and resolved minimum in the same sizing box. An intrinsic maximum
// cannot lower that minimum.
struct layout_unit content_block_limits_apply(struct content_block_limits self, struct layout_unit target,
                                              struct layout_unit content, struct layout_unit minimum) {
    content = MAX_OF(layout_unit_compare, content, minimum);
    if (self.minimum && self.maximum)
        return content;
    if (self.minimum)
        return MAX_OF(layout_unit_compare, target, content);
    if (self.maximum)
        return MIN_OF(layout_unit_compare, target, content);
    return target;
}

// resolve.rs:467-470
bool constraint_space_ratio_block_grows_to_content(const struct constraint_space *self,
                                                   const struct style_box_style *style) {
    return (self->ignore_own_size.at[1] || length_value_is_auto_or_intrinsic(style->size.at[1]))
           && style_box_style_automatic_content_minimum(style, 1);
}
