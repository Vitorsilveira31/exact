#ifndef EXACT_SURFACE_VECTOR_SWARM_SAVE_H
#define EXACT_SURFACE_VECTOR_SWARM_SAVE_H
#include "sim.h"
#include "../hosted/envelope.h"

// The host supplies the wall times, origin, focus and pending queue.
// The caller owns the returned envelope. Restored sections borrow it.
bool vector_swarm_save(const struct vector_swarm *sim, uint64_t tick, const struct hosted_save *save,
                       uint8_t **out, size_t *len);
bool vector_swarm_restore(struct vector_swarm *sim, uint64_t *tick, struct hosted_save *save,
                          const uint8_t *bytes, size_t len);

#ifdef __wasm__
// The Web worker owns pending input and saves a bare EXACT3GS simulation.
bool swarm_sim_save(const struct vector_swarm *sim, uint64_t tick, struct hosted_section pending,
                    uint8_t **out, size_t *len);
bool swarm_sim_restore(struct vector_swarm *sim, uint64_t *tick, struct hosted_section *pending,
                       const uint8_t *bytes, size_t len);
uint64_t swarm_sim_hash(const struct vector_swarm *sim, uint64_t tick, struct hosted_section pending,
                        struct hosted_section moves, struct hosted_section anchors);
#endif
#endif
