// layout/block/src/flow.rs
#include "layout-block.h"

enum : uint8_t { FLOAT_SIDES = 3 };
enum : uint8_t { CLEARED_START = 4 };

static void layout_block_flow_child_offer_width(struct layout_block_flow_child *self,
                                                const struct style_box_style *child,
                                                const struct style_box_style *parent,
                                                struct layout_unit width);
static struct layout_unit_x3 layout_block_flow_child_band_offer(const struct layout_block_flow_child *self,
                                                                const struct measured_block_frame *f,
                                                                struct logical_margins lm);
static struct frame_step layout_block_flow_child_probe_margin(struct layout_block_flow_child *self,
                                                              const struct measured_block_frame *f,
                                                              const struct step_context *ctx,
                                                              struct min_max_sizes_option content);

// `Ord::max` and `Ord::min` of a layout unit: `max` keeps the first only when it is greater, `min`
// keeps the first unless it is greater.
static struct layout_unit flow_unit_max(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) > 0 ? a : b;
}

static struct layout_unit flow_unit_min(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) <= 0 ? a : b;
}

static bool flow_unit_lt(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) < 0;
}

static bool flow_unit_ge(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) >= 0;
}

// `unwrap_or` of a layout unit option.
static struct layout_unit flow_unit_or(struct layout_unit_option x, struct layout_unit fallback) {
    return x.some ? x.value : fallback;
}

// `resolved_alignment(child, parent) == GridAlignment::Standard(AlignSelf::Stretch)`.
static bool flow_stretches(const struct style_box_style *child, const struct style_box_style *parent) {
    struct grid_alignment align = flow_resolved_alignment(child, parent);
    return align.kind == GRID_ALIGNMENT_STANDARD && align.standard == STYLE_ALIGN_SELF_STRETCH;
}

// `parent.writing.axis_sides(0).iter().all(|&side| !child.margin[side].is_auto())`.
static bool flow_inline_margins_set(const struct style_box_style *child,
                                    const struct style_box_style *parent) {
    struct size_x2 sides = writing_axis_sides(parent->writing, 0);
    for (size_t i = 0; i < 2; i++) {
        if (length_value_is_auto(child->margin.at[sides.at[i]]))
            return false;
    }
    return true;
}

// flow.rs:460-479
// An adjoining block aligns to its fit before margin collapse. Its border box uses the final
// stretch fit. Both use one content range.
bool layout_block_flow_child_align_ratio(struct layout_block_flow_child *self, const struct step_context *ctx,
                                         struct min_max_sizes_option content, enum unit_diagnostic *error) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, self->node);
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct constraint_space space = self->space;
    if (justify_fits_content(self->justify))
        space.auto_inline = AUTO_INLINE_FIT_CONTENT;
    struct logical_margins m = logical_margins_from_physical(style->writing, self->m);
    struct layout_unit_option offer = {};
    if (space.percent_basis.at[0].some) {
        struct layout_unit room = layout_unit_sub_sub(space.percent_basis.at[0].value, m.inline_low);
        offer = (struct layout_unit_option){
            true, flow_unit_max(layout_unit_sub_sub(room, m.inline_high), LAYOUT_UNIT_ZERO)};
    }
    if (offer.some)
        space.available.at[0] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = offer.value};
    else
        space.available.at[0] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
    struct layout_unit_bool_pair first;
    if (!geometry_metrics_fit_offer(style, space, calc, content, &first, error))
        return false;
    space.stretch_fit.at[1] = (struct layout_unit_option){};
    struct layout_unit_bool_pair aligned;
    if (!geometry_metrics_fit_offer(style, space, calc, content, &aligned, error))
        return false;
    self->inline_fit = (struct flow_inline_fit){.kind = FLOW_INLINE_FIT_ALIGN_TO, .align_to = aligned.first};
    self->space.fixed.at[0] = (struct layout_unit_definite_pair_option){true, {first.first, {first.second}}};
    return true;
}

// flow.rs:481-501
static void layout_block_flow_child_offer_width(struct layout_block_flow_child *self,
                                                const struct style_box_style *child,
                                                const struct style_box_style *parent,
                                                struct layout_unit width) {
    if (!self->space.orthogonal_flow) {
        if (self->float_ || self->space.available.at[0].kind == AVAILABLE_DEFINITE) {
            self->space.available.at[0] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = width};
            if (self->inline_fit.kind == FLOW_INLINE_FIT_STRETCH) {
                struct layout_unit min = self->inline_limits.at[0];
                struct layout_unit max = self->inline_limits.at[1];
                self->space.fixed.at[0] = (struct layout_unit_definite_pair_option){
                    true, {flow_unit_max(flow_unit_min(width, max), min), {true}}};
            }
        }
    } else if (!self->float_ && length_value_is_auto(child->size.at[1]) && flow_stretches(child, parent)
               && flow_inline_margins_set(child, parent)) {
        self->space.fixed.at[1] = (struct layout_unit_definite_pair_option){true, {width, {true}}};
    }
}

// flow.rs:502-507
void layout_block_flow_child_reset_band(struct layout_block_flow_child *self,
                                        const struct measured_block_frame *f) {
    self->l = f->metrics.start.x;
    self->r =
        layout_unit_add_add(self->l, flow_unit_or(geometry_metrics_inner(&f->metrics, 0), LAYOUT_UNIT_MAX));
    self->next = (struct layout_unit_option){};
    self->stage = STAGE_BAND;
}

// flow.rs:508-526
void layout_block_flow_child_reject_band(struct layout_block_flow_child *self, struct measured_block_frame *f,
                                         struct layout_unit next, struct layout_unit width) {
    struct block_extras *extras = measured_block_frame_extras(f);
    if (!extras->float_index) {
        struct float_index index = float_index_default();
        extras->float_index = BOX(index);
    }
    struct gap_search *search = &extras->float_index->search;
    if (search->own_height.some)
        self->probe_height = search->own_height.value;
    struct layout_unit_option tried = TAKE(&search->tried);
    if (tried.some) {
        // The measured border box or its aligned position ruled out this gap. Try only wider gaps
        // at the same top.
        search->min = flow_unit_max(width, layout_unit_add_add(tried.value, layout_unit_from_raw(1)));
    } else if (TAKE(&search->open_left)) {
        search->min = LAYOUT_UNIT_ZERO;
        self->probe_height = LAYOUT_UNIT_MAX;
    } else {
        search->min = LAYOUT_UNIT_ZERO;
        self->required = flow_unit_max(self->required, width);
        self->y = next;
    }
    layout_block_flow_child_reset_band(self, f);
}

// flow.rs:605-612
struct layout_unit layout_block_flow_child_band_capacity(const struct layout_block_flow_child *self,
                                                         struct logical_margins lm) {
    struct layout_unit width = layout_unit_sub_sub(self->r, self->l);
    if (self->float_)
        return layout_unit_sub_sub(layout_unit_sub_sub(width, lm.inline_low), lm.inline_high);
    return flow_unit_max(width, LAYOUT_UNIT_ZERO);
}

// flow.rs:614-630
// The border box must avoid floats, but its margins may overlap them.
static struct layout_unit_x3 layout_block_flow_child_band_offer(const struct layout_block_flow_child *self,
                                                                const struct measured_block_frame *f,
                                                                struct logical_margins lm) {
    struct layout_unit low = lm.inline_low;
    struct layout_unit high = lm.inline_high;
    if (!self->float_ && self->next.some) {
        struct layout_unit start = f->metrics.start.x;
        struct layout_unit end =
            layout_unit_add_add(start, flow_unit_or(geometry_metrics_inner(&f->metrics, 0), LAYOUT_UNIT_MAX));
        low = flow_unit_max(layout_unit_sub_sub(lm.inline_low, layout_unit_sub_sub(self->l, start)),
                            LAYOUT_UNIT_ZERO);
        high = flow_unit_max(layout_unit_sub_sub(lm.inline_high, layout_unit_sub_sub(end, self->r)),
                             LAYOUT_UNIT_ZERO);
    }
    // Floor the available margin box before removing the signed margins.
    struct layout_unit span =
        layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(self->r, self->l), low), high);
    struct layout_unit floor =
        layout_unit_sub_sub(layout_unit_sub_sub(LAYOUT_UNIT_ZERO, lm.inline_low), lm.inline_high);
    struct layout_unit available = flow_unit_max(flow_unit_max(span, floor), LAYOUT_UNIT_ZERO);
    return (struct layout_unit_x3){{low, high, available}};
}

// flow.rs:634-679
// CSS 2 §10.3.3: auto inline margins share the space the band leaves, never below zero, and the
// offset runs from the container's inline-start edge, the right one when its direction is rtl.
struct layout_unit layout_block_flow_child_inline_offset(const struct layout_block_flow_child *self,
                                                         const struct measured_block_frame *f,
                                                         const struct step_context *ctx,
                                                         struct layout_unit width) {
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, self->node);
    struct writing parent_writing = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    bool rtl = measured_block_frame_rtl_placement(f, parent_writing);
    if (!geometry_metrics_inner(&f->metrics, 0).some)
        return self->x;
    struct size_x2 sides = writing_axis_sides(parent_writing, 0);
    size_t lo_idx = sides.at[0];
    size_t hi_idx = sides.at[1];
    struct logical_margins lm = logical_margins_from_physical(parent_writing, self->m);
    struct layout_unit_x3 band = layout_block_flow_child_band_offer(self, f, lm);
    struct layout_unit low = band.at[0];
    struct layout_unit high = band.at[1];
    struct layout_unit available = band.at[2];
    bool lo_auto = length_value_is_auto(s->margin.at[lo_idx]);
    bool hi_auto = length_value_is_auto(s->margin.at[hi_idx]);
    struct layout_unit start;
    bool start_auto;
    bool end_auto;
    if (rtl) {
        start = high;
        start_auto = hi_auto;
        end_auto = lo_auto;
    } else {
        start = low;
        start_auto = lo_auto;
        end_auto = hi_auto;
    }
    struct layout_unit fit_width = width;
    if (self->inline_fit.kind == FLOW_INLINE_FIT_ALIGN_TO)
        fit_width = self->inline_fit.align_to;
    struct layout_unit spare;
    if (start_auto) {
        spare = layout_unit_sub_sub(available, fit_width);
    } else {
        struct layout_unit inner = flow_unit_max(layout_unit_sub_sub(self->r, self->l), LAYOUT_UNIT_ZERO);
        spare = layout_unit_sub_sub(layout_unit_sub_sub(layout_unit_sub_sub(inner, fit_width), lm.inline_low),
                                    lm.inline_high);
    }
    struct self_position_bool_pair_option position = justify_position(self->justify);
    if (start_auto && end_auto)
        start = flow_unit_max(layout_unit_from_raw(layout_unit_raw(spare) / 2), LAYOUT_UNIT_ZERO);
    else if (start_auto)
        start = flow_unit_max(spare, LAYOUT_UNIT_ZERO);
    else if (!end_auto && position.some)
        start = layout_unit_add_add(start, flow_alignment_offset(position.value, spare));
    if (rtl) {
        // A box narrower than its padding, borders and gutters keeps its inline-end content edge
        // where those edges put it, left of the clamped content box (CSS 2 §10.3.3 measures from
        // that edge).
        struct layout_unit end = self->r;
        struct layout_unit_option size = f->metrics.size.at[0];
        if (size.some && flow_unit_lt(size.value, f->metrics.edges.at[0])
            && layout_unit_equal(self->r, self->l))
            end = layout_unit_sub_sub(layout_unit_add_add(self->l, size.value), f->metrics.edges.at[0]);
        return layout_unit_sub_sub(layout_unit_sub_sub(end, start), fit_width);
    }
    return layout_unit_add_add(self->l, start);
}

// A descendant that drops below a float loses its adjoining margin. The first margin probe
// therefore needs the same inline origin as layout.
// flow.rs:682-719
static struct frame_step layout_block_flow_child_probe_margin(struct layout_block_flow_child *self,
                                                              const struct measured_block_frame *f,
                                                              const struct step_context *ctx,
                                                              struct min_max_sizes_option content) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, self->node);
    struct writing parent = ctx->tree->style(ctx->tree->self, ctx->node)->writing;
    struct layout_unit x = self->x;
    if (justify_uses_width(self->justify, f, style, parent)) {
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        struct geometry_metrics metrics = {};
        enum unit_diagnostic error = {};
        if (!geometry_metrics_new(style, &self->space, calc, &metrics, &error))
            return frame_step_from_unit_diagnostic(error);
        struct layout_unit width;
        struct layout_unit_option without = geometry_metrics_width_without_content(&metrics);
        if (without.some) {
            width = without.value;
        } else if (content.some) {
            struct layout_unit_bool_pair resolved = {};
            if (!geometry_metrics_resolve_natural_width(&metrics, style, &self->space, calc, content.value,
                                                        &resolved, &error))
                return frame_step_from_unit_diagnostic(error);
            width = resolved.first;
        } else {
            self->stage = STAGE_MARGIN_WIDTH;
            return measured_block_frame_natural_width_question(ctx, self->node, &self->space, &metrics);
        }
        x = layout_block_flow_child_inline_offset(self, f, ctx, width);
    }
    self->space.bfc_offset = (struct layout_point_option){
        true, geometry_translate(measured_block_frame_origin(f), geometry_point(x, self->y))};
    self->stage = STAGE_LAYOUT;
    return (struct frame_step){.kind = FRAME_STEP_CONTINUE};
}

// flow.rs:722-726
// Clearance starts a new margin group. Keep any extra distance the preceding margin already put
// between the content and the cleared edge.
void layout_block_flow_child_separate_margin(struct layout_block_flow_child *self, struct layout_unit start) {
    struct layout_unit advance =
        flow_unit_max(layout_unit_sub_sub(geometry_sum(self->space.margin_strut), start), LAYOUT_UNIT_ZERO);
    self->space.margin_origin = layout_unit_add_add(self->space.margin_origin, advance);
    self->space.margin_strut = geometry_margin((struct margin_strut){}, start);
}

// flow.rs:729-779
// A child's start margin can include descendants. Test it before adding the child's end margin or
// the next sibling's start margin.
struct stage_option layout_block_flow_child_resolve_clearance(struct layout_block_flow_child *self,
                                                              struct measured_block_frame *f,
                                                              struct layout_unit lead,
                                                              struct layout_unit start_margin,
                                                              struct margin_strut_option through) {
    if (self->bfc || self->clearance.some)
        return (struct stage_option){};
    struct layout_unit y = measured_block_frame_origin(f).y;
    if (!f->adjoins) {
        // An empty block can lose the preceding margin even when earlier content puts its border
        // edge below the float.
        if (!through.some)
            return (struct stage_option){};
        if (!self->space.clearance_floor.some)
            return (struct stage_option){};
        struct layout_unit edge = self->space.clearance_floor.value;
        if (!self->separates || flow_unit_ge(layout_unit_add_add(y, geometry_sum(through.value)), edge))
            return (struct stage_option){};
        self->clearance = (struct layout_unit_option){true, layout_unit_sub_sub(edge, y)};
        layout_block_flow_child_separate_margin(self, start_margin);
        bool changed = !margin_strut_equal(self->space.margin_strut, self->strut);
        return (struct stage_option){changed, STAGE_LAYOUT};
    }
    struct layout_unit start = f->space.margin_origin;
    bool empty = through.some;
    struct layout_unit_option bottom_option = TAKE(&self->inherited_bottom);
    if (bottom_option.some) {
        struct layout_unit bottom = bottom_option.value;
        bool moving = (measured_block_frame_extras(f)->adjoining_floats & FLOAT_SIDES) != 0;
        bool anchored = moving && !measured_block_frame_margin_probe(f)
                        && !layout_unit_equal(geometry_sum(f->leading), LAYOUT_UNIT_ZERO);
        bool fixed = (f->space.adjoining_floats & CLEARED_START) != 0;
        // During a leading-margin measurement the parent's own position is provisional. It cannot
        // limit a descendant's top.
        struct layout_unit top;
        if (empty || measured_block_frame_margin_probe(f) || !self->space.leading_margin_only)
            top = layout_unit_add_add(start, lead);
        else
            top =
                flow_unit_min(y, layout_unit_add_add(start, flow_unit_max(lead, geometry_sum(self->strut))));
        if (flow_unit_lt(top, bottom) && (!(anchored || fixed) || flow_unit_lt(y, bottom))) {
            self->y = layout_unit_sub_sub(bottom, y);
            self->clearance = (struct layout_unit_option){true, self->y};
            self->separates = !anchored;
            return (struct stage_option){!measured_block_frame_margin_probe(f), STAGE_BAND};
        }
    }
    struct layout_unit_option floor_option = f->space.clearance_floor;
    if (floor_option.some && !empty && flow_unit_lt(layout_unit_add_add(start, lead), floor_option.value)
        && flow_unit_ge(layout_unit_add_add(start, geometry_sum(f->leading)), floor_option.value)) {
        self->y = layout_unit_sub_sub(floor_option.value, y);
        self->clearance = (struct layout_unit_option){true, self->y};
    }
    return (struct stage_option){};
}
