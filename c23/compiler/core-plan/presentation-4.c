// engine/core-plan/src/presentation.rs
#include "core-plan.h"

// presentation.rs:670-672
bool presentation_has_grouped_rows(const struct plan *plan) {
    EACH (b, plan->bindings)
        if (presentation_grouped_row(*b))
            return true;
    return false;
}
