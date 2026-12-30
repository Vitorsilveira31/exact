// plan/src/code_pool.rs
#include "plan.h"

// code_pool.rs:223-225
struct u8_list plan_code_bytes(const struct plan *self) {
    return self->code;
}

// code_pool.rs:228-230
struct u8_list *plan_code_mut(struct plan *self) {
    return &self->code;
}

// code_pool.rs:233-235
void plan_replace_code(struct plan *self, struct u8_list bytes) {
    self->code = bytes;
}

// code_pool.rs:238-240
struct u8_list plan_code_at(const struct plan *self, struct plan_code c) {
    if ((size_t)c.offset + c.len > self->code.count)
        UNREACHABLE("validated code range");
    return SUBLIST(self->code, c.offset, c.offset + c.len);
}

// code_pool.rs:243-245
size_t plan_code_len(const struct plan *self) {
    return self->code.count;
}
