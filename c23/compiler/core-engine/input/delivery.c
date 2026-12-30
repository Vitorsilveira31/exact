// engine/core-engine/src/input/delivery.rs
#include "../core-engine.h"

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// Whether the next parameter after `*next` is a record. The Rust closure takes the next parameter
// of the iterator, so `*next` moves on only when there is one.
static bool deliver_key_record_param(const struct plan *plan, const struct u32_list *params, size_t *next) {
    if (*next >= params->count)
        return false;
    uint32_t param = params->at[(*next)++];
    return plan_type(plan, plan_param(plan, param)->ty)->kind == TYPE_KIND_RECORD;
}

// delivery.rs:8-36
enum verdict core_engine_core_engine_deliver_key(struct core_engine_core_engine *self, struct slot_id id,
                                                 enum event_kind kind, struct slice_plan_value_pair arg3,
                                                 struct api_write_list *writes) {
    struct handlers_row_option handler = {};
    if (self->session.some)
        handler = state_session_handler_row(&self->session.value, id, kind);
    if (!handler.some)
        return VERDICT_DROPPED;
    struct u32_list params = params_range_iter(plan_action(self->plan, handler.value.action)->params);
    size_t next = handler.value.args.len;
    if (deliver_key_record_param(self->plan, &params, &next))
        return core_engine_core_engine_deliver_action(self, id, kind,
                                                      (struct plan_value_option){true, arg3.second}, writes);
    if (deliver_key_record_param(self->plan, &params, &next))
        return core_engine_core_engine_deliver_action_args(
            self, id, kind, LIST_OF(struct plan_value_list, plan_value_str(arg3.first), arg3.second), writes);
    return core_engine_core_engine_deliver_action(
        self, id, kind, (struct plan_value_option){true, plan_value_str(arg3.first)}, writes);
}
#endif

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES)
// delivery.rs:44-52
bool core_engine_core_engine_takes_text_range(struct core_engine_core_engine *self, struct slot_id id,
                                              enum event_kind kind) {
    struct handlers_row_option row = {};
    if (self->session.some)
        row = state_session_handler_row(&self->session.value, id, kind);
    if (!row.some)
        return false;
    struct params_range params = plan_action(self->plan, row.value.action)->params;
    if (params.len <= row.value.args.len)
        return false;
    uint32_t last = params.start + params.len - 1;
    return plan_is_text_range(self->plan, plan_param(self->plan, last)->ty);
}
#endif

// delivery.rs:54-65
enum verdict core_engine_core_engine_deliver_action_args(struct core_engine_core_engine *self,
                                                         struct slot_id id, enum event_kind kind,
                                                         struct plan_value_list extra_args,
                                                         struct api_write_list *writes) {
    struct f64_option sample = core_engine_core_engine_prepare_input(self);
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct u32_list_action_fault_u32_event_error_trap_result result = {};
    result.ok = state_session_dispatch_at_args(&self->session.value, id, kind, extra_args, sample,
                                               &result.value, &result.error);
    return core_engine_core_engine_finish_input(self, id, kind, (struct u32_option){}, result, writes);
}

#if EXACT_IOS || EXACT_ANDROID
// The Rust method is compiled out on iOS and Android, where the host does not deliver a release.
// delivery.rs:68-81
enum verdict core_engine_core_engine_deliver_mouse([[maybe_unused]] struct core_engine_core_engine *self,
                                                   [[maybe_unused]] struct slot_id id,
                                                   [[maybe_unused]] struct mouse_release release,
                                                   [[maybe_unused]] struct api_write_list *writes) {
    UNREACHABLE("mouse release is not delivered on this platform");
}
#else
// The record of a pointer release: the node is the one shown for the control.
struct deliver_mouse_context {
    struct core_engine_core_engine *self;
    struct slot_id id;
    struct mouse_release release;
};

static struct plan_value deliver_mouse_record(void *context, struct state_session *session) {
    struct deliver_mouse_context *c = context;
    struct u32_option node = node_numbers_held(&c->self->view.numbers, c->id);
    if (!node.some)
        UNREACHABLE("shown control");
    return core_engine_core_engine_mouse_record(&c->self->view, session, node.value, c->release);
}

// delivery.rs:68-81
enum verdict core_engine_core_engine_deliver_mouse(struct core_engine_core_engine *self, struct slot_id id,
                                                   struct mouse_release release,
                                                   struct api_write_list *writes) {
    struct f64_option clock = core_engine_core_engine_prepare_input(self);
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct deliver_mouse_context context = {self, id, release};
    struct u32_list_action_fault_u32_event_error_trap_result result = {};
    result.ok = state_session_dispatch_press_at(&self->session.value, id, clock, deliver_mouse_record,
                                                &context, &result.value, &result.error);
    return core_engine_core_engine_finish_input(self, id, EVENT_KIND_PRESS, (struct u32_option){}, result,
                                                writes);
}
#endif

// delivery.rs:83-94
enum verdict core_engine_core_engine_deliver_action(struct core_engine_core_engine *self, struct slot_id id,
                                                    enum event_kind kind, struct plan_value_option payload,
                                                    struct api_write_list *writes) {
    struct f64_option sample = core_engine_core_engine_prepare_input(self);
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct u32_list_action_fault_u32_event_error_trap_result result = {};
    result.ok = state_session_dispatch_at(&self->session.value, id, kind, payload, sample, &result.value,
                                          &result.error);
    return core_engine_core_engine_finish_input(self, id, kind, (struct u32_option){}, result, writes);
}

// delivery.rs:96-100
struct f64_option core_engine_core_engine_prepare_input(struct core_engine_core_engine *self) {
    core_engine_core_engine_sync_geometry_frames(self);
    return core_engine_core_engine_sample_turn_clock(self);
}

// delivery.rs:102-144
enum verdict core_engine_core_engine_finish_input(
    struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind, struct u32_option action,
    struct u32_list_action_fault_u32_event_error_trap_result result, struct api_write_list *writes) {
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct state_session *session = &self->session.value;
    if (!result.ok) {
        struct action_fault_u32_event_error_trap *error = &result.error;
#if CORE_ENGINE_APP_MODULES
        // A module's view can send an event that this mount does not listen to.
        if (error->kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT
            && error->event.kind == EVENT_ERROR_MISSING_HANDLER
            && error->event.missing_handler == EVENT_KIND_MESSAGE)
            return VERDICT_ACCEPTED;
#endif
        struct u32_option handler = action.some ? action : state_session_handler(session, id, kind);
        PUSH(&self->log.refused,
             ((struct u64_refusal_reason_pair){
                 turn_log_next_index(&self->log),
                 {.kind = REFUSAL_REASON_ACTION, .action = action_refusal_new(handler, *error, false)}}));
        return VERDICT_COMMIT_REFUSED;
    }
    struct u32_list changed = result.value;
    bool offset_only =
        kind == EVENT_KIND_SCROLL && changed.count == 0 && state_session_commands(session).count == 0;
    core_engine_core_engine_append_writes(self, changed, writes);
    struct window_commit windows = core_engine_core_engine_project_changes(self, changed, offset_only);
    core_engine_core_engine_collect_host_commands(self, (struct slot_id_option){true, id});
    core_engine_core_engine_apply_changes(self, windows);
#if EXACT_NATIVE && EXACT_INVOKERS
    if (kind == EVENT_KIND_PRESS && self->view.dialogs.selected && changed.count) {
        struct opener_option button = core_engine_core_engine_idle_invoker(self, id);
        if (button.some)
            PUSH(&self->view.dialogs.openers, button.value);
    }
#endif
    return VERDICT_ACCEPTED;
}

#if EXACT_NATIVE
// delivery.rs:176-180
struct key_length_check core_engine_core_engine_key_payload_bound(struct core_engine_core_engine *self) {
    (void)self;
    return (struct key_length_check){input_check_key_bytes};
}

// delivery.rs:189-191
struct native_decision core_engine_core_engine_native_decision(struct core_engine_core_engine *self) {
    return self->view.native_decision;
}
#endif
