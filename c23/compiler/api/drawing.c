// engine/api/src/drawing.rs
#include "api.h"

// drawing.rs:62-64
bool draw_stamp_equal(const struct draw_stamp *self, const struct draw_stamp *other) {
    return self->value == other->value;
}
