#ifndef EXACT_ANDROID_WORLD_VULKAN_H
#define EXACT_ANDROID_WORLD_VULKAN_H

#include <vulkan/vulkan.h>
#include "../../selection/vulkan-bundle.h"

struct world_shaders;
struct world_stage {
    VkPipelineShaderStageCreateInfo info;
    const struct vulkan_entry *reflection;
    uint32_t local_size[3];
};

enum world_vertex_format : uint8_t {
    WORLD_FLOAT32,
    WORLD_FLOAT32X2,
    WORLD_FLOAT32X3,
    WORLD_FLOAT32X4,
    WORLD_UINT32,
    WORLD_UNORM8X4
};

struct world_attribute {
    enum world_vertex_format format;
    uint64_t offset;
    uint32_t location;
};

struct world_vertex_layout {
    uint64_t stride;
    bool instance;
    const struct world_attribute *attributes;
    uint32_t count;
};

struct world_binding {
    uint32_t group, binding;
    enum vulkan_stage visibility;
    enum vulkan_binding_kind kind;
};

struct world_shader_layout {
    const struct world_binding *bindings;
    uint32_t count;
};

// Register one world's immutable bundle on its frame thread. Close before destroying the device.
// shader_f16 indicates the capability enabled on the logical device.
const char *world_shaders_open(const struct vulkan_bundle *bundle, VkPhysicalDevice physical, VkDevice device,
                               bool shader_f16, struct world_shaders **out);
void world_shaders_close(struct world_shaders *shaders);

// A returned stage borrows its name, reflection and module from the registered shaders.
const char *world_render_stages(const struct world_shaders *shaders, struct slice key, struct slice vertex,
                                const struct slice *fragment, const struct world_vertex_layout *vertices,
                                uint32_t count, struct world_shader_layout layout, uint32_t targets,
                                const struct world_stage **vertex_out,
                                const struct world_stage **fragment_out);
const char *world_compute_stage(const struct world_shaders *shaders, struct slice key, struct slice name,
                                struct world_shader_layout layout, const struct world_stage **out);
#endif
