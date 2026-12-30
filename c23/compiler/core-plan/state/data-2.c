// engine/core-plan/src/state/data.rs
#include "../core-plan.h"

#if CORE_PLAN_APP_MODULES
// book.rs:171-174: the sequence of a stream resource, which is null for any other resource.
static uint64_t *book_stream(struct book *data, size_t index) {
    struct resource_rows rows = data->resources(data->self);
    if (index >= rows.rows.count)
        return nullptr;
    return resource_stream(&rows.rows.at[index]);
}
#endif

// data.rs:376-388
bool staging_flags(struct staging *self, struct core_turn *turn, size_t resource, bool pending, bool failed,
                   bool current, struct core_fault *error) {
    const enum resource_part parts[] = {RESOURCE_PART_PENDING, RESOURCE_PART_FAILED, RESOURCE_PART_CURRENT};
    const bool values[] = {pending, failed, current};
    for (size_t i = 0; i < 3; i++) {
        struct plan_value value = {.kind = PLAN_VALUE_BOOL, .bool_ = values[i]};
        if (!staging_stage(self, turn, core_data_cell(self->plan, resource, parts[i]), value, error))
            return false;
    }
    return true;
}

// data.rs:390-398
bool staging_value(struct staging *self, struct core_turn *turn, size_t resource, struct plan_value value,
                   struct core_fault *error) {
    struct plan_value next = state_state_resource_write(self->state, resource, value);
    return staging_stage(self, turn, core_data_cell(self->plan, resource, RESOURCE_PART_VALUE), next, error);
}

// data.rs:400-466
bool staging_question(struct staging *self, struct core_turn *turn, size_t resource,
                      struct core_data_question question, struct core_fault *error) {
    struct book *data = self->state->data;
    if (!data) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    bool current = data->question_current(data->self, resource, &question);
    if (!staging_flags(self, turn, resource, core_data_question_pending(&question),
                       core_data_question_failed(&question), current, error))
        return false;
    struct plan_value_x5_option flags = data_tail_flags(&question);
    if (flags.some) {
        size_t start = data->cell(data->self, resource, RESOURCE_PART_HAS_MORE);
        for (uint32_t offset = 0; offset < 5; offset++) {
            if (!staging_stage(self, turn, start + offset, flags.value.at[offset], error))
                return false;
        }
    }
    struct size_option failure_slot = state_state_failure_cell(self->state, resource);
    if (failure_slot.some) {
        struct plan_value cause = core_data_failure_option(data->cause(data->self, resource, &question));
        if (!staging_stage(self, turn, failure_slot.value, cause, error))
            return false;
    }
    struct plan_value_option value = {};
    switch (question.kind) {
    case CORE_DATA_QUESTION_SAMPLE:
        value = (struct plan_value_option){true, plan_value_clone(&question.sample)};
        break;
    case CORE_DATA_QUESTION_BAKED:
        value = (struct plan_value_option){true, plan_value_clone(&question.baked.value)};
        break;
    case CORE_DATA_QUESTION_UNMOUNT:
        value = (struct plan_value_option){true, plan_value_clone(&question.unmount)};
        break;
    case CORE_DATA_QUESTION_ASK:
        if (question.ask.taken.some) {
            value = (struct plan_value_option){true, plan_value_clone(&question.ask.taken.value.value)};
        } else if (!data->is_current(data->self, resource) && self->state->kept_seed) {
            value =
                kept_image_match_resource(self->state->kept_seed, self->plan, resource, question.ask.args);
        }
        break;
    default:
        break;
    }
    if (value.some && !staging_value(self, turn, resource, value.value, error))
        return false;
    if (core_data_question_list_changed(&question)) {
        size_t index = core_data_cell(self->plan, resource, RESOURCE_PART_VALUE);
        // An empty append and an equal-length refresh also replace
        // the page chain. Each landing owns a fresh set of lengths.
        struct plan_value_option lengths = core_data_question_page_lengths(&question);
        if (lengths.some) {
            if (!bindings_candidate_plan_value_stage(&self->candidate, &self->state->graph, turn, index,
                                                     lengths.value, &self->affected, core_eval_same, error))
                return false;
        } else {
            const struct plan_value *slot = &self->state->graph.slots.at[index].value;
            bool changed = slot->kind != PLAN_VALUE_BOOL || !slot->bool_;
            struct plan_value flag = {.kind = PLAN_VALUE_BOOL, .bool_ = changed};
            if (!staging_stage(self, turn, index, flag, error))
                return false;
        }
    }
    size_core_data_question_map_put(&self->questions, resource, question);
    return true;
}

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// data.rs:473-485
bool staging_end(struct staging *self, struct core_turn *turn, size_t resource,
                 struct core_data_failure_option failure, bool current, struct core_fault *error) {
    if (!staging_flags(self, turn, resource, false, failure.some, current, error))
        return false;
    struct size_option failure_slot = state_state_failure_cell(self->state, resource);
    if (failure_slot.some) {
        struct plan_value cause = core_data_failure_option(failure.some ? &failure.value : nullptr);
        return staging_stage(self, turn, failure_slot.value, cause, error);
    }
    return true;
}
#endif

// data.rs:487-523
bool staging_reply(struct staging *self, struct core_turn *turn, size_t resource,
                   struct plan_value_core_data_failure_result answer, struct core_fault *error) {
    struct book *data = self->state->data;
    bool refused = !answer.ok && answer.error.second;
    bool current = answer.ok;
    if (!current && data && !refused)
        current =
#if CORE_PLAN_APP_MODULES
            !book_stream(data, resource) &&
#endif
            data->is_current(data->self, resource);
    bool reread = false;
    if (data) {
        struct resource_rows rows = data->resources(data->self);
        struct core_data_question_option follow = resource_rows_follow_up(&rows, resource);
        if (follow.some) {
            size_core_data_question_map_put(&self->questions, resource, follow.value);
            reread = true;
        }
    }
    if (!staging_flags(self, turn, resource, reread, !reread && !answer.ok, current, error))
        return false;
    struct size_option failure_slot = state_state_failure_cell(self->state, resource);
    if (failure_slot.some) {
        const struct core_data_failure *cause = !reread && !answer.ok ? &answer.error : nullptr;
        if (!staging_stage(self, turn, failure_slot.value, core_data_failure_option(cause), error))
            return false;
    }
    struct plan_value_option value = {};
    if (answer.ok) {
        value = (struct plan_value_option){true, answer.value};
    } else if (data && refused) {
        struct resource_rows rows = data->resources(data->self);
        struct plan_value_ref_list stand_ins = resource_rows_stand_ins(&rows);
        if (resource < stand_ins.count)
            value = (struct plan_value_option){true, plan_value_clone(stand_ins.at[resource])};
    }
    if (value.some && !staging_value(self, turn, resource, value.value, error))
        return false;
    return true;
}

// data.rs:568-571
bool state_session_member_call_write(struct state_session *self, size_t family, struct builder *out) {
    struct book *data = state_session_data_mut(self);
    return data && data->member_call_write(data->self, family, out);
}

// data.rs:574-576
struct plan_value_list_option state_session_resource_asked(struct state_session *self, size_t index) {
    struct book *data = state_session_data(self);
    if (!data)
        return (struct plan_value_list_option){};
    return data->resource_asked(data->self, index);
}

// data.rs:578-587
void state_session_drop_kept(struct state_session *self, size_t index) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return;
    if (state->kept_seed)
        kept_image_remove_resource(state->kept_seed, self->plan, index);
    if (state->data)
        state->data->forget_answer(state->data->self, index);
}

// data.rs:589-595
void state_session_end_kept(struct state_session *self) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return;
    state_state_end_kept(state);
    state->settled.clean = (struct slice_set_option){};
    guards_settled_end_answers(&state->settled, self->plan);
}

// data.rs:597-599
bool state_session_keeps(struct state_session *self, struct core_data_capability cap) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    return state && core_data_capability_ticket(&cap) >= state->kept_from;
}

// data.rs:600-602
enum ticket_state state_session_work_state(struct state_session *self, struct core_data_capability cap) {
    struct book *data = state_session_data(self);
    return data ? data->state(data->self, cap) : TICKET_STATE_UNKNOWN;
}

// data.rs:604-606
struct issued_list state_session_take_calls(struct state_session *self) {
    struct book *data = state_session_data_mut(self);
    return data ? data->take_calls(data->self) : (struct issued_list){};
}

// data.rs:609-612
struct issued_list state_session_take_calls_to(struct state_session *self, struct slice source) {
    struct book *data = state_session_data_mut(self);
    return data ? data->take_calls_to(data->self, source) : (struct issued_list){};
}

// data.rs:614-616
struct issued_http_list state_session_take_http(struct state_session *self) {
    struct book *data = state_session_data_mut(self);
    return data ? data->take_http(data->self) : (struct issued_http_list){};
}

// data.rs:619-621
struct core_data_target_option state_session_work_target(struct state_session *self,
                                                         struct core_data_capability cap) {
    struct book *data = state_session_data(self);
    return data ? data->target(data->self, cap) : (struct core_data_target_option){};
}

// data.rs:625-633
struct slice_size_option_pair state_session_work_source(struct state_session *self,
                                                        struct core_data_target target) {
    struct str_id source = {};
    struct size_option resource = {};
    switch (target.kind) {
    case CORE_DATA_TARGET_RESOURCE:
        source = self->plan->resources.at[target.resource].source;
        resource = (struct size_option){true, target.resource};
        break;
    case CORE_DATA_TARGET_MEMBER:
        source = self->plan->resources.at[target.member.family].source;
        break;
    case CORE_DATA_TARGET_MUTATION:
        source = target.mutation.source;
        break;
    }
    return (struct slice_size_option_pair){plan_str(self->plan, source), resource};
}

// data.rs:635-639
bool state_session_is_http(struct state_session *self, struct core_data_capability cap) {
    struct book *data = state_session_data(self);
    struct core_data_target_option target = state_session_work_target(self, cap);
    return data && target.some && data->is_http(data->self, target.value);
}

// data.rs:641-644
struct u64_list state_session_take_cancelled(struct state_session *self) {
    struct book *data = state_session_data_mut(self);
    return data ? data->take_cancelled(data->self) : (struct u64_list){};
}

// data.rs:648-651
struct core_data_capability_option state_session_time_out(struct state_session *self, uint64_t ticket,
                                                          bool running) {
    struct book *data = state_session_data_mut(self);
    if (!data)
        return (struct core_data_capability_option){};
    return data->time_out(data->self, ticket, self->now_ms, running);
}

// data.rs:654-658
struct u32_option state_session_call_type(struct state_session *self, struct core_data_capability cap) {
    struct book *data = state_session_data(self);
    if (!data)
        return (struct u32_option){};
    struct core_data_target_option target = data->target(data->self, cap);
    if (!target.some || data->is_http(data->self, target.value))
        return (struct u32_option){};
    return (struct u32_option){true, data->reply_type(data->self, self->plan, target.value)};
}

// data.rs:662-664
struct u64_size_pair_option state_session_call_page_budget(struct state_session *self,
                                                           struct core_data_capability cap) {
    struct book *data = state_session_data(self);
    if (!data)
        return (struct u64_size_pair_option){};
    struct core_data_target_option target = data->target(data->self, cap);
    if (!target.some || target.value.kind != CORE_DATA_TARGET_RESOURCE)
        return (struct u64_size_pair_option){};
    struct resource_rows rows = data->resources(data->self);
    struct core_data_pages_pages *pages = resource_pages(&rows.rows.at[target.value.resource]);
    if (!pages)
        return (struct u64_size_pair_option){};
    return (struct u64_size_pair_option){true, core_data_pages_pages_remaining(pages)};
}

// data.rs:696-706
bool state_session_deliver_answer_at(struct state_session *self, struct core_data_capability cap,
                                     struct plan_value_core_data_failure_result value, struct f64_option now,
                                     struct delivered *out, struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (state && state->schedule)
        return scheduled_deliver(self, cap, value, now, out, error);
    return state_session_deliver_answer_unlanded(self, cap, value, now, out, error);
}

// The before-settlement step of a reply that is settled without one (`|_, _| Ok(())`).
static bool settle_without_step(void *, struct core_turn *, struct state_state *, struct core_fault *) {
    return true;
}

struct deliver_unlanded {
    struct core_data_capability cap;
    struct plan_value_core_data_failure_result value;
};

static bool deliver_unlanded_turn(void *context, struct state_session *session, struct delivered *out,
                                  struct action_fault_u32_event_error_trap *error) {
    struct deliver_unlanded *reply = context;
    return state_session_settle_reply(session, reply->cap, reply->value, settle_without_step, nullptr, out,
                                      error);
}

// data.rs:710-719
bool state_session_deliver_answer_unlanded(struct state_session *self, struct core_data_capability cap,
                                           struct plan_value_core_data_failure_result value,
                                           struct f64_option now, struct delivered *out,
                                           struct action_fault_u32_event_error_trap *error) {
    struct deliver_unlanded reply = {cap, value};
    struct action_fault_u32_event_error_trap missing = {.kind =
                                                            ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
    return state_session_sampled_delivered(self, now, missing, deliver_unlanded_turn, &reply, out, error);
}

#if CORE_PLAN_APP_MODULES
// data.rs:751-753
struct u64_option state_session_next_module_sequence(struct state_session *self, size_t index) {
    struct book *data = state_session_data(self);
    if (!data)
        return (struct u64_option){};
    uint64_t *sequence = book_stream(data, index);
    if (!sequence || *sequence == UINT64_MAX)
        return (struct u64_option){};
    return (struct u64_option){true, *sequence + 1};
}

// data.rs:758-766
bool state_session_publish_module_value(struct state_session *self, struct core_data_capability cap,
                                        struct plan_value value, struct f64_option now, struct u32_list *out,
                                        struct action_fault_u32_event_error_trap *error) {
    struct size_core_data_capability_u64_triple reader;
    if (!state_session_sample_reader(self, cap, &value, &reader, error))
        return false;
    struct size_core_data_capability_u64_triple_list readers =
        LIST_OF(struct size_core_data_capability_u64_triple_list, reader);
    return state_session_commit_sample(self, readers, value, now, out, error);
}
#endif
