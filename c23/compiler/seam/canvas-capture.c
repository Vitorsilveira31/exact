// data/seam/src/canvas_capture.rs
#include "seam.h"

// canvas_capture.rs:184-186
bool capture_job_equal(const struct capture_job *self, const struct capture_job *other) {
    return self->first == other->first;
}
