// layout/grid/src/placement.rs
#include "layout-grid.h"

enum : size_t { CELLS_PER_CHARGE = 64 };

static int64_t saturating_add(int64_t a, int64_t b) {
    int64_t sum;
    if (__builtin_add_overflow(a, b, &sum))
        return b > 0 ? INT64_MAX : INT64_MIN;
    return sum;
}

static int64_t unwrap_i64(struct i64_option option) {
    if (!option.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return option.value;
}

static bool range_is_empty(struct size_range range) {
    return !(range.start < range.end);
}

// The index of the item at the cursor of the current group.
static size_t placement_current_item(const struct placement_grid_placement *self) {
    struct size_option index = placement_group_get(&self->queue.at[self->group], self->index);
    if (!index.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return index.value;
}

// Removes the first item of the ordered map into `out`; false when the map is empty.
static bool placement_pop_ordered(struct i32_size_pair_placement_item_map *map, struct placement_item *out) {
    struct i32_size_pair_placement_item_map_entry *first = FIRST(*map);
    if (!first)
        return false;
    *out = first->value;
    REMOVE(map, 0, 1);
    return true;
}

static bool placement_drop_first_locked(struct i64_i64_map *map) {
    if (!map->count)
        return false;
    REMOVE(map, 0, 1);
    return true;
}

static bool placement_drop_first_dense(struct i64_option_i64_x2_pair_i64_x2_map *map) {
    if (!map->count)
        return false;
    REMOVE(map, 0, 1);
    return true;
}

// A locked minor start moves the item to the next row when it is before the cursor.
static void placement_locked_minor(struct i64_x2 *start, struct i64_option locked, size_t major,
                                   size_t minor) {
    if (!locked.some)
        return;
    if (locked.value < start->at[minor])
        start->at[major] += 1;
    start->at[minor] = locked.value;
}

// The next item of the zero-order or negative-order sequence, or the end of the gather.
static void placement_step_sort(struct placement_grid_placement *self) {
    size_t minor = self->minor;
    size_t major = 1 - minor;
    bool negative = self->ordered.count && FIRST(self->ordered)->key.first < 0;
    struct placement_item next = {};
    bool found;
    if (negative) {
        found = placement_pop_ordered(&self->ordered, &next);
    } else if (self->order_zero_cursor < self->order_zero.count) {
        next = self->order_zero.at[self->order_zero_cursor++];
        found = true;
    } else {
        found = placement_pop_ordered(&self->ordered, &next);
    }
    if (found) {
        placement_grid_placement_enqueue_item(self, next, major, minor);
        return;
    }
    self->order_zero = (struct placement_item_list){};
    self->occupied.origin = self->first;
    self->phase = (struct placement_phase){PLACEMENT_PHASE_START};
}

// Reads the next child: places its item or records it as out of flow.
static bool placement_step_gather(struct placement_grid_placement *self, struct layout_tree *tree, size_t i,
                                  bool *out, struct layout_refusal *error) {
    size_t minor = self->minor;
    size_t major = 1 - minor;
    struct node_key_option_option child = box_children_step(&self->children, tree);
    if (!child.some) {
        if (!self->ordered.count) {
            self->occupied.origin = self->first;
            self->phase = (struct placement_phase){PLACEMENT_PHASE_START};
        } else {
            self->order_zero = TAKE(&self->items);
            self->order_zero_cursor = 0;
            for (size_t g = 0; g < 3; g++) {
                self->queue.at[g].first = (struct size_range){};
                self->queue.at[g].rest.count = 0;
            }
            self->phase = (struct placement_phase){PLACEMENT_PHASE_SORT};
        }
        *out = false;
        return true;
    }
    if (!child.value.some) {
        *out = false;
        return true;
    }
    struct node_key node = child.value.value;
    self->phase = (struct placement_phase){PLACEMENT_PHASE_GATHER, .gather = i + 1};
    const struct style_box_style *style = tree->style(tree->self, node);
    if (style->position == STYLE_POSITION_ABSOLUTE || style->position == STYLE_POSITION_FIXED) {
        PUSH(&self->out_of_flow, node);
        *out = false;
        return true;
    }
    bool cell = style->display == STYLE_DISPLAY_TABLE_CELL;
    self->has_table_cells |= self->table && cell;
    self->has_table_parts |= self->table && (cell || style->part.some);
    if (self->intrinsic_grid_mode.some
        && types_writing_mode_is_vertical(self->intrinsic_grid_mode.value)
               != types_writing_mode_is_vertical(style->writing.mode)
        && geometry_orthogonal_fit_reads_edges(style, tree->calc_table(tree->self))) {
        self->measure_intrinsic_rows = true;
        self->intrinsic_grid_mode = (struct types_writing_mode_option){};
    }
    struct i64_option_i64_pair axes[2];
    for (size_t axis = 0; axis < 2; axis++) {
        if (self->lanes && axis == major)
            axes[axis] = (struct i64_option_i64_pair){.second = 1};
        else
            axes[axis] = placement(style->grid_item.placement.at[axis], self->explicit.at[axis]);
    }
    struct i64_option_x2 definite;
    struct i64_x2 span;
    for (size_t axis = 0; axis < 2; axis++) {
        definite.at[axis] = axes[axis].first;
        span.at[axis] = axes[axis].second;
    }
    for (size_t axis = 0; axis < 2; axis++) {
        if (span.at[axis] > (int64_t)self->max_tracks) {
            *error = placement_track_limit_for(self->max_tracks);
            return false;
        }
        if (definite.at[axis].some) {
            int64_t end;
            TRY(placement_extent_after(self->first.at[axis], self->end.at[axis], definite.at[axis].value,
                                       span.at[axis], self->max_tracks, &end, error));
            self->end.at[axis] = end;
            if (definite.at[axis].value < self->first.at[axis])
                self->first.at[axis] = definite.at[axis].value;
        } else if (axis == minor) {
            if (span.at[axis] > self->max_auto_span)
                self->max_auto_span = span.at[axis];
        }
    }
    struct placement_item item = {.node = node, .definite = definite, .span = span};
    self->reordered |= style->order != 0;
    if (style->order == 0)
        placement_grid_placement_enqueue_item(self, item, major, minor);
    else
        i32_size_pair_placement_item_map_put(&self->ordered, (struct i32_size_pair){style->order, i}, item);
    *out = false;
    return true;
}

// Chooses where the next item of the current group starts, or ends the group.
static bool placement_step_start(struct placement_grid_placement *self, bool *out,
                                 struct layout_refusal *error) {
    size_t minor = self->minor;
    size_t major = 1 - minor;
    if (self->lanes) {
        TRY(placement_grid_placement_finish_lanes(self, error));
        *out = true;
        return true;
    }
    struct size_option slot = placement_group_get(&self->queue.at[self->group], self->index);
    if (!slot.some) {
        if (self->group == 2) {
            placement_grid_placement_end_at_last_item(self);
            self->phase = (struct placement_phase){PLACEMENT_PHASE_CLEAR_OCCUPANCY};
            *out = false;
            return true;
        }
        self->group += 1;
        self->index = 0;
        if (self->group == 2) {
            int64_t end;
            TRY(placement_extent_after(self->first.at[minor], self->end.at[minor], self->first.at[minor],
                                       self->max_auto_span, self->max_tracks, &end, error));
            self->end.at[minor] = end;
            self->cursor = self->first;
        }
        *out = false;
        return true;
    }
    struct placement_item item = self->items.at[slot.value];
    struct i64_x2 start = self->first;
    struct i64_option_x2 axes = item.definite;
    switch (self->group) {
    case 0: {
        struct i64_x2 placed = {{unwrap_i64(axes.at[0]), unwrap_i64(axes.at[1])}};
        if (range_is_empty(self->queue.at[1].first) && range_is_empty(self->queue.at[2].first)) {
            self->items.at[slot.value].start = placed;
            self->phase = (struct placement_phase){PLACEMENT_PHASE_PLACED};
        } else {
            self->phase =
                (struct placement_phase){PLACEMENT_PHASE_MARK, .mark = placement_candidate_new(placed)};
        }
        *out = false;
        return true;
    }
    case 1:
        start.at[major] = unwrap_i64(axes.at[major]);
        if (!self->dense) {
            int64_t *locked = i64_i64_map_get(self->locked_cursor, start.at[major]);
            if (locked)
                start.at[minor] = *locked;
        }
        break;
    default:
        if (self->dense) {
            struct i64_option_i64_x2_pair key = {axes.at[minor], item.span};
            struct i64_x2 *saved = i64_option_i64_x2_pair_i64_x2_map_get(self->dense_cursor, key);
            if (saved)
                start = *saved;
            else
                placement_locked_minor(&start, axes.at[minor], major, minor);
        } else {
            start = self->cursor;
            placement_locked_minor(&start, axes.at[minor], major, minor);
        }
        break;
    }
    self->phase = (struct placement_phase){PLACEMENT_PHASE_PROBE, .probe = placement_candidate_new(start)};
    *out = false;
    return true;
}

// Writes the placed item's span into the occupancy and the extents, and advances the group.
static bool placement_step_placed(struct placement_grid_placement *self, bool *out,
                                  struct layout_refusal *error) {
    size_t minor = self->minor;
    size_t major = 1 - minor;
    struct placement_item item = self->items.at[placement_current_item(self)];
    for (size_t axis = 0; axis < 2; axis++) {
        int64_t end;
        TRY(placement_extent_after(self->first.at[axis], self->end.at[axis], item.start.at[axis],
                                   item.span.at[axis], self->max_tracks, &end, error));
        self->end.at[axis] = end;
        int64_t reach = item.start.at[axis] + item.span.at[axis];
        if (!self->last.at[axis].some || reach > self->last.at[axis].value)
            self->last.at[axis] = (struct i64_option){true, reach};
        if (self->coverage.at[axis].some) {
            struct i64_i64_map *coverage = &self->coverage.at[axis].value;
            int64_t start = item.start.at[axis];
            *i64_i64_map_entry(coverage, start, nullptr) += 1;
            *i64_i64_map_entry(coverage, start + item.span.at[axis], nullptr) -= 1;
        }
    }
    if (self->group == 1 && !self->dense) {
        // Only for items that start in the same row, as browsers do.
        int64_t end = item.start.at[minor] + item.span.at[minor];
        i64_i64_map_put(&self->locked_cursor, item.start.at[major], end);
    }
    if (self->group == 2) {
        if (self->dense) {
            struct i64_x2 next = item.start;
            if (item.definite.at[minor].some)
                next.at[major] += item.span.at[major];
            else
                next.at[minor] += item.span.at[minor];
            struct i64_option_i64_x2_pair key = {item.definite.at[minor], item.span};
            i64_option_i64_x2_pair_i64_x2_map_put(&self->dense_cursor, key, next);
        } else {
            self->cursor = item.start;
        }
    }
    self->index += 1;
    self->phase = (struct placement_phase){PLACEMENT_PHASE_START};
    *out = false;
    return true;
}

// Advance one bounded step. Areas are available once this returns true.
// placement.rs:429-676
bool placement_grid_placement_step(struct placement_grid_placement *self, struct layout_tree *tree, bool *out,
                                   struct layout_refusal *error) {
    switch (self->phase.kind) {
    case PLACEMENT_PHASE_GATHER:
        return placement_step_gather(self, tree, self->phase.gather, out, error);
    case PLACEMENT_PHASE_SORT:
        placement_step_sort(self);
        break;
    case PLACEMENT_PHASE_START:
        return placement_step_start(self, out, error);
    case PLACEMENT_PHASE_PROBE: {
        struct placement_item item = self->items.at[placement_current_item(self)];
        struct placement_phase next;
        TRY(placement_grid_placement_probe(self, self->phase.probe, item, &next, error));
        self->phase = next;
        break;
    }
    case PLACEMENT_PHASE_MARK: {
        struct placement_candidate candidate = self->phase.mark;
        struct placement_item *item = &self->items.at[placement_current_item(self)];
        for (size_t n = 0; n < CELLS_PER_CHARGE; n++) {
            placement_occupancy_set(&self->occupied, candidate.cell);
            if (placement_candidate_advance(&candidate, item->span)) {
                item->start = candidate.start;
                self->phase = (struct placement_phase){PLACEMENT_PHASE_PLACED};
                *out = false;
                return true;
            }
        }
        self->phase = (struct placement_phase){PLACEMENT_PHASE_MARK, .mark = candidate};
        break;
    }
    case PLACEMENT_PHASE_PLACED:
        return placement_step_placed(self, out, error);
    case PLACEMENT_PHASE_CLEAR_OCCUPANCY:
        for (size_t n = 0; n < CELLS_PER_CHARGE; n++) {
            if (placement_occupancy_clear_step(&self->occupied)
                && !placement_drop_first_locked(&self->locked_cursor)
                && !placement_drop_first_dense(&self->dense_cursor)) {
                self->phase = (struct placement_phase){PLACEMENT_PHASE_DONE};
                *out = true;
                return true;
            }
        }
        break;
    case PLACEMENT_PHASE_DONE:
        *out = true;
        return true;
    }
    *out = false;
    return true;
}

// placement.rs:678-714
bool placement_grid_placement_probe(const struct placement_grid_placement *self,
                                    struct placement_candidate candidate, struct placement_item item,
                                    struct placement_phase *out, struct layout_refusal *error) {
    size_t minor = self->minor;
    size_t major = 1 - minor;
    for (size_t n = 0; n < CELLS_PER_CHARGE; n++) {
        if (self->group == 2 && candidate.start.at[minor] + item.span.at[minor] > self->end.at[minor]) {
            candidate.start.at[major] += 1;
            candidate.start.at[minor] = self->first.at[minor];
            candidate = placement_candidate_new(candidate.start);
        }
        if (i64_x2_equal(&candidate.cell, &candidate.start)) {
            for (size_t axis = 0; axis < 2; axis++) {
                if (candidate.start.at[axis] < self->first.at[axis]
                    || saturating_add(candidate.start.at[axis], item.span.at[axis]) > self->end.at[axis]) {
                    int64_t unused;
                    TRY(placement_extent_after(self->first.at[axis], self->end.at[axis],
                                               candidate.start.at[axis], item.span.at[axis], self->max_tracks,
                                               &unused, error));
                }
            }
        }
        if (placement_occupancy_is_set(&self->occupied, candidate.cell)) {
            if (self->group == 2 && item.definite.at[minor].some)
                candidate.start.at[major] += 1;
            else
                candidate.start.at[minor] += 1;
            candidate = placement_candidate_new(candidate.start);
        } else if (placement_candidate_advance(&candidate, item.span)) {
            *out = (struct placement_phase){PLACEMENT_PHASE_MARK,
                                            .mark = placement_candidate_new(candidate.start)};
            return true;
        }
    }
    *out = (struct placement_phase){PLACEMENT_PHASE_PROBE, .probe = candidate};
    return true;
}
