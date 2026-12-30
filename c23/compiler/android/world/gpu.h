// The Android frame thread owns the device and the window's current swapchain.
#ifndef EXACT_ANDROID_WORLD_GPU_H
#define EXACT_ANDROID_WORLD_GPU_H
#include "vulkan.h"
#include <android/native_window.h>

enum { WORLD_GPU_SLOTS = 3 };
struct world_game_executor;
struct world_gpu;

struct world_gpu_frame {
    VkDevice device;
    VkPhysicalDevice physical;
    uint32_t capabilities;
    VkCommandBuffer command;
    VkImage image;
    VkImageView view;
    VkExtent2D extent, logical_extent;
    VkFormat format;
    VkSurfaceTransformFlagBitsKHR transform;
    VkImageUsageFlags usage;
    VkImageLayout layout;
    const struct world_shaders *shaders;
    const struct vulkan_bundle *bundle;
    struct world_game_executor **game;
    uint32_t slot, image_index;
    uint64_t generation;
};

const char *world_gpu_open(const struct vulkan_bundle *bundle, struct world_gpu **out);
uint32_t world_gpu_capabilities(const struct world_gpu *gpu);
VkResult world_gpu_attach(struct world_gpu *gpu, ANativeWindow *window, const uint32_t pixels[2]);
VkResult world_gpu_resize(struct world_gpu *gpu, const uint32_t pixels[2]);
// VK_NOT_READY skips this present. On success the slot is idle, command is recording
// and image is in layout. The encoder must restore layout before submit.
VkResult world_gpu_acquire(struct world_gpu *gpu, struct world_gpu_frame *frame);
VkResult world_gpu_submit(struct world_gpu *gpu);
VkResult world_gpu_detach(struct world_gpu *gpu);
void world_gpu_close(struct world_gpu *gpu);
#endif
