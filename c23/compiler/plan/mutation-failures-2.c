// plan/src/mutation_failures.rs
#include "plan.h"

// mutation_failures.rs:16-21
bool plan_reads_local_failure(const struct plan *self) {
    for (size_t i = 0; i < self->mutations.count; i++) {
        struct u32_x2_option status = plan_mutation_status(self, i);
        if (status.some
            && slice_starts(plan_str(self, plan_slot(self, status.value.at[1])->name), TEXT("@failure:")))
            return true;
    }
    return false;
}

// mutation_failures.rs:235-239
bool plan_handles_failures(const struct plan *self) {
    // is_reply_row, mutation_failures.rs:241-244, written out here: mutation_failures.c keeps it static.
    for (size_t i = 0; i < self->mutation_failures.count; i++) {
        const struct mutation_failures_row *row = &self->mutation_failures.at[i];
        const struct mutations_row *mutation = plan_mutation(self, row->mutation);
        bool reply = plan_receives_replies(self, row->mutation) && mutation->then.some
                     && mutation->then.value == row->action;
        if (!reply)
            return true;
    }
    return false;
}
