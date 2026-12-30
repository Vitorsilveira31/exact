// canvas/src/context/image.rs
#include "../canvas.h"

// image.rs:332-334
bool canvas_pattern_equal(const struct canvas_pattern *self, const struct canvas_pattern *other) {
    return self->id == other->id && self->inner == other->inner;
}
