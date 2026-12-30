// plan/src/builder/functions.rs
#include "../plan.h"

// functions.rs:6-9
uint32_t plan_builder_function(struct plan_builder *self, uint16_t arity, struct plan_code body) {
    struct functions_row row = {.arity = arity, .body = body};
    PUSH(&self->plan.functions, row);
    return self->plan.functions.count - 1;
}

// functions.rs:13-18
void plan_builder_count_scalars(struct plan_builder *self, struct asm_ *asm_) {
    if (!self->plan.scalar_counts.count)
        PUSH(&self->plan.scalar_counts, (struct scalar_counts_row){});
    asm__simple(asm_, OPCODE_COUNT_SCALARS);
}
