// engine/core-plan/src/state/reveals.rs
#include "../core-plan.h"

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// Answers the ticket of this reveal. No ticket is used twice.
// reveals.rs:29-39
uint32_t reveals_waiting_wait(struct reveals_waiting *self, struct slice command, struct plan_value_list held,
                              struct slice_list around) {
    self->last += 1;
    struct reveal reveal = {.ticket = self->last, .command = command, .held = held, .around = around};
    PUSH(&self->reveals, reveal);
    return self->last;
}
#endif

#if (!EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS) && EXACT_MOTION_RESULTS
// The `id` of the element whose motion `command` waits for, and the values that its action gets.
// reveals.rs:44-47
struct plan_value_option_plan_value_list_pair reveals_moved(struct slice command,
                                                            struct plan_value_list args) {
    bool moves = slice_starts(command, MOTION_THEN) && args.count > 0;
    struct plan_value_option first = {};
    if (moves) {
        first = (struct plan_value_option){true, args.at[0]};
        REMOVE(&args, 0, 1);
    }
    return (struct plan_value_option_plan_value_list_pair){first, args};
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// The host's `selected start end`.
// reveals.rs:50-55
struct slice_f64_x2_pair_option reveals_selected(struct slice answer) {
    struct slice_list words = slice_split(answer, TEXT(" "));
    struct slice outcome = words.at[0];
    uint32_t next = 1;
    struct f64_x2 offsets = {};
    for (uint32_t i = 0; i < 2; i++) {
        if (next >= words.count)
            return (struct slice_f64_x2_pair_option){};
        uint32_t n;
        if (!slice_u32(words.at[next++], &n))
            return (struct slice_f64_x2_pair_option){};
        offsets.at[i] = n;
    }
    return (struct slice_f64_x2_pair_option){true, {outcome, offsets}};
}

// Note the row of a windowed list that a reveal goes to, until the host sets off for it.
// reveals.rs:62-68
void state_session_aim_reveal(struct state_session *self, uint32_t ticket, struct slot_id_option row) {
    struct slot_id_slice_pair_option listed = {};
    if (row.some)
        listed = state_session_list_row(self, row.value);
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return;
    struct reveal_list *waiting = &state->reveals.reveals;
    for (uint32_t i = 0; i < waiting->count; i++) {
        if (waiting->at[i].ticket == ticket) {
            waiting->at[i].row = listed;
            return;
        }
    }
}
#endif

#if (!EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS) && EXACT_MOTION_RESULTS
// The motion of `ticket` was superseded, so its action never runs.
// reveals.rs:72-76
void state_session_forget_motion(struct state_session *self, uint32_t ticket) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return;
    RETAIN(reveal, &state->reveals.reveals, reveal->ticket != ticket);
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
static bool reveals_no_settlement(void *context, struct core_turn *turn, struct state_state *state,
                                  struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

struct reveal_invoke {
    uint32_t action;
    struct plan_value_list args;
    struct instances_context_plan_value context;
};

static bool reveals_invoke_turn(void *context, struct state_session *session, struct u32_list *out,
                                struct action_fault_u32_event_error_trap *error) {
    struct reveal_invoke *invoke = context;
    return state_session_invoke(session, invoke->action, invoke->args, invoke->context, reveals_no_settlement,
                                nullptr, out, error);
}

static bool reveals_listed(struct state_session *self, struct slot_id_slice_pair row) {
    struct f64_option_option top = state_session_list_item_top(self, row.first, row.second);
    return top.some && top.value.some;
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
// Run the action that waits for `ticket`. A second answer finds nothing to run. Neither does
// an answer whose action needs the state of a row or component that is gone.
// reveals.rs:80-120
struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option state_session_finish_reveal(
    struct state_session *self, uint64_t ticket, struct slice outcome, struct f64_option now) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return (struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option){};
    struct reveal_list *waiting = &state->reveals.reveals;
    uint32_t at = 0;
    while (at < waiting->count && waiting->at[at].ticket != ticket)
        at++;
    if (at == waiting->count)
        return (struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option){};
    struct reveal reveal = waiting->at[at];
    REMOVE(waiting, at, 1);
    struct u32_option action = plan_result_action(self->plan, reveal.command);
    if (!action.some)
        return (struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option){};
    struct slice_f64_x2_pair_option selected_range = reveals_selected(outcome);
    struct slice_f64_x2_pair_option range = {};
    if (slice_starts(reveal.command, SELECTION_THEN)) {
        range = selected_range;
        // Like the offsets of an unmeasured character, those of no range are -1.
        if (!range.some)
            range = (struct slice_f64_x2_pair_option){true, {outcome, {{-1.0, -1.0}}}};
    }
    struct slice shown = outcome;
    // A later reveal took the list elsewhere before the host could set off.
    if (slice_is(outcome, "removed") && reveal.row.some && reveals_listed(self, reveal.row.value))
        shown = TEXT("superseded");
    else if (range.some)
        shown = range.value.first;
    struct plan_value_list args = reveal.held;
    // The action of a motion runs only when it has finished, so there is nothing to tell.
#if EXACT_MOTION_RESULTS
    if (!slice_starts(reveal.command, MOTION_THEN)) {
#else
    if (true) {
#endif
        struct plan_value text = {.kind = PLAN_VALUE_STR, .str = shown};
        PUSH(&args, text);
    }
    if (range.some)
        for (uint32_t i = 0; i < 2; i++) {
            struct plan_value number = {.kind = PLAN_VALUE_NUMBER, .number = range.value.second.at[i]};
            PUSH(&args, number);
        }
    struct instances_context_plan_value context = instances_context_plan_value_default();
    struct instances_instances_plan_value_ref_list lives = timers_instance_lives(state, nullptr);
    bool found = false;
    for (uint32_t i = 0; i < reveal.around.count && !found; i++)
        for (uint32_t j = 0; j < lives.count && !found; j++) {
            struct instances_context_plan_value_option mounted =
                instances_instances_plan_value_mounted_context(lives.at[j], reveal.around.at[i]);
            if (mounted.some) {
                context = mounted.value;
                found = true;
            }
        }
    struct action_fault_u32_event_error_trap missing = {
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_UNKNOWN_ACTION,
        .unknown_action = action.value,
    };
    struct reveal_invoke invoke = {action.value, args, context};
    struct u32_list out = {};
    struct action_fault_u32_event_error_trap error = {};
    bool ok = state_session_sampled_u32_list(self, now, missing, reveals_invoke_turn, &invoke, &out, &error);
    struct u32_list_action_fault_u32_event_error_trap_result result = {};
    result.ok = ok;
    if (ok)
        result.value = out;
    else
        result.error = error;
    bool gone =
        !ok && error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP && error.trap.kind == TRAP_BAD_SCOPE;
    if (gone)
        return (struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option){};
    return (struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option){true,
                                                                                      {action.value, result}};
}
#endif
