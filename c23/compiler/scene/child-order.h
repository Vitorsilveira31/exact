#ifndef EXACT_SCENE_CHILD_ORDER_H
#define EXACT_SCENE_CHILD_ORDER_H
#include "scene.h"

struct i64_u32_pair_list_option snapshot_snapshot_rank_children(
    const struct snapshot_snapshot *self, struct u32_list children,
    struct i64_u32_pair_x16 *inline_, struct i64_u32_pair_list *spill);
#endif
