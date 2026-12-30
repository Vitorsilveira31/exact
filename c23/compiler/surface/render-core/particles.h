#ifndef EXACT_GAME_PARTICLES_H
#define EXACT_GAME_PARTICLES_H
#include "render-3d.h"

// Prepare uploads the two pose samples before the HDR pass. Draw runs inside the pass.
const char *game_particles(struct game_frame *frame, const struct game_3d_scene *scene, bool fresh,
                           uint32_t core_layout, uint32_t globals, bool prepare, float phase);

// The transparent model pass can interleave its geometry with prepared emitters.
uint32_t game_particle_depth(const struct game_3d_scene *scene, uint32_t i, float phase);
bool game_particle_draw(struct game_frame *frame, const struct game_3d_scene *scene, uint32_t i);
#endif
