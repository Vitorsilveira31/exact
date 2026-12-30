#ifndef EXACT_CORE_ENGINE_REVISION_NAMES_H
#define EXACT_CORE_ENGINE_REVISION_NAMES_H
#include "core-engine.h"

struct slice_option core_engine_core_engine_test_identifier(struct core_engine_core_engine *self,
                                                            uint32_t node);
bool core_engine_core_engine_take_revision_with_test_ids(
    struct core_engine_core_engine *self, struct slice_option (*previous)(void *context, uint32_t),
    void *context, struct scene_revision_u32_list_pair_option *out, struct slice *error);
#endif
