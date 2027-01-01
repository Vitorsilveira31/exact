// engine/core-engine/src/development/mounts.rs
#ifndef EXACT_CORE_ENGINE_DEVELOPMENT_MOUNTS_H
#define EXACT_CORE_ENGINE_DEVELOPMENT_MOUNTS_H
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
// A stable mount address in the admitted plan. `use_id` is absent for a direct
// declaration; keys distinguish repeated keyed instances of the same use.
struct development_mount {
    uint32_t site;
    bool has_use_id;
    uint32_t use_id;
    struct slice_list keys;
};
LIST(development_mount_list, struct development_mount);

bool development_mounts_read(struct core_engine_core_engine *engine,
                             struct development_mount_list *out, struct slice *error);
bool development_mount_equal(const struct development_mount *a,
                             const struct development_mount *b);
int development_mount_compare(const struct development_mount *a,
                              const struct development_mount *b);
#endif
#endif
