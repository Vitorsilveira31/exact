// plan/src/dials.rs
#include "plan.h"

// dials.rs:7-12
bool plan_has_dials(const struct plan *self) {
    return self->dials.count != 0;
}

// dials.rs:15-27
struct f64_option plan_dial_default(const struct plan *self, struct slice name) {
    for (size_t i = 0; i < self->dials.count; i++) {
        const struct dials_row *d = &self->dials.at[i];
        if (slice_equal(plan_str(self, d->name), name))
            return (struct f64_option){true, d->initial};
    }
    return (struct f64_option){};
}
