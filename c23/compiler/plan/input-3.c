// plan/src/input.rs
#include "plan.h"

// input.rs:72-80
bool plan_input_for_page_target(struct plan_input self, struct slice target, struct plan_input *out,
                                struct slice *error) {
    if (plan_needs_page_target(self.plan)) {
        OWN(&self.plan, plan_clone(self.plan));
        TRY(plan_bind_page_target(self.plan, target, error));
        self.digest = (struct u128_option){};
    } else {
        TRY(plan_check_page_target(self.plan, target, error));
    }
    *out = self;
    return true;
}
