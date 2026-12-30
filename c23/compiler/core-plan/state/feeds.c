// engine/core-plan/src/state/feeds.rs
#include "../core-plan.h"

static bool state_session_send_feed(struct state_session *self, size_t index,
                                    struct core_data_work_option work,
                                    struct action_fault_u32_event_error_trap *error);

// What `send_feed` gives the book for one ask: the core session and whether the ask is kept.
struct send_feed_turns {
    struct core_session *core;
    bool asks;
};

// The cancel of the old ask and the issue of the new one, run in one turn.
struct send_feed_action {
    struct capability_record_option old;
    bool asks;
};

static bool send_feed_turn(void *context, struct core_turn *turn, struct capability_record_option *out,
                           struct core_fault *error) {
    struct send_feed_action *action = context;
    if (action->old.some && !core_turn_cancel_work(turn, action->old.value, error))
        return false;
    if (!action->asks) {
        *out = (struct capability_record_option){};
        return true;
    }
    struct capability_record cap = {};
    if (!core_turn_issue_work(turn, &cap, error))
        return false;
    *out = (struct capability_record_option){true, cap};
    return true;
}

static bool send_feed_old(void *context, struct capability_record_option old,
                          struct capability_record_option *out, struct core_verdict *error) {
    struct send_feed_turns *turns = context;
    struct send_feed_action action = {old, turns->asks};
    return core_session_turn_capability_record_option(turns->core, send_feed_turn, &action, out, error);
}

// feeds.rs:9-16
bool state_session_ask_feed(struct state_session *self, size_t index, struct u32_list *out,
                            struct action_fault_u32_event_error_trap *error) {
    struct book *data = state_session_data(self);
    struct core_data_work_option work = {};
    if (data)
        work = data->feed_work(data->self, self->plan, index);
    if (!work.some) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    if (!state_session_send_feed(self, index, work, error))
        return false;
    *out = (struct u32_list){};
    return true;
}

// feeds.rs:19-32
// Replace the ask of feed `index`, or only cancel it.
static bool state_session_send_feed(struct state_session *self, size_t index,
                                    struct core_data_work_option work,
                                    struct action_fault_u32_event_error_trap *error) {
    struct send_feed_turns turns = {&self->core, work.some};
    struct book *data = state_session_data_mut(self);
    if (!data) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    struct core_verdict verdict = {};
    if (!data->ask_feed(data->self, index, work, self->now_ms, send_feed_old, &turns, &verdict)) {
        *error = (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                                                            .core = verdict};
        return false;
    }
    return true;
}

// feeds.rs:34-39
struct book_mut_size_pair_option state_session_feed(struct state_session *self,
                                                    struct core_data_target target) {
    if (target.kind != CORE_DATA_TARGET_RESOURCE)
        return (struct book_mut_size_pair_option){};
    struct book *data = state_session_data(self);
    if (!data)
        return (struct book_mut_size_pair_option){};
    return (struct book_mut_size_pair_option){true, {data, target.resource}};
}

// feeds.rs:43-46
struct hearing_option state_session_hearing(struct state_session *self, struct core_data_target target,
                                            struct u8_list_slice_option_pair_option answer, bool same) {
    struct book_mut_size_pair_option feed = state_session_feed(self, target);
    if (!feed.some)
        return (struct hearing_option){};
    struct book *data = feed.value.first;
    return data->feed_hearing(data->self, feed.value.second, answer, same);
}

// feeds.rs:49-51
bool state_session_shows(struct state_session *self, size_t index, const struct plan_value *answer) {
    const struct plan_value *value = state_session_resource_value(self, index);
    return value && core_eval_equivalent(value, answer);
}

// feeds.rs:55-58
bool state_session_hides_reply(struct state_session *self, struct core_data_target target, bool same) {
    struct book_mut_size_pair_option feed = state_session_feed(self, target);
    if (!feed.some)
        return false;
    struct book *data = feed.value.first;
    return data->feed_hides(data->self, feed.value.second, same);
}

// The completion of a pass over a resource: nothing is delivered to the book's turn.
static bool pass_over_settle(void *context, struct core_turn *turn, struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)error;
    return true;
}

static bool pass_over_turn(void *context, struct state_session *s,
                           struct action_fault_u32_event_error_trap *error) {
    struct core_data_capability *cap = context;
    struct door_completion completion = {CAPABILITY_CLASS_RESOURCE, {}};
    struct core_verdict verdict = {};
    if (!core_session_deliver_unit(&s->core, cap->record, completion, pass_over_settle, nullptr, &verdict)) {
        *error = (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                                                            .core = verdict};
        return false;
    }
    struct book *data = state_session_data_mut(s);
    if (data)
        data->spent(data->self, *cap, (struct core_data_failure_option){},
                    (struct unit_slice_option_result){});
    return true;
}

// feeds.rs:61-73
bool state_session_pass_over(struct state_session *self, struct core_data_capability cap,
                             struct f64_option now, struct action_fault_u32_event_error_trap *error) {
    struct action_fault_u32_event_error_trap missing = {.kind =
                                                            ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
    return state_session_sampled_unit(self, now, missing, pass_over_turn, &cap, error);
}

// feeds.rs:76-81
void state_session_heard(struct state_session *self, struct core_data_target target, struct heard heard) {
    struct book *data = state_session_data_mut(self);
    if (target.kind != CORE_DATA_TARGET_RESOURCE || !data)
        return;
    data->feed_heard(data->self, target.resource, heard, self->now_ms);
}

// feeds.rs:85-98
bool state_session_show_feeds(struct state_session *self, bool hidden, bool focused) {
    struct book *data = state_session_data_mut(self);
    bool moved = data && data->show_feeds(data->self, hidden, focused, self->now_ms);
    for (;;) {
        struct book *held = hidden ? state_session_data(self) : nullptr;
        struct size_option index = held ? held->feed_held(held->self) : (struct size_option){};
        if (!index.some)
            break;
        struct action_fault_u32_event_error_trap error = {};
        if (!state_session_send_feed(self, index.value, (struct core_data_work_option){}, &error))
            break;
    }
    return moved;
}
