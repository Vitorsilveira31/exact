// loader/src/loaded.rs
#include "transport.h"

static uint64_t loaded_loaded_core_engine_core_engine_callback_total_pruned(
    struct loaded_loaded_core_engine_core_engine_callback *self);
static uint64_t loaded_loaded_core_engine_core_engine_callback_pruned_at_or_before(
    struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t eng_idx);
static uint64_t loaded_loaded_core_engine_core_engine_callback_refusals_before_total(
    struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t index);

static uint64_t max_u64(uint64_t a, uint64_t b) {
    return a > b ? a : b;
}

static uint64_t min_u64(uint64_t a, uint64_t b) {
    return a < b ? a : b;
}

// The number of refused turns whose engine index is at most `index`: `partition_point` on a sorted list.
static uint32_t refused_at_or_before(struct u64_api_turn_pair_list refused, uint64_t index) {
    uint32_t lo = 0, hi = refused.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (refused.at[mid].first <= index)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// The number of refused turns whose index is below `index`: `partition_point` on a sorted list.
static uint32_t refused_before(struct u64_api_turn_pair_list refused, uint64_t index) {
    uint32_t lo = 0, hi = refused.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (refused.at[mid].second.index < index)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

static int api_turn_by_index(const void *a, const void *b) {
    uint64_t x = ((const struct api_turn *)a)->index, y = ((const struct api_turn *)b)->index;
    return x < y ? -1 : x > y;
}

// The loader identity is shared with exchanges and stays put when Loaded moves.
// Only a counter with a captured environment needs this larger identity.
struct counted_origin {
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    struct loader_engine transport;
#endif
    size_t (*count)(void *, struct core_engine_core_engine *);
    void *context;
};

static size_t engine_turn_count(struct loaded_loaded_core_engine_core_engine_callback *self) {
    if (self->turn_count)
        return self->turn_count(&self->engine);
    const struct counted_origin *origin = self->loader.state.origin;
    return origin->count(origin->context, &self->engine);
}

// loaded.rs:28-35
struct loaded_loaded_core_engine_core_engine_callback loaded_loaded_core_engine_core_engine_with_turn_count(
    struct core_engine_core_engine engine, struct faults faults, size_t body_ceiling,
    size_t (*turn_count)(void *context, struct core_engine_core_engine *), void *context) {
    struct loaded_loaded_core_engine_core_engine_callback loaded =
        loaded_loaded_core_engine_core_engine_callback_with_counter(engine, faults, body_ceiling, nullptr);
    struct counted_origin *origin = NEW(struct counted_origin);
    origin->count = turn_count;
    origin->context = context;
    loaded.loader.state.origin = origin;
    return loaded;
}

// loaded.rs:39-54
struct loaded_loaded_core_engine_core_engine_callback
loaded_loaded_core_engine_core_engine_callback_with_counter(
    struct core_engine_core_engine engine, struct faults faults, size_t body_ceiling,
    size_t (*turn_count)(struct core_engine_core_engine *)) {
    return (struct loaded_loaded_core_engine_core_engine_callback){
        .engine = engine,
        .faults = faults,
        .loader = loader_loader_data_capability_new(body_ceiling),
        .turn_count = turn_count,
    };
}

// loaded.rs:64-66
static uint64_t loaded_loaded_core_engine_core_engine_callback_total_pruned(
    struct loaded_loaded_core_engine_core_engine_callback *self) {
    return self->pruned_before + (self->pruned_tail.some ? self->pruned_tail.value.second : 0);
}

// loaded.rs:68-80
static uint64_t loaded_loaded_core_engine_core_engine_callback_pruned_at_or_before(
    struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t eng_idx) {
    uint64_t n = self->pruned_before != 0 && eng_idx >= self->pruned_before_at ? self->pruned_before : 0;
    if (self->pruned_tail.some && eng_idx >= self->pruned_tail.value.first)
        n += self->pruned_tail.value.second;
    return n;
}

// loaded.rs:81-89
struct exchange_verdict_pair_list loaded_loaded_core_engine_core_engine_callback_pump(
    struct loaded_loaded_core_engine_core_engine_callback *self, size_t *already_reported) {
    faults_clock(&self->faults, self->now);
    return core_state_data_capability_pump_ready(&self->loader.state, &self->engine, &self->faults, self->now,
                                                 already_reported);
}

// loaded.rs:101-115
struct faults_settled loaded_loaded_core_engine_core_engine_callback_settle(
    struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t now) {
    self->now = now;
    size_t held = 0;
    loaded_loaded_core_engine_core_engine_callback_pump(self, &held);
    for (;;) {
        struct faults_settled settled = faults_settle(&self->faults, now);
        if (!settled.completed.count)
            return settled;
        EACH (pair, settled.completed)
            (void)loader_loader_data_capability_complete(&self->loader, &pair->first, pair->second, now);
        loaded_loaded_core_engine_core_engine_callback_pump(self, &held);
    }
}

// loaded.rs:139-141
enum verdict loaded_loaded_core_engine_core_engine_callback_post(
    struct loaded_loaded_core_engine_core_engine_callback *self, struct api_event event) {
    return core_engine_core_engine_post(&self->engine, event);
}

// loaded.rs:142-144
enum verdict loaded_loaded_core_engine_core_engine_callback_run(
    struct loaded_loaded_core_engine_core_engine_callback *self) {
    return core_engine_core_engine_run(&self->engine);
}

// loaded.rs:145-147
bool loaded_loaded_core_engine_core_engine_callback_sync(
    struct loaded_loaded_core_engine_core_engine_callback *self, struct api_question question,
    struct answered *out, enum verdict *error) {
    return core_engine_core_engine_sync(&self->engine, question, out, error);
}

// loaded.rs:148-150
enum verdict loaded_loaded_core_engine_core_engine_callback_resize(
    struct loaded_loaded_core_engine_core_engine_callback *self, struct api_viewport viewport) {
    return core_engine_core_engine_resize(&self->engine, viewport);
}

// loaded.rs:151-153
enum verdict loaded_loaded_core_engine_core_engine_callback_refuse(
    struct loaded_loaded_core_engine_core_engine_callback *self, struct acknowledgement shown) {
    return core_engine_core_engine_refuse(&self->engine, shown);
}

// loaded.rs:154-156
enum verdict loaded_loaded_core_engine_core_engine_callback_acknowledge(
    struct loaded_loaded_core_engine_core_engine_callback *self, struct acknowledgement shown) {
    return core_engine_core_engine_acknowledge(&self->engine, shown);
}

// loaded.rs:160-185
enum verdict loaded_loaded_core_engine_core_engine_callback_deliver(
    struct loaded_loaded_core_engine_core_engine_callback *self, const struct exchange *exchange,
    struct api_reply reply) {
    size_t held = 0;
    loaded_loaded_core_engine_core_engine_callback_pump(self, &held);
    enum verdict queued = loader_loader_data_capability_complete(&self->loader, exchange, reply, self->now);
    if (queued != VERDICT_QUEUED) {
        uint64_t at = engine_turn_count(self);
        struct api_turn turn = {
            .index =
                at + loaded_loaded_core_engine_core_engine_callback_total_pruned(self) + self->refused.count,
            .cause = {.kind = API_CAUSE_DELIVER, .deliver = exchange_info(exchange).ticket},
            .verdict = queued,
            .url = core_engine_core_engine_url(&self->engine),
        };
        PUSH(&self->refused, {at, turn});
        return queued;
    }
    faults_forget(&self->faults, exchange);
    struct exchange_verdict_pair_list found =
        loaded_loaded_core_engine_core_engine_callback_pump(self, &held);
    EACH (pair, found)
        if (exchange_same(&pair->first, exchange))
            return pair->second;
    return VERDICT_ENDED;
}

// loaded.rs:186-189
struct api_work_exchange_list loaded_loaded_core_engine_core_engine_callback_take_work(
    struct loaded_loaded_core_engine_core_engine_callback *self) {
    size_t unused = 0;
    loaded_loaded_core_engine_core_engine_callback_pump(self, &unused);
    return faults_take_started(&self->faults);
}

// loaded.rs:190-197
struct u64_list loaded_loaded_core_engine_core_engine_callback_take_cancelled(
    struct loaded_loaded_core_engine_core_engine_callback *self) {
    size_t unused = 0;
    loaded_loaded_core_engine_core_engine_callback_pump(self, &unused);
    struct u64_list out = {};
    EACH (e, faults_take_aborted(&self->faults))
        PUSH(&out, exchange_info(e).ticket);
    return out;
}

// loaded.rs:198-200
bool loaded_loaded_core_engine_core_engine_callback_take_revision(
    struct loaded_loaded_core_engine_core_engine_callback *self, struct scene_revision_option *out,
    struct slice *error) {
    return core_engine_core_engine_take_revision(&self->engine, out, error);
}

// loaded.rs:201-203
bool loaded_loaded_core_engine_core_engine_callback_open(
    struct loaded_loaded_core_engine_core_engine_callback *self, struct slice url, struct slice *out,
    struct model_refusal *error) {
    return core_engine_core_engine_open(&self->engine, url, out, error);
}

// loaded.rs:204-206
struct slice loaded_loaded_core_engine_core_engine_callback_url(
    struct loaded_loaded_core_engine_core_engine_callback *self) {
    return core_engine_core_engine_url(&self->engine);
}

// loaded.rs:207-233
struct api_turn_list loaded_loaded_core_engine_core_engine_callback_turns(
    struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t from) {
    // A loader refusal is a real boundary observation with no engine call.
    uint64_t effective_from = max_u64(from, self->forgotten_merged);
    uint64_t earlier_total =
        loaded_loaded_core_engine_core_engine_callback_refusals_before_total(self, effective_from);
    uint64_t eng_from = effective_from > earlier_total ? effective_from - earlier_total : 0;
    struct api_turn_list turns = core_engine_core_engine_turns(&self->engine, eng_from);
    EACH (turn, turns) {
        uint64_t index = turn->index;
        turn->index += loaded_loaded_core_engine_core_engine_callback_pruned_at_or_before(self, index)
                       + refused_at_or_before(self->refused, index);
    }
    // Only filter out engine turns strictly older than `effective_from` once we have a newer
    // retained record (either a later engine turn or a retained refusal), preserving the
    // keep-newest rule even on engines with no-op `forget_turns`.
    uint32_t local_start = refused_before(self->refused, effective_from);
    bool has_refused = local_start < self->refused.count;
    if (turns.count > 1 || has_refused)
        RETAIN(t, &turns, t->index >= effective_from);
    if (has_refused) {
        for (uint32_t i = local_start; i < self->refused.count; i++)
            PUSH(&turns, api_turn_clone(&self->refused.at[i].second));
        SORT(&turns, api_turn_by_index);
    }
    return turns;
}

// loaded.rs:234-236
uint64_t loaded_loaded_core_engine_core_engine_callback_next_turn_index(
    struct loaded_loaded_core_engine_core_engine_callback *self) {
    return engine_turn_count(self) + loaded_loaded_core_engine_core_engine_callback_total_pruned(self)
           + self->refused.count;
}

// loaded.rs:237-293
void loaded_loaded_core_engine_core_engine_callback_forget_turns(
    struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t before) {
    uint64_t total = loaded_loaded_core_engine_core_engine_callback_next_turn_index(self);
    if (total == 0)
        return;
    uint64_t earlier_before =
        loaded_loaded_core_engine_core_engine_callback_refusals_before_total(self, before);
    uint64_t engine_before = before > earlier_before ? before - earlier_before : 0;
    core_engine_core_engine_forget_turns(&self->engine, engine_before);
    uint64_t eng_count = engine_turn_count(self);
    uint64_t oldest_eng = eng_count > 0 ? min_u64(engine_before, eng_count - 1) : 0;
    if (self->pruned_tail.some) {
        uint64_t tail_at = self->pruned_tail.value.first, tail_count = self->pruned_tail.value.second;
        if (eng_count > 0 && tail_at <= oldest_eng) {
            self->pruned_before += tail_count;
            self->pruned_before_at = max_u64(self->pruned_before_at, tail_at);
            self->pruned_tail = (struct u64_u64_pair_option){};
        }
    }
    uint64_t keep_from = min_u64(before, total - 1);
    uint64_t cutoff = keep_from > 0 ? keep_from - 1 : 0;
    uint32_t drop_n = 0;
    uint64_t max_pruned_next = self->forgotten_merged;
    for (uint32_t i = 0; i < self->refused.count; i++) {
        struct u64_api_turn_pair *entry = &self->refused.at[i];
        if (entry->second.index >= cutoff)
            break;
        if (eng_count > 0 && entry->first <= oldest_eng) {
            self->pruned_before += 1;
            self->pruned_before_at = max_u64(self->pruned_before_at, entry->first);
        } else if (!self->pruned_tail.some) {
            self->pruned_tail = (struct u64_u64_pair_option){true, {entry->first, 1}};
        } else if (self->pruned_tail.value.first == entry->first) {
            self->pruned_tail.value.second += 1;
        } else {
            break;
        }
        max_pruned_next = max_u64(max_pruned_next, entry->second.index + 1);
        drop_n++;
    }
    if (drop_n != 0) {
        REMOVE(&self->refused, 0, drop_n);
        self->forgotten_merged = max_pruned_next;
    }
}

// loaded.rs:307-309
static uint64_t loaded_loaded_core_engine_core_engine_callback_refusals_before_total(
    struct loaded_loaded_core_engine_core_engine_callback *self, uint64_t index) {
    return loaded_loaded_core_engine_core_engine_callback_total_pruned(self)
           + refused_before(self->refused, index);
}
