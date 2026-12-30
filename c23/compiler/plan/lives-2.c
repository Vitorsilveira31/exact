// plan/src/lives.rs
#include "plan.h"

// lives.rs:7-16
bool plan_has_live_sources(const struct plan *self) {
    return self->lives.count > 0;
}
