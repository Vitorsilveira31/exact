// layout/api/src/positioned.rs
#include "layout.h"

static void constraint_space_fix_positioned_inline(struct constraint_space *self,
                                                   const struct style_box_style *style,
                                                   struct layout_unit inline_,
                                                   struct ratio_block_option block);
static bool constraint_space_positioned_ratio_fit(
    struct constraint_space *self, const struct style_box_style *style, struct positioned_axis_x2 arg2,
    struct ratio_aspect_ratio ratio, struct block_fit_option block_fit, const struct calc_table *calc,
    struct positioned_inline_fit_option *out, enum unit_diagnostic *error);

static struct layout_unit unit_min(struct layout_unit a, struct layout_unit b) {
    return a.value <= b.value ? a : b;
}

static struct layout_unit unit_max(struct layout_unit a, struct layout_unit b) {
    return a.value >= b.value ? a : b;
}

// A block length of the child. A stretch length takes the room of the block axis.
static bool positioned_block_length(const struct constraint_space *self, const struct style_box_style *style,
                                    struct layout_unit block_available, struct layout_unit_x2 edges,
                                    const struct calc_table *calc, struct length_value v,
                                    struct layout_unit_option *out, enum unit_diagnostic *error) {
    if (length_value_is_stretch(v))
        return resolve_stretch(style, 1, (struct layout_unit_option){true, block_available},
                               self->percent_basis.at[0], edges.at[1], calc, out, error);
    return constraint_space_border_size(self, style, 1, v, edges.at[1], calc, out, error);
}

// The block limit of the child, transferred to the inline axis. A stretch limit uses the containing block.
static bool positioned_original_limit(const struct constraint_space *self,
                                      const struct style_box_style *style, struct length_value v,
                                      struct layout_unit used, struct layout_unit block_edge,
                                      struct layout_unit_option containing_inline,
                                      const struct calc_table *calc, struct layout_unit *out,
                                      enum unit_diagnostic *error) {
    if (!length_value_is_stretch(v)) {
        *out = used;
        return true;
    }
    struct layout_unit_option n = {};
    if (!resolve_stretch(style, 1, self->percent_basis.at[1], containing_inline, block_edge, calc, &n, error))
        return false;
    *out = n.some ? n.value : used;
    return true;
}

// Transfers a range of block sizes to the inline axis. The maximum stays unbounded.
static struct layout_unit_x2 positioned_transfer_range(const struct style_box_style *style,
                                                       struct ratio_aspect_ratio ratio,
                                                       struct layout_unit_x2 edges, struct layout_unit lo,
                                                       struct layout_unit hi) {
    struct layout_unit high = hi.value == LAYOUT_UNIT_MAX.value
                                  ? hi
                                  : style_box_style_transfer_border_size(style, ratio, edges, 0, hi);
    return (struct layout_unit_x2){{style_box_style_transfer_border_size(style, ratio, edges, 0, lo), high}};
}

// positioned.rs:298-316
struct question_kind positioned_fit_question(const struct positioned_fit *self, struct epoch epoch,
                                             bool measure) {
    struct constraint_space space = self->space;
    if (self->inline_.some) {
        const struct positioned_inline_fit *inline_fit = &self->inline_.value;
        struct intrinsic_input input = constraint_space_intrinsic_input(&space, epoch);
        // Positioned intrinsic sizing uses the child's inline
        // axis. The final fit enforces the actual padding floor.
        input.orthogonal_flow = false;
        input.definite_block = inline_fit->block;
        input.ignore_preferred_inline_size = inline_fit->bounds.some;
        input.ignore_inline_bounds = inline_fit->bounds.some || space.stretch_fit.at[0].some;
        return (struct question_kind){.kind = QUESTION_KIND_INTRINSIC, .intrinsic = input};
    }
    if (measure)
        return (struct question_kind){.kind = QUESTION_KIND_MEASURE, .measure = space};
    return (struct question_kind){.kind = QUESTION_KIND_LAYOUT, .layout = space};
}

// positioned.rs:318-341
struct fragment_id_option positioned_fit_accept(struct positioned_fit *self, struct frame_answer answer,
                                                const struct style_box_style *style) {
    struct constraint_space *space = &self->space;
    struct positioned_inline_fit_option inline_ = TAKE(&self->inline_);
    if (inline_.some) {
        if (answer.kind != FRAME_ANSWER_INTRINSIC)
            UNREACHABLE("positioned intrinsic question returns inline sizes");
        if (space->available.at[0].kind != AVAILABLE_DEFINITE)
            UNREACHABLE("positioned size has a definite offer");
        struct layout_unit offer = space->available.at[0].definite;
        struct positioned_inline_fit fit = inline_.value;
        if (fit.bounds.some) {
            struct layout_unit_option size = inline_bounds_resolve(
                &fit.bounds.value, style, offer, (struct min_max_sizes_option){true, answer.intrinsic});
            if (!size.some)
                UNREACHABLE("measured positioned content");
            constraint_space_fix_positioned_inline(space, style, size.value, fit.bounds.value.block);
        } else {
            space->available.at[0] = (struct available){
                AVAILABLE_DEFINITE, .definite = min_max_sizes_fit(answer.intrinsic, space->available.at[0])};
        }
        return (struct fragment_id_option){};
    }
    if (answer.kind != FRAME_ANSWER_LAYOUT)
        UNREACHABLE("positioned layout returns a fragment");
    return (struct fragment_id_option){true, answer.layout};
}

// positioned.rs:345-353
static void constraint_space_fix_positioned_inline(struct constraint_space *self,
                                                   const struct style_box_style *style,
                                                   struct layout_unit inline_,
                                                   struct ratio_block_option block) {
    self->fixed.at[0] = (struct layout_unit_definite_pair_option){true, {inline_, {true}}};
    self->ignore_own_size.at[0] = true;
    self->ignore_own_bounds.at[0] = true;
    if (block.some) {
        struct layout_unit size =
            style_box_style_transfer_border_size(style, block.value.ratio, block.value.edges, 1, inline_);
        block_fit_apply(block.value.fit, self, style, size);
    }
}

// positioned.rs:356-439
bool constraint_space_size_positioned(struct constraint_space self, const struct style_box_style *style,
                                      struct positioned_axis_x2 axes, const struct calc_table *calc,
                                      struct positioned_fit *out, enum unit_diagnostic *error) {
    // Establish stretch targets before asking the child about its content.
    // Between opposing insets only explicit stretch fills a table's axis.
    if (style->display == STYLE_DISPLAY_TABLE)
        for (size_t i = 0; i < 2; i++)
            if (axes.at[i].auto_ == AUTO_SIZE_NORMAL)
                axes.at[i].auto_ = AUTO_SIZE_FIT_CONTENT;
    bool replaced = leaf_sizing_is_replaced(style->leaf_sizing);
    struct ratio_aspect_ratio_option ratio = {};
    if (!ratio_aspect_ratio_preferred(style->aspect_ratio, &ratio, error))
        return false;
    if (replaced)
        ratio = (struct ratio_aspect_ratio_option){};
    struct inline_bounds_option bounds = {};
    struct block_fit_option block_fit = {};
    for (size_t axis = 0; axis < 2; axis++) {
        struct positioned_axis a = axes.at[axis];
        self.available.at[axis] = (struct available){AVAILABLE_DEFINITE, .definite = a.room};
        self.stretch_fit.at[axis] = (struct layout_unit_option){};
        if (style_box_style_uses_stretch(style, axis))
            self.stretch_fit.at[axis] = (struct layout_unit_option){true, a.room};
        // Its inline limits can depend on the resolved block size.
        if (axis == 0 && ratio.some)
            continue;
        bool aligned =
            length_value_is_auto(style->size.at[axis])
            && (a.auto_ == AUTO_SIZE_STRETCH || (a.auto_ == AUTO_SIZE_NORMAL && !replaced && !ratio.some));
        if (replaced) {
            if (aligned) {
                // The leaf clamps this target after measuring its natural dimensions.
                self.fixed.at[axis] = (struct layout_unit_definite_pair_option){true, {a.room, {true}}};
            }
        } else if (length_value_is_stretch(style->size.at[axis]) || aligned
                   || (style_box_style_has_intrinsic_bounds(style, axis)
                       && (style_box_style_uses_stretch(style, axis) || ratio.some))
                   || (axis == 0 && self.orthogonal_flow
                       && style_box_style_uses_intrinsic_keyword(style, 0))) {
            struct layout_unit_x2 pair_edges = {};
            TRY(resolve_box_edges(style, constraint_space_padding_basis(&self), calc, &pair_edges, error));
            struct layout_unit edges = pair_edges.at[axis];
            struct layout_unit_x2 limits = {};
            TRY(constraint_space_border_limits(&self, style, axis, edges, calc, &limits, error));
            struct layout_unit_option preferred = {};
            if (aligned)
                preferred = (struct layout_unit_option){true, a.room};
            else
                TRY(constraint_space_border_size(&self, style, axis, style->size.at[axis], edges, calc,
                                                 &preferred, error));
            if ((axis == 1 && !ratio.some) || !style_box_style_uses_intrinsic_keyword(style, axis)) {
                if (preferred.some) {
                    struct layout_unit clamped =
                        unit_max(unit_min(preferred.value, limits.at[1]), limits.at[0]);
                    self.fixed.at[axis] = (struct layout_unit_definite_pair_option){true, {clamped, {true}}};
                } else {
                    self.fixed.at[axis] = (struct layout_unit_definite_pair_option){};
                }
            } else if (axis == 0) {
                bounds = (struct inline_bounds_option){
                    true,
                    {
                        .preferred = preferred,
                        .intrinsic = {{edges, LAYOUT_UNIT_MAX}},
                        .transferred = {{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_MAX}},
                        .limits = limits,
                        .content_min = false,
                        .block = {},
                    },
                };
            } else {
                block_fit = (struct block_fit_option){true, {.target = preferred, .limits = limits}};
            }
        }
    }
    struct positioned_inline_fit_option inline_fit = {};
    if (ratio.some) {
        TRY(constraint_space_positioned_ratio_fit(&self, style, axes, ratio.value, block_fit, calc,
                                                  &inline_fit, error));
    } else {
        bool shrink =
            length_value_is_auto(style->size.at[0]) && !replaced && axes.at[0].auto_ == AUTO_SIZE_FIT_CONTENT;
        if (shrink && style_display_is_grid_like(style->display))
            self.auto_inline = AUTO_INLINE_FIT_CONTENT;
        if (shrink || bounds.some) {
            struct layout_unit_option block = {};
            if (self.fixed.at[1].some)
                block = (struct layout_unit_option){true, self.fixed.at[1].value.first};
            inline_fit = (struct positioned_inline_fit_option){true, {block, bounds}};
        }
    }
    *out = (struct positioned_fit){.space = self, .inline_ = inline_fit};
    return true;
}

// positioned.rs:441-530
static bool constraint_space_positioned_ratio_fit(
    struct constraint_space *self, const struct style_box_style *style, struct positioned_axis_x2 arg2,
    struct ratio_aspect_ratio ratio, struct block_fit_option block_fit, const struct calc_table *calc,
    struct positioned_inline_fit_option *out, enum unit_diagnostic *error) {
    struct positioned_axis inline_axis = arg2.at[0];
    struct positioned_axis block_axis = arg2.at[1];
    bool auto_inline = length_value_is_auto(style->size.at[0]);
    bool auto_block = length_value_is_auto(style->size.at[1]);
    bool fill = false;
    switch (inline_axis.auto_) {
    case AUTO_SIZE_STRETCH:
        fill = true;
        break;
    case AUTO_SIZE_NORMAL:
        fill = auto_block ? block_axis.auto_ != AUTO_SIZE_STRETCH
                          : length_value_is_intrinsic_keyword(style->size.at[1]);
        break;
    case AUTO_SIZE_FIT_CONTENT:
        fill = false;
        break;
    }
    struct layout_unit_option containing_inline = constraint_space_padding_basis(self);
    struct layout_unit_x2 actual = {};
    TRY(resolve_box_edges(style, containing_inline, calc, &actual, error));
    // A fit-content size reads percentage edges on the child's inline
    // axis. A stretch fit uses the containing block's inline axis.
    struct layout_unit_x2 edges = actual;
    if (self->orthogonal_flow && !fill)
        TRY(resolve_box_edges(style, self->percent_basis.at[0], calc, &edges, error));
    struct layout_unit_option min_length = {};
    TRY(positioned_block_length(self, style, block_axis.available, edges, calc, style->min_size.at[1],
                                &min_length, error));
    struct layout_unit min = min_length.some ? min_length.value : edges.at[1];
    struct layout_unit_option max_length = {};
    TRY(positioned_block_length(self, style, block_axis.available, edges, calc, style->max_size.at[1],
                                &max_length, error));
    struct layout_unit max = max_length.some ? max_length.value : LAYOUT_UNIT_MAX;
    struct length_value preferred = style->size.at[1];
    if (auto_block && block_axis.auto_ != AUTO_SIZE_FIT_CONTENT)
        preferred = (struct length_value){.kind = LENGTH_VALUE_KEYWORD, .keyword = SIZE_KEYWORD_STRETCH};
    struct layout_unit_option block_size = {};
    TRY(positioned_block_length(self, style, block_axis.available, edges, calc, preferred, &block_size,
                                error));
    if (block_size.some)
        block_size.value = unit_max(unit_min(block_size.value, max), min);
    // Intrinsic keywords use the inset-adjusted block size. Transfer
    // stretch limits to an automatic inline size from the original box.
    struct layout_unit_x2 intrinsic = {};
    if (block_size.some) {
        struct layout_unit v = style_box_style_transfer_border_size(style, ratio, edges, 0, block_size.value);
        intrinsic = (struct layout_unit_x2){{v, v}};
    } else {
        intrinsic = positioned_transfer_range(style, ratio, edges, min, max);
    }
    struct layout_unit_x2 transferred = {{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_MAX}};
    if (auto_inline) {
        struct layout_unit low = {};
        struct layout_unit high = {};
        TRY(positioned_original_limit(self, style, style->min_size.at[1], min, edges.at[1], containing_inline,
                                      calc, &low, error));
        TRY(positioned_original_limit(self, style, style->max_size.at[1], max, edges.at[1], containing_inline,
                                      calc, &high, error));
        transferred = positioned_transfer_range(style, ratio, edges, low, high);
    }
    struct inline_bounds fit = {};
    if (auto_inline && fill)
        fit.preferred = (struct layout_unit_option){true, inline_axis.room};
    else
        TRY(constraint_space_border_size(self, style, 0, style->size.at[0], actual.at[0], calc,
                                         &fit.preferred, error));
    fit.intrinsic = intrinsic;
    fit.transferred = transferred;
    TRY(constraint_space_border_limits(self, style, 0, actual.at[0], calc, &fit.limits, error));
    if (block_fit.some)
        fit.block = (struct ratio_block_option){true, {ratio, actual, block_fit.value}};
    fit.content_min = block_size.some && !fill && style_box_style_automatic_content_minimum(style, 0);
    struct layout_unit_option size =
        inline_bounds_resolve(&fit, style, inline_axis.room, (struct min_max_sizes_option){});
    if (size.some) {
        constraint_space_fix_positioned_inline(self, style, size.value, fit.block);
        *out = (struct positioned_inline_fit_option){};
        return true;
    }
    *out = (struct positioned_inline_fit_option){true, {block_size, {true, fit}}};
    return true;
}
