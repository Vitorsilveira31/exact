// game/android/src/vulkan.rs
#ifndef EXACT_ANDROID_GAME_EXECUTOR_H
#define EXACT_ANDROID_GAME_EXECUTOR_H

struct world_gpu_frame;
struct game_frame;
struct world_game_executor;

// The slot is idle before recording. The device is idle before resize and close.
const char *world_game_frame(const struct world_gpu_frame *gpu, const struct game_frame *frame);
void world_game_resize(struct world_game_executor *game);
void world_game_close(struct world_game_executor *game);
#endif
