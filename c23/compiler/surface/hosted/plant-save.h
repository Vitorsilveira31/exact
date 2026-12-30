// game/fixtures/plant-life/src/contract_hud.rs and game/hosted/src/envelope.rs
#ifndef COMPILER_SURFACE_HOSTED_PLANT_SAVE_H
#define COMPILER_SURFACE_HOSTED_PLANT_SAVE_H
#include "../plant-life/plant-life.h"
#include "envelope.h"

// A browser stores the simulation alone. The native hosts wrap it with settings and timing.
struct plant_sim_input {
    struct hosted_section pending;
    enum plant_placement placement;
    bool paused;
    // Hash input sorts moves and anchors separately. Save input includes both in pending.
    struct hosted_section moves, anchor;
};

bool plant_sim_save(const struct plant_world *world, struct plant_sim_input input,
                    uint8_t **out, size_t *len);
struct plant_world *plant_sim_restore(struct plant_runtime host, struct hosted_section data,
                                      struct plant_sim_input *input);
uint64_t plant_sim_hash(const struct plant_world *world, struct plant_sim_input input);

bool plant_save(const struct plant_world *world, uint64_t since, uint64_t returning,
                uint8_t least_origin, bool focused, const uint8_t *queue, size_t queue_len,
                struct hosted_section pending, uint8_t **out, size_t *len);
// The queue and input borrow from the envelope. A failed mount keeps the original save.
struct plant_world *plant_restore(struct plant_runtime host, const uint8_t *bytes, size_t len,
                                  uint64_t *since, uint64_t *returning, uint8_t *least_origin,
                                  bool *focused, const uint8_t **queue, size_t *queue_len,
                                  struct hosted_section *pending);
#endif
