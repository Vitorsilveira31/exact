// engine/core-engine/src/input/controls.rs
#include "../picker-bounds.h"

enum : int64_t { DAY = 1440 };
#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
static const struct generated_prop_id_u32_u32_triple BOUNDS_1[] = {{GENERATED_PROP_ID_MIN, 3, 10},
                                                                   {GENERATED_PROP_ID_MAX, 4, 21}};
static const struct generated_prop_id_u32_u32_triple_list BOUNDS = {(void *)BOUNDS_1, 2, 0};
#endif

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
// Rust's `as i64` from a float: NaN is 0 and the value saturates at the ends of the range.
static int64_t controls_as_i64(float x) {
    if (isnan(x))
        return 0;
    if (x >= 9223372036854775808.0f)
        return INT64_MAX;
    if (x <= -9223372036854775808.0f)
        return INT64_MIN;
    return (int64_t)x;
}

// controls.rs:330-343
static struct i64_option controls_read_bound(enum scene_kind kind, struct form_control row,
                                             enum generated_prop_id id) {
    if (id == GENERATED_PROP_ID_STEP) {
        if (row.step == 0.)
            return (struct i64_option){};
        return (struct i64_option){true, controls_as_i64(row.step)};
    }
    const struct generated_prop_id_u32_u32_triple *bound = nullptr;
    for (uint32_t i = 0; i < BOUNDS.count && !bound; i++)
        if (BOUNDS.at[i].first == id)
            bound = &BOUNDS.at[i];
    if (!bound)
        return (struct i64_option){};
    int64_t units = controls_as_i64(id == GENERATED_PROP_ID_MIN ? row.min : row.max);
    if ((row.flags & (1u << bound->second)) == 0)
        return (struct i64_option){};
    if (kind == SCENE_KIND_DATE_TIME_LOCAL)
        return (struct i64_option){true, units * DAY + (int64_t)((row.flags >> bound->third) & 0x7ff)};
    return (struct i64_option){true, units};
}
#endif

#if EXACT_NATIVE && EXACT_DATE_INPUT
// controls.rs:708-710
// The `min`, `max` and `step` of a displayed picker, in its kind's unit.
struct i64_option_x3 core_engine_core_engine_picker_bounds(enum scene_kind kind, struct form_control row) {
    return (struct i64_option_x3){{controls_read_bound(kind, row, GENERATED_PROP_ID_MIN),
                                   controls_read_bound(kind, row, GENERATED_PROP_ID_MAX),
                                   controls_read_bound(kind, row, GENERATED_PROP_ID_STEP)}};
}
#endif
