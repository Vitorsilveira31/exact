// layout/grid/src/oof.rs
#include "layout-grid.h"

static struct bool_x2 grid_frame_scroll_axes(const struct style_box_style *style);

// oof.rs:11-25
// The shared baseline of one line of a row, or the fallback where none is shared.
static struct layout_unit grid_baselines_line(const struct grid_baselines *self,
                                              const struct axis_sizing *rows, struct layout_unit start,
                                              bool lanes, size_t row, bool last,
                                              struct layout_unit fallback) {
    if (lanes)
        return fallback;
    const int64_t *first = size_i64_map_get(self->shared.at[1].at[0], row);
    const int64_t *end = size_i64_map_get(self->shared.at[1].at[1], row + 1);
    if (!first && !end)
        return fallback;
    struct i64_layout_unit_pair area = axis_sizing_area(rows, (struct size_range){row, row + 1});
    int64_t row_start = (int64_t)layout_unit_raw(start) + area.first;
    struct layout_unit_option first_unit = {};
    struct layout_unit_option end_unit = {};
    if (first)
        first_unit = (struct layout_unit_option){true, tracks_unit(row_start + *first)};
    if (end)
        end_unit = (struct layout_unit_option){
            true, tracks_unit(row_start + (int64_t)layout_unit_raw(area.second) - *end)};
    struct layout_unit_option picked;
    if (last)
        picked = end_unit.some ? end_unit : first_unit;
    else
        picked = first_unit.some ? first_unit : end_unit;
    return picked.some ? picked.value : fallback;
}

// oof.rs:10-30
struct baselines grid_baselines_export(const struct grid_baselines *self, const struct axis_sizing *rows,
                                       struct layout_unit start, bool lanes) {
    struct baselines out = {};
    if (self->first.some) {
        struct layout_unit line = grid_baselines_line(self, rows, start, lanes, self->first.value.first.first,
                                                      false, self->first.value.second);
        out.first = (struct layout_unit_option){true, line};
    }
    if (self->last.some) {
        struct layout_unit line = grid_baselines_line(
            self, rows, start, lanes, self->last.value.first.first - 1, true, self->last.value.second);
        out.last = (struct layout_unit_option){true, line};
    }
    return out;
}

// Ordering of (key, edge) pairs by the key first, as Rust orders tuples.
static int size_pair_compare(struct size_size_pair a, struct size_size_pair b) {
    if (a.first != b.first)
        return a.first < b.first ? -1 : 1;
    return (a.second > b.second) - (a.second < b.second);
}

// oof.rs:36-89
bool grid_frame_position_next(struct grid_frame *self, const struct step_context *ctx,
                              struct frame_step_option *out, enum unit_diagnostic *error) {
    struct placement_grid_placement *placement = &self->placement.value;
    const struct node_key *direct = nullptr;
    if (self->index < placement->out_of_flow.count)
        direct = &placement->out_of_flow.at[self->index];
    struct node_key node;
    struct out_of_flow_option inherited = {};
    if (direct) {
        node = *direct;
        self->index++;
    } else {
        struct out_of_flow *entry = POP_FRONT(&self->positioned);
        if (!entry) {
            self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_PUBLISH};
            *out = (struct frame_step_option){};
            return true;
        }
        node = entry->node;
        inherited = (struct out_of_flow_option){true, *entry};
    }
    struct box_geometry *geometry = &self->geometry.value;
    struct layout_unit_x2 size = grid_frame_logical_size(self);
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, node);
    bool root = (self->kind.kind == QUESTION_KIND_LAYOUT && self->kind.layout.layout_root)
                || (self->kind.kind == QUESTION_KIND_MEASURE && self->kind.measure.layout_root);
    // The grid area is the containing block only where the grid establishes it (CSS Grid 2 §10). A root
    // grid also resolves a child nobody above it can, but a static one keeps the child's static position
    // and its own padding box.
    bool inherited_establishes = inherited.some && inherited.value.containing_block.some;
    bool establishes =
        inherited_establishes
        || style_box_style_contains_positioned(ctx->tree->style(ctx->tree->self, ctx->node), style->position);
    bool contains = establishes || root || !ctx->tree->parent(ctx->tree->self, ctx->node).some;
    if (!contains && inherited.some) {
        PUSH(&self->out_of_flow, inherited.value);
        *out = (struct frame_step_option){};
        return true;
    }
    struct layout_unit_option_x2_x2 edges = {};
    bool free_container = !inherited.some || !inherited.value.containing_block.some;
    if (establishes && free_container) {
        struct size_option stack = grid_frame_stack_axis(self);
        for (size_t axis = 0; axis < 2; axis++) {
            if (stack.some && stack.value == axis)
                continue;
            const struct axis_sizing *sizing = &self->axes.at[axis].value;
            struct i64_option_x2 lines = placement_grid_placement_positioned_lines(
                placement, axis, style->grid_item.placement.at[axis]);
            for (size_t side = 0; side < 2; side++) {
                struct layout_unit_option edge = {};
                if (lines.at[side].some) {
                    struct layout_unit_option found =
                        axis_sizing_positioned_edge(sizing, lines.at[side].value, side == 0);
                    if (found.some)
                        edge = (struct layout_unit_option){
                            true, layout_unit_add_add(found.value, geometry->start.at[axis])};
                }
                edges.at[axis].at[side] = edge;
            }
        }
    }
    struct positioned position;
    TRY(positioned_new(ctx, geometry, size, node, inherited, establishes, edges, &position, error));
    if (!contains) {
        PUSH(&self->out_of_flow, positioned_static_entry(&position));
        *out = (struct frame_step_option){};
        return true;
    }
    *out = (struct frame_step_option){true, grid_frame_ask_positioned(self, ctx, position)};
    return true;
}

// oof.rs:93-105
struct frame_step grid_frame_ask_positioned(struct grid_frame *self, const struct step_context *ctx,
                                            struct positioned position) {
    struct question_kind kind =
        positioned_fit_question(&position.fit, ctx->tree->epoch(ctx->tree->self, position.node),
                                self->kind.kind == QUESTION_KIND_MEASURE);
    struct frame_step step = grid_frame_child_question(ctx, position.node, kind);
    self->pending = (struct layout_grid_pending_option){
        true, {.kind = LAYOUT_GRID_PENDING_POSITIONED, .positioned = position}};
    return step;
}

// oof.rs:108-225
bool grid_frame_place_child(struct grid_frame *self, const struct step_context *ctx, size_t index,
                            enum unit_diagnostic *error) {
    struct placement_item item = grid_frame_item(self, index);
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item.node);
    struct laid_out_item *laid = &self->laid_out.at[index];
    struct fragment_id id = laid->id;
    struct item_geometry *geometry = &laid->geometry;
    const struct fragment *frag = fragment_arena_borrow(ctx->arena, id);
    struct layout_size f_size = frag->size;
    struct baselines f_baselines = frag->baselines;
    struct layout_rect f_overflow = fragment_overflow_for_parent(frag, style);
    bool has_oof = out_of_flows_deref(&frag->out_of_flow).count > 0;
    struct box_geometry *parent = &self->geometry.value;
    struct writing writing = parent->writing;
    struct layout_unit_x2 size = types_logical_size(writing, f_size);
    struct size_range row = grid_frame_range(self, item, 1);
    size_t column = grid_frame_range(self, item, 0).start;
    int64_t offset[2];
    for (size_t axis = 0; axis < 2; axis++)
        offset[axis] = item_geometry_offset(geometry, axis, size.at[axis]);
    struct layout_unit_option_x2 area;
    for (size_t axis = 0; axis < 2; axis++)
        area.at[axis] = (struct layout_unit_option){true, geometry->size.at[axis]};
    struct size_option stack = grid_frame_stack_axis(self);
    if (stack.some) {
        offset[stack.value] += self->axes.at[stack.value].value.tracks.at[0].start;
        area.at[stack.value] = box_geometry_definite(parent, stack.value);
    }
    for (size_t axis = 0; axis < 2; axis++) {
        struct layout_unit_bool_pair_option baseline =
            item_geometry_baseline(geometry, parent, axis, size.at[axis], f_baselines);
        if (!baseline.some)
            continue;
        struct layout_unit b = baseline.value.first;
        bool use_end = baseline.value.second;
        struct size_size_pair sharing = layout_grid_sharing_edge(grid_frame_range(self, item, axis), use_end);
        const int64_t *distance =
            size_i64_map_get(self->baselines.shared.at[axis].at[sharing.first], sharing.second);
        if (!distance)
            continue;
        int64_t shared = use_end ? (int64_t)layout_unit_raw(geometry->size.at[axis]) - *distance : *distance;
        offset[axis] = geometry->origin.at[axis] + shared - layout_unit_raw(b);
    }
    struct grid_baselines *lines = &self->baselines;
    struct size_size_pair first = {row.start, column};
    struct size_size_pair last = {row.end, column};
    if (self->placement.value.has_table_parts) {
        // A row without a shared baseline uses the furthest content edge of the cells
        // that start in it, within the row, or else its top (CSS Tables 3 §3.10).
        bool cell = style->display == STYLE_DISPLAY_TABLE_CELL
                    || (style->part.some && style->part.value == BOX_PART_TABLE_CELL);
        if (cell || (style->part.some && style->part.value == BOX_PART_TABLE_ROW)) {
            struct layout_unit height = {};
            if (cell) {
                struct layout_unit_x2_x2 pad = geometry_logical_sides(writing, frag->padding);
                struct layout_unit_x2_x2 bor = geometry_logical_sides(writing, frag->border);
                struct layout_unit edges = layout_unit_add_add(pad.at[1].at[1], bor.at[1].at[1]);
                const struct axis_sizing *rows = &self->axes.at[1].value;
                struct i64_layout_unit_pair room =
                    axis_sizing_area(rows, (struct size_range){row.start, row.start + 1});
                height =
                    MAX_OF(layout_unit_compare,
                           layout_unit_sub_sub(MIN_OF(layout_unit_compare, size.at[1], room.second), edges),
                           (struct layout_unit){});
            }
            struct layout_unit edge = tracks_unit(offset[1] + layout_unit_raw(height));
            struct size_size_pair key = {row.start, 0};
            if (!lines->first.some || size_pair_compare(key, lines->first.value.first) < 0
                || (size_pair_compare(key, lines->first.value.first) == 0
                    && layout_unit_compare(edge, lines->first.value.second) > 0))
                lines->first = (struct size_size_pair_layout_unit_pair_option){true, {key, edge}};
            struct size_size_pair next_key = {row.start + 1, 0};
            int c = size_pair_compare(next_key, lines->last.value.first);
            if (!lines->last.some || c > 0
                || (c == 0 && layout_unit_compare(edge, lines->last.value.second) > 0))
                lines->last = (struct size_size_pair_layout_unit_pair_option){true, {next_key, edge}};
        }
    } else if (!style->grid_container.projected_subgrid && !(stack.some && stack.value == 1)) {
        struct layout_unit_x2 exported = baselines_for_export(
            f_baselines, writing.mode, parent->text_orientation, style->writing.mode, size.at[1]);
        struct layout_unit start = tracks_unit(offset[1] + layout_unit_raw(exported.at[0]));
        struct layout_unit end = tracks_unit(offset[1] + layout_unit_raw(exported.at[1]));
        if (!lines->first.some || size_pair_compare(first, lines->first.value.first) < 0)
            lines->first = (struct size_size_pair_layout_unit_pair_option){true, {first, start}};
        // Row lanes export the first item of their last row, and a grid the last one.
        int c = size_pair_compare(last, lines->last.value.first);
        if (!lines->last.some || c > 0 || (c == 0 && !stack.some))
            lines->last = (struct size_size_pair_layout_unit_pair_option){true, {last, end}};
    }
    struct i64_x2 off = {{offset[0], offset[1]}};
    struct layout_point flow = geometry_physical_offset(writing, grid_frame_logical_size(self), size, off);
    struct layout_point relative = {};
    if (style->position == STYLE_POSITION_RELATIVE)
        TRY(positioned_relative_offset(style->inset, area, writing, ctx->tree->calc_table(ctx->tree->self),
                                       &relative, error));
    struct layout_point point = {layout_unit_add_add(flow.x, relative.x),
                                 layout_unit_add_add(flow.y, relative.y)};
    if (self->lanes) {
        grid_frame_note_placed(self, index, f_size, f_overflow, point, relative);
        grid_frame_note_lines(self, ctx, index, f_baselines);
    }
    struct placed_child placed = {point, id};
    grid_frame_place_fragment(self, ctx, placed, f_overflow, has_oof, true);
    self->laid_out_held_from = index + 1;
    return true;
}

// oof.rs:230-232
// A grid scroll container's reversed physical axes; content alignment opens no start side (the
// pinned browser's `scroll-content-alignment` controls).
static struct bool_x2 grid_frame_scroll_axes(const struct style_box_style *style) {
    return writing_reversed_physical_axes(style->writing);
}

// oof.rs:234-264
void grid_frame_place_fragment(struct grid_frame *self, const struct step_context *ctx,
                               struct placed_child placed, struct layout_rect overflow, bool has_oof,
                               bool in_flow) {
    struct layout_point offset = placed.offset;
    // One accumulator a contribution: a scroll container publishes its
    // scroll bounds; any other grid its overflow rectangle, which a
    // child's contribution already unites with its border box.
    if (self->scroll_content.some) {
        const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
        struct layout_rect port = style_box_style_scrollport(
            style, types_physical_size(style->writing, grid_frame_logical_size(self)));
        struct bool_x2 axes = grid_frame_scroll_axes(style);
        scroll_content_include_reachable(&self->scroll_content.value, overflow, offset, port, axes);
    } else {
        self->overflow = geometry_union(self->overflow, overflow, offset);
    }
    // In-flow fragments are held from layout through placement.
    if (in_flow)
        child_list_push_retained(&self->children, ctx->arena, placed);
    else
        child_list_push(&self->children, ctx->arena, placed);
    if (has_oof)
        self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_FORWARD, .forward = {0, in_flow}};
}

// oof.rs:266-268
struct frame_step grid_frame_finish_layout(struct grid_frame *self) {
    struct fragment_id root = TAKE(&self->refs.root).value;
    return (struct frame_step){.kind = FRAME_STEP_FINISH,
                               .finish = {.kind = FRAME_ANSWER_LAYOUT, .layout = root}};
}

// oof.rs:271-335
void grid_frame_publish(struct grid_frame *self, const struct step_context *ctx) {
    struct box_geometry *geometry = &self->geometry.value;
    struct layout_unit inner = self->axes.at[1].value.fit.inner;
    enum height_proof proof =
        box_geometry_height_proof(geometry, inner, self->measured_block, self->lanes != nullptr);
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, ctx->node);
    struct layout_size size = types_physical_size(geometry->writing, grid_frame_logical_size(self));
    struct bool_x2 reverse = grid_frame_scroll_axes(style);
    struct size_option stack = grid_frame_stack_axis(self);
    // The tracks hold the items' margins and end before the padding (CSS Grid 2 §7.1);
    // an item itself adds visual overflow only. Chromium counts a stack from the start
    // of its container, wherever it is aligned.
    struct i64_x2 spans[2] = {};
    bool spans_ok = true;
    for (size_t axis = 0; axis < 2; axis++) {
        if (!self->axes.at[axis].some) {
            spans_ok = false;
            continue;
        }
        struct i64_x2 track = axis_sizing_track_span(&self->axes.at[axis].value);
        bool stacked = stack.some && stack.value == axis;
        spans[axis] = stacked ? (struct i64_x2){{0, track.at[1] - track.at[0]}} : track;
    }
    struct layout_unit_x2 container = grid_frame_logical_size(self);
    if (self->scroll_content.some && spans_ok) {
        struct layout_unit_x2 logical = {};
        struct i64_x2 origin = {};
        for (size_t axis = 0; axis < 2; axis++) {
            logical.at[axis] = tracks_unit(spans[axis].at[1] - spans[axis].at[0]);
            origin.at[axis] = (int64_t)layout_unit_raw(geometry->start.at[axis]) + spans[axis].at[0];
        }
        scroll_content_include_flow(&self->scroll_content.value,
                                    geometry_physical_offset(geometry->writing, container, logical, origin),
                                    types_physical_size(geometry->writing, logical), (struct layout_sides){},
                                    geometry->padding, writing_reversed_physical_axes(geometry->writing));
    }
    struct scroll_geometry *scroll = nullptr;
    if (self->scroll_content.some)
        scroll = scroll_content_finish(self->scroll_content.value, style, size, reverse);
    struct baselines_option lane_baselines = {};
    if (self->lanes)
        lane_baselines = lanes_baselines(self->lanes);
    struct baselines baselines = lane_baselines.some
                                     ? lane_baselines.value
                                     : grid_baselines_export(&self->baselines, &self->axes.at[1].value,
                                                             geometry->start.at[1], self->lanes != nullptr);
    struct fragment root_fragment = fragment_default();
    root_fragment.node = ctx->node;
    root_fragment.key = ctx->key.value;
    root_fragment.size = size;
    root_fragment.children = TAKE(&self->children);
    root_fragment.out_of_flow = out_of_flows_from_out_of_flow_list(TAKE(&self->out_of_flow));
    root_fragment.baselines = baselines;
    root_fragment.padding = geometry->padding;
    root_fragment.border = style->border;
    root_fragment.overflow = scroll ? scroll_geometry_border_overflow(*scroll, size) : self->overflow;
    root_fragment.scroll = scroll;
    root_fragment.proof = proof;
    root_fragment.provisional = ctx->provisional;
    struct fragment_id root = fragment_arena_insert(ctx->arena, root_fragment);
    if (self->lanes)
        grid_frame_record_lanes(self, ctx, root);
    self->refs.root = (struct fragment_id_option){true, root};
    self->phase = (struct layout_grid_phase){.kind = LAYOUT_GRID_PHASE_RELEASE};
}
