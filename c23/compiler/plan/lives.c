// plan/src/lives.rs
#include "plan.h"


// lives.rs:19-29
// Whether source `source` is `live`.
bool plan_is_live(const struct plan *self, uint32_t source) {
    EACH (row, self->lives) {
        if (row->source == source)
            return true;
    }
    return false;
}

// lives.rs:32-45
bool plan_validate_lives(const struct plan *self, struct plan_error *error) {
    // Both tables are in source order, so one pass also refuses a repeated row.
    uint32_t next_fetch = 0;
    for (uint32_t i = 0; i < self->lives.count; i++) {
        bool found = false;
        while (!found && next_fetch < self->fetches.count)
            found = self->fetches.at[next_fetch++].source == self->lives.at[i].source;
        if (!found) {
            *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                         .bad_reference = {TEXT("lives"), i, TEXT("source")}};
            return false;
        }
    }
    return true;
}
