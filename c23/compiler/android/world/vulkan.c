// gpu/vulkan/src/lib.rs::register, preflight/pipelines.rs and gpu/manifest/src/hash.rs
#include "vulkan.h"
#include "../../base/outside.h"
#include <stdlib.h>

struct world_shaders {
    const struct vulkan_bundle *bundle;
    VkDevice device;
    VkPhysicalDeviceLimits limits;
    bool vertex_formats[6];
    struct world_stage **stages;
};

void world_shaders_close(struct world_shaders *shaders) {
    if (!shaders)
        return;
    for (uint32_t i = 0; i < shaders->bundle->shader_count; i++) {
        struct world_stage *stages = shaders->stages[i];
        if (!stages)
            continue;
        for (uint32_t j = 0; j < shaders->bundle->shaders[i].entry_count; j++) {
            if (stages[j].info.module)
                vkDestroyShaderModule(shaders->device, stages[j].info.module, nullptr);
            free((void *)stages[j].info.pName);
        }
        free(stages);
    }
    free(shaders->stages);
    free(shaders);
}

static const char *prepare_stage(const struct vulkan_entry *entry, const VkPhysicalDeviceLimits *limits,
                                 bool shader_f16, struct world_stage *out) {
    if (entry->requires_f16 && !shader_f16)
        return "Vulkan shader requires ShaderF16 on this device.";
    for (uint32_t i = 0; i < entry->binding_count; i++)
        if (entry->bindings[i].group >= limits->maxBoundDescriptorSets)
            return "Vulkan shader exceeds the device's binding group limit.";
    for (uint32_t i = 0; i < entry->attributes.count; i++)
        if (entry->attributes.at[i].location >= limits->maxVertexInputAttributes)
            return "Vulkan shader exceeds the device's vertex input limit.";
    VkShaderStageFlagBits stage = VK_SHADER_STAGE_VERTEX_BIT;
    if (entry->stage == VULKAN_COMPUTE) {
        const char *failure = vulkan_compute_size(entry, out->local_size);
        if (failure)
            return failure;
        stage = VK_SHADER_STAGE_COMPUTE_BIT;
    } else if (entry->stage == VULKAN_FRAGMENT) {
        stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    char *name = malloc((size_t)entry->name.length + 1);
    if (!name)
        return "Cannot allocate the Vulkan entry name.";
    memcpy(name, entry->name.at, entry->name.length);
    name[entry->name.length] = 0;
    out->info = (VkPipelineShaderStageCreateInfo){
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = stage, .pName = name};
    out->reflection = entry;
    return nullptr;
}

static const char *register_bundle(struct world_shaders *shaders, bool shader_f16) {
    const struct vulkan_bundle *bundle = shaders->bundle;
    for (uint32_t i = 0; i < bundle->shader_count; i++) {
        const struct vulkan_shader *shader = &bundle->shaders[i];
        shaders->stages[i] = calloc(shader->entry_count, sizeof(struct world_stage));
        if (!shaders->stages[i])
            return "Cannot allocate Vulkan shader stages.";
        for (uint32_t j = 0; j < shader->entry_count; j++) {
            const char *failure =
                prepare_stage(&shader->entries[j], &shaders->limits, shader_f16, &shaders->stages[i][j]);
            if (failure)
                return failure;
        }
    }

    // All records pass the device checks before the first module reaches the driver.
    for (uint32_t i = 0; i < bundle->shader_count; i++) {
        const struct vulkan_shader *shader = &bundle->shaders[i];
        for (uint32_t j = 0; j < shader->entry_count; j++) {
            const struct vulkan_entry *entry = &shader->entries[j];
            VkShaderModuleCreateInfo info = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                             .codeSize = entry->word_count * sizeof(uint32_t),
                                             .pCode = entry->words};
            VkShaderModule module;
            VkResult result = vkCreateShaderModule(shaders->device, &info, nullptr, &module);
            if (result == VK_ERROR_DEVICE_LOST)
                return "Vulkan device lost during shader registration.";
            if (result != VK_SUCCESS)
                return "Vulkan shader module creation failed.";
            shaders->stages[i][j].info.module = module;
        }
    }
    return nullptr;
}

const char *world_shaders_open(const struct vulkan_bundle *bundle, VkPhysicalDevice physical, VkDevice device,
                               bool shader_f16, struct world_shaders **out) {
    *out = nullptr;
    if (!bundle || !bundle->shader_count || !physical || !device)
        return "Missing Vulkan shader bundle or device.";
    struct world_shaders *shaders = calloc(1, sizeof *shaders);
    if (!shaders)
        return "Cannot allocate a Vulkan shader registry.";
    shaders->stages = calloc(bundle->shader_count, sizeof *shaders->stages);
    if (!shaders->stages) {
        free(shaders);
        return "Cannot allocate Vulkan shader records.";
    }
    shaders->bundle = bundle;
    shaders->device = device;
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(physical, &properties);
    shaders->limits = properties.limits;
    static const VkFormat formats[] = {VK_FORMAT_R32_SFLOAT,       VK_FORMAT_R32G32_SFLOAT,
                                       VK_FORMAT_R32G32B32_SFLOAT, VK_FORMAT_R32G32B32A32_SFLOAT,
                                       VK_FORMAT_R32_UINT,         VK_FORMAT_R8G8B8A8_UNORM};
    for (size_t i = 0; i < sizeof formats / sizeof *formats; i++) {
        VkFormatProperties supported;
        vkGetPhysicalDeviceFormatProperties(physical, formats[i], &supported);
        shaders->vertex_formats[i] = (supported.bufferFeatures & VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT) != 0;
    }
    const char *failure = register_bundle(shaders, shader_f16);
    if (failure)
        world_shaders_close(shaders);
    else
        *out = shaders;
    return failure;
}

static const struct world_stage *find_entry(const struct world_shaders *shaders,
                                            const struct vulkan_shader *shader, enum vulkan_stage stage,
                                            struct slice name) {
    for (uint32_t i = 0; i < shader->entry_count; i++) {
        const struct vulkan_entry *entry = &shader->entries[i];
        if (entry->stage == stage && slice_equal(name, entry->name))
            return &shaders->stages[shader - shaders->bundle->shaders][i];
    }
    return nullptr;
}

static bool compatible_slots(const struct vulkan_entry *entry, struct world_shader_layout layout) {
    for (uint32_t i = 0; i < entry->binding_count; i++) {
        const struct vulkan_binding *slot = &entry->bindings[i];
        const struct world_binding *bound = nullptr;
        for (uint32_t j = 0; j < layout.count; j++) {
            if (layout.bindings[j].group == slot->group && layout.bindings[j].binding == slot->binding) {
                bound = &layout.bindings[j];
                break;
            }
        }
        // A shader using only non-filtering operations may also take a filterable texture.
        if (!bound
            || (bound->kind != slot->kind
                && !(slot->kind == VULKAN_TEXTURE_UNFILTERABLE && bound->kind == VULKAN_TEXTURE)))
            return false;
        if (bound->visibility != entry->stage
            && !(entry->stage != VULKAN_COMPUTE && bound->visibility == VULKAN_VERTEX_FRAGMENT))
            return false;
    }
    return true;
}

static void digest_integer(struct sha256 *digest, uint64_t value, uint32_t width) {
    char bytes[8];
    for (uint32_t i = 0; i < width; i++)
        bytes[i] = (char)(value >> (8 * i));
    sha256_add(digest, (struct slice){bytes, width});
}

static const char *vertex_inputs(const struct world_shaders *shaders, const struct vulkan_shader *shader,
                                 const struct vulkan_entry *entry, const struct world_vertex_layout *vertices,
                                 uint32_t count, uint8_t *locations) {
    const VkPhysicalDeviceLimits *limits = &shaders->limits;
    struct sha256 digest = sha256_start();
    sha256_add(&digest, TEXT("exact-gpu-vertex-layouts-v1\0"));
    digest_integer(&digest, count, 8);
    for (uint32_t i = 0; i < count; i++) {
        const struct world_vertex_layout *v = &vertices[i];
        if (v->stride > limits->maxVertexInputBindingStride)
            return "Vulkan vertex stride exceeds the device limit.";
        digest_integer(&digest, v->stride, 8);
        digest_integer(&digest, v->instance, 1);
        digest_integer(&digest, v->count, 8);
        for (uint32_t j = 0; j < v->count; j++) {
            const struct world_attribute *a = &v->attributes[j];
            if (a->format > WORLD_UNORM8X4 || !shaders->vertex_formats[a->format])
                return "Vulkan vertex format unsupported.";
            if (a->offset > limits->maxVertexInputAttributeOffset
                || a->location >= limits->maxVertexInputAttributes)
                return "Vulkan vertex attribute exceeds the device limit.";
            if (a->format != WORLD_UNORM8X4 && (a->offset % 4 || v->stride % 4))
                return "Unaligned Vulkan vertex attribute or stride.";
            if (locations[a->location])
                return "Duplicate Vulkan vertex attribute location.";
            locations[a->location] = 1 + (a->format == WORLD_UINT32 ? VULKAN_UINT : VULKAN_FLOAT);
            digest_integer(&digest, a->format, 1);
            digest_integer(&digest, a->offset, 8);
            digest_integer(&digest, a->location, 4);
        }
    }
    struct u8_x32 hash = sha256_finish(&digest);
    bool found = false;
    for (uint32_t i = 0; i < shader->layouts.length; i += 32)
        if (!memcmp(shader->layouts.at + i, hash.at, 32)) {
            found = true;
            break;
        }
    if (!found)
        return "Missing Vulkan vertex layout in the shader bundle.";
    for (uint32_t i = 0; i < entry->attributes.count; i++) {
        const struct vulkan_varying *input = &entry->attributes.at[i];
        if (locations[input->location] != input->kind + 1)
            return "Missing or incompatible Vulkan vertex attribute.";
    }
    return nullptr;
}

const char *world_render_stages(const struct world_shaders *shaders, struct slice key, struct slice vertex,
                                const struct slice *fragment, const struct world_vertex_layout *vertices,
                                uint32_t count, struct world_shader_layout layout, uint32_t targets,
                                const struct world_stage **vertex_out,
                                const struct world_stage **fragment_out) {
    *vertex_out = *fragment_out = nullptr;
    const VkPhysicalDeviceLimits *limits = &shaders->limits;
    if (targets > limits->maxColorAttachments || count > limits->maxVertexInputBindings)
        return "Vulkan pipeline exceeds the attachment or vertex binding limit.";
    const struct vulkan_shader *shader = vulkan_bundle_shader(shaders->bundle, key);
    if (!shader)
        return "Unknown Vulkan shader key.";
    const struct world_stage *v = find_entry(shaders, shader, VULKAN_VERTEX, vertex);
    const struct world_stage *f =
        fragment ? find_entry(shaders, shader, VULKAN_FRAGMENT, *fragment) : nullptr;
    if (!v || (fragment && !f))
        return "Vulkan shader entry mismatch.";
    uint8_t local[64] = {};
    uint32_t capacity = limits->maxVertexInputAttributes;
    uint8_t *locations = capacity <= sizeof local ? local : calloc(capacity, 1);
    if (!locations)
        return "Cannot allocate Vulkan vertex input locations.";
    const char *failure = vertex_inputs(shaders, shader, v->reflection, vertices, count, locations);
    if (locations != local)
        free(locations);
    if (failure)
        return failure;
    if (!compatible_slots(v->reflection, layout) || (f && !compatible_slots(f->reflection, layout)))
        return "Vulkan shader binding mismatch.";
    const uint32_t bounds[] = {limits->maxVertexOutputComponents, limits->maxFragmentInputComponents,
                               limits->maxFragmentOutputAttachments};
    failure = vulkan_pair(v->reflection, f ? f->reflection : nullptr, bounds, targets);
    if (failure)
        return failure;
    *vertex_out = v;
    *fragment_out = f;
    return nullptr;
}

const char *world_compute_stage(const struct world_shaders *shaders, struct slice key, struct slice name,
                                struct world_shader_layout layout, const struct world_stage **out) {
    *out = nullptr;
    const struct vulkan_shader *shader = vulkan_bundle_shader(shaders->bundle, key);
    if (!shader)
        return "Unknown Vulkan shader key.";
    const struct world_stage *stage = find_entry(shaders, shader, VULKAN_COMPUTE, name);
    if (!stage)
        return "Vulkan compute shader entry mismatch.";
    uint32_t remaining = shaders->limits.maxComputeWorkGroupInvocations;
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t axis = stage->local_size[i];
        if (!axis || axis > shaders->limits.maxComputeWorkGroupSize[i] || axis > remaining)
            return "Vulkan compute workgroup exceeds the device limits.";
        remaining /= axis;
    }
    if (!compatible_slots(stage->reflection, layout))
        return "Vulkan compute shader binding mismatch.";
    *out = stage;
    return nullptr;
}
