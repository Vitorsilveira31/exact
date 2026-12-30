// engine/core-engine/src/drag.rs
#include "core-engine.h"

// drag.rs:18-20
bool drag_owner_equal(const struct drag_owner *self, const struct drag_owner *other) {
    return self->value == other->value;
}
