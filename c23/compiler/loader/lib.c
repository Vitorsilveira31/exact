// loader/src/lib.rs
#include "../core-engine/core-engine.h"

// lib.rs:42-46
struct loader_loader_data_capability loader_loader_data_capability_new(size_t body_ceiling) {
    return (struct loader_loader_data_capability){core_state_data_capability_new(body_ceiling)};
}

// lib.rs:55-57
enum verdict loader_loader_data_capability_complete(struct loader_loader_data_capability *self,
                                                    const struct exchange *exchange, struct api_reply reply,
                                                    uint64_t now) {
    return core_state_data_capability_complete(&self->state, exchange, reply, now);
}

// lib.rs:64-66
void loader_loader_data_capability_close(struct loader_loader_data_capability *self) {
    core_state_data_capability_close(&self->state);
}

// lib.rs:86-88
void loader_loader_data_capability_drop(struct loader_loader_data_capability *self) {
    loader_loader_data_capability_close(self);
}
