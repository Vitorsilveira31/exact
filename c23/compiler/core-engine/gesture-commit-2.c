// engine/core-engine/src/gesture_commit.rs
#include "dialogs.h"

#if EXACT_NATIVE && EXACT_CANVAS_PANS
// The pan's element is mounted in the scene that the target names.
static bool gesture_pan_mounted(void *context, const struct snapshot_snapshot *scene, struct scene_target t) {
    (void)context;
    return core_engine_core_engine_mounted_item(scene, t) != nullptr;
}

// gesture_commit.rs:300-315
struct slot_id_option core_engine_core_engine_finishing_pan(struct core_engine_core_engine *self,
                                                            struct scene_target target,
                                                            enum native_event kind) {
    if (!self->receiver.pan.some)
        return (struct slot_id_option){};
    struct scene_target start = self->receiver.pan.value.first;
    struct slot_id slot = self->receiver.pan.value.second;
    if ((kind != NATIVE_EVENT_PAN_CANCEL && kind != NATIVE_EVENT_PAN_RELEASE) || start.node != target.node
        || start.generation != target.generation || target.revision < start.revision)
        return (struct slot_id_option){};
    struct slot_id_option displayed =
        core_engine_core_engine_displayed(self, target, gesture_pan_mounted, nullptr);
    if (!displayed.some || !slot_id_equal(displayed.value, slot))
        return (struct slot_id_option){};
    return displayed;
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// gesture_commit.rs:320-345
// Before resolving deferred dialog commands, reject malformed or stale pan input. Only the
// original captured lift can become a cancellation when the stack changes.
struct bool_option core_engine_core_engine_pan_before_dialog(struct core_engine_core_engine *self,
                                                             struct scene_target target,
                                                             enum native_event kind,
                                                             struct slice value) {
    struct plan_value_list_option parsed =
        gesture_commit_parse_core_gesture_commit(kind, value, (struct f64_x2){}, (struct bool_x2){});
    if (!parsed.some)
        return (struct bool_option){};
    if (kind == NATIVE_EVENT_PAN_RELEASE && core_engine_core_engine_finishing_pan(self, target, kind).some)
        return (struct bool_option){true, true};
    if (!self->session.some)
        return (struct bool_option){};
    struct state_session *session = &self->session.value;
    struct slot_id_option id = core_engine_core_engine_live_native_slot(self, target, true);
    if (!id.some)
        return (struct bool_option){};
    struct slot_id_option navigable = core_engine_core_engine_navigable(self, target, kind);
    struct reader_projection reader = state_session_reader(session);
    struct extended_option extended = reader_projection_extended(&reader, id.value);
    bool interactive_off =
        extended.some && extended.value.interactive.some && !extended.value.interactive.value;
    if ((kind != NATIVE_EVENT_PAN && kind != NATIVE_EVENT_PAN_RELEASE) || !navigable.some
        || !slot_id_equal(navigable.value, id.value) || interactive_off
        || (kind == NATIVE_EVENT_PAN_RELEASE
            && state_session_handler(session, id.value, EVENT_KIND_PAN).some))
        return (struct bool_option){};
    struct event_kind_option event = kinds_native_kind(kind);
    if (!event.some || !state_session_handler(session, id.value, event.value).some)
        return (struct bool_option){};
    return (struct bool_option){true, false};
}
#endif
