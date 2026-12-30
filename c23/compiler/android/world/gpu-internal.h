#ifndef EXACT_ANDROID_WORLD_GPU_INTERNAL_H
#define EXACT_ANDROID_WORLD_GPU_INTERNAL_H

#include "gpu.h"
#include <vulkan/vulkan_android.h>

struct gpu_image {
    VkImage image;
    VkImageView view;
    // A present semaphore can be reused only after the same image is acquired again.
    VkSemaphore ready;
};

struct gpu_chain {
    VkSwapchainKHR handle;
    VkImageUsageFlags usage;
    VkExtent2D extent, logical;
    VkSurfaceTransformFlagBitsKHR transform;
    struct gpu_image *images;
    uint32_t count;
};

struct gpu_slot {
    VkCommandPool pool;
    VkCommandBuffer command;
    VkSemaphore available;
    VkFence acquired, completed;
    bool acquiring, submitting;
};

struct world_gpu {
    VkInstance instance;
    VkPhysicalDevice physical;
    VkDevice device;
    VkQueue queue;
    uint32_t family, capabilities;
    const struct vulkan_bundle *bundle;
    struct world_shaders *shaders;
    struct world_game_executor *game;

    ANativeWindow *window;
    VkSurfaceKHR surface;
    VkExtent2D wanted;
    struct gpu_chain chain;
    struct gpu_slot slots[WORLD_GPU_SLOTS];
    uint32_t slot, image;
    uint64_t generation;
    bool acquired, rebuild, lost;
};

VkResult gpu_idle(struct world_gpu *gpu);
void gpu_release_surface(struct world_gpu *gpu);
#endif
