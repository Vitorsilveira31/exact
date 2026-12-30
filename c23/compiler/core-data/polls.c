// engine/core-data/src/polls.rs
#include "core-data.h"

static struct f64_option polls_find_number(struct slice json, struct slice key);
static struct plan_value_option polls_build_value(const struct plan *plan, uint32_t ty, double timestamp,
                                                  struct f64_option marker, uint64_t seq);
static double polls_floor_f64(double x);

// The byte a number text may hold: a digit, `.`, `-`, `+`, `e` or `E`.
static bool polls_number_byte(char c) {
    return (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E';
}

// polls.rs:22-40
static struct f64_option polls_find_number(struct slice json, struct slice key) {
    struct slice rest = json;
    uint32_t pos;
    while ((pos = slice_find(rest, key, 0)) != NONE) {
        struct slice after = slice_trim_start(slice_from(rest, pos + key.length));
        if (slice_strip_prefix(after, TEXT(":"), &after)) {
            struct slice trimmed = slice_trim_start(after);
            uint32_t end = 0;
            while (end < trimmed.length && polls_number_byte(trimmed.at[end]))
                end++;
            double v;
            if (slice_f64(slice_to(trimmed, end), &v) && isfinite(v))
                return (struct f64_option){true, v};
        }
        rest = slice_from(rest, pos + key.length);
    }
    return (struct f64_option){};
}

// polls.rs:42-63
struct slice_option polls_section(struct slice json, struct slice key) {
    uint32_t pos = slice_find(json, key, 0);
    if (pos == NONE)
        return (struct slice_option){};
    struct slice after = slice_trim_start(slice_from(json, pos + key.length));
    if (!slice_strip_prefix(after, TEXT(":"), &after))
        return (struct slice_option){};
    after = slice_trim_start(after);
    if (!slice_strip_prefix(after, TEXT("{"), &after))
        return (struct slice_option){};
    uint32_t depth = 1;
    for (uint32_t i = 0; i < after.length; i++) {
        char b = after.at[i];
        if (b == '{') {
            depth++;
        } else if (b == '}') {
            depth--;
            if (depth == 0)
                return (struct slice_option){true, slice_to(after, i)};
        }
    }
    return (struct slice_option){};
}

// The fields that `build_value` reads from the module's default section.
struct polls_value_fields {
    const struct plan *plan;
    double timestamp;
    struct f64_option marker;
    uint64_t seq;
};

static struct plan_value polls_number(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

// polls.rs:72-82
static struct plan_value_option polls_field(void *context, struct slice name, uint32_t field_ty) {
    const struct polls_value_fields *fields = context;
    struct plan_value value;
    if (slice_is(name, "timestamp")) {
        value = polls_number(fields->timestamp);
    } else if (slice_is(name, "marker")) {
        value = polls_number(fields->marker.some ? fields->marker.value : 0.0);
    } else if (slice_is(name, "sequence")) {
        value = polls_number((double)fields->seq);
    } else if (slice_is(name, "dropped")) {
        value = polls_number(0.0);
    } else if (slice_is(name, "interrupted")) {
        value = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = false};
    } else if (slice_is(name, "samples")) {
        value = (struct plan_value){.kind = PLAN_VALUE_LIST};
    } else {
        struct plan_value_option zero = core_data_zero(fields->plan, field_ty);
        if (!zero.some)
            return (struct plan_value_option){};
        return zero;
    }
    return (struct plan_value_option){true, value};
}

// polls.rs:65-83
static struct plan_value_option polls_build_value(const struct plan *plan, uint32_t ty, double timestamp,
                                                  struct f64_option marker, uint64_t seq) {
    struct polls_value_fields fields = {plan, timestamp, marker, seq};
    return viewport_project_record(16, plan, ty, polls_field, &fields);
}

// polls.rs:86-88
static double polls_floor_f64(double x) {
    return floor(x);
}

// polls.rs:108-149
double polls_beat_after(double nominal, double period, double cutoff) {
    double next = nominal + period;
    if (!isfinite(next))
        return INFINITY;
    if (next <= cutoff) {
        double k = polls_floor_f64((cutoff - nominal) / period) + 1.0;
        if (!isfinite(k))
            return INFINITY;
        if (k < 1.0)
            k = 1.0;
        next = nominal + k * period;
        while (isfinite(next) && k > 1.0) {
            double prev = nominal + (k - 1.0) * period;
            if (prev < next && prev > cutoff && prev > nominal) {
                k -= 1.0;
                next = prev;
            } else {
                break;
            }
        }
        while (isfinite(next) && next <= cutoff) {
            double next_k = k + 1.0;
            if (next_k <= k)
                return INFINITY;
            double cand = nominal + next_k * period;
            if (!isfinite(cand) || cand <= next)
                return INFINITY;
            k = next_k;
            next = cand;
        }
    }
    if (!isfinite(next) || next <= nominal)
        return INFINITY;
    return next;
}

// polls.rs:151-169
struct polls_entry_option polls_from_module(const struct plan *plan, size_t resource, uint32_t ty,
                                            struct slice sub) {
    struct slice_option poll = polls_section(sub, TEXT("\"poll\""));
    if (!poll.some)
        return (struct polls_entry_option){};
    struct f64_option period = polls_find_number(poll.value, TEXT("\"default\""));
    if (!period.some || !(period.value > 0.0))
        return (struct polls_entry_option){};
    struct slice_option def = polls_section(sub, TEXT("\"default\""));
    double timestamp = 0.0;
    struct f64_option marker = {};
    if (def.some) {
        struct f64_option found = polls_find_number(def.value, TEXT("\"timestamp\""));
        if (found.some)
            timestamp = found.value;
        marker = polls_find_number(def.value, TEXT("\"marker\""));
    }
    struct plan_value_option value = polls_build_value(plan, ty, timestamp, marker, 0);
    if (!value.some)
        return (struct polls_entry_option){};
    return (struct polls_entry_option){true,
                                       {resource, ty, period.value, period.value, 0, marker, value.value}};
}

// The `min_by` order of a deadline: its time, then its due item.
static int polls_total_cmp(double a, double b) {
    int64_t x = (int64_t)double_bits(a), y = (int64_t)double_bits(b);
    x ^= (int64_t)((uint64_t)(x >> 63) >> 1);
    y ^= (int64_t)((uint64_t)(y >> 63) >> 1);
    return (x > y) - (x < y);
}

static int polls_due_order(const struct f64_due_pair *a, const struct f64_due_pair *b) {
    int by_time = polls_total_cmp(a->first, b->first);
    return by_time ? by_time : due_compare(a->second, b->second);
}

// polls.rs:179-186
struct f64_due_pair_option polls_samples_due(const struct polls_samples *self) {
    struct f64_due_pair_option best = {};
    for (uint32_t i = 0; i < self->entries.count; i++) {
        const struct polls_entry *e = &self->entries.at[i];
        if (!isfinite(e->next_ms))
            continue;
        struct f64_due_pair pair = {e->next_ms, {.kind = DUE_POLL, .poll = i}};
        if (!best.some || polls_due_order(&pair, &best.value) < 0)
            best = (struct f64_due_pair_option){true, pair};
    }
    return best;
}

// polls.rs:188-206
struct size_option polls_samples_step(struct polls_samples *self, size_t index, const struct plan *plan,
                                      double now_ms, double nominal, bool live, double cutoff) {
    if (index >= self->entries.count)
        return (struct size_option){};
    struct polls_entry *entry = &self->entries.at[index];
    entry->seq += 1;
    struct plan_value_option value = polls_build_value(plan, entry->ty, now_ms, entry->marker, entry->seq);
    if (!value.some)
        return (struct size_option){};
    entry->value = value.value;
    entry->next_ms =
        live ? polls_beat_after(nominal, entry->period, fmax(now_ms, cutoff)) : nominal + entry->period;
    return (struct size_option){true, entry->resource};
}

// polls.rs:208-212
void polls_samples_reschedule_live(struct polls_samples *self, size_t index, double nominal, double done,
                                   double cutoff) {
    if (index < self->entries.count) {
        struct polls_entry *entry = &self->entries.at[index];
        entry->next_ms = polls_beat_after(nominal, entry->period, fmax(done, cutoff));
    }
}
