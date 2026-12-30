// engine/core-data/src/timeouts.rs
#include "core-data.h"

#define LATE_MS 100.0
#define GRACE_MS 1000.0

// The `min_by` order of a deadline: its time, then its due item.
static int timeouts_total_cmp(double a, double b) {
    int64_t x = (int64_t)double_bits(a), y = (int64_t)double_bits(b);
    x ^= (int64_t)((uint64_t)(x >> 63) >> 1);
    y ^= (int64_t)((uint64_t)(y >> 63) >> 1);
    return (x > y) - (x < y);
}

static int timeouts_due_order(const struct f64_due_pair *a, const struct f64_due_pair *b) {
    int by_time = timeouts_total_cmp(a->first, b->first);
    return by_time ? by_time : due_compare(a->second, b->second);
}

// timeouts.rs:21-30
void timeouts_limits_start(struct timeouts_limits *self, uint64_t ticket, const struct core_data_work *work,
                           double now, struct u64_core_data_capability_core_data_target_pair_map live) {
    if (work->kind != CORE_DATA_WORK_HTTP)
        return;
    const struct http_work *http = &work->http;
    if (!http->timeout.some)
        return;
    RETAIN(row, &self->value, u64_core_data_capability_core_data_target_pair_map_has(live, row->ticket));
    PUSH(&self->value, ((struct timeouts_limit){ticket, now + (double)http->timeout.value, false}));
}

// timeouts.rs:32-36
struct f64_due_pair_option timeouts_limits_due(const struct timeouts_limits *self,
                                               bool (*live)(void *context, uint64_t), void *context) {
    struct f64_due_pair_option best = {};
    for (uint32_t i = 0; i < self->value.count; i++) {
        const struct timeouts_limit *row = &self->value.at[i];
        if (!live(context, row->ticket))
            continue;
        struct f64_due_pair pair = {row->at, {.kind = DUE_TIMEOUT, .timeout = row->ticket}};
        if (!best.some || timeouts_due_order(&pair, &best.value) < 0)
            best = (struct f64_due_pair_option){true, pair};
    }
    return best;
}

// timeouts.rs:39-49
bool timeouts_limits_ends(struct timeouts_limits *self, uint64_t ticket, double now, bool running) {
    struct timeouts_limit *row = nullptr;
    EACH (candidate, self->value) {
        if (candidate->ticket == ticket) {
            row = candidate;
            break;
        }
    }
    if (!row)
        return false;
    bool moves = running && !row->extended && now - row->at > LATE_MS;
    if (moves) {
        row->extended = true;
        row->at = now + GRACE_MS;
    }
    return !moves;
}
