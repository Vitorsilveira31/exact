// plan/src/timeouts.rs
#include "plan.h"


// timeouts.rs:21-32
// The most milliseconds one request of `source` may take.
struct u32_option plan_request_timeout(const struct plan *self, uint32_t source) {
    EACH (row, self->timeouts)
        if (row->source == source)
            return (struct u32_option){true, row->ms};
    return (struct u32_option){};
}

// timeouts.rs:43-56
bool plan_validate_timeouts(const struct plan *self, struct plan_error *error) {
    uint32_t fetch = 0;
    for (uint32_t i = 0; i < self->timeouts.count; i++) {
        const struct timeouts_row *row = &self->timeouts.at[i];
        // Both tables are in source order, so one pass also refuses a repeated row.
        bool found = false;
        while (row->ms && !found && fetch < self->fetches.count)
            found = self->fetches.at[fetch++].source == row->source;
        if (row->ms == 0 || !found) {
            *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                         .bad_reference = {TEXT("timeouts"), i, TEXT("source or ms")}};
            return false;
        }
    }
    return true;
}

// timeouts.rs:62-70
void plan_builder_timeout(struct plan_builder *self, uint32_t source, uint32_t ms) {
    PUSH(&self->plan.timeouts, {source, ms});
}
