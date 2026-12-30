// kernel/schema/src/lib.rs
#include "schema.h"

// lib.rs:34-38
bool widget_aria_accepts_number(const struct widget_aria *self, double n) {
    if (!self->min.some)
        return false;
    return fmod(n, 1.0) == 0.0 && (double)self->min.value <= n && n <= (double)INT32_MAX;
}
