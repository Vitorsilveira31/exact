// game/fixtures/vector-swarm/src/overlay.rs
#ifndef EXACT_SURFACE_VECTOR_SWARM_DRONES_H
#define EXACT_SURFACE_VECTOR_SWARM_DRONES_H
#include "../device.h"
#include "sim.h"

// Fresh selects the first frame in a device generation. The host chooses indirect draws
// only when its device advertises INDIRECT_FIRST_INSTANCE.
bool vector_swarm_draw_drones(struct game_frame *frame, const struct vector_swarm *sim, bool fresh,
                              bool indirect, uint32_t *alive);
#endif
