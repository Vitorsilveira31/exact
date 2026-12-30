// plan/src/builder/visit_inputs.rs
#include "../plan.h"

// visit_inputs.rs:5-11
void plan_builder_visit_input(struct plan_builder *self, uint32_t resource, uint32_t slot,
                              bool initial_only) {
    struct visit_inputs_row row = {.resource = resource, .slot = slot, .initial_only = initial_only};
    PUSH(&self->plan.visit_inputs, row);
}
