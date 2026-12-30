// plan/src/sources.rs
#include "plan.h"

// sources.rs:26-31
bool plan_is_text_range(const struct plan *self, uint32_t id) {
    const struct types_row *ty = plan_type(self, id);
    if (!slice_equal(plan_str(self, ty->name), TEXT_RANGE))
        return false;
    if (!ty->fields.len)
        return false;
    const struct fields_row *last = plan_field(self, ty->fields.start + ty->fields.len - 1);
    return slice_equal(plan_str(self, last->name), TEXT_RANGE_TEXT);
}
