// engine/core-layout/src/lib.rs
#include "core-layout.h"

// lib.rs:138-140
struct live_job_simple_tree_layout_releases *driver_job_deref_mut(struct driver_job *self) {
    if (!self->value.some)
        UNREACHABLE("open layout session");
    return &self->value.value;
}

#if EXACT_HOST_APPKIT && (!EXACT_CORE_PRODUCT || EXACT_CANVAS_IMAGES)
// lib.rs:1220-1222
bool core_layout_driver_button_symbol_missing(struct core_layout_driver *self, struct slot_id id) {
    const struct f32_f32_pair *size = slot_id_f32_f32_pair_map_get(self->intrinsic, id);
    return size && size->first == 0 && size->second == 0;
}
#endif
