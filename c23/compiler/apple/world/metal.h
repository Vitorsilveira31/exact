// apple/world/src/host.rs
#ifndef EXACT_APPLE_WORLD_METAL_H
#define EXACT_APPLE_WORLD_METAL_H
#include <stdint.h>

struct world_metal;
struct surface_bar;
struct surface_terminal_frame;
struct terminal_grid;

// The main thread configures the view. A single frame thread draws to the retained layer.
const char *world_metal_open(struct world_metal **gpu, void *layer, uint32_t width, uint32_t height);
void world_metal_resize(struct world_metal *gpu, uint32_t width, uint32_t height);
void world_metal_close(struct world_metal *gpu);
bool world_metal_presented(const struct world_metal *gpu);
const char *world_metal_meter(struct world_metal *gpu, const struct surface_bar *bar);
const char *world_metal_terminal(struct world_metal *gpu, const struct surface_terminal_frame *frame,
                                 const struct terminal_grid *grid);
#endif
