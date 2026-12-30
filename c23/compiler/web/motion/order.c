// web/motion/src/abi.rs and motion/src/gesture/reorder/a11y.rs
#include "motion-abi.h"
#include <math.h>

struct order_state {
    struct reorder_session session;
    struct engine engine;
    struct reorder_list_desc_list lists;
    struct reorder_handle_desc_list handles;
};

static struct order_state *order_session(void) {
    static struct order_state state;
    if (!state.engine.links) {
        heap_root(&state, sizeof state);
        state.engine = engine_new();
    }
    return &state;
}

MOTION_EXPORT(m_order_reset)
void m_order_reset(uint32_t still) {
    struct order_state *state = order_session();
    *state = (struct order_state){.engine = engine_new()};
    engine_set_still(&state->engine, still != 0);
    heap_rest();
}

static struct slice order_key(uint32_t id) {
    struct builder key = {};
    put_unsigned(&key, id);
    return built(&key);
}

// Every key passed to the session came from order_key.
static uint32_t order_id(struct slice_option key) {
    uint32_t id = 0;
    if (key.some)
        for (uint32_t i = 0; i < key.value.length; i++)
            id = id * 10 + (key.value.at[i] - '0');
    return id;
}

MOTION_EXPORT(m_order_list)
void m_order_list(uint32_t id, uint32_t group, uint32_t count, double x, double y, double width,
                  double height, double scroll, double extent) {
    struct order_state *state = order_session();
    struct reorder_list_desc list = {
        .list_node = id,
        .list_id = order_key(id),
        .document_x = x,
        .viewport_origin = {{x, y}},
        .viewport_size = {{width, height}},
        .scroll_y = scroll,
        .max_scroll_y = fmax(0, extent - height),
        .content_extent = extent,
        .total_count = count,
    };
    if (group)
        list.group = (struct slice_option){true, order_key(group)};
    PUSH(&state->lists, list);
}

MOTION_EXPORT(m_order_row)
void m_order_row(uint32_t node, uint32_t index, uint32_t key, double y, double height, uint32_t active) {
    struct order_state *state = order_session();
    if (!state->lists.count)
        return;
    struct reorder_list_desc *list = &state->lists.at[state->lists.count - 1];
    PUSH(&list->slots, {
        .row_node = node,
        .key = order_key(key),
        .logical_index = index,
        .y = y,
        .height = height,
    });
    if (active)
        PUSH(&state->handles, {node, node, list->list_node, false});
}

MOTION_EXPORT(m_order_scroll)
double m_order_scroll(double position, double size, double dt) {
    const double max_dt = 0.032;
    return reorder_edge_velocity(position, 0, size) * (dt < 0 ? 0 : dt > max_dt ? max_dt : dt);
}

static void key_begin(struct reorder_session *session, uint64_t node, double now, struct engine *engine) {
    if (!reorder_session_ready_to_lift(session, engine))
        return;
    const struct reorder_handle_desc *handle = u64_reorder_handle_desc_map_get(session->handles, node);
    if (!handle || handle->disabled)
        return;
    const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(session->lists, handle->list_node);
    if (!list)
        return;
    for (uint32_t pos = 0; pos < list->slots.count; pos++) {
        const struct reorder_slot *slot = &list->slots.at[pos];
        if (slot->row_node != handle->row_node)
            continue;
        if (!isfinite(slot->height) || slot->height <= 0)
            return;
        session->active = (struct active_drag_option){true, {
            .origin_list_node = list->list_node,
            .origin_list_id = list->list_id,
            .origin_row_node = slot->row_node,
            .origin_key = slot->key,
            .origin_index = slot->logical_index,
            .origin_height = slot->height,
            .origin_rect = reorder_list_desc_slot_rect(list, pos),
            .group = list->group,
            .before_drop = reorder_list_desc_neighbors(list, slot->key, nullptr),
            .target_list_node = list->list_node,
            .target_before_key = reorder_list_desc_next_key(list, pos),
            .key_mode = true,
        }};
        reorder_session_gather(session, engine);
        reorder_session_apply_preview_displacements(session, engine, now, (struct u64_set_option){});
        return;
    }
}

static bool has_gap(const struct reorder_list_desc *list, struct slice_option before) {
    if (!list)
        return false;
    if (!before.some)
        return reorder_list_desc_end_mounted(list);
    EACH (slot, list->slots)
        if (slice_equal(slot->key, before.value))
            return true;
    return false;
}

enum order_input {
    ORDER_DOWN = 1, ORDER_MOVE, ORDER_UP,
    ORDER_KEY_BEGIN, ORDER_KEY_UP, ORDER_KEY_DOWN,
    ORDER_KEY_PREVIOUS_LIST, ORDER_KEY_NEXT_LIST, ORDER_KEY_DROP,
};

static const struct reorder_list_desc *key_peer(const struct reorder_session *session,
                                                const struct active_drag *drag, bool forward) {
    const struct reorder_list_desc *previous = nullptr;
    bool found = false;
    EACH (node, session->list_order) {
        const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(session->lists, *node);
        if (!list || !active_drag_accepts(drag, list))
            continue;
        if (found)
            return list;
        if (*node == drag->target_list_node) {
            if (!forward)
                return previous;
            found = true;
        }
        previous = list;
    }
    return nullptr;
}

// Skip the lifted rows. The gap past the last visible row is valid only at the end of the list.
static struct slice_option key_gap(const struct active_drag *drag, const struct reorder_list_desc *list,
                                   uint32_t kind) {
    struct slice_option previous = {};
    bool found = false;
    EACH (slot, list->slots) {
        if (list->list_node == drag->origin_list_node && active_drag_lifts(drag, slot))
            continue;
        struct slice_option current = {true, slot->key};
        if (found || kind == ORDER_KEY_PREVIOUS_LIST || kind == ORDER_KEY_NEXT_LIST)
            return current;
        if (drag->target_before_key.some && slice_equal(slot->key, drag->target_before_key.value)) {
            if (kind == ORDER_KEY_UP)
                return previous.some ? previous : current;
            found = true;
        }
        previous = current;
    }
    if (kind == ORDER_KEY_UP || !reorder_list_desc_end_mounted(list))
        return previous;
    return (struct slice_option){};
}

static void key_step(struct reorder_session *session, uint32_t kind, double now, struct engine *engine) {
    if (reorder_session_phase(session) != REORDER_PHASE_KEY_ACTIVE)
        return;
    struct active_drag *drag = &session->active.value;
    const struct reorder_list_desc *target =
        kind == ORDER_KEY_PREVIOUS_LIST || kind == ORDER_KEY_NEXT_LIST
            ? key_peer(session, drag, kind == ORDER_KEY_NEXT_LIST)
            : u64_reorder_list_desc_map_get(session->lists, drag->target_list_node);
    if (!target)
        return;
    struct slice_option before = key_gap(drag, target, kind);
    if ((target->list_node == drag->target_list_node && slice_option_equal(before, drag->target_before_key))
        || !has_gap(target, before))
        return;
    drag->target_list_node = target->list_node;
    drag->target_before_key = before;
    drag->gap_resolved = true;
    reorder_session_apply_preview_displacements(session, engine, now, (struct u64_set_option){});
}

static struct gesture_program_event_list key_drop(struct reorder_session *session, double now,
                                                  struct engine *engine) {
    if (reorder_session_phase(session) != REORDER_PHASE_KEY_ACTIVE)
        return (struct gesture_program_event_list){};
    struct active_drag *drag = &session->active.value;
    const struct reorder_list_desc *target = u64_reorder_list_desc_map_get(session->lists, drag->target_list_node);
    if (!drag->gap_resolved || !has_gap(target, drag->target_before_key))
        return reorder_session_cancel(session, now, engine);
    drag->key_mode = false;
    struct gesture_program_event_list events = reorder_session_commit_or_settle_drop(session, now, engine);
    if (reorder_session_phase(session) == REORDER_PHASE_SETTLING)
        reorder_session_finish_to_idle(session, engine);
    return events;
}

static bool order_preview(const struct reorder_session *session, const struct engine *engine,
                          struct f64_list *out) {
    const struct active_drag *drag = &session->active.value;
    if (session->active.some && drag->key_mode) {
        struct f64_x2 delta = {};
        if (drag->gap_resolved)
            delta = helpers_compute_destination_delta(session->lists, drag);
        PUSH(out, 0);
        PUSH(out, 0);
        PUSH(out, drag->origin_rect.at[0] + delta.at[0]);
        PUSH(out, drag->origin_rect.at[1] + delta.at[1]);
        PUSH(out, 1);
        PUSH(out, 0);
    } else {
        struct lifted_visual_option visual = reorder_session_lifted_visual(session, engine);
        if (!visual.some)
            return false;
        const struct lifted_visual *v = &visual.value;
        struct auto_scroll_hint_option hint = reorder_session_autoscroll_hint(session);
        PUSH(out, v->target_list_node);
        PUSH(out, order_id(v->target_before_key));
        PUSH(out, v->origin_rect.at[0] + v->dx);
        PUSH(out, v->origin_rect.at[1] + v->dy);
        PUSH(out, v->scale);
        PUSH(out, hint.some ? hint.value.velocity_dp_s : 0);
    }
    EACH (node, reorder_session_active_sibling_nodes(session)) {
        PUSH(out, *node);
        PUSH(out, reorder_session_sibling_offset(session, *node, engine));
    }
    return true;
}

MOTION_EXPORT(m_order_sample)
int32_t m_order_sample(uint32_t kind, uint32_t row, double x, double y, double now) {
    struct f64_list *out = motion_ops();
    struct order_state *state = order_session();
    struct reorder_session *session = &state->session;
    struct engine *engine = &state->engine;
    if (state->lists.count) {
        reorder_session_sync_lists(session, state->lists, state->handles, engine, now);
        state->lists = (struct reorder_list_desc_list){};
        state->handles = (struct reorder_handle_desc_list){};
    }
    struct gesture_program_event_list events = {};
    if (kind >= ORDER_DOWN && kind <= ORDER_UP) {
        const enum pointer_phase phases[] = {POINTER_PHASE_DOWN, POINTER_PHASE_MOVE, POINTER_PHASE_UP};
        uint64_t node = row;
        struct u64_list hits = {.at = &node, .count = 1};
        events = reorder_session_step_pointer_root(session, 1, phases[kind - ORDER_DOWN], x, y, now,
                                                   hits, 0, engine).second;
    } else if (kind == ORDER_KEY_BEGIN) {
        key_begin(session, row, now, engine);
    } else if (kind >= ORDER_KEY_UP && kind <= ORDER_KEY_NEXT_LIST) {
        key_step(session, kind, now, engine);
    } else if (kind == ORDER_KEY_DROP) {
        events = key_drop(session, now, engine);
    }
    bool commit = false;
    EACH (event, events)
        if (event->kind == GESTURE_PROGRAM_EVENT_COMMIT)
            commit = true;
    reorder_session_advance(session, now, engine);
    enum reorder_phase phase = reorder_session_phase(session);
    if (phase == REORDER_PHASE_ARMED)
        return 1;
    if (!commit && phase != REORDER_PHASE_DRAGGING && phase != REORDER_PHASE_KEY_ACTIVE)
        return 0;
    out->count = 0;
    if (!order_preview(session, engine, out))
        return 0;
    return commit ? -(int32_t)out->count : (int32_t)out->count;
}
