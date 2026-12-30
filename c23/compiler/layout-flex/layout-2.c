// layout/flex/src/layout.rs
#include "layout-flex.h"

static void layout_include_scrolling_bounds(struct layout *self, const struct style_box_style *parent,
                                            struct layout_rect f_overflow, struct layout_point offset,
                                            struct layout_point flow_offset, struct layout_size f_size,
                                            struct layout_unit_x4 margin);

// layout.rs:615-635
static void layout_include_scrolling_bounds(struct layout *self, const struct style_box_style *parent,
                                            struct layout_rect f_overflow, struct layout_point offset,
                                            struct layout_point flow_offset, struct layout_size f_size,
                                            struct layout_unit_x4 margin) {
    struct layout_rect port = style_box_style_scrollport(parent, layout_border_size(self));
    struct bool_x2 axes = layout_scroll_axes(self);
    scroll_content_include_reachable(&self->bounds, f_overflow, offset, port, axes);
    scroll_content_include_flow(&self->bounds, flow_offset, f_size, types_physical_sides(margin),
                                self->c.metrics.padding, container_physical_reverse(&self->c));
}

// The `from_start` closure of layout_place: the coordinate along the flex line's block axis.
static struct layout_unit layout_place_from_start(const struct layout *self, struct layout_point point,
                                                  struct layout_unit width) {
    switch (self->c.writing.mode) {
    case TYPES_WRITING_MODE_HORIZONTAL_TB:
        return point.y;
    case TYPES_WRITING_MODE_VERTICAL_LR:
    case TYPES_WRITING_MODE_SIDEWAYS_LR:
        return point.x;
    case TYPES_WRITING_MODE_VERTICAL_RL:
    case TYPES_WRITING_MODE_SIDEWAYS_RL:
        return layout_unit_sub_sub(layout_unit_sub_sub(layout_border_size(self).width, point.x), width);
    }
    UNREACHABLE("entered unreachable code");
}

// The `export` closure of layout_place. The opposite group supplies the baseline if the edge's own
// group is absent.
static struct layout_unit_option layout_place_export(const struct layout *self, const struct layout_line *l,
                                                     bool end) {
    struct layout_unit_option line = layout_line_baseline(l, end);
    if (!line.some)
        line = layout_line_baseline(l, !end);
    if (!line.some)
        return (struct layout_unit_option){};
    int64_t cross = self->line_offset + line.value.value;
    struct layout_point point = container_point(
        &self->c, (struct i64_x2){.at = {0, cross}},
        (struct layout_unit_x2){.at = {LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}}, layout_inner(self));
    return (struct layout_unit_option){true, layout_place_from_start(self, point, LAYOUT_UNIT_ZERO)};
}

// `c.inner[0].unwrap()` in layout_place. It is reached only when the earlier tests of the
// independence check have held, as in Rust.
static int64_t layout_place_inner_end(const struct container *c) {
    if (!c->inner.at[0].some)
        UNREACHABLE("called Option::unwrap() on a None value");
    return c->inner.at[0].value.value;
}

// layout.rs:638-816
bool layout_place(struct layout *self, const struct step_context *ctx, const struct style_box_style *parent,
                  struct fragment_id id, bool owned, enum unit_diagnostic *error) {
    const struct container *c = &self->c;
    size_t a = c->main;
    size_t b = 1 - a;
    const struct layout_line *l = &self->lines.at[self->line];
    const struct item_item *item = &self->items.at[self->i];
    const struct style_box_style *style = nullptr;
    if (item->clips_overflow || item->relative)
        style = ctx->tree->style(ctx->tree->self, item->node);
    const struct fragment *f = fragment_arena_get(ctx->arena, id);
    struct layout_size f_size = f->size;
    struct baselines f_baselines = f->baselines;
    enum height_proof f_proof = f->proof;
    struct layout_rect f_overflow = f->overflow;
    if (style && item->clips_overflow)
        f_overflow = fragment_overflow_for_parent(f, style);
    bool f_oof_empty = out_of_flows_deref(&f->out_of_flow).count == 0;
    bool f_provisional_none = !f->provisional.some;

    struct layout_unit_x2 size = types_logical_size(c->writing, f_size);
    int64_t free_space = (int64_t)self->main.value - l->extras - l->main_used;
    struct size_x2 sides = container_sides(c, a);
    size_t before = sides.at[0];
    size_t after = sides.at[1];
    self->main_cursor += item->margin.at[before].value;
    self->auto_index += item->auto_.at[before];
    bool distribute_auto = l->auto_margins > 0 && free_space > 0;
    int64_t offset_main;
    if (distribute_auto) {
        offset_main =
            alignment_share_prefix(free_space, self->auto_index, l->auto_margins, c->flex_reverse.at[a]);
    } else {
        offset_main = packing_before(packing_justify(parent->justify_content, c->flex_reverse.at[a]),
                                     self->i - l->start, l->end - l->start, free_space);
    }
    struct i64_x2 pos = {};
    pos.at[a] = self->main_cursor + offset_main;
    self->auto_index += item->auto_.at[after];
    self->main_cursor += (int64_t)size.at[a].value + item->margin.at[after].value + c->gap.at[a].value;
    sides = container_sides(c, b);
    before = sides.at[0];
    after = sides.at[1];
    int64_t free_cross = (int64_t)l->cross.value - size.at[b].value - item_item_margin_sum(item, c, b);
    bool shares = item_item_shares_baseline(item, c);
    int64_t delta;
    if (shares) {
        struct layout_unit_bool_pair cross_baseline =
            item_item_cross_baseline(item, c, f_baselines, size.at[b]);
        struct layout_unit_option shared = layout_line_baseline(l, cross_baseline.second);
        if (!shared.some)
            UNREACHABLE("baseline collected before placement");
        delta = layout_unit_sub_sub(layout_unit_sub_sub(shared.value, cross_baseline.first),
                                    item->margin.at[before])
                    .value;
    } else if (item->auto_.at[before] || item->auto_.at[after]) {
        if (item->auto_.at[before]) {
            int64_t room = free_cross > 0 ? free_cross : 0;
            delta = room / (1 + (int64_t)item->auto_.at[after]);
        } else {
            delta = 0;
        }
    } else {
        delta = alignment_cross_offset(item->align, c->flex_reverse.at[b], free_cross);
    }
    pos.at[b] = self->line_offset + item->margin.at[before].value + delta;
    struct layout_point flow_offset = container_point(c, pos, size, layout_inner(self));
    struct layout_point offset = flow_offset;
    if (item->relative) {
        // Before a content-based limit changes the height.
        struct layout_unit_x2 inner = layout_inner(self);
        struct layout_unit_option_x2 basis = {};
        basis.at[0] = (struct layout_unit_option){true, inner.at[0]};
        if (c->definite.at[1])
            basis.at[1] =
                c->inner.at[1].some ? c->inner.at[1] : (struct layout_unit_option){true, inner.at[1]};
        struct layout_point shift;
        enum unit_diagnostic shift_error;
        if (!positioned_relative_offset(style->inset, basis, c->writing,
                                        ctx->tree->calc_table(ctx->tree->self), &shift, &shift_error)) {
            if (owned)
                fragment_arena_release(ctx->arena, id);
            *error = shift_error;
            return false;
        }
        offset.x = layout_unit_add_add(offset.x, shift.x);
        offset.y = layout_unit_add_add(offset.y, shift.y);
    }
    if (self->independent) {
        struct layout_unit left = layout_unit_add_add(c->metrics.padding.left, c->metrics.border.left);
        self->independent = f_oof_empty && f_provisional_none && f_proof != HEIGHT_PROOF_UNPROVED
                            && layout_unit_compare(f_overflow.y, LAYOUT_UNIT_ZERO) >= 0
                            && (int64_t)f_overflow.y.value + f_overflow.height.value <= f_size.height.value
                            && (int64_t)offset.x.value + f_overflow.x.value >= left.value
                            && (int64_t)offset.x.value + f_overflow.x.value + f_overflow.width.value
                                   <= left.value + layout_place_inner_end(c);
    }
    struct placed_child placed = {.offset = offset, .fragment = id};
    if (owned)
        child_list_push_retained(&self->placed, ctx->arena, placed);
    else
        child_list_push(&self->placed, ctx->arena, placed);
    bool reverse_lines = c->flex_reverse.at[b];
    size_t last = self->lines.count - 1;
    size_t first_line = reverse_lines ? last : 0;
    size_t last_line = reverse_lines ? 0 : last;
    if (a == 0 && l->has_baseline) {
        struct baselines baselines = self->baselines;
        if (self->i == l->start && self->line == first_line)
            baselines.first = layout_place_export(self, l, reverse_lines);
        if (self->i == l->start && self->line == last_line)
            baselines.last = layout_place_export(self, l, !reverse_lines);
        self->baselines = baselines;
    } else {
        // A column's sharing groups align across its inline axis. Its
        // block baselines come from the items at the two logical edges.
        size_t first_item = c->flex_reverse.at[a] ? l->end - 1 : l->start;
        size_t last_item = c->flex_reverse.at[a] ? l->start : l->end - 1;
        struct layout_unit block_start = layout_place_from_start(self, flow_offset, f_size.width);
        struct layout_unit_x2 exported =
            baselines_for_export(f_baselines, c->writing.mode, c->text_orientation, item->mode, size.at[1]);
        if (self->line == first_line && self->i == first_item)
            self->baselines.first =
                (struct layout_unit_option){true, layout_unit_add_add(block_start, exported.at[0])};
        if (self->line == last_line && self->i == last_item)
            self->baselines.last =
                (struct layout_unit_option){true, layout_unit_add_add(block_start, exported.at[1])};
    }
    self->proved = self->proved && f_proof != HEIGHT_PROOF_UNPROVED;
    if (style_box_style_is_scroll_container(parent)) {
        layout_include_scrolling_bounds(self, parent, f_overflow, offset, flow_offset, f_size, item->margin);
    } else {
        scroll_content_include(&self->bounds, f_overflow, offset);
    }
    if (f_oof_empty) {
        self->i += 1;
        self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_PLACE};
    } else {
        self->descendants = 0;
        self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_DESCENDANTS};
    }
    return true;
}

// layout.rs:817-832
struct layout_size layout_border_size(const struct layout *self) {
    const struct container *c = &self->c;
    struct layout_unit_x2 inner = layout_inner(self);
    struct layout_unit_x2 axes = {};
    for (size_t a = 0; a < 2; a++) {
        // If an explicit fixed border size was handed in by the parent (e.g. a
        // flex item whose CSS height is smaller than its reserved scrollbar
        // gutter), keep the fixed border size rather than expanding to `edges`.
        struct layout_unit_definite_pair_option fixed = self->space.fixed.at[a];
        if (fixed.some && c->inner.at[a].some && c->inner.at[a].value.value == inner.at[a].value
            && layout_unit_compare(fixed.value.first, c->metrics.edges.at[a]) < 0) {
            axes.at[a] = fixed.value.first;
        } else {
            axes.at[a] = layout_unit_add_add(inner.at[a], c->metrics.edges.at[a]);
        }
    }
    return types_physical_size(c->writing, axes);
}

// layout.rs:834-836
// A flex scroll container's reversed physical axes.
struct bool_x2 layout_scroll_axes(const struct layout *self) {
    return container_physical_reverse(&self->c);
}

// layout.rs:838-870
struct frame_step layout_finish_fragment(struct layout *self, const struct step_context *ctx,
                                         const struct style_box_style *parent) {
    struct layout_unit_x2 inner = layout_inner(self);
    struct layout_size size = layout_border_size(self);
    struct scroll_geometry_shared_layout_rect_pair finished =
        scroll_content_finish_box(self->bounds, parent, size, layout_scroll_axes(self));
    bool definite = self->c.definite.at[1]
                    && (!self->c.ratio_axis.some || self->c.ratio_axis.value != 1 || self->c.definite.at[0]);
    enum height_proof proof;
    if (definite && self->c.inner.at[1].some && self->c.inner.at[1].value.value == inner.at[1].value)
        proof = HEIGHT_PROOF_DEFINITE;
    else if (self->proved)
        proof = HEIGHT_PROOF_MEASURED;
    else
        proof = HEIGHT_PROOF_UNPROVED;
    struct out_of_flow_list oof = {};
    if (self->extras)
        oof = TAKE(&self->extras->oof);
    if (!ctx->key.some)
        UNREACHABLE("called Option::unwrap() on a None value");
    struct fragment fragment = fragment_default();
    fragment.node = ctx->node;
    fragment.key = ctx->key.value;
    fragment.size = size;
    fragment.overflow = finished.second;
    fragment.scroll = finished.first;
    fragment.proof = proof;
    fragment.padding = self->c.metrics.padding;
    fragment.border = parent->border;
    fragment.baselines = self->baselines;
    fragment.children = TAKE(&self->placed);
    fragment.out_of_flow = out_of_flows_from_out_of_flow_list(oof);
    fragment.provisional = ctx->provisional;
    struct fragment_id id = fragment_arena_insert(ctx->arena, fragment);
    return (struct frame_step){.kind = FRAME_STEP_FINISH,
                               .finish = {.kind = FRAME_ANSWER_LAYOUT, .layout = id}};
}
