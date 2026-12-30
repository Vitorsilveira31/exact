// engine/core-plan/src/state/held.rs
#include "../core-plan.h"

#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
// held.rs:17-20
struct held_call_option state_session_hold(struct state_session *self, struct slot_id target,
                                           enum event_kind kind, struct plan_value payload) {
    struct u32_plan_value_list_instances_context_plan_value_triple invocation = {};
    struct action_fault_u32_event_error_trap error = {};
    if (!state_session_invocation(self, target, kind, (struct plan_value_option){true, payload}, &invocation,
                                  &error))
        return (struct held_call_option){};
    return (struct held_call_option){true, {invocation.first, invocation.second, invocation.third}};
}

// held.rs:22-24
struct open_swipe_list state_session_open_swipes(struct state_session *self) {
    const struct state_state *state = mounted_state_as_ref(&self->state);
    return state ? state->open_swipes : (struct open_swipe_list){};
}

// held.rs:26-28
struct open_swipe_list *state_session_open_swipes_mut(struct state_session *self) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    return state ? &state->open_swipes : nullptr;
}
#endif

// The settlement of a held call has no step of its own: the call only has to commit.
static bool held_no_settlement(void *context, struct core_turn *turn, struct state_state *state,
                               struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

static bool held_invoke_turn(void *context, struct state_session *session, struct u32_list *out,
                             struct action_fault_u32_event_error_trap *error) {
    struct held_call *call = context;
    return state_session_invoke(session, call->first, call->second, call->third, held_no_settlement, nullptr,
                                out, error);
}

#if !EXACT_CORE_PRODUCT || EXACT_SWIPE_TOGGLES
// held.rs:30-39
struct u32_u32_list_action_fault_u32_event_error_trap_result_pair state_session_run_held(
    struct state_session *self, struct held_call HeldCall, struct f64_option now) {
    struct action_fault_u32_event_error_trap missing = {
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_UNKNOWN_ACTION, .unknown_action = HeldCall.first};
    struct u32_list out = {};
    struct action_fault_u32_event_error_trap error = {};
    struct u32_list_action_fault_u32_event_error_trap_result result = {};
    if (state_session_sampled_u32_list(self, now, missing, held_invoke_turn, &HeldCall, &out, &error)) {
        result.ok = true;
        result.value = out;
    } else {
        result.error = error;
    }
    return (struct u32_u32_list_action_fault_u32_event_error_trap_result_pair){HeldCall.first, result};
}
#endif
