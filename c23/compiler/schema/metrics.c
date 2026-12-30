// kernel/schema/src/metrics.rs
#include "schema.h"

enum : size_t { STYLE_INDEX_BUCKETS = 64 };

// metrics.rs:29-30, 36-53
// Group style rows by name length. Each link is a one-based row index, with
// zero marking the end. A collision only adds an exact comparison.
static struct metrics_style_index metrics_style_index_build(void) {
    struct metrics_style_index index = {};
    if (GENERATED_METRICS.count > sizeof index.next.at / sizeof index.next.at[0])
        UNREACHABLE("metric table is larger than its style index");
    for (uint32_t i = 0; i < GENERATED_METRICS.count; i++) {
        const struct metric *row = &GENERATED_METRICS.at[i];
        if (row->kind == METRIC_KIND_STYLE) {
            size_t bucket = row->name.length % STYLE_INDEX_BUCKETS;
            index.next.at[i] = index.first.at[bucket];
            index.first.at[bucket] = (uint16_t)(i + 1);
        }
    }
    return index;
}

static const struct metrics_style_index *metrics_style_index_get(void) {
    static thread_local struct metrics_style_index index;
    static thread_local bool built;
    if (!built) {
        index = metrics_style_index_build();
        built = true;
    }
    return &index;
}

// metrics.rs:62-74
const struct metric *metrics_named(struct slice text) {
    struct slice name = {};
    if (!slice_strip_prefix(text, TEXT("-exact-"), &name))
        return nullptr;
    const struct metrics_style_index *index = metrics_style_index_get();
    uint16_t link = index->first.at[name.length % STYLE_INDEX_BUCKETS];
    while (link != 0) {
        size_t i = link - 1;
        const struct metric *row = &GENERATED_METRICS.at[i];
        if (slice_equal(row->name, name))
            return row;
        link = index->next.at[i];
    }
    return nullptr;
}

// metrics.rs:77-86
struct metric_value metrics_value(const struct metric *metric, enum metrics_column column) {
    switch (column) {
    case METRICS_COLUMN_WEB:
        return metric->web;
    case METRICS_COLUMN_IOS:
        return metric->ios;
    case METRICS_COLUMN_MAC:
        return metric->macos;
    case METRICS_COLUMN_NEUTRAL:
        return metric->neutral;
    case METRICS_COLUMN_MATERIAL:
        return metric->material;
    case METRICS_COLUMN_TERMINAL:
        return metric->terminal;
    }
    UNREACHABLE("metric column");
}

// metrics.rs:134-138
float metrics_text_style_size(uint8_t id, float root) {
    if (id >= TEXT_STYLES.count)
        return root;
    return metrics_ramp(TEXT_STYLES.at[id].sizes, root);
}

// metrics.rs:143-156
float metrics_ramp(struct f32_list sizes, float root) {
    const struct f32_list bodies = TEXT_STYLE_BODIES;
    size_t last = bodies.count - 1;
    if (root <= bodies.at[0])
        return sizes.at[0] * root / bodies.at[0];
    if (root >= bodies.at[last])
        return sizes.at[last] * root / bodies.at[last];
    size_t i = last;
    for (size_t j = 0; j < bodies.count; j++) {
        if (bodies.at[j] >= root) {
            i = j;
            break;
        }
    }
    float b0 = bodies.at[i - 1];
    float b1 = bodies.at[i];
    float t = (root - b0) / (b1 - b0);
    return sizes.at[i - 1] + (sizes.at[i] - sizes.at[i - 1]) * t;
}
