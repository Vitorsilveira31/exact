// plan/src/code_pool.rs
#include "plan.h"

// code_pool.rs:258-264
bool plan_is_code_paged(const struct plan *self) {
    // The code is one flat list in this translation: there is no paged storage.
    (void)self;
    return false;
}
