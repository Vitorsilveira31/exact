// data/seam/src/retirement.rs
#include "seam.h"

// retirement.rs:28-30
bool module_instance_equal(const struct module_instance *self, const struct module_instance *other) {
    return self->value == other->value;
}
