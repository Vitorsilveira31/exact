// layout/grid/src/lanes.rs
#include "layout-grid.h"

static void grid_frame_space_items(struct grid_frame *self, struct layout_tree *tree);

// `Range::len`, which is zero for a reversed range.
static size_t range_len(struct size_range r) {
    return r.end > r.start ? r.end - r.start : 0;
}

// `Option::unwrap_or_default` of a layout unit.
static struct layout_unit option_unit_or_zero(struct layout_unit_option option) {
    return option.some ? option.value : (struct layout_unit){};
}

static bool any_collapsed(const struct tracks_track_list *tracks, struct size_range range) {
    for (size_t i = range.start; i < range.end; i++)
        if (tracks->at[i].collapsed)
            return true;
    return false;
}

// The least of the values in the range, or `fallback` when the range is empty.
static int64_t least_in(const struct i64_list *values, struct size_range range, int64_t fallback) {
    if (range.start == range.end)
        return fallback;
    int64_t least = values->at[range.start];
    for (size_t i = range.start + 1; i < range.end; i++)
        if (values->at[i] < least)
            least = values->at[i];
    return least;
}

// lanes.rs:354-361
struct size_range grid_frame_sizing_range(const struct grid_frame *self, struct placement_item item,
                                          size_t axis) {
    if (self->lanes && self->lanes->grid_axis == axis && placement_item_floats(item, axis))
        return (struct size_range){0, self->axes.at[axis].value.tracks.count};
    return grid_frame_range(self, item, axis);
}

// lanes.rs:366-395
void grid_frame_contribute(struct grid_frame *self, size_t axis, struct placement_item item,
                           struct size_range span, struct contribution contribution) {
    struct axis_sizing *sizing = &self->axes.at[axis].value;
    if (!self->lanes) {
        axis_sizing_contribution(sizing, span, contribution);
        return;
    }
    struct lanes *lanes = self->lanes;
    if (lanes->grid_axis != axis) {
        int64_t first = self->placement.value.first.at[lanes->grid_axis];
        struct size_range lane = placement_item_range(item, lanes->grid_axis, first);
        struct size_option explicit = {!placement_item_floats(item, lanes->grid_axis), lane.start};
        struct lane_place at = lane_state_pick(&lanes->state, explicit, range_len(lane), lanes->tolerance);
        int64_t extent = layout_unit_raw(contribution.max_content);
        lane_state_place(&lanes->state, at, extent, lanes->gap);
    } else if (placement_item_floats(item, axis)) {
        for (size_t start = 0; start <= sizing->tracks.count - range_len(span); start++) {
            struct size_range tracks = {start, start + range_len(span)};
            if (!any_collapsed(&sizing->tracks, tracks))
                axis_sizing_contribution(sizing, tracks, contribution);
        }
    } else {
        axis_sizing_contribution(sizing, span, contribution);
    }
}

// lanes.rs:398-408
void grid_frame_fit_stack(struct grid_frame *self) {
    struct lanes *lanes = self->lanes;
    size_t stack = 1 - lanes->grid_axis;
    // Alignment in a definite size reads the end past the gap even if that is zero.
    struct layout_unit content =
        self->geometry.value.basis.at[stack].some
            ? tracks_unit(lane_state_end(&lanes->state) - layout_unit_raw(lanes->gap))
            : lane_state_content(&lanes->state, lanes->gap);
    axis_sizing_fit_stack(&self->axes.at[stack].value, content);
}

// lanes.rs:413-444
bool grid_frame_align_stack(struct grid_frame *self, const struct step_context *ctx,
                            struct frame_step_option *out, enum unit_diagnostic *error) {
    (void)error;
    if (!self->lanes->stretched.some) {
        grid_frame_fit_stack(self);
        grid_frame_space_items(self, ctx->tree);
    }
    struct lanes *lanes = self->lanes;
    size_t stack = 1 - lanes->grid_axis;
    size_t *popped = lanes->stretched.some ? POP(&lanes->stretched.value) : nullptr;
    if (!popped) {
        *out = (struct frame_step_option){};
        return true;
    }
    size_t index = *popped;
    struct node_key node = grid_frame_item(self, index).node;
    struct item_geometry *geometry = &self->laid_out.at[index].geometry;
    struct constraint_space space = geometry->space;
    struct layout_unit margins[2] = {option_unit_or_zero(geometry->margin.at[stack].at[0]),
                                     option_unit_or_zero(geometry->margin.at[stack].at[1])};
    struct layout_unit size =
        layout_unit_sub_sub(layout_unit_sub_sub(geometry->size.at[stack], margins[0]), margins[1]);
    size_t own_axis = stack ^ (size_t)space.orthogonal_flow;
    // The other size stays as the tracks were sized for it, even if content at the new size would take
    // less.
    const struct fragment *fragment = fragment_arena_borrow(ctx->arena, self->laid_out.at[index].id);
    struct layout_unit_x2 measured = types_logical_size(space.writing, fragment->size);
    size_t axes[2] = {own_axis, 1 - own_axis};
    struct layout_unit used[2] = {size, measured.at[1 - own_axis]};
    for (size_t i = 0; i < 2; i++) {
        space.fixed.at[axes[i]] = (struct layout_unit_definite_pair_option){true, {used[i], {true}}};
        space.ignore_own_bounds.at[axes[i]] = true;
    }
    self->pending =
        (struct layout_grid_pending_option){true, {.kind = LAYOUT_GRID_PENDING_STRETCH, .stretch = index}};
    struct question_kind kind = {.kind = QUESTION_KIND_LAYOUT, .layout = space};
    *out = (struct frame_step_option){true, grid_frame_child_question(ctx, node, kind)};
    return true;
}

// lanes.rs:449-481
// Extends the area of each item to the next in its lanes, or to the end of the container's own
// size or else of its content. A stretched item takes it whatever its maximum size, as in
// Chromium.
static void grid_frame_space_items(struct grid_frame *self, struct layout_tree *tree) {
    struct lanes *lanes = self->lanes;
    struct size_list stretched = {};
    if (lanes->movable) {
        size_t axis = lanes->grid_axis, stack = 1 - lanes->grid_axis;
        const struct box_geometry *parent = &self->geometry.value;
        const struct placement_grid_placement *placement = &self->placement.value;
        int64_t start = layout_unit_raw(parent->start.at[stack]);
        int64_t gap = layout_unit_raw(lanes->gap);
        struct layout_unit_option basis = parent->basis.at[stack];
        int64_t end = basis.some ? layout_unit_raw(basis.value) + gap : lane_state_end(&lanes->state);
        struct i64_list next = {};
        for (size_t i = 0; i < lanes->state.ends.count; i++)
            PUSH(&next, start + end);
        for (size_t index = self->laid_out.count; index-- > 0;) {
            struct placement_item *item = &placement->items.at[index];
            struct size_range own = placement_item_range(*item, axis, placement->first.at[axis]);
            struct item_geometry *geometry = &self->laid_out.at[index].geometry;
            int64_t at = geometry->origin.at[stack];
            struct layout_unit size = geometry->size.at[stack];
            int64_t limit = least_in(&next, own, at);
            int64_t outer = layout_unit_raw(size) + gap;
            int64_t free = limit - at - (outer > 0 ? outer : 0);
            const struct style_box_style *style = tree->style(tree->self, item->node);
            size_t own_axis = stack ^ (size_t)geometry->space.orthogonal_flow;
            bool stretches = geometry->align.at[stack] == STYLE_ALIGN_SELF_STRETCH;
            bool grows = length_value_is_auto(style->size.at[own_axis]);
            if (free > 0 && lanes->aligned && (grows || !stretches)) {
                geometry->size.at[stack] = tracks_unit(layout_unit_raw(size) + free);
                if (stretches)
                    PUSH(&stretched, index);
            }
            for (size_t i = own.start; i < own.end; i++)
                next.at[i] = at;
        }
    }
    lanes->stretched = (struct size_list_option){true, stretched};
}

// lanes.rs:484-495
struct lane_place grid_frame_choose_lanes(struct grid_frame *self, size_t index) {
    const struct lanes *lanes = self->lanes;
    size_t axis = lanes->grid_axis;
    int64_t first = self->placement.value.first.at[axis];
    struct placement_item *item = &self->placement.value.items.at[index];
    struct size_range own = placement_item_range(*item, axis, first);
    struct size_option explicit = {!placement_item_floats(*item, axis), own.start};
    struct lane_place at = lane_state_pick(&lanes->state, explicit, range_len(own), lanes->tolerance);
    placement_item_place(item, axis, at.lane, first);
    return at;
}

// lanes.rs:498-519
bool grid_frame_lanes_geometry(struct grid_frame *self, const struct step_context *ctx, size_t index,
                               struct item_geometry *out, enum unit_diagnostic *error) {
    struct lanes *lanes = self->lanes;
    size_t axis = lanes->grid_axis;
    if (index % LANE_CHECKPOINT_STRIDE == 0)
        PUSH(&lanes->checkpoints, lane_state_checkpoint(&lanes->state, index));
    struct lane_place at = grid_frame_choose_lanes(self, index);
    struct node_key node = grid_frame_item(self, index).node;
    const struct axis_sizing *sizing = &self->axes.at[axis].value;
    return lanes_item_geometry(
        (struct box_geometry_ref_style_box_style_ref_pair){&self->geometry.value,
                                                           ctx->tree->style(ctx->tree->self, ctx->node)},
        (struct style_box_style_ref_bool_pair){ctx->tree->style(ctx->tree->self, node),
                                               ctx->tree->has_measured_leaf(ctx->tree->self, node)},
        axis, axis_sizing_area(sizing, (struct size_range){at.lane, at.lane + at.span}), at.stack_pos,
        ctx->tree->calc_table(ctx->tree->self), out, error);
}

// lanes.rs:523-565
void grid_frame_stack_item(struct grid_frame *self, const struct step_context *ctx, size_t index,
                           struct item_geometry *geometry, struct fragment_id id) {
    struct placement_item item = grid_frame_item(self, index);
    struct lanes *lanes = self->lanes;
    size_t axis = lanes->grid_axis, stack = 1 - lanes->grid_axis;
    const struct box_geometry *parent = &self->geometry.value;
    const struct fragment *fragment = fragment_arena_borrow(ctx->arena, id);
    struct layout_size size = fragment->size;
    struct baselines lines = fragment->baselines;
    enum height_proof proof = fragment->proof;
    struct layout_unit before = option_unit_or_zero(geometry->margin.at[stack].at[0]);
    struct layout_unit after = option_unit_or_zero(geometry->margin.at[stack].at[1]);
    int64_t outer = layout_unit_raw(before)
                    + layout_unit_raw(types_logical_size(parent->writing, size).at[stack])
                    + layout_unit_raw(after);
    struct size_range own = placement_item_range(item, axis, self->placement.value.first.at[axis]);
    struct lane_place at = {own.start, range_len(own), !placement_item_floats(item, axis),
                            geometry->origin.at[stack] - layout_unit_raw(parent->start.at[stack])};
    lane_state_place(&lanes->state, at, outer, lanes->gap);
    lane_item_list_push(&lanes->items, lane_place_record(at, outer));
    geometry->size.at[stack] = tracks_unit(outer);
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
    const struct style_box_style *parent_style = ctx->tree->style(ctx->tree->self, ctx->node);
    enum style_align_self align = geometry_item_alignment(parent_style, style, stack).first;
    bool kept = align == STYLE_ALIGN_SELF_END || align == STYLE_ALIGN_SELF_FLEX_END
                || align == STYLE_ALIGN_SELF_CENTER || align == STYLE_ALIGN_SELF_STRETCH;
    geometry->align.at[stack] = kept ? align : STYLE_ALIGN_SELF_START;
    lanes->aligned |= align != STYLE_ALIGN_SELF_NORMAL;
    lanes->movable |= geometry->align.at[stack] != STYLE_ALIGN_SELF_START
                      || !geometry->margin.at[stack].at[0].some || !geometry->margin.at[stack].at[1].some;
    if (axis == 0) {
        self->measured_block &= proof != HEIGHT_PROOF_UNPROVED;
        if (style->writing.mode == parent->writing.mode) {
            int64_t top = geometry->origin.at[1] + layout_unit_raw(before);
            lane_state_include_lines(&lanes->state, lines, top);
        }
    }
}

// lanes.rs:567-579
void grid_frame_note_placed(struct grid_frame *self, size_t index, struct layout_size size,
                            struct layout_rect overflow, struct layout_point offset,
                            struct layout_point relative) {
    struct layout_unit width = grid_frame_logical_size(self).at[0];
    struct lanes *lanes = self->lanes;
    struct layout_unit_option_x2 margin = self->laid_out.at[index].geometry.margin.at[1];
    lanes->contained &= lanes_stays_inside(size, overflow, offset, relative, margin, width);
}

// lanes.rs:583-592
void grid_frame_note_lines(struct grid_frame *self, const struct step_context *ctx, size_t index,
                           struct baselines lines) {
    enum types_writing_mode mode =
        ctx->tree->style(ctx->tree->self, grid_frame_item(self, index).node)->writing.mode;
    if (mode == self->geometry.value.writing.mode) {
        const struct item_geometry *geometry = &self->laid_out.at[index].geometry;
        int64_t before = layout_unit_raw(option_unit_or_zero(geometry->margin.at[1].at[0]));
        int64_t start = self->axes.at[1].value.tracks.at[0].start;
        int64_t top = geometry->origin.at[1] + start + before;
        lanes_include_lines(&self->lanes->baselines, lines, top);
    }
}

// lanes.rs:595-636
// Keeps what an edit needs to start from this layout (LLP 1186).
void grid_frame_record_lanes(struct grid_frame *self, const struct step_context *ctx,
                             struct fragment_id fragment) {
    const struct placement_grid_placement *placement = &self->placement.value;
    const struct box_geometry *geometry = &self->geometry.value;
    const struct axis_sizing *columns = &self->axes.at[0].value;
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    struct lanes *lanes = self->lanes;
    if (ctx->provisional.some || lanes->grid_axis != 0 || lanes->movable
        || columns->tracks.count > MAX_FAST_LANES
        || any_collapsed(&columns->tracks, (struct size_range){0, columns->tracks.count})
        || !writing_equal(geometry->writing, (struct writing){}) || !geometry->basis.at[0].some
        || style_box_style_is_scroll_container(style)
        || style->aspect_ratio.some
        // A record numbers its items as the container's children.
        || placement->out_of_flow.count != 0
        || out_of_flows_deref(&fragment_arena_borrow(ctx->arena, fragment)->out_of_flow).count != 0
        || placement->items.count != ctx->tree->node_info(ctx->tree->self, ctx->node).children.count
        || placement->reordered)
        return;
    struct lanes_record record = {};
    record.fragment = fragment;
    record.space = ctx->key.some ? ctx->key.value.first : (struct space_id){};
    record.shape =
        lanes_shape(geometry, style, 0, (struct layout_unit_x2){.at = {axis_sizing_gap(columns), lanes->gap}},
                    lanes->tolerance);
    record.tracks = lanes_track_records(columns->tracks);
    record.checkpoints = TAKE(&lanes->checkpoints);
    record.overflow_contained = lanes->contained && box_geometry_block_holds_content(geometry);
    record.tail = lane_state_checkpoint(&lanes->state, placement->items.count);
    record.items = TAKE(&lanes->items);
    fragment_arena_set_lanes_record(ctx->arena, ctx->node, BOX(record));
    lanes->recorded = true;
}
