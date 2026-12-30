// engine/core-engine/src/input/delivery.rs
#include "../scroll-input.h"

// delivery.rs:148-150
// Live views renewed in place by row rebinding since the previous read. The incremental core
// retires and creates row slots rather than rebinding in place.
struct u32_list core_engine_core_engine_take_renewed_views(struct core_engine_core_engine *self) {
    (void)self;
    return (struct u32_list){};
}

#if EXACT_NATIVE
// delivery.rs:153-155
void core_engine_core_engine_install_field_policy(struct core_engine_core_engine *self) {
    self->view.sites.field_policy = true;
}
#endif

#if EXACT_NATIVE
// delivery.rs:158-160
void core_engine_core_engine_install_field_submit(struct core_engine_core_engine *self) {
    self->view.sites.submit = true;
}
#endif

#if EXACT_NATIVE
// delivery.rs:163-165
void core_engine_core_engine_install_key_receiver(struct core_engine_core_engine *self) {
    self->view.key_receiver_installed = true;
}
#endif

#if EXACT_NATIVE
// delivery.rs:168-170
void core_engine_core_engine_install_hover_receiver(struct core_engine_core_engine *self) {
    self->view.sites.hover = true;
}
#endif

#if EXACT_NATIVE
// delivery.rs:173-173
void core_engine_core_engine_install_gesture_receiver(struct core_engine_core_engine *self) {
    (void)self;
}
#endif

#if EXACT_NATIVE
// delivery.rs:194-200
bool core_engine_core_engine_live_alert_target(struct core_engine_core_engine *self,
                                               struct scene_target target) {
    const struct scene_item *item = snapshot_snapshot_item(producer_snapshot(&self->view.scene), target.node);
    return item && item->node.generation == target.generation;
}
#endif
