// engine/core-engine/src/input.rs
#include "core-engine.h"

// input.rs:1273-1279
struct f64_option core_engine_core_engine_sample_turn_clock(struct core_engine_core_engine *self) {
    if (self->timing.arm.turn_sample.some)
        return (struct f64_option){true, self->timing.arm.turn_sample.value};
    if (!self->timing.clock)
        return (struct f64_option){};
    return (struct f64_option){true, self->timing.clock(self->timing.clock_context)};
}

#if EXACT_NATIVE
// input.rs:1282-1416
enum verdict core_engine_core_engine_dispatch_native_dialog(struct core_engine_core_engine *self,
                                                            struct scene_target target, enum event_kind event,
                                                            uint64_t request, struct slice value,
                                                            struct api_write_list *writes) {
    struct slot_id_option found =
        core_engine_core_engine_live_native_slot(self, target, event == EVENT_KIND_PRESS);
    if (!found.some)
        return VERDICT_DROPPED;
    struct slot_id id = found.value;
#if EXACT_CANVAS_PANS && EXACT_DIALOGS
    struct u64_bool_pair_option live = self->view.dialogs.live_request;
    if (live.some && event == EVENT_KIND_CANCEL && live.value.first == request) {
        if (!core_engine_core_engine_begin_pan_request(self, false))
            return VERDICT_DROPPED;
        self->view.dialogs.live_request = (struct u64_bool_pair_option){};
        if (!core_engine_core_engine_takes_live_request(self, target.node, live.value.second))
            return VERDICT_DROPPED;
    }
#endif
    if (event == EVENT_KIND_CLOSE && core_engine_core_engine_retires_close(self, target.node))
        return VERDICT_DROPPED;
    core_engine_core_engine_collect_before_cancel(self, event);
    if (!self->session.some)
        UNREACHABLE("displayed document");
    bool has = state_session_handler(&self->session.value, id, event).some;
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    // The host cannot see which record a selection action takes, so the range follows the mouse.
    struct plan_value_option range = {};
    if (event == EVENT_KIND_PRESS) {
        struct slice mouse, rest;
        if (slice_split_once(value, TEXT(" "), &mouse, &rest)) {
            if (!has) {
                struct api_event press = {.kind = API_EVENT_PRESS, .press = {target.node}};
                return core_engine_core_engine_dispatch(self, &press, writes);
            }
            value = mouse;
            range = range_commits_parse(rest);
            if (range.some && !core_engine_core_engine_takes_text_range(self, id, event))
                range = (struct plan_value_option){};
        }
    }
#endif
    if (!self->session.some)
        UNREACHABLE("displayed document");
    struct plan_value_option payload = {};
    // The commands drained by a cancel, which Rust keeps as `Option`: `cancels` says whether there are some.
    bool cancels = false;
    struct slice_plan_value_list_pair_list prior_commands = {};
    size_t dialog_cmds_before = 0;
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    if (event == EVENT_KIND_PRESS && range.some) {
        payload = range;
    } else
#endif
        if ((EXACT_HOST_APPKIT || EXACT_PRESS_DETAIL) && event == EVENT_KIND_PRESS && value.length) {
        struct f64_x2 edge =
            snapshot_snapshot_padding_edge(producer_snapshot(&self->view.scene), target.node);
        struct plan_value_option record = gesture_commit_mouse(value, edge);
        if (!record.some)
            return VERDICT_APP_REFUSED;
        // The host applies a published invocation. Links and other defaults still need Press.
        if (EXACT_PRESS_DETAIL && !has) {
            const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
            if (!u64_scene_invocation_slice_pair_map_has(scene_invocation_of(&scene->sides), target.node)) {
                struct api_event press = {.kind = API_EVENT_PRESS, .press = {target.node}};
                return core_engine_core_engine_dispatch(self, &press, writes);
            }
        }
        payload = record;
    } else if (event == EVENT_KIND_PRESS || event == EVENT_KIND_CLOSE) {
        // No payload.
    } else if (event == EVENT_KIND_TOGGLE) {
        struct slice a, b;
        if (!slice_split_once(value, TEXT(","), &a, &b) || !slice_in(a, "open", "closed")
            || !slice_in(b, "open", "closed"))
            return VERDICT_APP_REFUSED;
        struct plan_value record =
            plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(a), plan_value_str(b)));
        payload = (struct plan_value_option){true, record};
    } else if (event == EVENT_KIND_CANCEL) {
        prior_commands = state_session_drain_commands(&self->session.value);
        cancels = true;
        dialog_cmds_before = core_engine_core_engine_pending_dialog_command_count(self);
    } else {
        return VERDICT_DROPPED;
    }
#if EXACT_MAC_TEXT_EXPORT
    if (event == EVENT_KIND_PRESS && request != 0) {
        // An ordinary button without a handler may invoke a dialog or follow a link.
        if (!has) {
            if (!payload.some) {
                struct api_event press = {.kind = API_EVENT_PRESS, .press = {target.node}};
                return core_engine_core_engine_dispatch(self, &press, writes);
            }
            return VERDICT_ACCEPTED;
        }
        // Only this commit can spend the foreground press. Discard older, unactivated saves.
        core_engine_core_engine_collect_host_commands(self, (struct slot_id_option){});
        self->window.export_activation = (uint32_t)request;
        enum verdict verdict = core_engine_core_engine_deliver_action(self, id, event, payload, writes);
        self->window.export_activation = 0;
        return verdict;
    }
#endif
    enum verdict verdict = VERDICT_ACCEPTED;
    if (has)
        verdict = core_engine_core_engine_deliver_action(self, id, event, payload, writes);
    if (event == EVENT_KIND_TOGGLE)
        return verdict;
    bool allowed = false;
    if (cancels) {
        struct slice_plan_value_list_pair_list prior = prior_commands;
        allowed = core_engine_core_engine_pending_dialog_command_count(self) == dialog_cmds_before;
        if (!self->session.some)
            UNREACHABLE("displayed document");
        struct slice_plan_value_list_pair_list drained = state_session_drain_commands(&self->session.value);
        EACH (c, drained) {
            if (slice_is(c->first, "haptic"))
                PUSH(&prior, *c);
            else
                allowed = false;
        }
        if (prior.count)
            state_session_restore_commands(&self->session.value, prior);
    }
    if (verdict == VERDICT_ACCEPTED)
        self->view.native_decision =
            native_decision_new(request, target.node, target.generation, (uint32_t)allowed);
    return verdict;
}
#endif

static struct plan_value pointer_number(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value pointer_bool(bool b) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = b};
}

#if EXACT_ENGINE_DEVELOPMENT || CORE_ENGINE_POINTER_EVENTS || CORE_ENGINE_CONTACT_INPUT                      \
    || (EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_CONTEXT_EVENTS))
// input.rs:1454-1472
struct plan_value input_pointer_record(struct slice pointer, struct f64_x2 arg1, struct f64_x2 arg2,
                                       double button, double buttons, double pressure, uint8_t flags,
                                       struct plan_value_option_x2 arg7) {
    // PointerEvent fields follow the Contract declaration order.
    struct plan_value_list fields = {};
    PUSH(&fields, pointer_number(arg1.at[0]));
    PUSH(&fields, pointer_number(arg1.at[1]));
    PUSH(&fields, pointer_number(button));
    PUSH(&fields, pointer_number(buttons));
    PUSH(&fields, pointer_number(pressure));
    PUSH(&fields, plan_value_str(pointer));
    PUSH(&fields, pointer_number(1.));
    PUSH(&fields, pointer_number(arg2.at[0]));
    PUSH(&fields, pointer_number(arg2.at[1]));
    const uint8_t masks[] = {1, 2, 4, 8};
    for (size_t i = 0; i < sizeof masks / sizeof *masks; i++)
        PUSH(&fields, pointer_bool((flags & masks[i]) != 0));
    if (arg7.at[0].some)
        PUSH(&fields, arg7.at[0].value);
    if (arg7.at[1].some)
        PUSH(&fields, arg7.at[1].value);
    return plan_value_record(fields);
}
#endif
