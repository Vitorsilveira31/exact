// motion/src/gesture/reorder/a11y.rs
#include "../../motion.h"

static struct reorder_list_desc_ref_size_pair_option reorder_session_action_source(
    const struct reorder_session *self, uint64_t handle_node);
static struct reorder_list_desc_ref_slice_option_pair_option reorder_session_action_gap(
    const struct reorder_session *self, const struct reorder_list_desc *list, size_t pos,
    struct reorder_step_action action);
static struct gesture_commit_kind_option a11y_drop_kind(const struct reorder_slot *row,
                                                        struct slice_option before, struct slice from,
                                                        struct slice to);

// Whether a mounted row of `list` has `key`.
static bool a11y_has_key(const struct reorder_list_desc *list, struct slice key) {
    for (uint32_t i = 0; i < list->slots.count; i++)
        if (slice_equal(list->slots.at[i].key, key))
            return true;
    return false;
}

// a11y.rs:206-214
static struct reorder_list_desc_ref_size_pair_option reorder_session_action_source(
    const struct reorder_session *self, uint64_t handle_node) {
    const struct reorder_handle_desc *handle = u64_reorder_handle_desc_map_get(self->handles, handle_node);
    if (!handle || handle->disabled)
        return (struct reorder_list_desc_ref_size_pair_option){};
    const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(self->lists, handle->list_node);
    if (!list)
        return (struct reorder_list_desc_ref_size_pair_option){};
    for (uint32_t i = 0; i < list->slots.count; i++)
        if (list->slots.at[i].row_node == handle->row_node)
            return (struct reorder_list_desc_ref_size_pair_option){true, {list, i}};
    return (struct reorder_list_desc_ref_size_pair_option){};
}

// a11y.rs:218-247
// Resolve against the current window both when building the menu and when invoking an action. The
// window may have changed while the menu was open.
static struct reorder_list_desc_ref_slice_option_pair_option reorder_session_action_gap(
    const struct reorder_session *self, const struct reorder_list_desc *list, size_t pos,
    struct reorder_step_action action) {
    const struct reorder_slot *slot = &list->slots.at[pos];
    switch (action.kind) {
    case REORDER_STEP_ACTION_MOVE_UP:
    case REORDER_STEP_ACTION_MOVE_DOWN: {
        struct slice_option_option before =
            reorder_step_action_adjacent(action, list->slots, pos, list->total_count);
        if (!before.some)
            return (struct reorder_list_desc_ref_slice_option_pair_option){};
        return (struct reorder_list_desc_ref_slice_option_pair_option){true, {list, before.value}};
    }
    case REORDER_STEP_ACTION_MOVE_TO_LIST: {
        if (!list->group.some)
            return (struct reorder_list_desc_ref_slice_option_pair_option){};
        const struct reorder_list_desc *dest =
            u64_reorder_list_desc_map_get(self->lists, action.move_to_list);
        if (!dest)
            return (struct reorder_list_desc_ref_slice_option_pair_option){};
        if (dest->list_node == list->list_node || !dest->group.some
            || !slice_equal(dest->group.value, list->group.value) || (slot->selected && !dest->several)
            || a11y_has_key(dest, slot->key))
            return (struct reorder_list_desc_ref_slice_option_pair_option){};
        struct slice_option before = {};
        if (!reorder_list_desc_end_mounted(dest)) {
            const struct reorder_slot *first = FIRST(dest->slots);
            if (!first)
                return (struct reorder_list_desc_ref_slice_option_pair_option){};
            before = (struct slice_option){true, first->key};
        }
        return (struct reorder_list_desc_ref_slice_option_pair_option){true, {dest, before}};
    }
    }
    UNREACHABLE("reorder step action");
}

// a11y.rs:250-271
// Computes available atomic screen-reader actions for `handle_node`.
struct reorder_available_actions reorder_session_available_actions(const struct reorder_session *self,
                                                                   uint64_t handle_node) {
    struct reorder_list_desc_ref_size_pair_option source = reorder_session_action_source(self, handle_node);
    if (!source.some)
        return (struct reorder_available_actions){};
    const struct reorder_list_desc *list = source.value.first;
    size_t pos = source.value.second;
    struct u64_slice_pair_list target_lists = {};
    if (list->group.some) {
        EACH (id, self->list_order) {
            struct reorder_list_desc_ref_slice_option_pair_option target = reorder_session_action_gap(
                self, list, pos,
                (struct reorder_step_action){REORDER_STEP_ACTION_MOVE_TO_LIST, .move_to_list = *id});
            if (target.some)
                PUSH(&target_lists, {*id, target.value.first->list_id});
        }
    }
    bool can_move_up =
        reorder_session_action_gap(self, list, pos, (struct reorder_step_action){REORDER_STEP_ACTION_MOVE_UP})
            .some;
    bool can_move_down = reorder_session_action_gap(
                             self, list, pos, (struct reorder_step_action){REORDER_STEP_ACTION_MOVE_DOWN})
                             .some;
    return (struct reorder_available_actions){can_move_up, can_move_down, target_lists};
}

// a11y.rs:274-292
// Executes one atomic screen-reader reorder action and returns the resulting commit event.
struct gesture_program_event_option reorder_session_step_action(struct reorder_session *self,
                                                                uint64_t handle_node,
                                                                struct reorder_step_action action,
                                                                double _now_s, struct engine *_engine) {
    (void)_now_s;
    (void)_engine;
    struct reorder_list_desc_ref_size_pair_option source = reorder_session_action_source(self, handle_node);
    if (!source.some)
        return (struct gesture_program_event_option){};
    const struct reorder_list_desc *list = source.value.first;
    size_t pos = source.value.second;
    struct reorder_list_desc_ref_slice_option_pair_option gap =
        reorder_session_action_gap(self, list, pos, action);
    if (!gap.some)
        return (struct gesture_program_event_option){};
    const struct reorder_list_desc *target = gap.value.first;
    struct slice_option before = gap.value.second;
    // The host can uncover a mounted list without installing a new snapshot.
    if (list->viewport_size.at[0] == 0. || list->viewport_size.at[1] == 0.
        || target->viewport_size.at[0] == 0. || target->viewport_size.at[1] == 0.)
        return (struct gesture_program_event_option){};
    struct gesture_commit_kind_option kind =
        a11y_drop_kind(&list->slots.at[pos], before, list->list_id, target->list_id);
    if (!kind.some)
        return (struct gesture_program_event_option){};
    struct gesture_commit commit = {target->list_node, kind.value};
    return (struct gesture_program_event_option){true,
                                                 {.kind = GESTURE_PROGRAM_EVENT_COMMIT, .commit = commit}};
}

// a11y.rs:295-308
static struct gesture_commit_kind_option a11y_drop_kind(const struct reorder_slot *row,
                                                        struct slice_option before, struct slice from,
                                                        struct slice to) {
    struct reorder_drop_commit drop = {row->key, before, from, to};
    struct gesture_commit_kind kind = {.kind = GESTURE_COMMIT_KIND_REORDER_DROP, .reorder_drop = BOX(drop)};
    if (!gesture_commit_kind_is_valid(&kind))
        return (struct gesture_commit_kind_option){};
    return (struct gesture_commit_kind_option){true, kind};
}

// The `after` closure of `adjacent`: `some` is false when the rows are not consecutive (None);
// otherwise `next` is `Some(index)` of the next row that stays, or `None` at the end of the list.
struct a11y_after {
    bool some;
    struct size_option next;
};

static struct a11y_after a11y_after_staying(struct reorder_slot_list slots, size_t pos, size_t count,
                                            size_t i) {
    for (;;) {
        if (slots.at[i].logical_index + 1 >= count)
            return (struct a11y_after){true, {}};
        if (i + 1 >= slots.count || slots.at[i + 1].logical_index != slots.at[i].logical_index + 1)
            return (struct a11y_after){};
        i += 1;
        if (!reorder_slot_moves_with(&slots.at[pos], &slots.at[i]))
            return (struct a11y_after){true, {true, i}};
    }
}

// a11y.rs:329-368
struct slice_option_option reorder_step_action_adjacent(struct reorder_step_action self,
                                                        struct reorder_slot_list slots, size_t pos,
                                                        size_t count) {
    if (slots.at[pos].logical_index >= count)
        return (struct slice_option_option){};
    switch (self.kind) {
    case REORDER_STEP_ACTION_MOVE_UP: {
        size_t i = pos;
        for (;;) {
            if (i == 0)
                return (struct slice_option_option){};
            const struct reorder_slot *previous = &slots.at[i - 1];
            if (previous->logical_index + 1 != slots.at[i].logical_index)
                return (struct slice_option_option){};
            i -= 1;
            if (!reorder_slot_moves_with(&slots.at[pos], &slots.at[i]))
                return (struct slice_option_option){true, {true, previous->key}};
        }
    }
    case REORDER_STEP_ACTION_MOVE_DOWN: {
        struct a11y_after next = a11y_after_staying(slots, pos, count, pos);
        if (!next.some || !next.next.some)
            return (struct slice_option_option){};
        struct a11y_after after = a11y_after_staying(slots, pos, count, next.next.value);
        if (!after.some)
            return (struct slice_option_option){};
        if (!after.next.some)
            return (struct slice_option_option){true, {}};
        return (struct slice_option_option){true, {true, slots.at[after.next.value].key}};
    }
    case REORDER_STEP_ACTION_MOVE_TO_LIST:
        return (struct slice_option_option){};
    }
    UNREACHABLE("reorder step action");
}
