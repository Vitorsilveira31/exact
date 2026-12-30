// engine/core/src/scene_delta_host.rs
#include "core.h"

#if EXACT_TIER2_TEXT
// scene_delta_host.rs:28-32
void host_publication_force_whole_projection(struct host_publication *self) {
    self->offset_only = false;
    self->dirty = true;
    self->force_whole = true;
}
#endif
