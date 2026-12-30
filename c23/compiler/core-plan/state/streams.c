// engine/core-plan/src/state/streams.rs
#include "../core-plan.h"

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
static bool state_session_stream_index(struct state_session *self, struct core_data_capability cap,
                                       size_t *out, struct action_fault_u32_event_error_trap *error);
#endif

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// streams.rs:11-24
bool state_session_stream_event(struct state_session *self, struct core_data_capability cap,
                                struct plan_value_option value, uint32_t callback, struct u32_list *out,
                                struct action_fault_u32_event_error_trap *error) {
    size_t index;
    if (!state_session_stream_index(self, cap, &index, error))
        return false;
    struct core_plan_data_sample_option sample = {};
    if (value.some)
        sample = (struct core_plan_data_sample_option){
            true, {.kind = CORE_PLAN_DATA_SAMPLE_VALUE, .value = value.value}};
    struct u32_list writes = {};
    if (!state_session_stream_turn(self, index, sample, (struct u32_option){true, callback}, &writes, error))
        return false;
    struct book *data = state_session_data_mut(self);
    if (value.some && data)
        data->confirm_event(data->self, index, cap);
    *out = writes;
    return true;
}
#endif

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// streams.rs:28-40
bool state_session_clear_stream(struct state_session *self, struct core_data_capability cap,
                                struct u32_list_option *out,
                                struct action_fault_u32_event_error_trap *error) {
    size_t index;
    if (!state_session_stream_index(self, cap, &index, error))
        return false;
    struct book *data = state_session_data_mut(self);
    if (!data) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    data->subscribed(data->self, index);
    if (data->is_current(data->self, index) || !data->has_answer(data->self, index)) {
        *out = (struct u32_list_option){};
        return true;
    }
    struct core_plan_data_sample_option clear = {true, {.kind = CORE_PLAN_DATA_SAMPLE_CLEAR}};
    struct u32_list writes = {};
    if (!state_session_stream_turn(self, index, clear, (struct u32_option){}, &writes, error))
        return false;
    data = state_session_data_mut(self);
    if (data)
        data->forget_answer(data->self, index);
    *out = (struct u32_list_option){true, writes};
    return true;
}
#endif

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)                                    \
    && (!EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS)
// streams.rs:44-49
bool state_session_connect_stream(struct state_session *self, struct core_data_capability cap, uint64_t id,
                                  struct action_fault_u32_event_error_trap *error) {
    size_t index;
    if (!state_session_stream_index(self, cap, &index, error))
        return false;
    struct book *data = state_session_data_mut(self);
    if (!data) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    data->connected(data->self, index, id);
    return true;
}
#endif

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// streams.rs:52-55
bool state_session_lose_stream(struct state_session *self, struct core_data_capability cap,
                               struct u32_list *out, struct action_fault_u32_event_error_trap *error) {
    size_t index;
    if (!state_session_stream_index(self, cap, &index, error))
        return false;
    struct core_plan_data_sample_option lost = {true, {.kind = CORE_PLAN_DATA_SAMPLE_LOST}};
    return state_session_stream_turn(self, index, lost, (struct u32_option){}, out, error);
}
#endif

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// The sequence of a stream resource: the book keeps one only for a stream (book.rs:171-174).
static bool stream_has_sequence(struct book *data, size_t index) {
    struct resource_rows rows = data->resources(data->self);
    return index < rows.rows.count && resource_stream(&rows.rows.at[index]) != nullptr;
}

// Whether a stream end is current: the request was answered, and a failed module stream is never
// current, as in `Staging::reply`.
static bool stream_end_current(bool answered, bool module, struct core_data_failure_option failure) {
    return answered && !(module && failure.some);
}

static struct core_plan_data_sample stream_end_sample(bool answered, bool module,
                                                      struct core_data_failure_option failure) {
    return (struct core_plan_data_sample){.kind = CORE_PLAN_DATA_SAMPLE_END,
                                          .end = {failure, stream_end_current(answered, module, failure)}};
}

// The settlement of an end without a before-settlement step (`|_, _| Ok(())`).
static bool stream_settle_before([[maybe_unused]] void *context, [[maybe_unused]] struct core_turn *turn,
                                 [[maybe_unused]] struct state_state *state,
                                 [[maybe_unused]] struct core_fault *error) {
    return true;
}

// The resource commit of an end, which carries no action (`|_| Ok(())`).
static bool stream_deliver_none([[maybe_unused]] void *context, [[maybe_unused]] struct core_turn *turn,
                                [[maybe_unused]] struct core_fault *error) {
    return true;
}

// streams.rs:60-101
bool state_session_end_stream(struct state_session *self, struct core_data_capability cap,
                              struct core_data_failure_option failure, struct u32_option callback,
                              struct u32_list_action_fault_u32_event_error_trap_option_pair *out,
                              struct action_fault_u32_event_error_trap *error) {
    size_t index;
    if (!state_session_stream_index(self, cap, &index, error))
        return false;
    struct book *data = state_session_data(self);
    if (!data) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    bool module = stream_has_sequence(data, index);
    bool answered = data->is_current(data->self, index);
    struct core_plan_data_sample_option sample = {true, stream_end_sample(answered, module, failure)};
    struct u32_list writes = {};
    struct action_fault_u32_event_error_trap_option refused = {};
    if (!state_session_stream_turn(self, index, sample, callback, &writes, error)) {
        refused = (struct action_fault_u32_event_error_trap_option){true, *error};
        // The callback refused: the stream ends as failed, without it.
        failure = (struct core_data_failure_option){
            true, core_data_failure_new(TEXT("error"), TEXT("Stream end action refused"), TEXT(""))};
        struct core_plan_data_sample_option retry = {true, stream_end_sample(answered, module, failure)};
        struct action_fault_u32_event_error_trap ignored = {};
        struct u32_list retried = {};
        if (!state_session_stream_turn(self, index, retry, (struct u32_option){}, &retried, &ignored))
            retried = (struct u32_list){};
        writes = retried;
    }
    // The callback can cancel the request by closing its gate or leaving its page.
    if (state_session_work_state(self, cap) == TICKET_STATE_LIVE) {
        struct door_completion completion = {CAPABILITY_CLASS_RESOURCE, {}};
        struct core_verdict verdict = {};
        if (!core_session_deliver_unit(&self->core, core_data_capability_record(&cap), completion,
                                       stream_deliver_none, nullptr, &verdict)) {
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE, .core = verdict};
            return false;
        }
        struct unit_slice_option_result outcome = {.ok = true};
        if (failure.some)
            outcome = (struct unit_slice_option_result){.error = core_data_failure_message(&failure.value)};
        else if (!answered)
            outcome = (struct unit_slice_option_result){.error = {}};
        data = state_session_data_mut(self);
        if (data)
            data->spent(data->self, cap, (struct core_data_failure_option){}, outcome);
    }
    *out = (struct u32_list_action_fault_u32_event_error_trap_option_pair){writes, refused};
    return true;
}
#endif

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// streams.rs:103-108
static bool state_session_stream_index(struct state_session *self, struct core_data_capability cap,
                                       size_t *out, struct action_fault_u32_event_error_trap *error) {
    struct core_data_target_option target = state_session_work_target(self, cap);
    if (target.some && target.value.kind == CORE_DATA_TARGET_RESOURCE) {
        *out = target.value.resource;
        return true;
    }
    *error =
        (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
    return false;
}
#endif

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// The writes of a turn that commits a sample, and the callback that runs after it.
struct stream_turn_writes {
    struct u32_option callback;
    struct size_plan_value_map *changes;
};

static bool stream_turn_writes(void *context, const struct plan *plan, struct state_state *state,
                               struct action_intents *out, struct action_fault_u32_event_error_trap *error) {
    struct stream_turn_writes *turn = context;
    if (!turn->callback.some) {
        *out = (struct action_intents){};
        return true;
    }
    // Resolve the event's dependent derives before the callback reads them. Settlement publishes
    // dependencies only if the turn commits.
    struct bindings_bindings_plan_value_unit_destination *graph = &state->graph;
    struct size_set affected = {};
    EACH (entry, *turn->changes) {
        struct size_list readers = bindings_readers_iter(&graph->readers.at[entry->key]);
        EACH (r, readers)
            size_set_add(&affected, *r);
    }
    struct core_eval_scratch scratch = {};
    while (affected.count) {
        size_t i = affected.at[0];
        size_set_remove(&affected, i);
        const struct destination *target = &graph->bindings.at[i].target;
        if (target->kind != DESTINATION_DERIVE)
            continue;
        struct image scope = image_new(0, state, *turn->changes);
        struct plan_value_size_pair evaluated = {};
        struct trap trap = {};
        // `eval_binding::<true>` on `Image<true>` (SELECT 0). The C image has no DATA, so the select-0 body serves.
        if (!state_state_eval_binding_false(state, plan, i, target, &scope, &scratch, &evaluated, &trap)) {
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP, .trap = trap};
            return false;
        }
        size_t cell = target->derive.first;
        const struct plan_value *previous = size_plan_value_map_get(*turn->changes, cell);
        if (!previous)
            previous = &graph->slots.at[cell].value;
        if (!core_eval_equivalent(previous, &evaluated.first)) {
            size_plan_value_map_put(turn->changes, cell, evaluated.first);
            struct size_list readers = bindings_readers_iter(&graph->readers.at[cell]);
            EACH (r, readers)
                size_set_add(&affected, *r);
        }
    }
    struct image done = image_new(UINT32_MAX, state, *turn->changes);
    struct actions_call call = {};
    if (!actions_call_new(plan, turn->callback.value, (struct plan_value_list){}, &call, error))
        return false;
    if (!image_evaluate(&done, plan, call, error))
        return false;
    return image_intents(done, out, error);
}
#endif

#if CORE_PLAN_APP_MODULES && (!EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS)
// streams.rs:111-180
bool state_session_stream_turn(struct state_session *self, size_t index,
                               struct core_plan_data_sample_option sample, struct u32_option callback,
                               struct u32_list *out, struct action_fault_u32_event_error_trap *error) {
    struct size_plan_value_map changes = {};
    if (sample.some) {
        struct state_state *state = mounted_state_as_ref(&self->state);
        if (!state) {
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
            return false;
        }
        struct book *book = state_session_data(self);
        if (!book) {
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
            return false;
        }
        const struct core_plan_data_sample *s = &sample.value;
        bool settled = false;
        bool current = false;
        const struct core_data_failure *failure = nullptr;
        switch (s->kind) {
        case CORE_PLAN_DATA_SAMPLE_VALUE: {
            struct plan_value value = state_state_resource_write(state, index, plan_value_clone(&s->value));
            size_plan_value_map_put(&changes, book->cell(book->self, index, RESOURCE_PART_VALUE), value);
            settled = true;
            current = true;
            break;
        }
        case CORE_PLAN_DATA_SAMPLE_CLEAR:
        case CORE_PLAN_DATA_SAMPLE_LOST:
            break;
        case CORE_PLAN_DATA_SAMPLE_END:
            settled = true;
            failure = s->end.failure.some ? &s->end.failure.value : nullptr;
            current = s->end.current;
            break;
        }
        if (settled) {
            size_plan_value_map_put(&changes, book->cell(book->self, index, RESOURCE_PART_PENDING),
                                    (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = false});
            size_plan_value_map_put(
                &changes, book->cell(book->self, index, RESOURCE_PART_FAILED),
                (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = failure != nullptr});
            size_plan_value_map_put(&changes, book->cell(book->self, index, RESOURCE_PART_CURRENT),
                                    (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = current});
            struct size_option failure_cell = state_state_failure_cell(state, index);
            if (failure_cell.some)
                size_plan_value_map_put(&changes, failure_cell.value, core_data_failure_option(failure));
        }
    }
    struct stream_turn_writes turn = {callback, &changes};
    struct size_core_plan_data_sample_pair_list samples = {};
    if (sample.some)
        PUSH(&samples, {index, sample.value});
    struct instances_context_plan_value context = {};
    struct core_data_capability_plan_value_core_data_failure_result_pair_option reply = {};
    struct size_plan_value_pair_list overlays = {};
    return state_session_settle_with_reply(self, &context, stream_turn_writes, &turn, stream_settle_before,
                                           nullptr, reply, false, overlays, &samples, out, error);
}
#endif
