// engine/core-data/src/mutations.rs
#include "core-data.h"

enum : uint64_t { DETACHED = 0 };

static struct plan_value_option mutation_take_key(struct mutation *self, uint64_t seq);

// Writes the low `width` bytes of `value`, least significant first, as `to_le_bytes` does.
static void push_le(struct u8_list *out, uint64_t value, int width) {
    for (int i = 0; i < width; i++)
        PUSH(out, (uint8_t)(value >> (8 * i)));
}

// mutations.rs:27-32
// Validation follows execution of the whole body, before any request or write lands.
bool send_check_arguments(const struct send *self, struct trap *error) {
    TRY(core_data_arguments(self->args, (struct size_option){true, self->pc}, error));
    struct plan_value_list key = {};
    if (self->key.some)
        PUSH(&key, self->key.value);
    TRY(core_data_arguments(key, (struct size_option){true, self->pc}, error));
    return true;
}

// mutations.rs:64-66
bool due_is_mutation(struct due self) {
    return self.kind == DUE_THEN || self.kind == DUE_COMPLETION || self.kind == DUE_QUEUE;
}

// mutations.rs:68-75
struct u32_option due_action(struct due self, const struct plan *plan) {
    switch (self.kind) {
    case DUE_THEN:
        return plan->mutations.at[self.then].then;
    case DUE_COMPLETION:
        return (struct u32_option){true, self.completion.second};
    case DUE_TIMER:
        return (struct u32_option){true, plan->timers.at[self.timer].action};
    default:
        return (struct u32_option){};
    }
}

// mutations.rs:80-82
// Whether a send can change what a server answers. A call to a module or the device cannot.
bool mutations_reaches_server(struct core_data_target_option target) {
    return target.some && target.value.kind == CORE_DATA_TARGET_MUTATION && target.value.mutation.fetch.some;
}

// mutations.rs:86-93
// Only the host-send root includes the call encoder in a product.
struct core_data_work mutations_host_call(struct slice target, struct slice source,
                                          struct plan_value_list args) {
    return (struct core_data_work){.kind = CORE_DATA_WORK_CALL,
                                   .call = {false, target, source, core_data_encode_list(args)}};
}

// mutations.rs:114-116
struct completions completions_default(void) {
    return (struct completions){};
}

// mutations.rs:136-150
void mutation_detach(struct mutation *self) {
    EACH (pair, self->active)
        pair->second = DETACHED;
    EACH (pending, self->waiting) {
        OWN(pending, mutations_pending_clone(*pending));
        (*pending)->seq = DETACHED;
    }
    self->keys = (struct u64_plan_value_pair_list){};
    self->failure = (struct core_data_failure_option){};
    self->completions = completions_default();
    self->follow = false;
}

// mutations.rs:154-158
// Detached sends form a prefix. A newest mutation has at most one observed send, even when
// several earlier writes are still out.
bool mutation_observed(const struct mutation *self) {
    const struct core_data_capability_u64_pair *last = LAST(self->active);
    return last && last->second != DETACHED;
}

// mutations.rs:160-166
bool mutation_pending(const struct mutation *self) {
    if (mutation_observed(self))
        return true;
    struct mutations_pending **last = LAST(self->waiting);
    return last && (*last)->seq != DETACHED;
}

// mutations.rs:169-171
// A visible failure still needs its status cell reset on unmount.
bool mutation_needs_observer(const struct mutation *self) {
    return mutation_pending(self) || self->follow || mutation_front(self) != nullptr || self->failure.some;
}

// mutations.rs:173-176
struct core_data_capability_option mutation_withdraw(struct mutation *self) {
    if (!mutation_observed(self))
        return (struct core_data_capability_option){};
    struct core_data_capability_u64_pair *last = POP(&self->active);
    return (struct core_data_capability_option){true, last->first};
}

// mutations.rs:178-193
void mutation_compact_idle(struct mutation *self) {
    // Only the capacity of the lists changes, never their contents, so nothing is done.
    (void)self;
}

// mutations.rs:195-197
const struct mutations_completion *mutation_front(const struct mutation *self) {
    return FIRST(self->completions.value.at[0]);
}

// mutations.rs:199-201
const struct plan_value *mutation_next_outcome(const struct mutation *self) {
    const struct mutations_completion *front = mutation_front(self);
    return front && front->outcome.some ? &front->outcome.value : nullptr;
}

// mutations.rs:204-206
const struct plan_value *mutation_next_outcome_key(const struct mutation *self) {
    const struct mutations_completion *front = mutation_front(self);
    return front && front->key.some ? &front->key.value : nullptr;
}

// mutations.rs:210-213
// End the send numbered `seq` and give back its local key.
static struct plan_value_option mutation_take_key(struct mutation *self, uint64_t seq) {
    for (uint32_t i = 0; i < self->keys.count; i++) {
        if (self->keys.at[i].first == seq) {
            struct plan_value_option taken = {true, self->keys.at[i].second};
            REMOVE(&self->keys, i, 1);
            return taken;
        }
    }
    return (struct plan_value_option){};
}

// mutations.rs:215-218
struct u64_option mutation_take_sequence(struct mutation *self, struct core_data_capability cap) {
    for (uint32_t i = 0; i < self->active.count; i++) {
        if (core_data_capability_equal(&self->active.at[i].first, &cap)) {
            struct u64_option taken = {true, self->active.at[i].second};
            REMOVE(&self->active, i, 1);
            return taken;
        }
    }
    return (struct u64_option){};
}

// mutations.rs:223-262
// Each accepted failure, and each reply that `then` takes, gets its own action. In
// parallel mode only the highest send number publishes its result to the shared status
// cells.
bool mutation_conclude(struct mutation *self, const struct plan *plan, size_t index, uint64_t seq,
                       struct plan_value_ref_core_data_failure_result answer) {
    struct plan_value_option key = mutation_take_key(self, seq);
    bool retired = !answer.ok && answer.error.first.kind == CORE_DATA_CAUSE_RETIRED;
    if (seq == DETACHED || retired)
        return false;
    const struct mutations_row *row = &plan->mutations.at[index];
    struct mutations_completion_list *queue = &self->completions.value.at[0];
    struct u32_option failed = plan_failure_action(plan, index);
    bool receives = plan_receives_replies(plan, index);
    struct u32_option action;
    const struct plan_value *outcome;
    if (answer.ok) {
        action = row->then;
        outcome = receives ? answer.value : nullptr;
    } else {
        action = failed;
        outcome = core_data_failure_report(&answer.error);
    }
    if (action.some && (receives || failed.some)) {
        struct plan_value_option cloned = {};
        if (outcome)
            cloned = (struct plan_value_option){true, plan_value_clone(outcome)};
        PUSH(queue, ((struct mutations_completion){seq, action.value, !answer.ok, cloned, key}));
        self->follow = true;
    }
    self->follow |= answer.ok && row->then.some;
    bool newest = row->mode != GENERATED_MUTATION_MODE_PARALLEL || seq >= self->concluded;
    if (newest) {
        self->concluded = seq;
        self->failure = answer.ok ? (struct core_data_failure_option){}
                                  : (struct core_data_failure_option){true, answer.error};
    }
    return newest;
}

// mutations.rs:265-314
void mutation_canonical_encode(const struct mutation *self, struct u64_u64_map *ticket_map,
                               struct u8_list *out) {
    push_le(out, self->active.count, 8);
    EACH (pair, self->active) {
        PUSH(out, (uint8_t)(pair->second == DETACHED));
        core_data_push_ticket(ticket_map, pair->first.ticket, out);
    }
    push_le(out, self->waiting.count, 8);
    EACH (pending, self->waiting) {
        push_le(out, (*pending)->source.value, 4);
        PUSH(out, (uint8_t)((*pending)->seq == DETACHED));
        PUSH(out, (uint8_t)(*pending)->work.ok);
    }
    const struct mutations_completion_list *queue = &self->completions.value.at[0];
    if (queue->count) {
        PUSH(out, (uint8_t)2);
        push_le(out, queue->count, 8);
        EACH (completion, *queue) {
            PUSH(out, (uint8_t)(completion->seq == self->concluded));
            const struct plan_value *outcome =
                completion->outcome.some ? &completion->outcome.value : &PLAN_VALUE_NONE;
            EXTEND(out, plan_value_to_bytes(outcome));
            if (completion->key.some)
                EXTEND(out, plan_value_to_bytes(&completion->key.value));
        }
    } else {
        PUSH(out, (uint8_t)self->follow);
    }
    EACH (key, self->keys)
        EXTEND(out, plan_value_to_bytes(&key->second));
    PUSH(out, (uint8_t)self->armed.some);
    PUSH(out, (uint8_t)self->deferred);
    struct u8_list_option bytes = {};
    if (self->failure.some) {
        const struct plan_value *report = core_data_failure_report(&self->failure.value);
        if (report)
            bytes = (struct u8_list_option){true, plan_value_to_bytes(report)};
    }
    core_data_push_opt_bytes(out, bytes);
}

// mutations.rs:333-343
struct size_bool_core_data_failure_option_triple_list mutation_changes_flags(
    const struct mutation_changes *self) {
    struct size_bool_core_data_failure_option_triple_list out = {};
    EACH (row, self->rows) {
        bool pending = mutation_pending(&row->value) || size_size_map_has(self->opening, row->key);
        PUSH(&out, ((struct size_bool_core_data_failure_option_triple){
                       row->key, pending, core_data_failure_option_clone(row->value.failure)}));
    }
    return out;
}

// mutations.rs:347-359
// The outstanding keys of each staged mutation that `plan` gives keys.
struct size_plan_value_pair_list mutation_changes_keys(const struct mutation_changes *self,
                                                       const struct plan *plan,
                                                       size_t (*declaration)(void *context, size_t),
                                                       void *context) {
    struct size_plan_value_pair_list out = {};
    EACH (row, self->rows) {
        uint32_t mutation = (uint32_t)declaration(context, row->key);
        if (!plan_send_key_type(plan, mutation).some)
            continue;
        struct plan_value_list keys = {};
        EACH (key, row->value.keys)
            PUSH(&keys, plan_value_clone(&key->second));
        struct plan_value value = {.kind = PLAN_VALUE_LIST, .list = keys};
        PUSH(&out, ((struct size_plan_value_pair){row->key, value}));
    }
    return out;
}

// mutations.rs:364-395
// Each unsettled send is a writer of its declared refresh targets. A failure or a cancellation
// reconciles only targets whose last writer has gone.
bool mutation_changes_adjust_refreshes(struct mutation_changes *self, struct data *data,
                                       const struct plan *plan, size_t index, ptrdiff_t delta,
                                       struct bool_option ended, struct core_fault *error) {
    if (delta == 0)
        return true;
    const struct mutations_row *row = &plan->mutations.at[data_declaration(data, index)];
    for (uint32_t id = row->refreshes.start; id < row->refreshes.start + row->refreshes.len; id++) {
        size_t resource = plan_mutation_refreshe(plan, id)->resource;
        bool fresh = false;
        size_t *count = size_size_map_entry(&self->refresh_writers, resource, &fresh);
        if (fresh)
            *count = data_refresh_count(data, resource);
        bool overflow = delta < 0 ? (size_t)-delta > *count : (size_t)delta > SIZE_MAX - *count;
        if (overflow) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        *count = *count + (size_t)delta;
        if (ended.some && (ended.value || *count == 0))
            PUSH(&self->refresh, resource);
    }
    return true;
}

// mutations.rs:410-412
// Extra rows are allocated only when instances overlap. A row is reusable once its observer and
// all its transport work have gone.
size_t data_declaration(struct data *self, size_t index) {
    struct size_u32_option_pair_option extra = data_extra(self, index);
    return extra.some ? extra.value.first : index;
}

// mutations.rs:414-418
struct size_u32_option_pair_option data_extra(struct data *self, size_t index) {
    struct size_u32_option_pair_list extra = self->observers.second.at[0];
    size_t base = self->mutations.count - extra.count;
    if (index < base)
        return (struct size_u32_option_pair_option){};
    size_t k = index - base;
    if (k >= extra.count)
        return (struct size_u32_option_pair_option){};
    return (struct size_u32_option_pair_option){true, extra.at[k]};
}

// A row that an instance of `id` can reuse: it has the declaration, no sends and no observer.
static bool instance_row_free(struct data *self, const struct size_slice_pair_list *observers, size_t id,
                              size_t i) {
    const struct mutation *row = &self->mutations.at[i];
    if (data_declaration(self, i) != id || row->active.count || row->waiting.count)
        return false;
    for (uint32_t k = 0; k < observers->count; k++) {
        if (observers->at[k].first == i)
            return false;
    }
    return true;
}

// mutations.rs:420-453
bool data_instance(struct data *self, const struct plan *plan, size_t id, struct slice address, size_t *out,
                   struct core_fault *error) {
    const struct size_slice_pair_list *observers = &self->observers.first.at[0];
    for (uint32_t k = 0; k < observers->count; k++) {
        const struct size_slice_pair *pair = &observers->at[k];
        // Weak::ptr_eq: the same allocation of the owner's address, not the same text.
        bool same_address = pair->second.at == address.at;
        if (data_declaration(self, pair->first) == id && same_address) {
            *out = pair->first;
            return true;
        }
    }
    if (instance_row_free(self, observers, id, id)) {
        *out = id;
        return true;
    }
    for (size_t i = plan->mutations.count; i < self->mutations.count; i++) {
        if (instance_row_free(self, observers, id, i)) {
            *out = i;
            return true;
        }
    }
    size_t i = self->mutations.count;
    if (!due_deadlines_grow(&self->due, i)) {
        *error = core_fault_from_unit();
        return false;
    }
    PUSH(&self->mutations, mutation_default());
    struct size_u32_option_pair extra = {id, plan->mutations.at[id].then};
    PUSH(&self->observers.second.at[0], extra);
    *out = i;
    return true;
}

// mutations.rs:455-462
struct mutation *data_staged(struct data *self, struct size_mutation_map *rows, size_t index) {
    bool fresh = false;
    struct mutation *row = size_mutation_map_entry(rows, index, &fresh);
    if (fresh)
        *row = mutation_clone(&self->mutations.at[index]);
    return row;
}

#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
// mutations.rs:467-475
// A message names the connection that is open when the action sends it. If that one ends while
// the message waits in a queue, the message must not reach the next one.
struct http_request data_address(struct data *self, struct http_request request) {
    if (slice_is(request.method, "socket")) {
        for (uint32_t i = 0; i < self->resources.count; i++) {
            const struct resource *r = &self->resources.at[i];
            if (!slice_equal(r->source, request.url))
                continue;
            if (r->sample.kind == SAMPLE_KIND_SOCKET)
                request.url = format("{}", r->sample.socket);
            break;
        }
    }
    return request;
}
#endif
