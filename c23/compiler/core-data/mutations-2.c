// engine/core-data/src/mutations.rs
#include "core-data.h"

enum : size_t { OUTSTANDING = 64 };
enum : uint64_t { DETACHED = 0 };

// The sends that row `i` holds as another row of declaration `id`, and that the send `index` does not
// count as its own.
static size_t other_outstanding(struct data *self, size_t i, size_t index, size_t id) {
    if (i == index || data_declaration(self, i) != id)
        return 0;
    return self->mutations.at[i].active.count + self->mutations.at[i].waiting.count;
}

// mutations.rs:477-481
size_t data_refresh_count(struct data *self, size_t resource) {
    return self->refresh_writers.at[resource];
}

// mutations.rs:483-494
void data_own_finish_follow(struct data *self, size_t index, double now) {
    struct mutation *row = &self->mutations.at[index];
    struct mutations_completion_list *queue = &row->completions.value.at[0];
    if (queue->count) {
        REMOVE(queue, 0, 1);
        bool more = queue->count > 0;
        mutation_compact_idle(row);
        data_set_follow(self, index, more, now);
    }
    if (!mutation_needs_observer(&self->mutations.at[index]))
        observers_remove(&self->observers, index);
}

// mutations.rs:496-519
void data_install_row(struct data *self, size_t index, struct mutation row, double now) {
    mutation_compact_idle(&row);
    struct due desired = {};
    bool has = false;
    if (row.follow) {
        has = true;
        const struct mutations_completion *front = mutation_front(&row);
        if (front) {
            desired = (struct due){.kind = DUE_COMPLETION, .completion = {index, front->action}};
        } else {
            struct size_u32_option_pair_option extra = data_extra(self, index);
            if (extra.some && extra.value.second.some)
                desired =
                    (struct due){.kind = DUE_COMPLETION, .completion = {index, extra.value.second.value}};
            else
                desired = (struct due){.kind = DUE_THEN, .then = index};
        }
    } else if (!row.active.count && row.waiting.count) {
        has = true;
        desired = (struct due){.kind = DUE_QUEUE, .queue = index};
    }
    bool differs = row.armed.some != has || (has && !due_equal(row.armed.value.second, desired));
    if (differs) {
        row.armed = has ? (struct u64_due_pair_option){true, {double_bits(fmax(now, 0.)), desired}}
                        : (struct u64_due_pair_option){};
        if (!row.deferred)
            due_deadlines_set(&self->due, index, row.armed);
    }
    self->mutations.at[index] = row;
}

// mutations.rs:521-722
bool data_own_mutations(struct data *self, const struct plan *plan, struct send_list sends,
                        struct size_list assigned, struct u32_plan_value_pair_list *writes,
                        struct size_option head,
                        struct core_data_capability_plan_value_core_data_failure_result_pair_option landed,
                        struct mutation_changes *out, struct core_fault *error) {
    struct size_mutation_map rows = {};
    struct mutation_changes result = {.sent = self->sent};

    EACH (failure, self->pending_failures) {
        if (failure->first.kind != CORE_DATA_TARGET_MUTATION)
            continue;
        size_t index = failure->first.mutation.index;
        TRY(mutation_changes_adjust_refreshes(&result, self, plan, index, -1,
                                              (struct bool_option){true, false}, error));
        struct mutation *candidate = data_staged(self, &rows, index);
        mutation_conclude(
            candidate, plan, data_declaration(self, index), failure->second,
            (struct plan_value_ref_core_data_failure_result){.ok = false, .error = failure->third});
        result.ended =
            result.ended | mutations_reaches_server((struct core_data_target_option){true, failure->first});
    }

    if (landed.some) {
        struct core_data_capability cap = landed.value.first;
        struct plan_value_core_data_failure_result value = landed.value.second;
        struct core_data_target_option target = data_own_target(self, cap);
        if (!target.some || target.value.kind != CORE_DATA_TARGET_MUTATION) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        size_t index = target.value.mutation.index;
        const struct mutations_row *row = &plan->mutations.at[data_declaration(self, index)];
        struct mutation *candidate = data_staged(self, &rows, index);
        struct u64_option seq = mutation_take_sequence(candidate, cap);
        if (!seq.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        result.ended = result.ended | mutations_reaches_server(data_own_target(self, cap));
        TRY(mutation_changes_adjust_refreshes(&result, self, plan, index, -1,
                                              (struct bool_option){true, value.ok}, error));
        struct plan_value_ref_core_data_failure_result answer = {.ok = value.ok};
        if (value.ok)
            answer.value = &value.value;
        else
            answer.error = value.error;
        if (mutation_conclude(candidate, plan, data_declaration(self, index), seq.value, answer))
            result.value =
                value.ok
                    ? (struct u32_plan_value_pair_option){true, {row->slot, plan_value_some(value.value)}}
                    : (struct u32_plan_value_pair_option){};
    }

    if (head.some) {
        size_t index = head.value;
        struct mutation *candidate = data_staged(self, &rows, index);
        struct mutations_pending **next = FIRST(candidate->waiting);
        if (!next) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        struct mutations_pending *shared = *next;
        REMOVE(&candidate->waiting, 0, 1);
        struct mutations_pending pending = is_shared(shared) ? mutations_pending_clone(shared) : *shared;
        TRY(mutation_changes_start(&result, self, plan, index, candidate, pending, error));
    }

    EACH (send, sends) {
        size_t index = send->index;
        const struct mutations_row *row = &plan->mutations.at[data_declaration(self, index)];
        struct size_option fetch = {};
        const size_t *found = u32_size_map_get(self->fetch_by_source, send->source.value);
        if (found)
            fetch = (struct size_option){true, *found};

        struct core_data_work_core_data_failure_result work;
        if (fetch.some) {
            if (!self->fetch_link.some) {
                *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                return false;
            }
            struct fetch_link link = self->fetch_link.value;
            const struct fetches_row *decl = &plan->fetches.at[fetch.value];
            if (send->args.count != plan->sources.at[decl->source].params.len) {
                *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                return false;
            }
            struct slice_option seal = data_account_seal(self);
            struct http_request request;
            struct core_data_failure failure;
            if (!link.request(plan, decl, send->args, seal, &request, &failure)) {
                work = (struct core_data_work_core_data_failure_result){.error = failure};
            } else {
#if !EXACT_CORE_PRODUCT || EXACT_SOCKET_STREAMS
                request = data_address(self, request);
#endif
                struct http_work http = {plan_str(plan, row->name), request, false, false,
                                         plan_request_timeout(plan, decl->source)};
                work = (struct core_data_work_core_data_failure_result){
                    .ok = true, .value = {.kind = CORE_DATA_WORK_HTTP, .http = http}};
            }
        } else {
            work = (struct core_data_work_core_data_failure_result){
                .ok = true,
                .value =
                    mutations_host_call(plan_str(plan, row->name), plan_str(plan, send->source), send->args)};
        }

        struct mutation *candidate = data_staged(self, &rows, index);
        const size_t *opened = size_size_map_get(result.opening, index);
        size_t staged = opened ? *opened : 0;
        size_t completed = candidate->completions.value.at[0].count;
        if (plan_mutation_status(plan, data_declaration(self, index)).some) {
            // A detached write continues to occupy its declaration's budget.
            size_t id = data_declaration(self, index);
            size_t other = other_outstanding(self, id, index, id);
            for (size_t i = plan->mutations.count; i < self->mutations.count; i++)
                other += other_outstanding(self, i, index, id);
            bool replace =
                row->mode == GENERATED_MUTATION_MODE_NEWEST && (mutation_observed(candidate) || staged > 0);
            if (!replace
                && other + candidate->active.count + candidate->waiting.count + staged >= OUTSTANDING) {
                *error = (struct core_fault){.kind = CORE_FAULT_SENDS_WAITING};
                return false;
            }
        }
        if (completed >= OUTSTANDING) {
            *error = (struct core_fault){.kind = CORE_FAULT_SENDS_WAITING};
            return false;
        }
        if (result.sent == UINT64_MAX) {
            *error = (struct core_fault){.kind = CORE_FAULT_RESOURCE_EXHAUSTED};
            return false;
        }
        result.sent++;
        if (send->key.some)
            PUSH(&candidate->keys, {result.sent, send->key.value});
        struct mutations_pending pending = {send->source, fetch, work, result.sent};

        ptrdiff_t delta = 1;
        if (row->mode == GENERATED_MUTATION_MODE_QUEUE
            && (candidate->follow || staged > 0 || candidate->active.count || candidate->waiting.count)) {
            if (candidate->waiting.count >= OUTSTANDING) {
                *error = (struct core_fault){.kind = CORE_FAULT_SENDS_WAITING};
                return false;
            }
            PUSH(&candidate->waiting, BOX(pending));
            TRY(mutation_changes_adjust_refreshes(&result, self, plan, index, delta, (struct bool_option){},
                                                  error));
            continue;
        }
        if (row->mode == GENERATED_MUTATION_MODE_PARALLEL
            && completed + candidate->active.count + staged >= OUTSTANDING) {
            *error = (struct core_fault){.kind = CORE_FAULT_SENDS_WAITING};
            return false;
        }
        if (row->mode == GENERATED_MUTATION_MODE_NEWEST) {
            struct core_data_capability_option old = mutation_withdraw(candidate);
            if (old.some || staged > 0)
                delta -= 1;
            if (candidate->active.count >= OUTSTANDING) {
                *error = (struct core_fault){.kind = CORE_FAULT_SENDS_WAITING};
                return false;
            }
            if (old.some)
                PUSH(&result.drops, old.value);
        }
        TRY(mutation_changes_adjust_refreshes(&result, self, plan, index, delta, (struct bool_option){},
                                              error));
        TRY(mutation_changes_start(&result, self, plan, index, candidate, pending, error));
    }

    // The server may have taken a send that was in flight before this turn, so its
    // cancellation refreshes. A send of this turn never left and only stops counting.
    // Those stop first, so that the last cancellation finds no writer.
    struct size_list cancelled = {};
    EACH (at, assigned) {
        size_t index = *at;
        struct mutation *row = data_staged(self, &rows, index);
        // The front stays reserved while its handler runs. Clearing it
        // acknowledges only that failure, even through a helper action.
        const struct mutations_completion *c = mutation_front(row);
        if (c && !row->follow && c->failed) {
            uint32_t slot = plan->mutations.at[data_declaration(self, index)].slot;
            size_t before = writes->count;
            RETAIN(w, writes, !(w->first == slot && plan_value_equal(&w->second, &PLAN_VALUE_NONE)));
            if (writes->count != before) {
                if (c->seq == row->concluded)
                    row->failure = (struct core_data_failure_option){};
                continue;
            }
        }
        row->failure = (struct core_data_failure_option){};
        if (plan->mutations.at[data_declaration(self, index)].mode == GENERATED_MUTATION_MODE_NEWEST) {
            struct core_data_capability_option old = mutation_withdraw(row);
            bool opened = size_size_map_remove(&result.opening, index, nullptr);
            if (opened || old.some) {
                bool refreshes = plan->mutations.at[data_declaration(self, index)].refreshes.len > 0;
                if (refreshes && mutation_observed(&self->mutations.at[index]))
                    PUSH(&cancelled, index);
                else
                    TRY(mutation_changes_adjust_refreshes(&result, self, plan, index, -1,
                                                          (struct bool_option){}, error));
            }
            if (old.some)
                PUSH(&result.drops, old.value);
        }
    }
    EACH (c, cancelled)
        TRY(mutation_changes_adjust_refreshes(&result, self, plan, *c, -1, (struct bool_option){true, false},
                                              error));

    result.rows = rows;
    *out = result;
    return true;
}

// mutations.rs:724-772
bool data_prepare_mutations(struct data *self, const struct plan *plan, struct core_turn *turn,
                            struct mutation_changes changes, struct core_data_prepared *prepared,
                            struct core_fault *error) {
    bool sent = false;
    EACH (open, changes.opens)
        sent = sent || open->second.fetch.some;
    bool settled = changes.ended;
    if (!settled && !sent) {
        EACH (cap, changes.drops) {
            if (mutations_reaches_server(data_own_target(self, *cap))) {
                settled = true;
                break;
            }
        }
    }
    prepared->write_settled = (struct bool_option){sent || settled, settled};

    EACH (cap, changes.drops)
        TRY(core_data_prepared_retire(prepared, turn, *cap, error));

    EACH (open, changes.opens) {
        size_t index = open->first;
        struct mutations_pending pending = open->second;
        if (!pending.work.ok) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        struct core_data_work work = pending.work.value;
        struct mutation *candidate = size_mutation_map_get(changes.rows, index);
        if (!candidate) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        if (plan->mutations.at[data_declaration(self, index)].mode == GENERATED_MUTATION_MODE_NEWEST) {
            struct core_data_capability_option old = mutation_withdraw(candidate);
            if (old.some)
                TRY(core_data_prepared_retire(prepared, turn, old.value, error));
        }
        struct core_data_capability capability;
        TRY(core_data_prepared_issue(prepared, turn, &capability, error));
        // Assigning a newest slot withdraws its pending opens.
        if (pending.seq == DETACHED || size_size_map_has(changes.opening, index))
            PUSH(&candidate->active, {capability, pending.seq});
        else
            TRY(core_data_prepared_retire(prepared, turn, capability, error));
        struct core_data_target target = {.kind = CORE_DATA_TARGET_MUTATION,
                                          .mutation = {index, pending.source, pending.fetch}};
        PUSH(&prepared->sends, {capability, target, work});
    }
    SORT(&prepared->cancelled, u64_order);
    prepared->mutations = changes.rows;
    prepared->refresh_writers = changes.refresh_writers;
    prepared->sent = changes.sent > prepared->sent ? changes.sent : prepared->sent;
    return true;
}

// mutations.rs:778-807
bool mutation_changes_start(struct mutation_changes *self, struct data *data, const struct plan *plan,
                            size_t index, struct mutation *candidate, struct mutations_pending pending,
                            struct core_fault *error) {
    if (pending.work.ok) {
        // A send that starts clears the failure an earlier one left.
        if (pending.seq != DETACHED) {
            candidate->failure = (struct core_data_failure_option){};
            size_t *count = size_size_map_entry(&self->opening, index, nullptr);
            *count += 1;
        }
        PUSH(&self->opens, {index, pending});
        return true;
    }
    struct core_data_failure cause = pending.work.error;
    mutation_conclude(candidate, plan, data_declaration(data, index), pending.seq,
                      (struct plan_value_ref_core_data_failure_result){.ok = false, .error = cause});
    return mutation_changes_adjust_refreshes(self, data, plan, index, -1, (struct bool_option){true, false},
                                             error);
}
