// kernel/schema/src/metrics.rs
#include "schema.h"

// metrics.rs:29-30, 36-53
// Group style rows by name length. Each link is a one-based row index, with
// zero marking the end. A collision only adds an exact comparison.
const struct metrics_style_index STYLE_INDEX = {
    .first = {{0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  12, 0, 4, 3, 13, 66, 0, 71, 84, 83, 95, 77,
               78, 79, 87, 93, 96, 94, 91, 42, 34, 88, 30, 0, 0, 0, 0,  0,  0, 0,  0,  0,  0,  0,
               0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0, 0,  0,  0, 0,  0,  0}},
    .next = {{0,  0,  0,  0,  0,  5,  6,  7,  1,  0,  0,  0,  0,  9,  0,  8,  16, 14, 15, 0,  0,  18, 19,
              10, 21, 0,  23, 25, 2,  0,  20, 26, 0,  0,  0,  27, 35, 28, 29, 32, 39, 40, 36, 43, 24, 22,
              45, 0,  44, 0,  50, 48, 49, 38, 54, 52, 47, 57, 31, 55, 17, 51, 46, 62, 58, 11, 61, 37, 33,
              69, 67, 63, 72, 65, 56, 53, 74, 59, 64, 68, 80, 76, 82, 75, 60, 85, 81, 0,  86, 0,  90, 41,
              89, 70, 73, 92, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
              0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
              0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
              0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
              0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
              0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
              0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0}},
};

// metrics.rs:91-100
struct f32_option metrics_length_in(size_t index, enum metrics_column column, float em, float rem) {
    if (index >= GENERATED_METRICS.count)
        UNREACHABLE("index out of bounds");
    struct metric_value value = metrics_value(&GENERATED_METRICS.at[index], column);
    switch (value.kind) {
    case METRIC_VALUE_NUMBER:
        return (struct f32_option){true, (float)value.number};
    case METRIC_VALUE_EM:
        return (struct f32_option){true, (float)value.em * em};
    case METRIC_VALUE_REM:
        return (struct f32_option){true, (float)value.rem * rem};
    case METRIC_VALUE_TEXT:
        return (struct f32_option){};
    }
    UNREACHABLE("metric value");
}

// metrics.rs:114-123
size_t metrics_column_index(enum metrics_column column) {
    switch (column) {
    case METRICS_COLUMN_WEB:
    case METRICS_COLUMN_MATERIAL:
    case METRICS_COLUMN_TERMINAL:
        return 0;
    case METRICS_COLUMN_IOS:
        return 1;
    case METRICS_COLUMN_MAC:
        return 2;
    case METRICS_COLUMN_NEUTRAL:
        return 3;
    }
    UNREACHABLE("metric column");
}

// metrics.rs:171-173
const struct color_role *metrics_role_of(uint8_t id) {
    if (id >= GENERATED_COLOR_ROLES.count)
        return nullptr;
    return &GENERATED_COLOR_ROLES.at[id];
}
