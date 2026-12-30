// engine/scroll-placement/src/lib.rs
#include "scroll-placement.h"

enum : uint16_t { F_PINNED = 8 };

// lib.rs:261-263
bool planner_pinned(const struct planner *self) {
    return planner_has(self, F_PINNED);
}
