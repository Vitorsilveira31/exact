// engine/core-plan/src/state/list.rs
#include "../core-plan.h"

static bool list_list_row_written(struct list_list *self, size_t index,
                                  struct slice_u32_plan_value_map_map writes);

// The sum of the heights of rows `[0, end)`; the index holds every row it is asked for.
static double window_prefix_height(const struct size_index *index, size_t end) {
    struct f64_option height = size_index_prefix(index, end);
    if (!height.some)
        UNREACHABLE("list prefix");
    return height.value;
}

// Whether two sets share no item.
static bool sets_disjoint(struct size_set a, struct size_set b) {
    EACH (item, a) {
        if (size_set_has(b, *item))
            return false;
    }
    return true;
}

// The entry of `fresh` for a row index; the entries are in increasing order of index.
static const struct size_template_keyed_pair *fresh_at(struct size_template_keyed_pair_list fresh,
                                                       size_t index) {
    uint32_t low = 0, high = fresh.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (fresh.at[middle].first < index)
            low = middle + 1;
        else
            high = middle;
    }
    return low < fresh.count && fresh.at[low].first == index ? &fresh.at[low] : nullptr;
}

// list.rs:1067-1069
bool list_list_children(struct list_list *self, struct core_plan_list_child_list *out, struct trap *error) {
    struct core_plan_list_child_list_size_range_x4_pair pair = {};
    TRY(list_list_window_children(self, &pair, error));
    *out = pair.first;
    return true;
}

// list.rs:1070-1112
bool list_list_window_children(struct list_list *self,
                               struct core_plan_list_child_list_size_range_x4_pair *out, struct trap *error) {
    const struct size_index *index = self->index;
    if (size_index_total_height(index) * 64. > (double)INT32_MAX) {
        *error = trap_at((struct trap){.kind = TRAP_CONSTRAINT, .constraint = EXTENT},
                         (struct read_site){.kind = READ_SITE_REGION, .region = self->site->region});
        return false;
    }
    // Keep a complete initial page addressable across authored layout reads.
    struct f64_f64_body_font_triple_option port = self->port;
#if !EXACT_CORE_PRODUCT
    bool keep_port = !self->keep_initial_page || size_index_len(index) > self->options.initial;
    if (!keep_port)
        port = (struct f64_f64_body_font_triple_option){};
#endif
    size_t initial_end =
        self->options.initial < size_index_len(index) ? self->options.initial : size_index_len(index);
    struct size_range initial = {0, initial_end};
    struct size_range_list ranges = {};
    struct size_range_x4 measured = {};
    if (!port.some) {
        ranges = LIST_OF(struct size_range_list, initial);
        measured = (struct size_range_x4){.at = {initial, {}, {}, {}}};
    } else {
        double height = port.value.first;
        struct list_index_window window = {};
        enum index_error ierr = {};
        if (!list_list_row_window(self, index, height, &window, &ierr)) {
            *error = list_corrupt(ierr);
            return false;
        }
        if (self->passed.some && TALL_ROWS)
            size_index_cover(index, &window, (struct size_range){self->passed.value, self->passed.value + 1});
        struct size_option goal = list_list_goal(self, index);
        if (goal.some)
            size_index_cover(index, &window, (struct size_range){goal.value, goal.value + 1});
        struct size_range_x3 bands = {};
        if (!list_list_deferred_bands(self, index, height, &bands, &ierr)) {
            *error = list_corrupt(ierr);
            return false;
        }
        struct size_range host = size_index_cover(index, &window, bands.at[0]);
        struct size_range shown = size_index_cover(index, &window, bands.at[1]);
        struct size_range other = size_index_cover(index, &window, bands.at[2]);
        ranges = window.segments;
        measured = (struct size_range_x4){.at = {window.overscan, host, shown, other}};
    }
    // The final step is the gap after the last run, up to the end of the list.
    size_t length = size_index_len(index);
    struct core_plan_list_child_list children = {};
    size_t cursor = 0, space = 0;
    for (uint32_t r = 0; r <= ranges.count; r++) {
        struct size_range range = r < ranges.count ? ranges.at[r] : (struct size_range){length, length};
        if (range.start > cursor) {
            double gap = window_prefix_height(index, range.start) - window_prefix_height(index, cursor);
            if (gap > 0.) {
                PUSH(&children, ((struct core_plan_list_child){.kind = CORE_PLAN_LIST_CHILD_SPACE,
                                                               .space = {space, gap}}));
                space++;
            }
        }
        for (size_t i = range.start; i < range.end; i++)
            PUSH(&children, ((struct core_plan_list_child){.kind = CORE_PLAN_LIST_CHILD_ROW, .row = i}));
        cursor = range.end;
    }
    out->first = children;
    out->second = measured;
    return true;
}

// list.rs:1113-1118
void list_list_placed(struct list_list *self, const struct core_turn *turn, struct slot_id parent) {
    const struct keyed_collection *collection = core_turn_collection(turn, parent);
    if (!collection)
        UNREACHABLE("list collection");
    struct slot_id_list slots = keyed_collection_iter(collection);
    OWN(&self->mounted, list_mounted_list_clone(*self->mounted));
    struct list_mounted_list *mounted = self->mounted;
    for (uint32_t i = 0; i < mounted->count && i < slots.count; i++)
        mounted->at[i].slot = (struct slot_id_option){true, slots.at[i]};
}

// list.rs:1119-1124
struct list_mount_key list_list_mount_key(struct list_list *self, struct core_plan_list_child child) {
    if (child.kind == CORE_PLAN_LIST_CHILD_SPACE)
        return (struct list_mount_key){.kind = LIST_MOUNT_KEY_SPACE, .space = child.space.first};
    return (struct list_mount_key){.kind = LIST_MOUNT_KEY_ROW,
                                   .row = list_list_row(self, child.row)->identity};
}

// list.rs:1125-1130
struct slice list_list_key(struct list_list *self, struct core_plan_list_child child) {
    struct list_mount_key key = list_list_mount_key(self, child);
    if (key.kind == LIST_MOUNT_KEY_SPACE)
        return format("gap/{}", key.space);
    return format("row/{}", key.row);
}

// list.rs:1131-1137
bool list_list_charge_row(struct list_list *self, size_t total, size_t row, size_t limit, size_t *out,
                          struct trap *error) {
    size_t bytes = total > SIZE_MAX - row ? SIZE_MAX : total + row;
    if (bytes > limit) {
        *error = trap_at((struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {0}},
                         (struct read_site){.kind = READ_SITE_REGION, .region = self->site->region});
        return false;
    }
    *out = bytes;
    return true;
}

// list.rs:1139-1198
// The mount of `old` that held `child`: the same row or gap by key, or by position when the
// rows only grew or shrank at the ends.
struct size_option list_list_prior_mounts(struct list_list *self, struct list_list *old,
                                          struct core_plan_list_child arg2) {
    struct core_plan_list_child child = arg2;
    // A change in gap size preserves its ordinal even when the adjacent rows change.
    // End-only additions or trims shift surviving row indices by a constant.
    bool shifted = self->items == old->items && self->prefix == old->prefix && self->suffix == old->suffix
                   && old->staged_prefix.count == 0 && old->staged_suffix.count == 0
                   && old->staged_pop_front + old->staged_pop_back == 0
                   && ((self->staged_prefix.count == 0 && self->staged_suffix.count == 0)
                       || self->staged_pop_front + self->staged_pop_back == 0);
    if (!shifted) {
        struct list_mount_key key = list_list_mount_key(self, child);
        for (uint32_t at = 0; at < old->mounted->count; at++) {
            struct list_mount_key mount = list_list_mount_key(old, old->mounted->at[at].child);
            if (mount.kind == key.kind
                && (key.kind == LIST_MOUNT_KEY_SPACE ? mount.space == key.space
                                                     : slice_equal(mount.row, key.row)))
                return (struct size_option){true, at};
        }
        return (struct size_option){};
    }
    size_t new_start = self->staged_prefix.count;
    size_t new_end = list_list_len(self) - self->staged_suffix.count;
    size_t old_start = self->staged_pop_front;
    size_t index;
    if (child.kind == CORE_PLAN_LIST_CHILD_ROW) {
        if (child.row < new_start || child.row >= new_end)
            return (struct size_option){};
        index = child.row - new_start + old_start;
    } else {
        index = child.space.first;
    }
    for (uint32_t at = 0; at < old->mounted->count; at++) {
        const struct core_plan_list_child *mounted = &old->mounted->at[at].child;
        if (mounted->kind != child.kind)
            continue;
        size_t position = child.kind == CORE_PLAN_LIST_CHILD_ROW ? mounted->row : mounted->space.first;
        if (position == index)
            return (struct size_option){true, at};
    }
    return (struct size_option){};
}

// list.rs:1200-1295
bool list_list_realize(struct list_list *self, struct core_plan_list_child_list window, struct list_list *old,
                       const struct rows_program *program, const struct plan *p,
                       struct core_eval_scope *scope, struct size_set changed,
                       const struct instances_instances_plan_value *previous,
                       struct slice_u32_plan_value_map_map writes, bool enclosing_changed, size_t limit,
                       struct realized *out, struct trap *error) {
    struct instances_instances_plan_value live = instances_instances_plan_value_default();
    size_t bytes = 0;
    bool replaced_order = self->items != old->items;
    struct core_plan_list_child_size_option_rendered_child_option_triple_list children = {};
    struct core_eval_scratch scratch = {};
    struct slice_list_option selected = {};
    if (!self->duplicates && sets_disjoint(*self->subject, changed)) {
        struct forest *forest = rows_program_forest(program);
        if (forest)
            selected = forest_selected_keys(forest, p, self->site->region, scope);
    }
    EACH (item, window) {
        struct core_plan_list_child child = *item;
        struct size_option prior = list_list_prior_mounts(self, old, child);
        const struct list_mounted *held = prior.some ? &old->mounted->at[prior.value] : nullptr;
        bool update;
        if (held && held->child.kind == CORE_PLAN_LIST_CHILD_ROW && child.kind == CORE_PLAN_LIST_CHILD_ROW) {
            size_t a = held->child.row, b = child.row;
            const struct template_keyed *incoming = nullptr;
            if (replaced_order) {
                incoming = list_list_row(self, b);
            } else {
                const struct size_template_keyed_pair *fresh = fresh_at(self->fresh, b);
                if (fresh)
                    incoming = &fresh->second;
            }
            update =
                (a != b && program->positions)
                || list_list_changed_edge(self, (struct size_size_pair){a, list_list_len(old)},
                                          (struct size_size_pair){b, list_list_len(self)})
                || (incoming && !core_eval_equivalent(&incoming->item, &list_list_row(old, a)->item))
                || enclosing_changed || list_list_row_written(self, b, writes)
                || (changed.count != 0
                    && (!selected.some || slice_list_has(selected.value, list_list_row(self, b)->identity))
                    && row_facts_changed(held->facts, self, b, p, scope, &scratch, changed))
                || !list_list_section_stands(self, b);
        } else {
            update = !held || !core_plan_list_child_equal(held->child, child);
        }
        struct rendered_child_option rendered = {};
        if (update) {
            size_t left = limit > bytes ? limit - bytes : 0;
            struct rendered_child rendered_one = {};
            if (!list_list_render(self, child, program, p, scope, previous, writes, &live, left,
#if CORE_PLAN_LIST_SELECTION
                                  nullptr,
#endif
                                  &rendered_one, error))
                return false;
            rendered = (struct rendered_child_option){true, rendered_one};
        }
        size_t row = rendered.some ? rendered.value.facts.bytes : held->facts->bytes;
        TRY(list_list_charge_row(self, bytes, row, limit, &bytes, error));
        PUSH(&children, {child, prior, rendered});
    }
    *out = (struct realized){.children = children, .live = live, .bytes = bytes};
    return true;
}

// list.rs:1297-1306
static bool list_list_row_written(struct list_list *self, size_t index,
                                  struct slice_u32_plan_value_map_map writes) {
    if (writes.count == 0)
        return false;
    struct slice path = template_address(self->site->path, list_list_row(self, index)->identity);
    // The first write at or after the path.
    uint32_t low = 0, high = writes.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (slice_compare(writes.at[middle].key, path) < 0)
            low = middle + 1;
        else
            high = middle;
    }
    if (low == writes.count)
        return false;
    struct slice key = writes.at[low].key;
    return slice_equal(key, path) || list_below(path, key);
}

// list.rs:1310-1315
const struct windows *state_session_windows(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->region.some)
        return nullptr;
    return mounted_region_windows(&state->region.value);
}

struct window_at_context {
    struct slot_id id;
    double offset;
    struct window_target target;
};

static bool measure_window_at_turn(void *context, struct state_session *s, struct window_feedback *out,
                                   struct action_fault_u32_event_error_trap *error) {
    struct window_at_context *at = context;
    return state_session_measure_window(s, at->id, at->offset, at->target, out, error);
}

// list.rs:1319-1331
bool state_session_measure_window_at(struct state_session *self, struct slot_id id, double offset,
                                     struct window_target target, struct f64_option now,
                                     struct window_feedback *out,
                                     struct action_fault_u32_event_error_trap *error) {
    if (!now.some)
        return state_session_measure_window(self, id, offset, target, out, error);
    struct action_fault_u32_event_error_trap missing = {
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT,
        .event = {.kind = EVENT_ERROR_UNKNOWN_TARGET, .unknown_target = id},
    };
    struct window_at_context context = {id, offset, target};
    return state_session_sampled_window_feedback(self, now, missing, measure_window_at_turn, &context, out,
                                                 error);
}

// list.rs:1333-1347
struct slot_id_option state_session_shown_target(struct state_session *self,
                                                 const struct node_numbers *numbers, uint32_t node,
                                                 uint32_t generation) {
    struct reader_projection reader = state_session_reader(self);
    struct slot_id_option id = node_numbers_resolve(numbers, &reader, node);
    if (!id.some)
        return (struct slot_id_option){};
    struct core_plan_paint_reader style = state_session_style_reader(self);
    struct u32_option stamp = core_plan_paint_reader_list_generation(&style, id.value);
    if (stamp.some)
        return stamp.value == generation ? (struct slot_id_option){true, id.value}
                                         : (struct slot_id_option){};
    return node_numbers_target(numbers, &reader, node, generation);
}
