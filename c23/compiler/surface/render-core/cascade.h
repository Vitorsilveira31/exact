// game/3d/src/cascade.rs
#ifndef EXACT_GAME_CASCADE_H
#define EXACT_GAME_CASCADE_H
struct game_3d_scene;
bool game_cascade_splits(float near_plane, float ends[4]);
bool game_cascades(const struct game_3d_scene *scene, float aspect, float matrices[2][16]);
#endif
