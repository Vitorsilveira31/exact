// scene/src/producer.rs
#ifndef COMPILER_SCENE_COMPARED_H
#define COMPILER_SCENE_COMPARED_H
#include "scene.h"

struct scene_item_ref_list_removal_list_pair producer_diff_items_placed(const struct scene_tables *last,
                                                                        const struct scene_tables *tables);
#if !EXACT_NATIVE
bool scene_revision_compared(struct scene_header header, const struct scene_tables *last,
                             const struct scene_tables *tables, struct scene_revision_option *out,
                             struct slice *error);
#endif
#endif
