// motion/src/velocity.rs
#include "motion.h"

enum : size_t { CAPACITY = 16 };

// velocity.rs:26-28
struct velocity_tracker velocity_tracker_new(void) {
    return (struct velocity_tracker){};
}

// velocity.rs:31-34
void velocity_tracker_reset(struct velocity_tracker *self) {
    self->samples.count = 0;
    self->head = 0;
}

// velocity.rs:38-64
void velocity_tracker_push(struct velocity_tracker *self, double time, struct motion_property_value value) {
    if (!isfinite(time) || !motion_property_value_is_finite(value))
        return;
    uint32_t len = self->samples.count;
    if (len > 0) {
        size_t last_idx = (self->head + len - 1) & (CAPACITY - 1);
        struct f64_f64_f64_triple *last = &self->samples.at[last_idx];
        if (time < last->first)
            return;
        if (last->first == time) {
            last->second = value.x;
            last->third = value.y;
            return;
        }
    }
    if (len == CAPACITY) {
        self->samples.at[self->head] = (struct f64_f64_f64_triple){time, value.x, value.y};
        self->head = (self->head + 1) & (CAPACITY - 1);
    } else {
        if (len == 4 && self->samples.room < CAPACITY)
            list_grow((void **)&self->samples.at, &self->samples.room, self->samples.count,
                      (uint32_t)(CAPACITY - len), sizeof *self->samples.at);
        PUSH(&self->samples, {time, value.x, value.y});
    }
}
