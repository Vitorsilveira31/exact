// engine/core-plan/src/state/scheduled.rs
#include "../core-plan.h"

// `BTreeMap<SlotsId, Option<Value>>` of the values a delivery changes.
MAP(u32_plan_value_option_map, uint32_t, struct plan_value_option, u32_order);

struct slot_before {
    uint32_t slot;
    struct plan_value_option value;
};

struct slot_before_option {
    bool some;
    struct slot_before value;
};

// `Option<&Value>::cloned()`.
static struct plan_value_option cloned_value(const struct plan_value *value) {
    if (!value)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_clone(value)};
}

// `impl dyn Book`: the row that a mutation declares, which is the mutation itself unless it has an owner.
static size_t book_declaration(struct book *self, size_t index) {
    const struct owner_links *owners = self->resources(self->self).owners;
    return owners ? owners->declaration(self, index) : index;
}

// scheduled.rs:6-10
struct book *scheduled_book(struct state_session *session) {
    struct book *data = state_session_data_mut(session);
    if (!data)
        UNREACHABLE("armed mutation");
    return data;
}

// A settlement with no fault: `|_, _| Ok(())`.
static bool accept_turn(void *, struct core_turn *, struct state_state *, struct core_fault *) {
    return true;
}

// The intents of `Due::Queue(index)`: the queue head is `index`.
struct queue_head {
    size_t index;
};

static bool queue_head_writes(void *context, const struct plan *, struct state_state *,
                              struct action_intents *out, struct action_fault_u32_event_error_trap *) {
    struct queue_head *head = context;
    *out = (struct action_intents){.head = {true, head->index}};
    return true;
}

// scheduled.rs:13-85
bool scheduled_step(struct state_session *session, double at, struct due due, struct u32_list *out,
                    struct action_fault_u32_event_error_trap *error) {
    switch (due.kind) {
    case DUE_THEN:
    case DUE_COMPLETION: {
        size_t index = due.kind == DUE_THEN ? due.then : due.completion.first;
        struct u32_option action = due_action(due, session->plan);
        if (!action.some)
            UNREACHABLE("armed continuation");
        uint32_t id = action.value;
        double now = session->now_ms;
        // The mutation owners are on in this program, so an owned mutation takes its context from the state.
        bool owned = index >= session->plan->mutations.count
                     || plan_slot(session->plan, session->plan->mutations.at[index].slot)->owner.some;
        struct instances_context_plan_value context = {};
        if (owned) {
            struct instances_context_plan_value_option found = {};
            struct state_state *state = mounted_state_as_ref(&session->state);
            if (state)
                found = state_state_mutation_context(state, index);
            if (!found.some) {
                *error = (struct action_fault_u32_event_error_trap){
                    .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                    .core = {.kind = CORE_VERDICT_REFUSED,
                             .refused = {.kind = REFUSAL_CAUSE_FAULT,
                                         .fault = {.kind = CORE_FAULT_STALE_SCOPE}}},
                };
                return false;
            }
            context = found.value;
        }
        struct book *data = scheduled_book(session);
        struct plan_value_option arg = {};
        if (due.kind == DUE_COMPLETION)
            arg = cloned_value(data->next_outcome(data->self, index));
        // The key of the send, which an action with two parameters takes as its second (exact_send_keys).
        struct plan_value_option key = cloned_value(data->next_outcome_key(data->self, index));
        data->set_follow(data->self, index, false, now);
        if (key.some && plan_action(session->plan, id)->params.len != 2)
            key = (struct plan_value_option){};
        struct plan_value_list params = {};
        if (arg.some)
            PUSH(&params, arg.value);
        if (key.some)
            PUSH(&params, key.value);
        struct u32_list invoked = {};
        struct action_fault_u32_event_error_trap invoke_error = {};
        bool ok =
            state_session_invoke(session, id, params, context, accept_turn, nullptr, &invoked, &invoke_error);
        bool resource_full = !ok && invoke_error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE
                             && (invoke_error.core.kind == CORE_VERDICT_RESOURCE_EXHAUSTED
                                 || invoke_error.core.kind == CORE_VERDICT_DOOR);
        // The invoke may have replaced the book, so it is taken again, as `book(session)` does in Rust.
        if (resource_full) {
            struct book *after = scheduled_book(session);
            after->set_follow(after->self, index, true, at);
        } else if (due.kind == DUE_COMPLETION || owned) {
            struct book *after = scheduled_book(session);
            after->finish_follow(after->self, index, session->now_ms);
        }
        if (!ok) {
            *error = invoke_error;
            return false;
        }
        *out = invoked;
        return true;
    }
    case DUE_QUEUE: {
        struct instances_context_plan_value context = {};
        struct queue_head head = {due.queue};
        return state_session_settle(session, &context, queue_head_writes, &head, accept_turn, nullptr, out,
                                    error);
    }
    case DUE_TIMER:
        return timers_step(session, due.timer, false, at, out, error);
    case DUE_FEED:
        return state_session_ask_feed(session, due.feed, out, error);
    case DUE_POLL:
    case DUE_TIMEOUT:
        // The engine settles a timeout as a failed reply.
        *out = (struct u32_list){};
        return true;
    case DUE_LIVE_TIME:
        return state_session_tick_live_times(session, out, error);
    }
    UNREACHABLE("due kind");
}

// The reply of `deliver`, settled as the turn of `sampled`.
struct reply_args {
    struct core_data_capability cap;
    struct plan_value_core_data_failure_result value;
};

static bool settle_reply_turn(void *context, struct state_session *session, struct delivered *out,
                              struct action_fault_u32_event_error_trap *error) {
    struct reply_args *reply = context;
    return state_session_settle_reply(session, reply->cap, reply->value, accept_turn, nullptr, out, error);
}

// The slot that a delivery can settle, with its value before the answer; none when the target is
// not a mutation whose row can change.
static struct slot_before_option delivered_slot_before(struct state_session *session,
                                                       struct core_data_target_option target,
                                                       struct f64_option now) {
    if (!target.some || target.value.kind != CORE_DATA_TARGET_MUTATION)
        return (struct slot_before_option){};
    struct state_state *state = mounted_state_as_ref(&session->state);
    if (!state || !state->data)
        return (struct slot_before_option){};
    struct book *data = state->data;
    size_t index = target.value.mutation.index;
    const struct mutations_row *row = &session->plan->mutations.at[book_declaration(data, index)];
    // Settlement can disarm a timer that precedes a ready continuation.
    double through = fmax(state_session_now(session), now.some ? now.value : 0.0);
    bool ready = row->then.some;
    if (!ready)
        ready = data->waiting(data->self, index) > 0;
    if (!ready) {
        struct f64_due_pair_option due = data->due(data->self);
        ready = due.some && due.value.first <= through;
    }
    if (!ready)
        return (struct slot_before_option){};
    return (struct slot_before_option){true,
                                       {row->slot, cloned_value(state_session_slot(session, row->slot))}};
}

// The state of one visit of `deliver`: what it changes and what it records.
struct deliver_visit {
    struct slot_before_option old;
    struct u32_plan_value_option_map *before;
    struct delivered *receipt;
};

static bool deliver_visit_due(void *context, struct state_session *session, double, struct due due) {
    struct deliver_visit *visit = context;
    struct delivered *receipt = visit->receipt;
    if (!due_is_mutation(due))
        return false;
    struct slot_before_option taken = TAKE(&visit->old);
    if (taken.some)
        u32_plan_value_option_map_put(visit->before, taken.value.slot, taken.value.value);
    struct u32_option action = due_action(due, session->plan);
    if (action.some) {
        const struct actions_row *row = plan_action(session->plan, action.value);
        for (uint32_t i = row->writes.start; i < row->writes.start + row->writes.len; i++) {
            uint32_t slot = plan_write(session->plan, i)->slot;
            bool fresh = false;
            struct plan_value_option *value = u32_plan_value_option_map_entry(visit->before, slot, &fresh);
            if (fresh)
                *value = cloned_value(state_session_slot(session, slot));
        }
    }
    // The engine projects the reply, its continuation and the next queue head together.
    bool reset = state_session_take_did_reset(session);
    struct u32_list more = {};
    struct action_fault_u32_event_error_trap run_error = {};
    bool ran = state_session_run_due(session, &more, &run_error);
    struct state_state *state = mounted_state_as_mut(&session->state);
    if (!state)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    state->last_turn_reset |= reset;
    if (!ran) {
        if (!receipt->refused.some)
            receipt->refused =
                (struct u32_option_action_fault_u32_event_error_trap_pair_option){true, {action, run_error}};
        return false;
    }
    if (more.count) {
        EXTEND(&receipt->writes, more);
        SORT(&receipt->writes, u32_order);
        DEDUP(&receipt->writes, u32_order);
    }
    return true;
}

// Whether a slot that the delivery wrote still differs from its value before the delivery. A slot
// that was not recorded is kept.
static bool slot_kept(struct state_session *session, struct u32_plan_value_option_map before, uint32_t id) {
    struct plan_value_option *old = u32_plan_value_option_map_get(before, id);
    if (!old)
        return true;
    const struct plan_value *now = state_session_slot(session, id);
    if (!now)
        return old->some;
    return !old->some || !plan_value_equal(now, &old->value);
}

// scheduled.rs:88-158
bool scheduled_deliver(struct state_session *session, struct core_data_capability cap,
                       struct plan_value_core_data_failure_result value, struct f64_option now,
                       struct delivered *out, struct action_fault_u32_event_error_trap *error) {
    struct slot_before_option old =
        delivered_slot_before(session, state_session_work_target(session, cap), now);
    struct reply_args reply = {cap, value};
    struct delivered receipt = {};
    struct action_fault_u32_event_error_trap missing = {.kind =
                                                            ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
    TRY(state_session_sampled_delivered(session, now, missing, settle_reply_turn, &reply, &receipt, error));
    struct u32_plan_value_option_map before = {};
    struct deliver_visit visit = {old, &before, &receipt};
    state_session_visit_due(session, state_session_now(session), deliver_visit_due, &visit);
    if (before.count)
        RETAIN(id, &receipt.writes, slot_kept(session, before, *id));
    *out = receipt;
    return true;
}
