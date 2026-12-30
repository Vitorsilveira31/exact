// forma/src/trace.rs
#include "forma.h"

// Whether a check on this thread records [`crate::Checked::by_tuple`]; `traced` sets it for its call.
// trace.rs:4-8
static thread_local bool TRACED;

// trace.rs:14-23
struct folding_option trace_traced(struct folding_option (*f)(void *context), void *context) {
    bool saved = TRACED;
    TRACED = true;
    struct folding_option result = f(context);
    TRACED = saved;
    return result;
}

// trace.rs:26-28
bool trace_on(void) {
    return TRACED;
}
