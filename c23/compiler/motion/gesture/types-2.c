// motion/src/gesture/types.rs
#include "../motion.h"

// types.rs:115-117
struct gesture_error gesture_error_from_engine_error(struct engine_error value) {
    return (struct gesture_error){GESTURE_ERROR_ENGINE_REFUSED, {.engine_refused = value}};
}

// types.rs:145-150
struct edge_distances edge_distances_default(void) {
    return (struct edge_distances){.leading = INFINITY, .trailing = INFINITY};
}

// types.rs:172-181
struct pointer_sample pointer_sample_new(uint32_t pointer_id, enum pointer_phase phase, double x, double y,
                                         double time_s) {
    return (struct pointer_sample){
        .pointer_id = pointer_id,
        .phase = phase,
        .x = x,
        .y = y,
        .time_s = time_s,
        .edge = edge_distances_default(),
    };
}
