// LLP 1225.000. The APK verifier and the frame thread read the same Vulkan bundle.
#ifndef EXACT_VULKAN_BUNDLE_H
#define EXACT_VULKAN_BUNDLE_H

#include "../surface/shader-keys.h"

enum vulkan_stage : uint8_t { VULKAN_VERTEX, VULKAN_FRAGMENT, VULKAN_VERTEX_FRAGMENT, VULKAN_COMPUTE };
enum vulkan_scalar : uint8_t { VULKAN_FLOAT, VULKAN_SINT, VULKAN_UINT };
enum vulkan_binding_kind : uint8_t {
    VULKAN_UNIFORM,
    VULKAN_STORAGE_READ,
    VULKAN_TEXTURE,
    VULKAN_SAMPLER,
    VULKAN_DEPTH_TEXTURE,
    VULKAN_COMPARISON_SAMPLER,
    VULKAN_TEXTURE_ARRAY,
    VULKAN_STORAGE_READ_WRITE,
    VULKAN_STORAGE_WRITE_RGBA16_FLOAT,
    VULKAN_STORAGE_WRITE_R32_FLOAT,
    VULKAN_STORAGE_WRITE_RGBA8_UNORM,
    VULKAN_TEXTURE_UNFILTERABLE,
    VULKAN_TEXTURE_UINT
};

struct vulkan_binding {
    uint32_t group, binding;
    enum vulkan_binding_kind kind;
    uint64_t minimum_size;
};

struct vulkan_varying {
    uint32_t location;
    enum vulkan_scalar kind;
    uint32_t components;
};

struct vulkan_interface {
    struct vulkan_varying *at;
    uint32_t count;
};

struct vulkan_entry {
    struct slice name;
    enum vulkan_stage stage;
    struct vulkan_binding *bindings;
    uint32_t binding_count;
    struct vulkan_interface attributes, inputs, outputs;
    uint32_t *words, word_count;
    bool requires_f16;
};

struct vulkan_shader {
    struct slice key, layouts, seal;
    struct vulkan_entry *entries;
    uint32_t entry_count;
};

struct vulkan_bundle {
    struct slice manifest;
    struct shader_selection *rows;
    uint32_t row_count;
    struct vulkan_shader *shaders;
    uint32_t shader_count;
};

// The caller keeps the source bytes alive until the bundle is released.
// A null return means success. Checking source provenance remains the baker's job.
const char *vulkan_bundle_open(struct slice bytes, struct vulkan_bundle *out);
void vulkan_bundle_close(struct vulkan_bundle *bundle);
const struct vulkan_shader *vulkan_bundle_shader(const struct vulkan_bundle *bundle, struct slice key);
const struct shader_selection *vulkan_bundle_select(const struct vulkan_bundle *bundle, struct slice name,
                                                    const uint32_t *words, uint32_t count);
const char *vulkan_compute_size(const struct vulkan_entry *entry, uint32_t size[3]);
const char *vulkan_pair(const struct vulkan_entry *vertex, const struct vulkan_entry *fragment,
                        const uint32_t limits[3], uint32_t targets);
#endif
