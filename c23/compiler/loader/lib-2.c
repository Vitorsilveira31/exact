// loader/src/lib.rs
#include "../core-engine/core-engine.h"

// lib.rs:59-62
const struct data_capability *loader_loader_data_capability_asker(
    const struct loader_loader_data_capability *self, const struct exchange *exchange) {
    struct wire_group_data_capability *group =
        u64_wire_group_data_capability_map_get(self->state.groups, exchange->id);
    if (!group)
        return nullptr;
    struct waiter_data_capability *waiter = FIRST(group->waiters);
    return waiter ? &waiter->capability : nullptr;
}
