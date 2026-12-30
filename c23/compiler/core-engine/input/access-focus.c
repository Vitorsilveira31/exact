// engine/core-engine/src/input/access_focus.rs
#include "../core-engine.h"

struct access_focus_collect {
    struct state_session *session;
    enum event_kind kind;
    struct slot_id_list *now;
};

static bool access_focus_collect_listener(void *context, struct slot_id slot) {
    struct access_focus_collect *collect = context;
    if (state_session_handler(collect->session, slot, collect->kind).some)
        PUSH(collect->now, slot);
    return false;
}

static struct plan_value_option access_focus_bool(bool value) {
    return (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = value}};
}

#if EXACT_NATIVE && EXACT_ACCESS_FOCUS
// access_focus.rs:10-67
enum verdict core_engine_core_engine_move_access_focus(struct core_engine_core_engine *self,
                                                       struct scene_target target, struct slice value,
                                                       struct api_write_list *writes) {
    enum event_kind kind = EVENT_KIND_ACCESSIBILITYFOCUSCHANGE;
    struct slot_id_list now = {};
    // A stop report has no target. Its carrier may already have left the scene.
    struct slot_id_option focused = {};
    if (!slice_is(value, "none")) {
        struct state_session_ref_slot_id_pair_option shown =
            core_engine_core_engine_shown_node(self, target.node, target.generation);
        if (!shown.some)
            return VERDICT_DROPPED;
        struct reader_projection reader = state_session_reader(shown.value.first);
        struct access_focus_collect collect = {shown.value.first, kind, &now};
        reader_projection_ancestor(&reader, shown.value.second, access_focus_collect_listener, &collect);
        focused = (struct slot_id_option){true, shown.value.second};
    }
    struct slot_id_list held = TAKE(&self->receiver.access_focus);
    uint32_t common = 0;
    while (common < held.count && common < now.count
           && slot_id_equal(held.at[common], now.at[now.count - 1 - common]))
        common++;
    enum verdict verdict = VERDICT_DROPPED;
    // Only advance past a change once the action succeeds. The next report can retry it.
    while (held.count > common) {
        struct slot_id slot = held.at[held.count - 1];
        if (core_engine_core_engine_focus_listener_live(self, slot)) {
            verdict =
                core_engine_core_engine_deliver_action(self, slot, kind, access_focus_bool(false), writes);
            if (verdict != VERDICT_ACCEPTED)
                break;
        }
        POP(&held);
    }
    if (focused.some && held.count == common) {
        for (uint32_t k = common; k < now.count; k++) {
            struct slot_id slot = now.at[now.count - 1 - k];
            // An earlier action may have unmounted the target or its listener.
            if (!core_engine_core_engine_focus_listener_live(self, focused.value)
                || !core_engine_core_engine_focus_listener_live(self, slot))
                break;
            verdict =
                core_engine_core_engine_deliver_action(self, slot, kind, access_focus_bool(true), writes);
            if (verdict != VERDICT_ACCEPTED)
                break;
            PUSH(&held, slot);
        }
    }
    RETAIN(slot, &held, core_engine_core_engine_focus_listener_live(self, *slot));
    self->receiver.access_focus = held;
    return verdict;
}
#endif
