// scene/src/producer.rs
#include "scene.h"

#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
// producer.rs:77-79
void producer_inherit_modal_panels(struct producer *self, const struct snapshot_snapshot *shown) {
    self->walked.modal_panels = u32_u32_pair_list_clone(shown->modal_panels);
}
#endif
