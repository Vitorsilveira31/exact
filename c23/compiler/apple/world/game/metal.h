// apple/world/src/host.rs
#ifndef EXACT_APPLE_GAME_METAL_H
#define EXACT_APPLE_GAME_METAL_H
#include "../metal.h"
struct game_frame;
bool world_metal_indirect(struct world_metal *gpu);
bool world_metal_astc(struct world_metal *gpu);
const char *world_metal_frame(struct world_metal *gpu, const struct game_frame *frame);
#endif
