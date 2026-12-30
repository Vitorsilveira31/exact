// layout/grid/src/lanes.rs
#include "layout-grid.h"

enum : int64_t { NO_ROOM = 2305843009213693951ull };

// lanes.rs:13-13
const struct layout_unit LANES_ZERO = {.value = 0};

static int64_t saturating_add(int64_t a, int64_t b) {
    int64_t sum;
    if (__builtin_add_overflow(a, b, &sum))
        return b > 0 ? INT64_MAX : INT64_MIN;
    return sum;
}

static int32_t clamp_i32(int64_t v) {
    return v < INT32_MIN ? INT32_MIN : v > INT32_MAX ? INT32_MAX : (int32_t)v;
}

// The stacking start of an item over these lanes: the furthest end among them, and at least zero.
static int64_t lane_start(const struct lane_state *self, size_t lane, size_t span) {
    int64_t start = 0;
    for (size_t i = lane; i < lane + span; i++)
        if (self->ends.at[i] > start)
            start = self->ends.at[i];
    return start;
}

// The first lane in from..to whose start is within the limit.
static bool first_within(const struct lane_state *self, size_t from, size_t to, size_t span, int64_t limit,
                         size_t *lane, int64_t *start) {
    for (size_t l = from; l < to; l++) {
        int64_t s = lane_start(self, l, span);
        if (s <= limit) {
            *lane = l;
            *start = s;
            return true;
        }
    }
    return false;
}

// lanes.rs:20-25
size_t lanes_grid_axis_for(const struct style_box_style *s) {
    bool row_lanes = s->grid.columns.count == 0 && !s->grid_container.auto_repeat.at[0].some
                     && (s->grid.rows.count != 0 || s->grid_container.auto_repeat.at[1].some);
    return row_lanes;
}

// lanes.rs:29-42
bool lanes_stacking(const struct style_box_style *s, const struct style_text_style *text, size_t stack,
                    struct layout_unit_option basis, const struct calc_table *calc,
                    struct layout_unit_i64_pair *out, enum unit_diagnostic *error) {
    int64_t tolerance = 0;
    switch (s->grid_container.flow_tolerance.kind) {
    case GRID_FLOW_TOLERANCE_INFINITE:
        tolerance = INT64_MAX;
        break;
    case GRID_FLOW_TOLERANCE_NORMAL: {
        struct layout_unit font_size;
        if (!style_text_style_font_size_unit(text, &font_size, error))
            return false;
        tolerance = layout_unit_raw(font_size);
        break;
    }
    case GRID_FLOW_TOLERANCE_LENGTH: {
        struct layout_unit length;
        if (!layout_grid_geometry_used_gap(s->grid_container.flow_tolerance.length, basis, calc, &length,
                                           error))
            return false;
        tolerance = layout_unit_raw(length);
        break;
    }
    }
    struct layout_unit gap;
    if (!layout_grid_geometry_used_gap(s->gap.at[stack], basis, calc, &gap, error))
        return false;
    *out = (struct layout_unit_i64_pair){gap, tolerance};
    return true;
}

// lanes.rs:44-65
struct lanes_shape lanes_shape(const struct box_geometry *geometry, const struct style_box_style *style,
                               size_t grid_axis, struct layout_unit_x2 arg3, int64_t tolerance) {
    return (struct lanes_shape){
        .grid_gap = arg3.at[0],
        .stack_gap = arg3.at[1],
        .stack_basis = box_geometry_definite(geometry, 1 - grid_axis),
        .tolerance = tolerance,
        .content_start = {.x = geometry->start.at[0], .y = geometry->start.at[1]},
        .padding = geometry->padding,
        .border = style->border,
        .justify_items = style->grid_container.justify_items,
        .align_items = style->align_items,
    };
}

// lanes.rs:67-70
struct i64_layout_unit_bool_triple_list lanes_track_records(struct tracks_track_list tracks) {
    struct i64_layout_unit_bool_triple_list records = {};
    EACH (track, tracks)
        PUSH(&records, {track->start, track->base, track->min.kind == TRACKS_BREADTH_AUTO});
    return records;
}

// lanes.rs:92-100
struct lane_item_record lane_place_record(struct lane_place self, int64_t outer_stack) {
    return (struct lane_item_record){
        .start_lane = (uint16_t)self.lane,
        .span = (uint16_t)self.span,
        .stack_start = clamp_i32(self.stack_pos),
        .outer_stack = clamp_i32(outer_stack),
    };
}

// lanes.rs:104-110
struct lane_state lane_state_empty(size_t lanes) {
    struct lane_state state = {};
    for (size_t i = 0; i < lanes; i++)
        PUSH(&state.ends, 0);
    return state;
}

// lanes.rs:115-139
struct lane_place lane_state_pick(const struct lane_state *self, struct size_option explicit, size_t span,
                                  int64_t tolerance) {
    size_t lane;
    int64_t stack_pos;
    if (explicit.some) {
        lane = explicit.value;
        stack_pos = lane_start(self, lane, span);
    } else {
        size_t last = self->ends.count - span;
        int64_t shortest = lane_start(self, 0, span);
        for (size_t l = 1; l <= last; l++) {
            int64_t s = lane_start(self, l, span);
            if (s < shortest)
                shortest = s;
        }
        int64_t limit = saturating_add(shortest, tolerance);
        if (limit > NO_ROOM - 1)
            limit = NO_ROOM - 1;
        size_t from = self->cursor <= last ? self->cursor : 0;
        if (!first_within(self, from, last + 1, span, limit, &lane, &stack_pos)
            && !first_within(self, 0, from, span, limit, &lane, &stack_pos)) {
            lane = 0;
            stack_pos = shortest;
        }
    }
    return (struct lane_place){
        .lane = lane,
        .span = span,
        .explicit = explicit.some,
        .stack_pos = stack_pos,
    };
}

// lanes.rs:143-150
void lane_state_place(struct lane_state *self, struct lane_place at, int64_t outer_stack,
                      struct layout_unit gap) {
    size_t past = at.lane + at.span;
    int64_t taken = saturating_add(outer_stack, layout_unit_raw(gap));
    if (taken < 0)
        taken = 0;
    for (size_t i = at.lane; i < past; i++)
        self->ends.at[i] = at.stack_pos + taken;
    if (!at.explicit)
        self->cursor = past >= self->ends.count ? 0 : past;
}

// lanes.rs:153-155
void lane_state_include_lines(struct lane_state *self, struct baselines lines, int64_t top) {
    lanes_include_lines(&self->baselines, lines, top);
}

// lanes.rs:158-161
int64_t lane_state_end(const struct lane_state *self) {
    bool found = false;
    int64_t end = 0;
    EACH (e, self->ends) {
        if (*e == NO_ROOM)
            continue;
        if (!found || *e > end)
            end = *e;
        found = true;
    }
    return end;
}

// lanes.rs:165-170
struct layout_unit lane_state_content(const struct lane_state *self, struct layout_unit gap) {
    int64_t end = lane_state_end(self);
    if (end == 0)
        return LANES_ZERO;
    return tracks_unit(end - layout_unit_raw(gap));
}

// lanes.rs:172-179
struct lane_checkpoint *lane_state_checkpoint(const struct lane_state *self, size_t item_idx) {
    struct lane_checkpoint checkpoint = {
        .item_idx = item_idx,
        .cursor = (uint32_t)self->cursor,
        .ends = i64_list_clone(self->ends),
        .baselines = self->baselines,
    };
    return BOX(checkpoint);
}

// lanes.rs:181-189
struct lane_state lane_state_resume(const struct lane_checkpoint *checkpoint) {
    return (struct lane_state){
        .ends = i64_list_clone(checkpoint->ends),
        .cursor = checkpoint->cursor,
        .baselines = checkpoint->baselines,
    };
}

// lanes.rs:191-195
bool lane_state_is_at(const struct lane_state *self, const struct lane_checkpoint *checkpoint) {
    return checkpoint->cursor == self->cursor && baselines_equal(checkpoint->baselines, self->baselines)
           && i64_list_equal(checkpoint->ends, self->ends);
}

// lanes.rs:201-209
void lanes_include_lines(struct baselines *own, struct baselines lines, int64_t top) {
    if (!lines.first.some)
        return;
    struct layout_unit top_unit = tracks_unit(top);
    struct layout_unit first = layout_unit_add_add(top_unit, lines.first.value);
    struct layout_unit last = lines.last.some ? layout_unit_add_add(top_unit, lines.last.value) : first;
    own->first = (struct layout_unit_option){
        true,
        own->first.some ? MIN_OF(layout_unit_compare, own->first.value, first) : first,
    };
    own->last = (struct layout_unit_option){
        true,
        own->last.some ? MAX_OF(layout_unit_compare, own->last.value, last) : last,
    };
}

// lanes.rs:214-232
bool lanes_item_geometry(struct box_geometry_ref_style_box_style_ref_pair arg0,
                         struct style_box_style_ref_bool_pair item, size_t grid_axis,
                         struct i64_layout_unit_pair arg3, int64_t stack_pos, const struct calc_table *calc,
                         struct item_geometry *out, enum unit_diagnostic *error) {
    size_t stack = 1 - grid_axis;
    struct layout_unit_option basis = box_geometry_definite(arg0.first, stack);
    struct layout_unit fallback = basis.some ? basis.value : LANES_ZERO;
    struct i64_layout_unit_pair_x2 areas = {};
    areas.at[0] = (struct i64_layout_unit_pair){stack_pos, fallback};
    areas.at[1] = (struct i64_layout_unit_pair){stack_pos, fallback};
    areas.at[grid_axis] = arg3;
    for (size_t i = 0; i < 2; i++)
        areas.at[i].first += layout_unit_raw(arg0.first->start.at[i]);
    struct layout_unit_option block = stack == 1 ? basis : (struct layout_unit_option){true, arg3.second};
    return item_geometry_with_block_basis(arg0, item, areas, stack == 1, block, calc, out, error);
}

// lanes.rs:237-254
bool lanes_stays_inside(struct layout_size size, struct layout_rect overflow, struct layout_point offset,
                        struct layout_point relative, struct layout_unit_option_x2 margin,
                        struct layout_unit width) {
    for (size_t i = 0; i < 2; i++)
        if (margin.at[i].some && layout_unit_compare(margin.at[i].value, LANES_ZERO) < 0)
            return false;
    return layout_point_equal(relative, (struct layout_point){})
           && layout_unit_compare(overflow.x, LANES_ZERO) >= 0
           && layout_unit_compare(overflow.y, LANES_ZERO) >= 0
           && layout_unit_compare(layout_unit_add_add(overflow.x, overflow.width), size.width) <= 0
           && layout_unit_compare(layout_unit_add_add(overflow.y, overflow.height), size.height) <= 0
           && layout_unit_compare(offset.x, LANES_ZERO) >= 0 && layout_unit_compare(offset.y, LANES_ZERO) >= 0
           && layout_unit_compare(layout_unit_add_add(offset.x, size.width), width) <= 0;
}

// lanes.rs:280-295
struct lanes lanes_new(size_t grid_axis) {
    return (struct lanes){
        .grid_axis = grid_axis,
        .state = lane_state_empty(0),
        .gap = LANES_ZERO,
        .contained = true,
    };
}

// lanes.rs:298-300
struct baselines_option lanes_baselines(const struct lanes *self) {
    if (self->grid_axis != 0)
        return (struct baselines_option){};
    return (struct baselines_option){true, self->baselines};
}

// lanes.rs:306-308
struct size_option grid_frame_stack_axis(const struct grid_frame *self) {
    if (!self->lanes)
        return (struct size_option){};
    return (struct size_option){true, 1 - self->lanes->grid_axis};
}

// lanes.rs:312-351
bool grid_frame_start_stack(struct grid_frame *self, const struct step_context *ctx,
                            enum unit_diagnostic *error) {
    struct lanes *lanes = self->lanes;
    size_t grid_axis = lanes->grid_axis;
    size_t stack = 1 - grid_axis;
    const struct box_geometry *geometry = &self->geometry.value;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    struct layout_unit_option basis = geometry->basis.at[stack];
    struct axis_sizing sizing =
        axis_sizing_stack(basis, geometry->limits.at[stack], geometry->align.at[stack]);
    sizing.fit.ratio_minimum = geometry->ratio_minimum.at[stack];
    if (stack == 1)
        sizing.fit.intrinsic_bounds = geometry_intrinsic_row_bounds(style, &self->kind);
    self->axes.at[stack] = (struct axis_sizing_option){true, sizing};

    const struct style_text_style *text = ctx->tree->text_style(ctx->tree->self, ctx->node);
    struct layout_unit_i64_pair stacked;
    if (!lanes_stacking(style, text, stack, basis, ctx->tree->calc_table(ctx->tree->self), &stacked, error))
        return false;
    lanes->gap = stacked.first;
    lanes->tolerance = stacked.second;

    const struct placement_grid_placement *placement = &self->placement.value;
    int64_t first = placement->first.at[grid_axis];
    int64_t end = placement->end.at[grid_axis];
    size_t count = end > first ? (size_t)(end - first) : 0;
    lanes->state = lane_state_empty(count);
    if (placement->coverage.at[grid_axis].some) {
        const struct i64_i64_map *coverage = &placement->coverage.at[grid_axis].value;
        const struct grid_auto_repeat_option *repeat = &style->grid_container.auto_repeat.at[grid_axis];
        struct i64_range_option fit =
            repeat_plan_fit_range(&self->repeats.at[grid_axis], repeat->some ? &repeat->value : nullptr);
        int64_t covered = 0;
        for (size_t i = 0; i < count; i++) {
            int64_t index = first + (int64_t)i;
            const int64_t *cover = i64_i64_map_get(*coverage, index);
            covered += cover ? *cover : 0;
            bool in_fit = fit.some && index >= fit.value.start && index < fit.value.end;
            if (covered == 0 && in_fit)
                lanes->state.ends.at[i] = NO_ROOM;
        }
    }

    if (stack == 1) {
        grid_frame_start_layout(self);
        return true;
    }
    if (basis.some || !self->axes.at[1].some)
        return grid_frame_start_axis(self, ctx, 1, (struct layout_unit_option){}, error);
    self->inline_cursor = 0;
    self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_SIZE, .size = 0};
    return true;
}
