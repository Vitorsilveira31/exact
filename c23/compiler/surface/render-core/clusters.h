// game/3d/src/{clusters,lamps}.rs
#ifndef EXACT_GAME_CLUSTERS_H
#define EXACT_GAME_CLUSTERS_H
#include <stdint.h>

struct game_3d_scene;
enum {
    GAME_GRID_BYTES = 160 + 16 * 16 * 9 * 24,
    GAME_LAMP_BYTES = 256 * 64,
};

// Both buffers start clear. The camera and light positions are at the frame phase.
bool game_clusters(const struct game_3d_scene *scene, float aspect, uint32_t *grid, float *lamps);
#endif
