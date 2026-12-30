// engine/core-data/src/pages.rs
#include "core-data.h"

static struct core_data_pages_pages *pages_mut(struct resource *resource);

// Trap::Malformed { pc: 0 }
static struct trap pages_malformed(void) {
    return (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
}

// The aggregate of one settlement: the chunks before its page, then the page; empty when cleared.
static struct plan_value pages_delta_aggregate(const struct core_data_pages_pages *self,
                                               const struct delta *delta) {
    struct plan_value_list pages = {};
    if (delta->kind == DELTA_PUT) {
        if (delta->put.index > self->chunks.count)
            UNREACHABLE("pages aggregate past the committed chunks");
        for (size_t i = 0; i < delta->put.index; i++)
            PUSH(&pages, plan_value_clone(&self->chunks.at[i]));
        PUSH(&pages, plan_value_clone(&delta->put.page));
    }
    return plan_value_list(pages);
}

// pages.rs:13-15
size_t pages_cell(size_t slots, size_t resources, size_t ordinal, enum resource_part part) {
    return slots + resources * 4 + ordinal * PAGE_CELLS + ((size_t)part - 4);
}

// pages.rs:18-20
struct core_data_pages_pages *resource_pages(struct resource *self) {
    return self->family.kind == ANY_CORE_DATA_PAGES_PAGES ? self->family.at : nullptr;
}

// pages.rs:89-94
bool pages_state_pending(const struct pages_state *self, bool head) {
    return (self->pending.some && (self->pending.value.index == 0) == head) || (!head && self->more);
}

// pages.rs:96-99
const struct plan_value *pages_state_continuation(const struct pages_state *self) {
    if (!self->committed.some || self->committed.value.next.kind != PLAN_VALUE_OPTION)
        return nullptr;
    if (!self->committed.value.next.option)
        return nullptr;
    return &self->committed.value.next;
}

// pages.rs:101-109
void pages_state_fail(struct pages_state *self, size_t index, struct core_data_failure cause) {
    self->pending = (struct pages_request_option){};
    self->more = false;
    if (index == 0)
        self->head_failure = (struct core_data_failure_option){true, cause};
    else
        self->tail_failure = (struct core_data_failure_option){true, cause};
}

// pages.rs:113-115
const struct core_data_failure *pages_change_cause(struct pages_change *self) {
    return self->state.head_failure.some ? &self->state.head_failure.value : nullptr;
}

// pages.rs:116-124
struct core_data_question pages_change_question(struct pages_change self) {
    struct list_change list = {
        .pending = pages_state_pending(&self.state, true),
        .failed = self.state.head_failure.some,
        .current = self.state.committed.some,
        .changed = self.delta.kind != DELTA_KEEP,
    };
    list.payload = (struct any){BOX(self), ANY_PAGES_CHANGE};
    return (struct core_data_question){.kind = CORE_DATA_QUESTION_PAGES, .pages = list};
}

// pages.rs:128-133
struct pages_change *core_data_question_page_change(const struct core_data_question *self) {
    if (self->kind != CORE_DATA_QUESTION_PAGES)
        return nullptr;
    return list_change_get_pages_change(&self->pages);
}

// pages.rs:136-146
struct plan_value_x5_option core_data_question_page_flags(const struct core_data_question *self) {
    struct pages_change *change = core_data_question_page_change(self);
    if (!change)
        return (struct plan_value_x5_option){};
    const struct pages_state *state = &change->state;
    // Tail graph cells follow ResourcePart order.
    struct plan_value_x5 flags = {{
        {.kind = PLAN_VALUE_BOOL, .bool_ = change->has_more},
        {.kind = PLAN_VALUE_BOOL, .bool_ = change->capped},
        {.kind = PLAN_VALUE_BOOL, .bool_ = pages_state_pending(state, false)},
        {.kind = PLAN_VALUE_BOOL, .bool_ = state->tail_failure.some},
        core_data_failure_option(state->tail_failure.some ? &state->tail_failure.value : nullptr),
    }};
    return (struct plan_value_x5_option){true, flags};
}

// pages.rs:159-178
bool core_data_pages_pages_new(const struct plan *plan, const struct resource_pages_row *row,
                               bool (*lower)(struct u8_list, struct core_eval_step_list *out,
                                             struct slice *error),
                               size_t ordinal, struct size_projection_view_map views,
                               struct core_data_pages_pages *out, struct slice *error) {
    *out = (struct core_data_pages_pages){
        .ordinal = ordinal,
        .max = row->max_pages,
        .cursor_ty = row->cursor_ty,
        .projection = projection_cache_new(views),
    };
    TRY(lower(plan_code_at(plan, row->query_key_expr), &out->query, error));
    TRY(lower(plan_code_at(plan, row->next_expr), &out->next, error));
    return true;
}

// pages.rs:180-183
struct u64_size_pair core_data_pages_pages_remaining(struct core_data_pages_pages *self) {
    if (!self->state.pending.some)
        UNREACHABLE("live page request");
    return bounds_size_remaining(
        projection_cache_prefix_size(&self->projection, self->state.pending.value.index));
}

// pages.rs:185-187
bool core_data_pages_pages_current(struct core_data_pages_pages *self) {
    return self->state.committed.some;
}

// pages.rs:189-195
size_t core_data_pages_pages_count(struct core_data_pages_pages *self, struct delta *delta) {
    switch (delta->kind) {
    case DELTA_KEEP:
        return self->chunks.count;
    case DELTA_CLEAR:
        return 0;
    case DELTA_PUT:
        return delta->put.index + 1;
    }
    UNREACHABLE("delta kind");
}

// pages.rs:197-212
struct pages_change core_data_pages_pages_stage(struct core_data_pages_pages *self, struct pages_state state,
                                                struct delta delta, bool answered) {
    size_t count = core_data_pages_pages_count(self, &delta);
    bool more = pages_state_continuation(&state) != nullptr;
    state.more = state.more && more && count < self->max;
    return (struct pages_change){
        .state = state,
        .delta = delta,
        .has_more = more && count < self->max,
        .capped = more && count == self->max,
        .answered = answered,
    };
}

// pages.rs:214-332
bool core_data_pages_pages_ask(struct core_data_pages_pages *self, struct resource *resource,
                               const struct plan *plan,
                               bool (*run)(struct core_eval_step_list, const struct plan *,
                                           struct core_eval_scope *, struct plan_value *out,
                                           struct trap *error),
                               struct core_eval_scope *scope, enum demand demand,
                               const struct core_data_question *prior, struct slice_option seal,
                               struct core_data_question_option *out, struct trap *error) {
    struct pages_change *prior_change = prior ? core_data_question_page_change(prior) : nullptr;
    const struct pages_state *current = prior_change ? &prior_change->state : &self->state;
    bool answered = prior_change && prior_change->answered;
    bool open = true;
    if (resource->gate.some) {
        struct plan_value gate = {};
        if (!run(resource->gate.value, plan, scope, &gate, error)) {
            *error = trap_asking(*error, (struct question_site){.kind = QUESTION_SITE_GATE});
            return false;
        }
        if (gate.kind != PLAN_VALUE_BOOL) {
            *error = trap_asking(pages_malformed(), (struct question_site){.kind = QUESTION_SITE_GATE});
            return false;
        }
        open = gate.bool_;
    }
    struct plan_value_option key = {.some = open};
    if (open) {
        if (!run(self->query, plan, scope, &key.value, error)) {
            *error = trap_asking(*error, (struct question_site){.kind = QUESTION_SITE_PAGE_KEY});
            return false;
        }
        if (key.value.kind != PLAN_VALUE_LIST) {
            *error = trap_asking(pages_malformed(), (struct question_site){.kind = QUESTION_SITE_PAGE_KEY});
            return false;
        }
    }
    // Record a closed gate on boot so reopening bypasses the HTTP cache.
    bool reset = current->generation == 0;
    if (!reset) {
        if (current->query.some && key.some)
            reset = !core_eval_equivalent(&current->query.value, &key.value);
        else
            reset = current->query.some != key.some;
    }
    bool retry = (demand == DEMAND_RETRY || demand == DEMAND_MORE_OR_RETRY) && !reset
                 && (current->head_failure.some || current->tail_failure.some);
    bool more =
        demand == DEMAND_MORE || demand == DEMAND_MORE_OR_RETRY || (current->more && !current->pending.some);
    bool head = reset || demand == DEMAND_REFRESH || (retry && current->head_failure.some);
    size_t index =
        prior_change ? core_data_pages_pages_count(self, &prior_change->delta) : self->chunks.count;
    if (!head
        && (!open || current->pending.some || current->head_failure.some || index >= self->max
            || !(retry || (more && !current->tail_failure.some)) || !pages_state_continuation(current))) {
        if (!(more && open && pages_state_pending(current, true) && !current->more)) {
            *out = (struct core_data_question_option){};
            return true;
        }
        struct pages_state state = pages_state_clone(current);
        state.more = true;
        struct pages_change draft =
            core_data_pages_pages_stage(self, state, (struct delta){.kind = DELTA_KEEP}, answered);
        if (!draft.state.more) {
            *out = (struct core_data_question_option){};
            return true;
        }
        *out = (struct core_data_question_option){true, pages_change_question(draft)};
        return true;
    }
    struct pages_state state = {};
    if (reset) {
        state.query = key;
        state.generation = current->generation;
    } else {
        state = pages_state_clone(current);
    }
    // A simultaneous reply is already visible to this turn's readers.
    // A reset must clear it, and a refresh must retain it.
    struct delta delta = {.kind = DELTA_KEEP};
    if (reset && (self->chunks.count || current->committed.some))
        delta.kind = DELTA_CLEAR;
    else if (prior_change)
        delta = delta_clone(&prior_change->delta);
    struct pages_request request = {};
    if (head) {
        if (state.generation == UINT64_MAX) {
            *error = pages_malformed();
            return false;
        }
        state.generation++;
        if (!open) {
            *out = (struct core_data_question_option){};
            if (reset)
                *out = (struct core_data_question_option){
                    true, pages_change_question(core_data_pages_pages_stage(self, state, delta, answered))};
            return true;
        }
        state.head_failure = (struct core_data_failure_option){};
        state.tail_failure = (struct core_data_failure_option){};
        state.more = pages_state_pending(current, false);
        request =
            (struct pages_request){.generation = state.generation, .index = 0, .cursor = PLAN_VALUE_NONE};
    } else {
        const struct plan_value *continuation = pages_state_continuation(&state);
        if (!continuation)
            UNREACHABLE("a continuation to ask from");
        state.tail_failure = (struct core_data_failure_option){};
        state.more = false;
        request = (struct pages_request){
            .generation = state.committed.value.generation,
            .index = index,
            .cursor = plan_value_clone(continuation),
        };
    }
    struct plan_value_list cursors = {&request.cursor, 1, 1};
    struct parameters params = {scope, cursors};
    struct core_eval_scope params_scope = parameters_as_core_eval_scope(&params);
    struct plan_value_list args = {};
    if (!resource_arguments(resource, plan, run, &params_scope, &args, error))
        return false;
    bool forced = resource->held.closed || retry || demand == DEMAND_REFRESH;
    struct pages_change draft = core_data_pages_pages_stage(self, state, delta, answered);
    // Even an identical HTTP request belongs to a new generation.
    struct core_data_question ask = resource_request(resource, plan, args, nullptr, forced, seal);
    if (ask.kind == CORE_DATA_QUESTION_REJECTED)
        pages_state_fail(&draft.state, request.index, core_data_failure_clone(&ask.rejected.cause));
    else
        draft.state.pending = (struct pages_request_option){true, request};
    draft.request = (struct core_data_question_option){true, ask};
    *out = (struct core_data_question_option){true, pages_change_question(draft)};
    return true;
}

// pages.rs:334-394
bool core_data_pages_pages_answer(struct core_data_pages_pages *self, const struct plan *plan,
                                  bool (*run)(struct core_eval_step_list, const struct plan *,
                                              struct core_eval_scope *, struct plan_value *out,
                                              struct trap *error),
                                  struct core_eval_scope *scope,
                                  struct plan_value_core_data_failure_result answer,
                                  struct core_data_question *out, struct trap *error) {
    struct pages_state state = pages_state_clone(&self->state);
    if (!state.pending.some) {
        *error = pages_malformed();
        return false;
    }
    struct pages_request request = state.pending.value;
    state.pending = (struct pages_request_option){};
    // The live capability has already matched. Its request descriptor
    // must still name the same committed prefix and continuation.
    if (request.index == 0) {
        if (state.generation != request.generation) {
            *error = pages_malformed();
            return false;
        }
    } else {
        const struct plan_value *continuation = pages_state_continuation(&state);
        if (request.index != self->chunks.count || !state.committed.some
            || state.committed.value.generation != request.generation || !continuation
            || !plan_value_equal(continuation, &request.cursor)) {
            *error = pages_malformed();
            return false;
        }
    }
    struct delta delta = {.kind = DELTA_KEEP};
    if (!answer.ok && answer.error.first.kind == CORE_DATA_CAUSE_PAGE_LIMIT) {
        *error = (struct trap){TRAP_VALUE_TOO_LARGE, .value_too_large = {.pc = 0}};
        return false;
    }
    if (!answer.ok) {
        pages_state_fail(&state, request.index, answer.error);
    } else {
        struct plan_value page = answer.value;
        struct bounds_size size = projection_cache_prefix_size(&self->projection, request.index);
        if (!bounds_size_add_value(&size, &page, 0, error))
            return false;
        struct plan_value params_at[2] = {plan_value_clone(&page), plan_value_clone(&request.cursor)};
        struct plan_value_list params_list = {params_at, 2, 2};
        struct parameters params = {scope, params_list};
        struct core_eval_scope params_scope = parameters_as_core_eval_scope(&params);
        struct plan_value next = {};
        if (!run(self->next, plan, &params_scope, &next, error)) {
            *error = trap_asking(*error, (struct question_site){.kind = QUESTION_SITE_CONTINUATION});
            return false;
        }
        bool next_ok = next.kind == PLAN_VALUE_OPTION
                       && (!next.option
                           || (plan_value_conforms(next.option, plan, self->cursor_ty)
                               && core_data_finite(next.option)));
        if (!next_ok) {
            *error = pages_malformed();
            return false;
        }
        if (request.index != 0 && plan_value_equal(&next, &request.cursor)) {
            pages_state_fail(
                &state, request.index,
                core_data_failure_new(TEXT("pagination"), TEXT("non-advancing pagination cursor"), TEXT("")));
        } else {
            struct costs costs = {};
            if (!projection_cache_project(&self->projection, &page, request.index, size, &costs, error))
                return false;
            state.committed = (struct continuation_option){true, {request.generation, next}};
            delta = (struct delta){.kind = DELTA_PUT,
                                   .put = {.index = request.index, .page = page, .costs = costs}};
        }
    }
    *out = pages_change_question(core_data_pages_pages_stage(self, state, delta, true));
    return true;
}

// pages.rs:396-418
const struct plan_value *core_data_pages_pages_aggregate(struct core_data_pages_pages *self,
                                                         const struct core_data_question *question) {
    struct pages_change *change = question ? core_data_question_page_change(question) : nullptr;
    if (change && change->delta.kind != DELTA_KEEP) {
        if (!change->aggregate.some) {
            self->previous = (struct plan_value_option){};
            change->aggregate = (struct plan_value_option){true, pages_delta_aggregate(self, &change->delta)};
        }
        return &change->aggregate.value;
    }
    if (!self->aggregate.some) {
        self->previous = (struct plan_value_option){};
        self->aggregate =
            (struct plan_value_option){true, plan_value_list(plan_value_list_clone(self->chunks))};
    }
    return &self->aggregate.value;
}

// pages.rs:421-440
void core_data_pages_pages_canonical_encode(struct core_data_pages_pages *self, bool omit_cached,
                                            struct u8_list *out) {
    const struct pages_state *state = &self->state;
    PUSH(out, (uint8_t)pages_state_pending(state, true));
    PUSH(out, (uint8_t)pages_state_pending(state, false));
    if (omit_cached)
        return;
    struct plan_value next = state->committed.some ? state->committed.value.next : PLAN_VALUE_NONE;
    struct plan_value query = state->query.some ? state->query.value : PLAN_VALUE_NONE;
    const struct plan_value *aggregate = core_data_pages_pages_aggregate(self, nullptr);
    struct plan_value values[] = {
        query,
        *aggregate,
        next,
        core_data_failure_option(state->head_failure.some ? &state->head_failure.value : nullptr),
        core_data_failure_option(state->tail_failure.some ? &state->tail_failure.value : nullptr),
    };
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++)
        core_data_push_bytes(out, plan_value_to_bytes(&values[i]));
}

// pages.rs:443-445
static struct core_data_pages_pages *pages_mut(struct resource *resource) {
    return resource_pages(resource);
}

// pages.rs:447-476
bool pages_prepare(size_t index, struct resource *resource, struct any update,
                   struct core_data_prepared *prepared, struct core_data_question_bool_pair_option *out,
                   struct core_fault *error) {
    if (update.kind != ANY_PAGES_CHANGE) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct pages_change change = *(struct pages_change *)update.at;
    if (change.delta.kind == DELTA_PUT && !pages_mut(resource)) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    // Reuse the ordinary resource outbox so mixed page and scalar requests
    // are released in declaration order. A landing consumes its own ticket.
    struct core_data_question_option ask = TAKE(&change.request);
    if (!ask.some && !change.state.query.some)
        ask = (struct core_data_question_option){true, {.kind = CORE_DATA_QUESTION_CLOSE}};
    struct size_any_pair entry = {index, (struct any){BOX(change), ANY_PAGES_CHANGE}};
    PUSH(&prepared->lists, entry);
    if (ask.some)
        *out = (struct core_data_question_bool_pair_option){true, {ask.value, change.answered}};
    else
        *out = (struct core_data_question_bool_pair_option){};
    return true;
}

// pages.rs:478-516
void pages_install(struct resource *resource, struct any update) {
    struct pages_change change = *(struct pages_change *)update.at;
    struct core_data_failure_option head = change.state.head_failure;
    resource->held.failure = head.some ? core_data_failure_message(&head.value) : (struct slice_option){};
    struct core_data_pages_pages *pages = pages_mut(resource);
    if (!pages)
        UNREACHABLE("prepared pages");
    pages->state = change.state;
    if (change.delta.kind == DELTA_KEEP)
        return;
    bool appending = change.delta.kind == DELTA_PUT && change.delta.put.index >= 1;
    projection_cache_invalidate(&pages->projection, !appending);
    projection_cache_commit_reads(&pages->projection, change.projections);
    if (!appending)
        pages->previous = (struct plan_value_option){};
    switch (change.delta.kind) {
    case DELTA_KEEP:
        UNREACHABLE("a kept page is not installed");
    case DELTA_CLEAR:
        pages->chunks = (struct plan_value_list){};
        break;
    case DELTA_PUT:
        if ((size_t)pages->chunks.count > change.delta.put.index)
            pages->chunks.count = (uint32_t)change.delta.put.index;
        PUSH(&pages->chunks, change.delta.put.page);
        projection_cache_install(&pages->projection, change.delta.put.costs);
        break;
    }
    struct plan_value_option old = pages->aggregate;
    pages->aggregate = (struct plan_value_option){};
    if (change.aggregate.some)
        pages->aggregate = change.aggregate;
    else if (appending && old.some)
        pages->previous = old;
}
