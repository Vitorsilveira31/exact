// layout/grid/src/placement.rs
#include "layout-grid.h"

// placement.rs:10-12
struct layout_refusal placement_track_limit_for(size_t max) {
    return (struct layout_refusal){.kind = LAYOUT_REFUSAL_GRID_TRACK_LIMIT, .grid_track_limit = {max}};
}

// placement.rs:14-16
struct layout_refusal placement_track_limit(void) {
    return placement_track_limit_for(PLACEMENT_MAX_GRID_TRACKS);
}

// placement.rs:18-32
bool placement_extent_after(int64_t first, int64_t end, int64_t start, int64_t span, size_t max, int64_t *out,
                            struct layout_refusal *error) {
    int64_t reach, size;
    if (__builtin_add_overflow(start, span, &reach)) {
        *error = placement_track_limit_for(max);
        return false;
    }
    reach = reach > end ? reach : end;
    int64_t low = first < start ? first : start;
    if (__builtin_sub_overflow(reach, low, &size) || size > (int64_t)max) {
        *error = placement_track_limit_for(max);
        return false;
    }
    *out = reach;
    return true;
}

// placement.rs:34-41
static int64_t placement_line_index(int32_t line, int64_t explicit) {
    int64_t n = line;
    if (n < 0)
        return explicit + 1 + n;
    return n - 1;
}

// placement.rs:74-90
struct i64_option_i64_pair placement(struct style_grid_line_x2 arg0, int64_t explicit) {
    struct style_grid_line start = arg0.at[0], end = arg0.at[1];
    if (start.kind == STYLE_GRID_LINE_LINE && end.kind == STYLE_GRID_LINE_LINE) {
        int64_t a = placement_line_index(start.line, explicit);
        int64_t b = placement_line_index(end.line, explicit);
        int64_t d = a - b;
        if (d < 0)
            d = -d;
        return (struct i64_option_i64_pair){{true, a < b ? a : b}, d > 1 ? d : 1};
    }
    if (start.kind == STYLE_GRID_LINE_LINE && end.kind == STYLE_GRID_LINE_SPAN) {
        return (struct i64_option_i64_pair){{true, placement_line_index(start.line, explicit)},
                                            (int64_t)(end.span > 1 ? end.span : 1)};
    }
    if (start.kind == STYLE_GRID_LINE_SPAN && end.kind == STYLE_GRID_LINE_LINE) {
        int64_t span = (int64_t)(start.span > 1 ? start.span : 1);
        return (struct i64_option_i64_pair){{true, placement_line_index(end.line, explicit) - span}, span};
    }
    if (start.kind == STYLE_GRID_LINE_LINE && end.kind == STYLE_GRID_LINE_AUTO)
        return (struct i64_option_i64_pair){{true, placement_line_index(start.line, explicit)}, 1};
    if (start.kind == STYLE_GRID_LINE_AUTO && end.kind == STYLE_GRID_LINE_LINE)
        return (struct i64_option_i64_pair){{true, placement_line_index(end.line, explicit) - 1}, 1};
    if (start.kind == STYLE_GRID_LINE_SPAN || end.kind == STYLE_GRID_LINE_SPAN) {
        const struct style_grid_line *s = start.kind == STYLE_GRID_LINE_SPAN ? &start : &end;
        return (struct i64_option_i64_pair){{false, 0}, (int64_t)(s->span > 1 ? s->span : 1)};
    }
    return (struct i64_option_i64_pair){{false, 0}, 1};
}

// placement.rs:101-104
struct size_range placement_item_range(struct placement_item self, size_t axis, int64_t first) {
    size_t start = (size_t)(self.start.at[axis] - first);
    return (struct size_range){start, start + (size_t)self.span.at[axis]};
}

// placement.rs:107-109
bool placement_item_floats(struct placement_item self, size_t axis) {
    return !self.definite.at[axis].some;
}

// placement.rs:112-114
void placement_item_place(struct placement_item *self, size_t axis, size_t start, int64_t first) {
    self->start.at[axis] = first + (int64_t)start;
}

// placement.rs:124-126
struct placement_candidate placement_candidate_new(struct i64_x2 start) {
    return (struct placement_candidate){start, start};
}

// placement.rs:128-135
bool placement_candidate_advance(struct placement_candidate *self, struct i64_x2 span) {
    self->cell.at[0] += 1;
    if (self->cell.at[0] == self->start.at[0] + span.at[0]) {
        self->cell.at[0] = self->start.at[0];
        self->cell.at[1] += 1;
    }
    return self->cell.at[1] == self->start.at[1] + span.at[1];
}

// placement.rs:160-172
bool placement_occupancy_is_set(const struct placement_occupancy *self, struct i64_x2 arg1) {
    size_t c = (size_t)(arg1.at[0] - self->origin.at[0]);
    size_t r = (size_t)(arg1.at[1] - self->origin.at[1]);
    if (c < 64)
        return r < self->narrow.count && (self->narrow.at[r] & (1ull << c)) != 0;
    uint64_t *bits = size_x2_u64_map_get(self->wide, (struct size_x2){{r, c >> 6}});
    return bits && (*bits & (1ull << (c & 63))) != 0;
}

// placement.rs:175-186
void placement_occupancy_set(struct placement_occupancy *self, struct i64_x2 arg1) {
    size_t c = (size_t)(arg1.at[0] - self->origin.at[0]);
    size_t r = (size_t)(arg1.at[1] - self->origin.at[1]);
    if (c < 64) {
        while ((size_t)self->narrow.count <= r)
            PUSH(&self->narrow, 0);
        self->narrow.at[r] |= 1ull << c;
    } else {
        uint64_t *bits = size_x2_u64_map_entry(&self->wide, (struct size_x2){{r, c >> 6}}, nullptr);
        *bits |= 1ull << (c & 63);
    }
}

// placement.rs:188-191
bool placement_occupancy_clear_step(struct placement_occupancy *self) {
    self->narrow.count = 0;
    bool empty = self->wide.count == 0;
    if (!empty)
        REMOVE(&self->wide, 0, 1);
    return empty;
}

// placement.rs:203-211
void placement_group_push(struct placement_group *self, size_t index) {
    if (self->first.start >= self->first.end)
        self->first = (struct size_range){index, index + 1};
    else if (index == self->first.end)
        self->first.end += 1;
    else
        PUSH(&self->rest, index);
}

// placement.rs:213-219
struct size_option placement_group_get(const struct placement_group *self, size_t at) {
    size_t len = self->first.end > self->first.start ? self->first.end - self->first.start : 0;
    if (at < len)
        return (struct size_option){true, self->first.start + at};
    if (at - len < self->rest.count)
        return (struct size_option){true, self->rest.at[at - len]};
    return (struct size_option){};
}

// placement.rs:259-263
static void placement_retire_map_i32_size_pair_placement_item(const struct fragment_arena *arena,
                                                              struct i32_size_pair_placement_item_map *map) {
    (void)arena;
    *map = (struct i32_size_pair_placement_item_map){};
}

// placement.rs:259-263
static void placement_retire_map_i64_i64(const struct fragment_arena *arena, struct i64_i64_map *map) {
    (void)arena;
    *map = (struct i64_i64_map){};
}

// placement.rs:259-263
static void placement_retire_map_i64_option_i64_x2_pair_i64_x2(
    const struct fragment_arena *arena, struct i64_option_i64_x2_pair_i64_x2_map *map) {
    (void)arena;
    *map = (struct i64_option_i64_x2_pair_i64_x2_map){};
}

// placement.rs:259-263
static void placement_retire_map_size_x2_u64(const struct fragment_arena *arena,
                                             struct size_x2_u64_map *map) {
    (void)arena;
    *map = (struct size_x2_u64_map){};
}

// placement.rs:266-275
void placement_grid_placement_retire(struct placement_grid_placement *self,
                                     const struct fragment_arena *arena) {
    placement_retire_map_i32_size_pair_placement_item(arena, &self->ordered);
    self->occupied.narrow.count = 0;
    placement_retire_map_size_x2_u64(arena, &self->occupied.wide);
    placement_retire_map_i64_i64(arena, &self->locked_cursor);
    placement_retire_map_i64_option_i64_x2_pair_i64_x2(arena, &self->dense_cursor);
    for (size_t i = 0; i < 2; i++) {
        if (self->coverage.at[i].some) {
            struct i64_i64_map coverage = self->coverage.at[i].value;
            self->coverage.at[i] = (struct i64_i64_map_option){};
            placement_retire_map_i64_i64(arena, &coverage);
        }
    }
}

// placement.rs:278-324
bool placement_grid_placement_new(struct layout_tree *tree, struct node_key grid, struct size_x2 explicit,
                                  struct box_children (*children_of)(struct node_key),
                                  struct placement_grid_placement *out, struct layout_refusal *error) {
    const struct style_box_style *style = tree->style(tree->self, grid);
    const struct grid_container_style *container = &style->grid_container;
    size_t max_tracks =
        container->track_limit.some ? (size_t)container->track_limit.value : PLACEMENT_MAX_GRID_TRACKS;
    for (size_t i = 0; i < 2; i++) {
        if (explicit.at[i] > max_tracks) {
            *error = placement_track_limit_for(max_tracks);
            return false;
        }
    }
    *out = (struct placement_grid_placement){
        .table = style->display == STYLE_DISPLAY_TABLE,
        .explicit = {(int64_t)explicit.at[0], (int64_t)explicit.at[1]},
        .max_tracks = max_tracks,
        .end = {(int64_t)explicit.at[0], (int64_t)explicit.at[1]},
        .children = children_of(grid),
        .phase = {.kind = PLACEMENT_PHASE_GATHER, .gather = 0},
        .minor = container->auto_flow.axis == GRID_FLOW_AXIS_COLUMN,
        .dense = container->auto_flow.packing == GRID_PACKING_DENSE,
    };
    return true;
}

// placement.rs:327-334
struct placement_grid_placement placement_grid_placement_for_lanes(struct placement_grid_placement self,
                                                                   size_t grid_axis) {
    size_t stack = 1 - grid_axis;
    self.lanes = true;
    self.minor = grid_axis;
    self.explicit.at[stack] = 0;
    self.end.at[stack] = 1;
    return self;
}

// placement.rs:338-373
bool placement_grid_placement_finish_lanes(struct placement_grid_placement *self,
                                           struct layout_refusal *error) {
    size_t axis = self->minor;
    int64_t first = self->first.at[axis];
    int64_t extent;
    if (!placement_extent_after(first, self->end.at[axis], first, self->max_auto_span, self->max_tracks,
                                &extent, error))
        return false;
    self->end.at[axis] = extent;
    int64_t floating = 0;
    EACH (item, self->items) {
        struct i64_option start = item->definite.at[axis];
        item->start.at[axis] = start.some ? start.value : first;
        if (!start.some) {
            floating += item->span.at[axis];
            continue;
        }
        int64_t end = start.value + item->span.at[axis];
        if (!self->last.at[axis].some || self->last.at[axis].value < end)
            self->last.at[axis] = (struct i64_option){true, end};
        if (self->coverage.at[axis].some) {
            struct i64_i64_map *coverage = &self->coverage.at[axis].value;
            (*i64_i64_map_entry(coverage, start.value, nullptr)) += 1;
            (*i64_i64_map_entry(coverage, end, nullptr)) -= 1;
        }
    }
    if (floating == 0)
        placement_grid_placement_end_at_last_item(self);
    if (self->coverage.at[axis].some) {
        struct i64_i64_map *coverage = &self->coverage.at[axis].value;
        (*i64_i64_map_entry(coverage, first, nullptr)) += 1;
        (*i64_i64_map_entry(coverage, first + floating, nullptr)) -= 1;
    }
    self->phase = (struct placement_phase){.kind = PLACEMENT_PHASE_DONE};
    return true;
}

// placement.rs:377-383
void placement_grid_placement_end_at_last_item(struct placement_grid_placement *self) {
    for (size_t axis = 0; axis < 2; axis++) {
        if (self->explicit.at[axis] == 0 && self->last.at[axis].some)
            self->end.at[axis] = self->last.at[axis].value;
    }
}

// placement.rs:386-395
void placement_grid_placement_enqueue_item(struct placement_grid_placement *self, struct placement_item item,
                                           size_t major, size_t minor) {
    bool definite_major = item.definite.at[major].some;
    bool definite_minor = item.definite.at[minor].some;
    size_t group = definite_major ? (definite_minor ? 0 : 1) : 2;
    placement_group_push(&self->queue.at[group], self->items.count);
    PUSH(&self->items, item);
}

// placement.rs:398-416
struct i64_option_x2 placement_grid_placement_positioned_lines(const struct placement_grid_placement *self,
                                                               size_t axis, struct style_grid_line_x2 arg2) {
    struct style_grid_line start = arg2.at[0], end = arg2.at[1];
    int64_t explicit = self->explicit.at[axis];
    struct i64_option_x2 lines;
    if (start.kind == STYLE_GRID_LINE_LINE && end.kind == STYLE_GRID_LINE_AUTO) {
        lines = (struct i64_option_x2){{{true, placement_line_index(start.line, explicit)}, {}}};
    } else if (start.kind == STYLE_GRID_LINE_AUTO && end.kind == STYLE_GRID_LINE_LINE) {
        lines = (struct i64_option_x2){{{}, {true, placement_line_index(end.line, explicit)}}};
    } else {
        struct i64_option_i64_pair p = placement(arg2, explicit);
        lines.at[0] = p.first;
        lines.at[1] =
            p.first.some ? (struct i64_option){true, p.first.value + p.second} : (struct i64_option){};
    }
    for (size_t i = 0; i < 2; i++) {
        int64_t v = lines.at[i].value;
        if (lines.at[i].some && !(self->first.at[axis] <= v && v <= self->end.at[axis]))
            lines.at[i] = (struct i64_option){};
    }
    return lines;
}
