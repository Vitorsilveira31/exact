// plan/src/value.rs
#include "plan.h"

// value.rs:894-896
bool plan_root_settings_required(const struct plan *self) {
    for (uint32_t i = 0; i < self->slots.count; i++)
        if (self->slots.at[i].persist && !self->slots.at[i].owner.some)
            return true;
    return plan_chooses_locale(self);
}
