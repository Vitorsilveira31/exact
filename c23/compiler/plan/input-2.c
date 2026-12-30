// plan/src/input.rs
#include "plan.h"

// input.rs:83-85
struct plan *plan_input_plan(const struct plan_input *self) {
    return self->plan;
}

// input.rs:88-90
struct plan_view plan_input_view(const struct plan_input *self) {
    return (struct plan_view){self->plan, self->digest};
}

// input.rs:94-96
struct plan *plan_input_into_plan(struct plan_input self) {
    return self.plan;
}

// input.rs:98-100
struct plan_input plan_input_into_input(struct plan_input self) {
    return self;
}
