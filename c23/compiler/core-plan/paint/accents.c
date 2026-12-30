// engine/core-plan/src/paint/accents.rs
#include "../core-plan.h"

// accents.rs:22-33
// Links that keep the roles that follow `accent-color` for the engine to resolve.
struct paint_unit paint_unit_with_accent_roles(
    struct paint_unit self, struct u32_x2_accent_use_pair_option (*pairs)(const struct plan *, uint8_t)) {
    self.accents = pairs;
    return self;
}

// accents.rs:46-48
// Present exactly when the links keep such roles.
struct accent_pair_reader core_plan_links_accent_pairs(const struct core_plan_links *self) {
    if (!self->styles || !self->styles->paint)
        return (struct accent_pair_reader){};
    return (struct accent_pair_reader){self->styles->paint->accents};
}
