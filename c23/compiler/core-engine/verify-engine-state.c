// engine/core-engine/src/canonical.rs (LLP 1196 D1a).
#include "verify-engine-state.h"
#include "development-state.h"
#include "publisher.h"
#include "verify-plan-state.h"
#include "../core-plan/core-plan.h"
#include "../route/route.h"
#include <string.h>

struct verify_canonical_visit_id {
    uint64_t raw;
    uint64_t normalized;
    bool occupied;
};

struct verify_canonical_visit_ids {
    struct verify_canonical_visit_id *at;
    size_t room;
    uint64_t count;
};

struct verify_canonical_depth_frame {
    struct slot_id slot;
    uint32_t depth;
};
LIST(verify_canonical_depth_frame_list, struct verify_canonical_depth_frame);

struct verify_canonical_tree_row {
    struct text_node_slot_id_list_pair node;
    uint32_t depth;
};
LIST(verify_canonical_tree_rows, struct verify_canonical_tree_row);

static void verify_canonical_u8(struct builder *out, uint8_t value) {
    put_byte(out, (char)value);
}

static void verify_canonical_u32(struct builder *out, uint32_t value) {
    uint8_t bytes[4];
    for (uint32_t i = 0; i < 4; i++)
        bytes[i] = (uint8_t)(value >> (8 * i));
    put(out, (struct slice){(const char *)bytes, sizeof bytes});
}

static void verify_canonical_u64(struct builder *out, uint64_t value) {
    uint8_t bytes[8];
    for (uint32_t i = 0; i < 8; i++)
        bytes[i] = (uint8_t)(value >> (8 * i));
    put(out, (struct slice){(const char *)bytes, sizeof bytes});
}

static void verify_canonical_f32(struct builder *out, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    verify_canonical_u32(out, bits);
}

static void verify_canonical_f64(struct builder *out, double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    verify_canonical_u64(out, bits);
}

static void verify_canonical_blob(struct builder *out, struct slice bytes) {
    verify_canonical_u64(out, bytes.length);
    put(out, bytes);
}

static void verify_canonical_timer(struct builder *out, const struct timer_slot *timer) {
    verify_canonical_u8(out, timer->armed);
    if (timer->armed)
        verify_canonical_f64(out, timer->next_ms);
}

static uint64_t verify_canonical_visit_id_hash(uint64_t raw) {
    raw = (raw ^ (raw >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    raw = (raw ^ (raw >> 27)) * UINT64_C(0x94d049bb133111eb);
    return raw ^ (raw >> 31);
}

static struct verify_canonical_visit_ids
verify_canonical_visit_ids_new(uint64_t entries) {
    size_t room = 8;
    while ((uint64_t)room < entries * 2)
        room *= 2;
    struct verify_canonical_visit_ids ids = {
        .at = allocate(room * sizeof *ids.at),
        .room = room,
    };
    memset(ids.at, 0, room * sizeof *ids.at);
    return ids;
}

static uint64_t verify_canonical_visit_id(struct verify_canonical_visit_ids *ids, uint64_t raw) {
    size_t index = verify_canonical_visit_id_hash(raw) & (ids->room - 1);
    while (ids->at[index].occupied) {
        if (ids->at[index].raw == raw)
            return ids->at[index].normalized;
        index = (index + 1) & (ids->room - 1);
    }
    uint64_t normalized = ids->count++;
    ids->at[index] = (struct verify_canonical_visit_id){raw, normalized, true};
    return normalized;
}

static bool verify_canonical_router(struct state_session *session, struct builder *out) {
    struct core_route_routes_ref_plan_value_ref_pair_option route = state_session_route(session);
    if (!route.some) {
        verify_canonical_u8(out, 0);
        return true;
    }
    struct router_option router = core_route_routes_router(route.value.first, route.value.second);
    if (!router.some) {
        verify_canonical_u8(out, 0);
        return true;
    }
    verify_canonical_u8(out, 1);
    verify_canonical_blob(out, router.value.tab);
    verify_canonical_u64(out, router.value.tabs.count);
    uint64_t visit_count = 0;
    EACH (tab, router.value.tabs)
        visit_count += tab->stack.count;
    struct verify_canonical_visit_ids ids = verify_canonical_visit_ids_new(visit_count);
    EACH (tab, router.value.tabs) {
        verify_canonical_blob(out, tab->name);
        verify_canonical_u64(out, tab->stack.count);
        EACH (entry, tab->stack) {
            verify_canonical_u64(out, verify_canonical_visit_id(&ids, entry->id));
            verify_canonical_blob(out, entry->url);
            verify_canonical_blob(out, entry->fragment);
        }
    }
    return true;
}

static bool verify_canonical_tree(struct state_session *session,
                                  const struct slot_id_list *roots,
                                  struct builder *out, struct slice *error) {
    struct reader_projection reader = state_session_reader(session);
    struct text_node_slot_id_list_pair_core_fault_result_list preorder =
        reader_projection_preorder(&reader, *roots);
    struct verify_canonical_depth_frame_list pending = {};
    struct verify_canonical_tree_rows rows = {};
    for (uint32_t i = roots->count; i-- > 0;)
        PUSH(&pending, ((struct verify_canonical_depth_frame){roots->at[i], 0}));
    EACH (result, preorder) {
        if (!result->ok) {
            if (error)
                *error = TEXT("canonical scene preorder contains a stale slot");
            return false;
        }
        if (!pending.count) {
            if (error)
                *error = TEXT("canonical scene preorder does not match its roots");
            return false;
        }
        struct verify_canonical_depth_frame frame = pending.at[--pending.count];
        if (!slot_id_equal(frame.slot, result->value.first.id)) {
            if (error)
                *error = TEXT("canonical scene preorder does not match its children");
            return false;
        }
        for (uint32_t i = result->value.second.count; i-- > 0;)
            PUSH(&pending, ((struct verify_canonical_depth_frame){result->value.second.at[i],
                                                                 frame.depth + 1}));
        PUSH(&rows, ((struct verify_canonical_tree_row){result->value, frame.depth}));
    }
    if (pending.count) {
        if (error)
            *error = TEXT("canonical scene preorder omitted reachable children");
        return false;
    }
    verify_canonical_u64(out, rows.count);
    for (uint32_t i = 0; i < rows.count; i++) {
        struct verify_canonical_tree_row *entry = &rows.at[i];
        struct text_node_slot_id_list_pair *row = &entry->node;
        struct u32_option site = state_session_node_site(session, row->first.id);
        verify_canonical_u32(out, entry->depth);
        verify_canonical_u32(out, site.some ? site.value : UINT32_MAX);
        struct slice text = row->first.text.value;
        if (!text.length)
            verify_canonical_u8(out, 0);
        else {
            verify_canonical_u8(out, 1);
            verify_canonical_blob(out, text);
        }
    }
    return true;
}

static void verify_canonical_session_limits(const struct core_engine_core_engine *engine,
                                            struct builder *out) {
    verify_canonical_u64(out, engine->queue.count);
    verify_canonical_u64(out, engine->window.intents.count);
    verify_canonical_u64(out, engine->window.surface_messages.count);
}

static bool verify_canonical_session(struct core_engine_core_engine *engine,
                                     struct builder *out, struct slice *error) {
    struct state_session *session = &engine->session.value;
    struct state_state *state = mounted_state_as_ref(&session->state);
    verify_canonical_f64(out, session->now_ms);
    if (!state) {
        verify_canonical_u8(out, 0);
        return true;
    }
    verify_canonical_u8(out, 1);
    verify_canonical_f64(out, state->settled_ms);
    if (!verify_canonical_router(session, out))
        return false;
    struct slice_list modals = modals_open(&state->modals);
    verify_canonical_u64(out, modals.count);
    EACH (modal, modals)
        verify_canonical_blob(out, *modal);
    verify_canonical_u64(out, state->timers.count);
    EACH (timer, state->timers)
        verify_canonical_timer(out, timer);
    if (state->instance_timers.count) {
        verify_canonical_u64(out, state->instance_timers.count);
        EACH (entry, state->instance_timers) {
            verify_canonical_u64(out, entry->key.first);
            verify_canonical_blob(out, entry->key.second);
            verify_canonical_u64(out, entry->value.order);
            verify_canonical_timer(out, &entry->value.slot);
        }
    }
    return verify_canonical_tree(session, &engine->view.sites.roots, out, error);
}

static struct verify_projection_result verify_projection_error(const char *message) {
    return (struct verify_projection_result){
        .status = VERIFY_PROJECTION_ERROR,
        .error = {message, (uint32_t)strlen(message)},
    };
}

struct verify_projection_result
verify_engine_state(const struct core_engine_core_engine *engine, struct builder *out) {
    if (!engine || !out)
        return verify_projection_error("missing engine or output");
    if (engine->queue.count) {
        return verify_projection_error("exact-state snapshot has pending engine inputs");
    }
#if EXACT_NATIVE
    if (engine->view.scene.out.some && engine->view.scene.out.value.third.some)
        return verify_projection_error("exact-state snapshot has a publication in flight");
    struct verify_projection_result result = {
        .status = VERIFY_PROJECTION_DEGRADED,
    };
    PUSH(&result.opaque, VERIFY_PROJECTION_OPAQUE_CORE_ENGINE_NATIVE);
#else
    struct bool_bool_bool_triple stamp = publisher_canonical_stamp(&engine->view.scene);
    if (stamp.second)
        return verify_projection_error("exact-state snapshot has a publication in flight");
    struct verify_projection_result result = {
        .status = VERIFY_PROJECTION_COMPLETE,
    };
#endif
    struct builder projection = {};
    put(&projection, TEXT("EXC1"));
    struct api_viewport viewport = dev_current_viewport(engine);
    verify_canonical_f32(&projection, viewport.width);
    verify_canonical_f32(&projection, viewport.height);
    verify_canonical_f32(&projection, viewport.font);
    verify_canonical_blob(&projection, engine->url);
    struct env_layout_env env = window_state_layout_env(&engine->window);
    verify_canonical_u8(&projection, env.fold.cols >= 2);
    verify_canonical_u8(&projection, env.fold.posture);
    verify_canonical_u8(&projection, env.fold.cols);
    verify_canonical_u8(&projection, env.fold.rows);
    verify_canonical_u8(&projection, env.fold.separating);
    verify_canonical_u8(&projection, env.regions.present);
    verify_canonical_f32(&projection, env.keyboard_height);
    verify_canonical_u8(&projection,
                        engine->window.rooted | (engine->window.back_to_first_tab << 1));
    verify_canonical_u8(&projection, engine->session.some);
    if (engine->session.some && !verify_canonical_session((struct core_engine_core_engine *)engine,
                                                          &projection, &result.error))
        return result.error.length
                   ? (struct verify_projection_result){.status = VERIFY_PROJECTION_ERROR,
                                                       .error = result.error}
                   : verify_projection_error("exact-state session projection failed");
    if (!verify_plan_state(engine, &projection, &result.error))
        return result.error.length
                   ? (struct verify_projection_result){.status = VERIFY_PROJECTION_ERROR,
                                                       .error = result.error}
                   : verify_projection_error("exact-state plan projection failed");
#if !EXACT_NATIVE
    verify_canonical_u8(&projection, stamp.first);
    verify_canonical_u8(&projection, stamp.second);
    verify_canonical_u8(&projection, stamp.third);
#else
    verify_canonical_u8(&projection, 0);
    verify_canonical_u8(&projection, 0);
    verify_canonical_u8(&projection, 0);
#endif
    verify_canonical_session_limits(engine, &projection);
    put(out, built(&projection));
    return result;
}
