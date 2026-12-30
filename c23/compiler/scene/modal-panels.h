#ifndef EXACT_SCENE_MODAL_PANELS_H
#define EXACT_SCENE_MODAL_PANELS_H
#include "scene.h"

#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
bool snapshot_snapshot_set_modal_panels(struct snapshot_snapshot *self, struct u32_u32_pair_list panels);
#endif
#endif
