// motion/src/engine/first_frame.rs
#include "../motion.h"

// first_frame.rs:17-19
double engine_sample_time(const struct engine *self) {
    return fmax(self->now, self->shown);
}
