// plan/src/bytes.rs
#include "plan.h"

// bytes.rs:173-176
enum route_param_kind sticky_fail_route_param_kind(struct sticky *self, struct plan_error error,
                                                   enum route_param_kind placeholder) {
    if (!self->error.some)
        self->error = (struct plan_error_option){true, error};
    return placeholder;
}
