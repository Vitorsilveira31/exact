// canvas/src/context.rs
#include "canvas.h"

// context.rs:485-487
bool canvas_gradient_equal(const struct canvas_gradient *self, const struct canvas_gradient *other) {
    return self->id == other->id && self->inner == other->inner;
}
