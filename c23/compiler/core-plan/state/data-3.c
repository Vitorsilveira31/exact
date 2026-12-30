// engine/core-plan/src/state/data.rs
#include "../../core-engine/core-engine.h"

// The state of a session, when one is mounted.
static struct state_state *data_state_of(struct state_session *self) {
    return mounted_state_as_mut(&self->state);
}

static bool data_missing_router(struct action_fault_u32_event_error_trap *error) {
    *error =
        (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
    return false;
}

static bool data_invalid_plan(struct action_fault_u32_event_error_trap *error) {
    struct refusal_cause cause = {.kind = REFUSAL_CAUSE_FAULT, .fault = {.kind = CORE_FAULT_INVALID_PLAN}};
    *error = (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
        .core = {.kind = CORE_VERDICT_REFUSED, .refused = cause},
    };
    return false;
}

// f64::total_cmp
static uint64_t f64_bits(double x) {
    uint64_t bits;
    memcpy(&bits, &x, sizeof bits);
    return bits;
}

static int total_cmp(double a, double b) {
    int64_t x = (int64_t)f64_bits(a);
    int64_t y = (int64_t)f64_bits(b);
    x ^= (int64_t)(((uint64_t)(x >> 63)) >> 1);
    y ^= (int64_t)(((uint64_t)(y >> 63)) >> 1);
    return (x > y) - (x < y);
}

// The index that a due item names, or the ticket of a timeout.
static uint64_t due_index(const struct due *due) {
    switch (due->kind) {
    case DUE_THEN:
        return due->then;
    case DUE_COMPLETION:
        return due->completion.first;
    case DUE_QUEUE:
        return due->queue;
    case DUE_TIMER:
        return due->timer;
    case DUE_POLL:
        return due->poll;
    case DUE_FEED:
        return due->feed;
    case DUE_TIMEOUT:
        return due->timeout;
    case DUE_LIVE_TIME:
        return 0;
    }
    UNREACHABLE("a due item has a kind");
}

// The order of `Due`: by variant, then by its fields.
static int due_order(const struct due *a, const struct due *b) {
    if (a->kind != b->kind)
        return a->kind < b->kind ? -1 : 1;
    uint64_t x = due_index(a), y = due_index(b);
    if (x != y)
        return x < y ? -1 : 1;
    if (a->kind == DUE_COMPLETION) {
        if (a->completion.second != b->completion.second)
            return a->completion.second < b->completion.second ? -1 : 1;
    }
    return 0;
}

// The order of a (time, due) pair: by time, then by due.
static int due_pair_order(const struct f64_due_pair *a, const struct f64_due_pair *b) {
    int by_time = total_cmp(a->first, b->first);
    return by_time ? by_time : due_order(&a->second, &b->second);
}

// The earlier of two optional deadlines; on a tie the first one.
static struct f64_due_pair_option due_min(struct f64_due_pair_option a, struct f64_due_pair_option b) {
    if (!a.some)
        return b;
    if (b.some && due_pair_order(&b.value, &a.value) < 0)
        return b;
    return a;
}

// The order of a (time, timer index) pair: by time, then by index.
static int timer_pair_order(const struct f64_size_pair *a, const struct f64_size_pair *b) {
    int by_time = total_cmp(a->first, b->first);
    if (by_time)
        return by_time;
    return (a->second > b->second) - (a->second < b->second);
}

// The earlier of two timer deadlines, as a due item; on a tie the first one.
static struct f64_due_pair_option timer_due_min(struct f64_size_pair_option a,
                                                struct f64_size_pair_option b) {
    if (!a.some)
        return b.some ? (struct f64_due_pair_option){true,
                                                     {b.value.first,
                                                      {.kind = DUE_TIMER, .timer = b.value.second}}}
                      : (struct f64_due_pair_option){};
    if (b.some && timer_pair_order(&b.value, &a.value) < 0)
        a = b;
    return (struct f64_due_pair_option){true, {a.value.first, {.kind = DUE_TIMER, .timer = a.value.second}}};
}

#if CORE_PLAN_APP_MODULES
// data.rs:770-781
bool state_session_publish_shared_value(struct state_session *self, struct core_data_capability_list readers,
                                        struct plan_value value, struct f64_option now, struct u32_list *out,
                                        struct action_fault_u32_event_error_trap *error) {
    struct size_core_data_capability_u64_triple_list samples = {};
    EACH (cap, readers) {
        struct size_core_data_capability_u64_triple sample = {};
        if (!state_session_sample_reader(self, *cap, &value, &sample, error))
            return false;
        PUSH(&samples, sample);
    }
    return state_session_commit_sample(self, samples, value, now, out, error);
}

// data.rs:785-800
bool state_session_sample_reader(struct state_session *self, struct core_data_capability cap,
                                 const struct plan_value *value,
                                 struct size_core_data_capability_u64_triple *out,
                                 struct action_fault_u32_event_error_trap *error) {
    struct core_data_target_option target = state_session_work_target(self, cap);
    if (!target.some || target.value.kind != CORE_DATA_TARGET_RESOURCE)
        return data_missing_router(error);
    size_t index = target.value.resource;
    struct u64_option sequence = state_session_next_module_sequence(self, index);
    if (!sequence.some)
        return data_missing_router(error);
    if (!plan_value_conforms(value, self->plan, self->plan->resources.at[index].ty))
        return data_missing_router(error);
    *out = (struct size_core_data_capability_u64_triple){index, cap, sequence.value};
    return true;
}
#endif

static bool settle_writes_nothing(void *context, const struct plan *plan, struct state_state *state,
                                  struct action_intents *out,
                                  struct action_fault_u32_event_error_trap *error) {
    (void)context;
    (void)plan;
    (void)state;
    (void)error;
    *out = (struct action_intents){};
    return true;
}

static bool settle_before_nothing(void *context, struct core_turn *turn, struct state_state *state,
                                  struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

struct commit_sample_turn {
    struct size_core_plan_data_sample_pair_list *samples;
};

static bool commit_sample_turn(void *context, struct state_session *self, struct u32_list *out,
                               struct action_fault_u32_event_error_trap *error) {
    struct commit_sample_turn *turn = context;
    return state_session_settle_with_reply(
        self, &(struct instances_context_plan_value){}, settle_writes_nothing, nullptr, settle_before_nothing,
        nullptr, (struct core_data_capability_plan_value_core_data_failure_result_pair_option){}, false,
        (struct size_plan_value_pair_list){}, turn->samples, out, error);
}

// book.rs:177-184: a sample confirms its sequence only while the request that it answers is still held.
static void book_confirm_sample(struct book *data, size_t index, struct core_data_capability cap,
                                uint64_t sequence) {
    struct resource_rows rows = data->resources(data->self);
    struct resource *row = &rows.rows.at[index];
    if (row->held.active.some && core_data_capability_equal(&row->held.active.value, &cap)) {
        uint64_t *position = resource_stream(row);
        if (position)
            *position = sequence;
    }
}

#if CORE_PLAN_APP_MODULES
// data.rs:803-828
bool state_session_commit_sample(struct state_session *self,
                                 struct size_core_data_capability_u64_triple_list readers,
                                 struct plan_value value, struct f64_option now, struct u32_list *out,
                                 struct action_fault_u32_event_error_trap *error) {
    // The last reader takes the value itself, so a single one costs no copy.
    struct size_core_plan_data_sample_pair_list samples = {};
    for (uint32_t i = 0; i < readers.count; i++) {
        struct core_plan_data_sample sample = {
            .kind = CORE_PLAN_DATA_SAMPLE_VALUE,
            .value = i + 1 < readers.count ? plan_value_clone(&value) : value,
        };
        struct size_core_plan_data_sample_pair pair = {readers.at[i].first, sample};
        PUSH(&samples, pair);
    }
    struct commit_sample_turn turn = {&samples};
    struct action_fault_u32_event_error_trap missing = {.kind =
                                                            ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
    if (!state_session_sampled_u32_list(self, now, missing, commit_sample_turn, &turn, out, error))
        return false;
    struct book *data = state_session_data_mut(self);
    if (data) {
        EACH (reader, readers)
            book_confirm_sample(data, reader->first, reader->second, reader->third);
    }
    return true;
}
#endif

// data.rs:830-874
bool state_session_settle_reply(struct state_session *self, struct core_data_capability cap,
                                struct plan_value_core_data_failure_result value,
                                bool (*before_settlement)(void *context, struct core_turn *,
                                                          struct state_state *, struct core_fault *error),
                                void *context, struct delivered *out,
                                struct action_fault_u32_event_error_trap *error) {
    // show: the answer lands when the state takes it, and otherwise the state keeps its rest.
    bool landed = false;
    struct core_data_target_option target = state_session_work_target(self, cap);
    struct state_state *state = data_state_of(self);
    if (state) {
        if (state_state_lands(state, self->plan, target, &value)) {
            value = (struct plan_value_core_data_failure_result){.ok = false,
                                                                 .error = core_data_failure_unspecified()};
            landed = true;
        } else {
            state_state_rest(state, self->plan);
        }
    }
    size_t before = core_session_outcomes(&self->core).count;

    struct u32_list writes = {};
    struct action_fault_u32_event_error_trap fault = {};
    if (state_session_settle_with_reply(
            self, &(struct instances_context_plan_value){}, settle_writes_nothing, nullptr, before_settlement,
            context,
            (struct core_data_capability_plan_value_core_data_failure_result_pair_option){true, {cap, value}},
            landed, (struct size_plan_value_pair_list){}, &(struct size_core_plan_data_sample_pair_list){},
            &writes, &fault)) {
        *out = (struct delivered){.answer_committed = true, .writes = writes};
        return true;
    }
    if (core_session_outcomes(&self->core).count == before
        || state_session_work_state(self, cap) != TICKET_STATE_CONSUMED) {
        *error = fault;
        return false;
    }
    // A second refusal leaves the spent ticket's failure pending for a later turn.
    struct u32_list again = {};
    struct action_fault_u32_event_error_trap second = {};
    if (!state_session_settle(self, &(struct instances_context_plan_value){}, settle_writes_nothing, nullptr,
                              settle_before_nothing, nullptr, &again, &second)) {
        *error = fault;
        return false;
    }
    *out = (struct delivered){
        .answer_committed = false,
        .writes = again,
        .refused = {true, {{}, fault}},
    };
    return true;
}

// data.rs:878-880
struct book *state_session_data(struct state_session *self) {
    struct state_state *state = data_state_of(self);
    return state ? state->data : nullptr;
}

// data.rs:881-884
struct book *state_session_data_mut(struct state_session *self) {
    struct state_state *state = data_state_of(self);
    return state ? state->data : nullptr;
}

// data.rs:886-888
bool state_session_is_resource_current(struct state_session *self, size_t index) {
    struct book *data = state_session_data(self);
    return data && data->is_current(data->self, index);
}

// data.rs:890-900
const struct plan_value *state_session_resource_value(struct state_session *self, size_t index) {
    struct state_state *state = data_state_of(self);
    if (!state || index >= self->plan->resources.count || !state->data)
        return nullptr;
    const struct plan_value *value = state->data->aggregate(state->data->self, index, nullptr);
    if (value)
        return value;
    return state_state_resource_cell(state, index);
}

// data.rs:933-945
struct f64_due_pair_option state_session_due_for_clock(struct state_session *self, bool live) {
    struct state_state *state = data_state_of(self);
    if (!state)
        return (struct f64_due_pair_option){};
    struct f64_due_pair_option live_time = {};
    if (state->live_times) {
        struct f64_option at = live_times_due(state->live_times);
        if (at.some)
            live_time = (struct f64_due_pair_option){true, {at.value, {.kind = DUE_LIVE_TIME}}};
    }
    return due_min(state_session_task_due(self, live), live_time);
}

// data.rs:948-968
struct f64_due_pair_option state_session_task_due(struct state_session *self, bool live) {
    struct state_state *state = data_state_of(self);
    if (!state)
        return (struct f64_due_pair_option){};
    struct f64_due_pair_option data = {};
    struct book *book = state_session_data(self);
    if (book)
        data = book->due(book->self);
    // An instance's timer is due as its row: the step runs the earliest instance.
    bool pending = live && core_session_awaiting_presentation(&self->core);
    struct f64_size_pair_option root = timers_due(state->timers, self->plan, pending);
    struct f64_size_pair_option instance = timers_instance_due(state->instance_timers, self->plan, pending);
    return due_min(data, timer_due_min(root, instance));
}

// data.rs:972-978
bool state_session_visit_due(struct state_session *self, double through,
                             bool (*visit)(void *context, struct state_session *, double, struct due),
                             void *context) {
    return state_session_visit_clock_due(self, through, true, false, visit, context);
}

struct visit_clock_due_call {
    bool (*visit)(void *context, struct state_session *, double, struct due);
    void *context;
};

static struct state_session *session_itself(void *context, struct state_session *session) {
    (void)context;
    return session;
}

static bool visit_clock_due_item(void *context, struct state_session *session, double at, struct due due,
                                 double *through) {
    (void)through;
    struct visit_clock_due_call *call = context;
    return call->visit(call->context, session, at, due);
}

// data.rs:983-999
bool state_session_visit_clock_due(struct state_session *self, double through, bool limit_total, bool live,
                                   bool (*visit)(void *context, struct state_session *, double, struct due),
                                   void *context) {
    struct visit_clock_due_call call = {visit, context};
    return state_session_visit_clock_batch_on_state_session_true_4294967295(
        self, session_itself, nullptr, through, limit_total, live, 0, visit_clock_due_item, &call);
}

// data.rs:1005-1045
bool state_session_visit_clock_batch_on_core_engine_core_engine_true_true_true_4294967295(
    struct core_engine_core_engine *owner,
    struct state_session *(*session)(void *context, struct core_engine_core_engine *), void *session_context,
    double through, bool limit_total, bool live, size_t fires,
    bool (*visit)(void *context, struct core_engine_core_engine *, double, struct due, double *),
    void *visit_context) {
    struct size_list deferred = {};
    bool has_last = false;
    uint64_t last_at = 0;
    bool exhausted = false;
    for (;;) {
        struct f64_due_pair_option next = state_session_due_for_clock(session(session_context, owner), live);
        if (!next.some || !(next.value.first <= through))
            break;
        double at = next.value.first;
        struct due due = next.value.second;
        if (!limit_total && (!has_last || last_at != f64_bits(at))) {
            fires = 0;
            has_last = true;
            last_at = f64_bits(at);
        }
        if (fires >= CORE_PLAN_TIMER_FIRE_LIMIT) {
            exhausted = true;
            break;
        }
        fires += 1;
        if (!visit(visit_context, owner, at, due, &through)) {
            if (due.kind != DUE_QUEUE && due.kind != DUE_THEN && due.kind != DUE_COMPLETION)
                break;
            if (state_session_defer_due_mutation(session(session_context, owner), due_index(&due), true))
                PUSH(&deferred, due_index(&due));
        }
    }
    EACH (i, deferred)
        state_session_defer_due_mutation(session(session_context, owner), *i, false);
    return !exhausted;
}

// data.rs:1005-1045
bool state_session_visit_clock_batch_on_state_session_true_4294967295(
    struct state_session *owner, struct state_session *(*session)(void *context, struct state_session *),
    void *session_context, double through, bool limit_total, bool live, size_t fires,
    bool (*visit)(void *context, struct state_session *, double, struct due, double *), void *visit_context) {
    struct size_list deferred = {};
    bool has_last = false;
    uint64_t last_at = 0;
    bool exhausted = false;
    for (;;) {
        struct f64_due_pair_option next = state_session_due_for_clock(session(session_context, owner), live);
        if (!next.some || !(next.value.first <= through))
            break;
        double at = next.value.first;
        struct due due = next.value.second;
        if (!limit_total && (!has_last || last_at != f64_bits(at))) {
            fires = 0;
            has_last = true;
            last_at = f64_bits(at);
        }
        if (fires >= CORE_PLAN_TIMER_FIRE_LIMIT) {
            exhausted = true;
            break;
        }
        fires += 1;
        if (!visit(visit_context, owner, at, due, &through)) {
            if (due.kind != DUE_QUEUE && due.kind != DUE_THEN && due.kind != DUE_COMPLETION)
                break;
            if (state_session_defer_due_mutation(session(session_context, owner), due_index(&due), true))
                PUSH(&deferred, due_index(&due));
        }
    }
    EACH (i, deferred)
        state_session_defer_due_mutation(session(session_context, owner), *i, false);
    return !exhausted;
}

// data.rs:1048-1051
bool state_session_defer_due_mutation(struct state_session *self, size_t index, bool deferred) {
    struct book *book = state_session_data_mut(self);
    return book && book->defer(book->self, index, deferred);
}

// data.rs:1082-1084
bool state_session_run_due(struct state_session *self, struct u32_list *out,
                           struct action_fault_u32_event_error_trap *error) {
    return state_session_run_due_at(self, false, self->now_ms, out, error);
}

// Runs a poll of a resource: its refresh settles with the poll's time as the change key.
static bool run_due_poll(struct state_session *self, bool live, double cutoff, double at, size_t index,
                         struct u32_list *out, struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = data_state_of(self);
    if (!state)
        return data_missing_router(error);
    struct f64_option old_key = state->change_key;
    if (!state->data)
        return data_missing_router(error);
    struct size_option resource =
        state->data->step_poll(state->data->self, index, self->plan, self->now_ms, at, live, cutoff);
    if (!resource.some)
        return data_missing_router(error);
    state->change_key = (struct f64_option){true, at};
    struct size_list rows = {};
    PUSH(&rows, resource.value);
    bool ok = state_session_settle_intents(self, turns_refresh_rows(rows), out, error);
    state = data_state_of(self);
    if (state)
        state->change_key = old_key;
    return ok;
}

// data.rs:1087-1126
bool state_session_run_due_at(struct state_session *self, bool live, double cutoff, struct u32_list *out,
                              struct action_fault_u32_event_error_trap *error) {
    struct f64_due_pair_option next = state_session_due_for_clock(self, live);
    if (!next.some) {
        *out = (struct u32_list){};
        return true;
    }
    double at = next.value.first;
    struct due due = next.value.second;
    switch (due.kind) {
    case DUE_LIVE_TIME:
        return state_session_tick_live_times(self, out, error);
    case DUE_TIMER:
        return timers_step(self, due.timer, live, cutoff, out, error);
    case DUE_POLL:
        return run_due_poll(self, live, cutoff, at, due.poll, out, error);
    case DUE_FEED:
        return state_session_ask_feed(self, due.feed, out, error);
    default:
        break;
    }
    struct state_state *state = data_state_of(self);
    if (state && state->schedule)
        return scheduled_step(self, at, due, out, error);
    return data_invalid_plan(error);
}

// data.rs:1129-1132
struct events state_session_work_events(struct state_session *self) {
    struct book *book = state_session_data_mut(self);
    return book ? book->take_events(book->self) : (struct events){};
}
