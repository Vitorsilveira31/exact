// engine/core-layout/src/spacing.rs
#include "core-layout.h"

#if EXACT_APPLE && EXACT_HOST_APPKIT
// spacing.rs:159-166
void core_layout_driver_mark_all_spacing(struct core_layout_driver *self) {
    if (!self->spacing)
        return;
    EACH (pair, layout_pages_pages_node_meta_box_iter(&self->nodes)) {
        const struct node_meta *meta = pair->second;
        if (!computed_style_system_gap(meta->style) || !meta->key.some)
            continue;
        struct slot_id_option slot =
            layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(meta->key.value));
        if (slot.some)
            slot_id_set_add(&self->spacing->stale, slot.value);
    }
}
#endif
