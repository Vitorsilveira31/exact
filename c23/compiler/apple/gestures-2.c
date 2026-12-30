// apple/src/gestures.rs
#include "apple.h"
#include "../base/host.h"
#if APPLE_SESSION_GESTURES

static const enum property_property CHANNELS_1[] = {
    PROPERTY_PROPERTY_TRANSLATE, PROPERTY_PROPERTY_SCALE,  PROPERTY_PROPERTY_ROTATE,
    PROPERTY_PROPERTY_OPACITY,   PROPERTY_PROPERTY_HEIGHT,
};
static const struct property_property_list CHANNELS = {(void *)CHANNELS_1, 5, 0};

// A row of the snapshot that names a list, with its text.
struct gestures_listing {
    struct exact_reorder_row row;
    struct slice text;
};
LIST(gestures_listing_list, struct gestures_listing);
MAP(gestures_slots_map, uint32_t, struct reorder_slot_list, u32_order);

// What the snapshot visitor collects, in the order the rows come.
struct gestures_collected {
    struct gestures_listing_list lists;
    struct reorder_handle_desc_list handles;
    struct gestures_slots_map slots;
};

// The host's row query, as a measurement of a reorder list by its node.
struct gestures_viewport_query {
    bool (*query)(void *, uint32_t, double *);
    void *ctx;
};

static struct reorder_viewport_option gestures_reorder_viewport(bool (*query)(void *, uint32_t, double *),
                                                                void *ctx, uint32_t node);
static bool gestures_reorder_owns_touch(enum reorder_phase phase);

// gestures.rs:561-586
static struct reorder_viewport_option gestures_reorder_viewport(bool (*query)(void *, uint32_t, double *),
                                                                void *ctx, uint32_t node) {
    double g[9] = {};
    if (!query(ctx, node, g))
        return (struct reorder_viewport_option){};
    for (uint32_t i = 0; i < 9; i++) {
        if (!isfinite(g[i]))
            return (struct reorder_viewport_option){};
    }
    if (g[2] <= 0 || g[3] <= 0 || g[5] < 0 || g[6] < 0 || g[8] < 0)
        return (struct reorder_viewport_option){};
    return (struct reorder_viewport_option){true,
                                            {.document_x = g[7],
                                             .top_clip = g[8],
                                             .origin = {{g[0], g[1]}},
                                             .size = {{g[2], g[3]}},
                                             .offset = g[4],
                                             .maximum = g[5],
                                             .extent = g[6]}};
}

// The reorder engine measures a row through the host's query, given as a context.
static struct reorder_viewport_option gestures_measure_viewport(void *context, uint64_t id) {
    const struct gestures_viewport_query *q = context;
    return gestures_reorder_viewport(q->query, q->ctx, (uint32_t)id);
}

// Whether byte `at` of `text` begins a character (`is_char_boundary` for an index below the end).
static bool gestures_is_char_boundary(struct slice text, uint32_t at) {
    return ((uint8_t)text.at[at] & 0xC0) != 0x80;
}

static int gestures_by_logical_index(const void *a, const void *b) {
    const struct reorder_slot *x = a, *y = b;
    return (x->logical_index > y->logical_index) - (x->logical_index < y->logical_index);
}

// Reads one row of a snapshot into its list, slot or handle. Text that is not UTF-8 drops the row.
static void gestures_collect(void *ctx, const struct exact_reorder_row *row, const uint8_t *text_ptr,
                             size_t text_len) {
    if (!ctx || !row || text_len > UINT32_MAX)
        return;
    struct gestures_collected *out = ctx;
    struct slice text = {(const char *)text_ptr, (uint32_t)text_len};
    if (!text_len)
        text = (struct slice){};
    else if (!text_ptr || !text_is_utf8(text))
        return;
    if (row->role == 0 && isfinite(row->row_y)) {
        struct gestures_listing listing = {*row, slice_copy(text)};
        PUSH(&out->lists, listing);
    } else if (row->role == 1 && isfinite(row->row_y) && isfinite(row->row_height) && row->row_height > 0) {
        struct reorder_slot_list *rows = gestures_slots_map_entry(&out->slots, row->parent_list, nullptr);
        struct reorder_slot slot = {
            .row_node = row->row_node,
            .logical_index = row->index,
            .key = slice_copy(text),
            .y = row->row_y,
            .height = row->row_height,
            .selected = (row->flags & 2) != 0,
        };
        PUSH(rows, slot);
    } else if (row->role == 2) {
        struct reorder_handle_desc handle = {
            .handle_node = row->node,
            .row_node = row->row_node,
            .list_node = row->parent_list,
            .disabled = row->flags != 0,
        };
        PUSH(&out->handles, handle);
    }
}

// gestures.rs:708-710
static bool gestures_reorder_owns_touch(enum reorder_phase phase) {
    return phase == REORDER_PHASE_ARMED || phase == REORDER_PHASE_DRAGGING;
}

// gestures.rs:598-706
bool exact_gesture_reorder_sync_snapshot(void *raw, const void *snapshot_raw,
                                         void (*visit)(const void *, void *,
                                                       void (*)(void *, const struct exact_reorder_row *,
                                                                const uint8_t *, size_t)),
                                         double now_s, void *ctx,
                                         bool (*query_list)(void *, uint32_t, double *),
                                         void (*emit_handle)(void *, uint32_t, bool)) {
    HOST_CALL;
    if (!raw || !snapshot_raw || !visit || !query_list)
        return false;
    struct apple_gesture_session *session = raw;
    struct gestures_collected collected = {};
    visit(snapshot_raw, &collected, gestures_collect);
    struct gestures_listing_list listings = collected.lists;
    struct reorder_handle_desc_list handles = collected.handles;
    struct gestures_slots_map slots = collected.slots;
    if (!listings.count && !handles.count
        && !reorder_session_has_lists(gesture_runtime_reorder(&session->runtime)))
        return false;
    // A visitor can present a row before its list. Only mounted rows occupy slots.
    struct reorder_list_desc_list lists = {};
    EACH (listing, listings) {
        struct reorder_viewport_option measured =
            gestures_reorder_viewport(query_list, ctx, listing->row.node);
        struct reorder_viewport port = measured.some ? measured.value : (struct reorder_viewport){};
        struct slice list_id = listing->text;
        struct slice_option group = {};
        size_t split = listing->row.id_len;
        if (split < list_id.length && gestures_is_char_boundary(list_id, split)) {
            group = (struct slice_option){true, slice_from(list_id, split)};
            list_id = slice_to(list_id, split);
        }
        struct reorder_slot_list rows = {};
        gestures_slots_map_remove(&slots, listing->row.node, &rows);
        SORT(&rows, gestures_by_logical_index);
        struct reorder_list_desc desc = {
            .list_node = listing->row.node,
            .list_id = list_id,
            .group = group,
            .document_x = port.document_x,
            .top_clip = port.top_clip,
            .first_y = listing->row.row_y,
            .viewport_origin = port.origin,
            .viewport_size = port.size,
            .scroll_y = port.offset,
            .max_scroll_y = port.maximum,
            .content_extent = port.extent,
            .total_count = listing->row.index,
            .slots = rows,
            .several = (listing->row.flags & 2) != 0,
        };
        PUSH(&lists, desc);
    }
    if (emit_handle) {
        EACH (handle, handles) {
            emit_handle(ctx, (uint32_t)handle->handle_node, handle->disabled);
        }
    }
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&session->runtime);
    struct gesture_program_event_list evs =
        reorder_session_sync_lists(reorder, lists, handles, &session->engine, now_s);
    apple_gesture_session_record_events(session, evs);
    return gestures_reorder_owns_touch(reorder_session_phase(gesture_runtime_reorder(&session->runtime)));
}

// gestures.rs:719-758
uint32_t exact_gesture_reorder_step_pointer(void *raw, uint32_t pointer_id, uint32_t phase, double root_x,
                                            double root_y, double time_s, const uint64_t *hit_ptr,
                                            size_t hit_len, void *ctx,
                                            bool (*row)(void *, uint32_t, double *)) {
    HOST_CALL;
    if (!raw)
        return 0;
    struct apple_gesture_session *session = raw;
    struct pointer_phase_u64_list_pair_option input = gestures_pointer_input(phase, hit_ptr, hit_len);
    if (!input.some)
        return 0;
    enum pointer_phase pointer = input.value.first;
    struct u64_list hit = input.value.second;
    double slop = platform_feel_ios().slop;
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&session->runtime);
    struct bool_gesture_program_event_list_pair stepped = reorder_session_step_pointer_root(
        reorder, pointer_id, pointer, root_x, root_y, time_s, hit, slop, &session->engine);
    apple_gesture_session_record_events(session, stepped.second);
    if (pointer == POINTER_PHASE_DOWN && row) {
        struct gestures_viewport_query measure = {row, ctx};
        reorder_session_measure_armed_row(reorder, gestures_measure_viewport, &measure);
    }
    enum reorder_phase rphase = reorder_session_phase(gesture_runtime_reorder(&session->runtime));
    if (pointer == POINTER_PHASE_DOWN && rphase != REORDER_PHASE_ARMED)
        return 0;
    return (uint32_t)stepped.first
           | ((uint32_t)reorder_session_is_active(gesture_runtime_reorder(&session->runtime)) << 1)
           | ((uint32_t)(rphase == REORDER_PHASE_DRAGGING) << 2);
}

// gestures.rs:766-790
bool exact_gesture_reorder_refresh(void *raw, double now_s, uint64_t input_handle, void *ctx,
                                   bool (*query)(void *, uint32_t, double *)) {
    HOST_CALL;
    if (!raw || !query)
        return false;
    struct apple_gesture_session *session = raw;
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&session->runtime);
    struct gestures_viewport_query measure = {query, ctx};
    struct gesture_program_event_list_option events = reorder_session_refresh_viewports(
        reorder, gestures_measure_viewport, &measure,
        (struct u64_option){input_handle != UINT64_MAX, input_handle}, now_s, &session->engine);
    if (!events.some) {
        if (gestures_reorder_owns_touch(reorder_session_phase(reorder))) {
            struct gesture_program_event_list cancelled =
                reorder_session_cancel(reorder, now_s, &session->engine);
            apple_gesture_session_record_events(session, cancelled);
        }
        return false;
    }
    apple_gesture_session_record_events(session, events.value);
    return true;
}

// gestures.rs:797-802
void exact_gesture_reorder_reject_hold(void *raw, double now_s) {
    HOST_CALL;
    if (!raw)
        return;
    struct apple_gesture_session *session = raw;
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&session->runtime);
    struct gesture_program_event_list events = reorder_session_reject_hold(reorder, now_s, &session->engine);
    apple_gesture_session_record_events(session, events);
}

// gestures.rs:809-814
void exact_gesture_reorder_cancel(void *raw, double now_s) {
    HOST_CALL;
    if (!raw)
        return;
    struct apple_gesture_session *session = raw;
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&session->runtime);
    struct gesture_program_event_list events = reorder_session_cancel(reorder, now_s, &session->engine);
    apple_gesture_session_record_events(session, events);
}

// gestures.rs:821-833
bool exact_gesture_reorder_autoscroll(void *raw, uint64_t *out_list_node, uint32_t *out_axis,
                                      double *out_vel) {
    HOST_CALL;
    if (!raw || !out_list_node || !out_axis || !out_vel)
        return false;
    struct apple_gesture_session *session = raw;
    struct auto_scroll_hint_option hint =
        reorder_session_autoscroll_hint(gesture_runtime_reorder(&session->runtime));
    if (!hint.some)
        return false;
    *out_list_node = hint.value.list_node;
    *out_axis = hint.value.axis;
    *out_vel = hint.value.velocity_dp_s;
    return true;
}

// gestures.rs:841-866
bool exact_gesture_reorder_lifted(void *raw, double now_s, uint64_t *out_nodes, double *out_vals) {
    HOST_CALL;
    if (!raw || !out_nodes || !out_vals)
        return false;
    struct apple_gesture_session *session = raw;
    double t = fmax(now_s, engine_now(&session->engine));
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&session->runtime);
    struct gesture_program_event_list evs = reorder_session_advance(reorder, t, &session->engine);
    apple_gesture_session_record_events(session, evs);
    struct lifted_visual_option visual =
        reorder_session_lifted_visual(gesture_runtime_reorder(&session->runtime), &session->engine);
    if (!visual.some)
        return false;
    const struct lifted_visual *vis = &visual.value;
    out_nodes[0] = vis->origin_row_node;
    out_nodes[1] = vis->origin_list_node;
    out_nodes[2] = vis->hidden_row_node.some ? vis->hidden_row_node.value : 0;
    out_nodes[3] = vis->target_list_node;
    for (uint32_t i = 0; i < 4; i++)
        out_vals[i] = vis->origin_rect.at[i];
    out_vals[4] = vis->dx;
    out_vals[5] = vis->dy;
    out_vals[6] = vis->scale;
    out_vals[7] = vis->elevation;
    out_vals[8] = vis->opacity;
    return true;
}

// gestures.rs:874-895
bool exact_gesture_reorder_sibling_offsets(void *raw, double now_s, void *ctx,
                                           void (*emit)(void *, uint64_t, double)) {
    HOST_CALL;
    if (!raw)
        return false;
    struct apple_gesture_session *session = raw;
    double t = fmax(now_s, engine_now(&session->engine));
    struct engine_error error;
    engine_advance(&session->engine, t, &error);
    engine_frame(&session->engine);
    struct u64_list rows = reorder_session_active_sibling_nodes(gesture_runtime_reorder(&session->runtime));
    if (emit) {
        EACH (row, rows) {
            double dy = reorder_session_sibling_offset(gesture_runtime_reorder(&session->runtime), *row,
                                                       &session->engine);
            emit(ctx, *row, dy);
        }
    }
    return reorder_session_is_active(gesture_runtime_reorder(&session->runtime))
           || engine_settle_time(&session->engine).some;
}

// gestures.rs:904-914
void exact_gesture_reorder_companions(void *raw, void *ctx, void (*emit)(void *, uint64_t, double)) {
    HOST_CALL;
    if (!raw)
        return;
    struct apple_gesture_session *session = raw;
    if (!emit)
        return;
    struct u64_u64_option_f64_triple_list companions =
        reorder_session_companions(gesture_runtime_reorder(&session->runtime), &session->engine);
    EACH (companion, companions) {
        uint64_t row = companion->second.some ? companion->second.value : 0;
        emit(ctx, (companion->first << 32) | row, companion->third);
    }
}

// gestures.rs:923-938
uint32_t exact_gesture_reorder_available_actions(void *raw, uint64_t handle_node, void *ctx,
                                                 void (*emit_target)(void *, uint64_t, const uint8_t *,
                                                                     size_t)) {
    HOST_CALL;
    if (!raw)
        return 0;
    struct apple_gesture_session *session = raw;
    struct reorder_available_actions avail =
        reorder_session_available_actions(gesture_runtime_reorder(&session->runtime), handle_node);
    if (emit_target) {
        EACH (target, avail.target_lists) {
            emit_target(ctx, target->first, (const uint8_t *)target->second.at, target->second.length);
        }
    }
    return (uint32_t)avail.can_move_up | ((uint32_t)avail.can_move_down << 1);
}

// gestures.rs:945-969
bool exact_gesture_reorder_step_action(void *raw, uint64_t handle_node, uint32_t kind,
                                       uint64_t target_list_node, double now_s) {
    HOST_CALL;
    if (!raw)
        return false;
    struct apple_gesture_session *session = raw;
    struct reorder_step_action action = {};
    switch (kind) {
    case 0:
        action.kind = REORDER_STEP_ACTION_MOVE_UP;
        break;
    case 1:
        action.kind = REORDER_STEP_ACTION_MOVE_DOWN;
        break;
    case 2:
        action.kind = REORDER_STEP_ACTION_MOVE_TO_LIST;
        action.move_to_list = target_list_node;
        break;
    default:
        return false;
    }
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&session->runtime);
    struct gesture_program_event_option ev =
        reorder_session_step_action(reorder, handle_node, action, now_s, &session->engine);
    if (!ev.some)
        return false;
    apple_gesture_session_record_events(session, LIST_OF(struct gesture_program_event_list, ev.value));
    return true;
}

// gestures.rs:976-992
bool exact_gesture_observe_style(void *raw, uint64_t node, uint32_t prop_code, double x, double y,
                                 double now_s) {
    HOST_CALL;
    if (!raw || !isfinite(x) || !isfinite(y))
        return false;
    if (prop_code >= CHANNELS.count)
        return false;
    struct apple_gesture_session *session = raw;
    return apple_gesture_session_observe_authored(session, node, CHANNELS.at[prop_code],
                                                  motion_property_value_new(x, y), now_s);
}
#endif
