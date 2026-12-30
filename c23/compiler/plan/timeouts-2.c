// plan/src/timeouts.rs
#include "plan.h"

// timeouts.rs:9-18
bool plan_has_timeouts(const struct plan *self) {
    return self->timeouts.count != 0;
}

// timeouts.rs:35-40
struct u32_option plan_timeout_named(const struct plan *self, struct slice source) {
    if (!plan_has_timeouts(self))
        return (struct u32_option){};
    const struct fetches_row *row = plan_fetch_named(self, source);
    if (!row)
        return (struct u32_option){};
    return plan_request_timeout(self, row->source);
}
