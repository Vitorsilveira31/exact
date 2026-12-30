#pragma once
#include "../layout.h"

static inline struct shaped_run_shared_shape_failure_result layout_shape_sync(
    struct shaper *shaper, const struct shape_input *input) {
    if (!shaper)
        return (struct shaped_run_shared_shape_failure_result){.error = SHAPE_FAILURE_UNAVAILABLE};
    struct shape_request req = shape_input_request(input);
    if (shape_request_is_valid(&req)) {
        struct shaped_run run = shaper->shape(shaper->self, &req);
        if (shape_request_accepts(&req, &run))
            return (struct shaped_run_shared_shape_failure_result){.ok = true, .value = BOX(run)};
    }
    return (struct shaped_run_shared_shape_failure_result){.error = SHAPE_FAILURE_INVALID_REPLY};
}
