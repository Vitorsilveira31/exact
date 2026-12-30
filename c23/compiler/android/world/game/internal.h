// gpu/vulkan/src/{resources,render,transfer}.rs
#ifndef EXACT_ANDROID_GAME_INTERNAL_H
#define EXACT_ANDROID_GAME_INTERNAL_H
#include "executor.h"
#include "../gpu.h"
#include "../../../surface/device.h"
#include <stdlib.h>
#include <string.h>

struct game_vk_texture {
    VkImage image;
    VkDeviceMemory memory;
    VkImageLayout layout;
    VkFormat format;
    VkImageAspectFlags aspect;
    VkExtent2D size;
    uint32_t layers, samples, usage, levels;
    bool initialized, array;
};

struct game_vk_buffer {
    VkBuffer buffer;
    VkDeviceMemory memory;
    uint64_t size;
    uint32_t usage;
};

struct game_vk_resource {
    struct game_vk_resource *next;
    uint32_t handle;
    enum game_kind kind;
#if EXACT_WORLD_PLANT_LIFE
    bool comparison;
#endif
    union {
        struct game_vk_buffer buffer;
        struct game_vk_texture texture;
        struct {
            VkImageView view;
            uint32_t texture;
        } view;
        VkSampler sampler;
        struct slice shader;
        struct {
            VkDescriptorSetLayout layout;
            struct game_binding_layout *entries;
            uint32_t count;
        } group_layout;
        struct {
            VkDescriptorPool pool;
            VkDescriptorSet set;
            uint32_t layout;
            struct game_binding *entries;
            uint32_t count;
        } group;
        struct {
            VkPipelineLayout layout;
            uint32_t *groups;
            uint32_t count;
        } pipeline_layout;
        struct {
            VkPipeline pipeline;
            uint32_t layout;
            VkFormat format;
            uint32_t samples, vertex_count;
            bool depth, constant;
            const struct vulkan_entry *vertex, *fragment;
        } pipeline;
    };
};

struct game_vk_pass {
    struct game_vk_pass *next;
    VkFramebuffer framebuffer;
    VkRenderPass pass;
};

struct game_vk_flight {
    struct game_vk_resource *retired;
    struct game_vk_pass *passes;
};

struct game_vk_drawer;
enum { GAME_VK_BUCKETS = 257 };
struct world_game_executor {
    VkDevice device;
    VkPhysicalDeviceMemoryProperties memory;
    VkPhysicalDeviceLimits limits;
    struct game_vk_flight flight[WORLD_GPU_SLOTS];
    struct game_vk_resource *live[GAME_VK_BUCKETS];
    struct game_vk_drawer *drawer;
    uint32_t generation;
    uint64_t submission;
    bool opened;
};

struct game_vk {
    struct world_game_executor *game;
    const struct world_gpu_frame *gpu;
    struct game_vk_flight *flight;
    const struct game_frame *frame;
    struct game_vk_buffer *staging;
    uint8_t *mapped;
    uint64_t staged;
};

struct game_vk_resource *game_vk_get(struct game_vk *ctx, enum game_kind kind, uint32_t handle);
VkFormat game_vk_format(enum game_format format);
VkResult game_vk_pass_new(VkDevice device, VkFormat format, uint32_t samples, bool depth, bool resolve,
                          const struct game_pass *description, VkRenderPass *out);
const char *game_vk_create_pipeline_resource(struct game_vk *ctx, const struct game_command *cmd,
                                             struct game_vk_resource *resource);
void game_vk_drop_pipeline_resource(VkDevice device, struct game_vk_resource *resource);

struct game_vk_resource *game_vk_temporary(struct game_vk *ctx, enum game_kind kind);
const char *game_vk_create_data(struct game_vk *ctx, const struct game_command *cmd,
                                struct game_vk_resource *resource);
void game_vk_drop_data(VkDevice device, struct game_vk_resource *resource);
const char *game_vk_transfer(struct game_vk *ctx, const struct game_command *cmd);
const char *game_vk_flush(struct game_vk *ctx);
void game_vk_transition(struct game_vk *ctx, struct game_vk_texture *texture, VkImageLayout layout);
const char *game_vk_sample(struct game_vk *ctx, struct game_vk_texture *texture);
const char *game_vk_render(struct game_vk *ctx, uint32_t *cursor);
const char *game_vk_compute(struct game_vk *ctx, uint32_t *cursor);
const char *game_vk_present(struct game_vk *ctx, const struct game_command *cmd);
void game_vk_drawer_close(struct world_game_executor *game);
#endif
