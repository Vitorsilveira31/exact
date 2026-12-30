// plan/src/input.rs. The reader borrows strings and both pools from the input.
#ifndef EXACT_PLAN_DECODE_H
#define EXACT_PLAN_DECODE_H
#include "format.h"

// The caller guarantees that the bytes stay immutable for the lifetime of the plan.
static inline bool plan_input_decode_bundled(struct u8_list bytes, unsigned __int128 tables,
                                             struct plan_input *out, struct slice *error) {
    struct plan *plan = NEW(struct plan);
    struct plan_error refusal = {};
    if (!plan_decode_admitted(bytes, tables, plan, &refusal)) {
        *error = plan_error_text(&refusal);
        return false;
    }
    *out = (struct plan_input){plan, {true, tables}};
    return true;
}

static inline bool plan_input_decode(struct u8_list bytes, unsigned __int128 tables,
                                     struct plan_input *out, struct slice *error) {
    return plan_input_decode_bundled(COPY(bytes), tables, out, error);
}
#endif
