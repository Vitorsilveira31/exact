// gpu/vulkan/src/{resources,convert}.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "internal.h"
#include <math.h>

static struct slice text(struct game_text name) {
    return (struct slice){name.at, name.length};
}

static const char *make_sampler(struct game_vk *ctx, const struct game_command *cmd,
                                struct game_vk_resource *out) {
    static const VkSamplerAddressMode modes[] = {
        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, VK_SAMPLER_ADDRESS_MODE_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT,
    };
    if (cmd->sampler.address >= 3 || cmd->sampler.mag > 1 || cmd->sampler.min > 1 || cmd->sampler.mipmap > 1)
        return "Invalid Vulkan sampler mode.";
    VkSamplerAddressMode address = modes[cmd->sampler.address];
    VkSamplerCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = cmd->sampler.mag ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
        .minFilter = cmd->sampler.min ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
        .mipmapMode = cmd->sampler.mipmap ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = address,
        .addressModeV = address,
        .addressModeW = address,
        .maxAnisotropy = 1.0f,
        .maxLod = 32.0f,
    };
#if EXACT_WORLD_PLANT_LIFE
    // An ordinary sampler leaves anisotropy at zero. Only the filtered variant requests more than one.
    uint8_t requested = cmd->sampler.anisotropy;
    if (requested > 16 || (requested > 1 && !(cmd->sampler.min && cmd->sampler.mag && cmd->sampler.mipmap)))
        return "Vulkan anisotropy requires linear filtering and at most 16 samples.";
    if (requested > 1) {
        VkPhysicalDeviceFeatures features;
        vkGetPhysicalDeviceFeatures(ctx->gpu->physical, &features);
        float limit = ctx->game->limits.maxSamplerAnisotropy;
        if (features.samplerAnisotropy && isfinite(limit) && limit >= 2) {
            info.anisotropyEnable = VK_TRUE;
            info.maxAnisotropy = limit < requested ? (uint8_t)limit : requested;
        }
    }
    if (cmd->sampler.comparison) {
        if (cmd->sampler.compare > GAME_ALWAYS)
            return "Invalid Vulkan sampler comparison.";
        info.compareEnable = VK_TRUE;
        info.compareOp = (VkCompareOp)cmd->sampler.compare;
    }
    out->comparison = cmd->sampler.comparison;
#endif
    VkSampler sampler;
    if (vkCreateSampler(ctx->game->device, &info, nullptr, &sampler) != VK_SUCCESS)
        return "Cannot create Vulkan sampler.";
    out->sampler = sampler;
    return nullptr;
}

static VkShaderStageFlags stages(enum game_stage stage) {
    switch (stage) {
    case GAME_VERTEX:
        return VK_SHADER_STAGE_VERTEX_BIT;
    case GAME_FRAGMENT:
        return VK_SHADER_STAGE_FRAGMENT_BIT;
    case GAME_VERTEX_FRAGMENT:
        return VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    case GAME_COMPUTE:
        return VK_SHADER_STAGE_COMPUTE_BIT;
    }
    return 0;
}

static VkDescriptorType descriptor_type(enum game_binding_kind kind) {
    switch (kind) {
    case GAME_UNIFORM:
        return VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    case GAME_STORAGE_READ:
    case GAME_STORAGE_READ_WRITE:
        return VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    case GAME_TEXTURE_SAMPLE:
    case GAME_DEPTH_TEXTURE:
    case GAME_TEXTURE_ARRAY:
    case GAME_TEXTURE_UNFILTERABLE:
    case GAME_TEXTURE_UINT:
        return VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
    case GAME_SAMPLER_BINDING:
    case GAME_COMPARISON_SAMPLER:
        return VK_DESCRIPTOR_TYPE_SAMPLER;
    }
    return VK_DESCRIPTOR_TYPE_MAX_ENUM;
}

static const char *make_group_layout(struct game_vk *ctx, const struct game_command *cmd,
                                     struct game_vk_resource *out) {
    uint32_t count = cmd->group_layout.count;
    const struct game_binding_layout *entries = cmd->group_layout.entries;
    if (count && !entries)
        return "Missing Vulkan binding declarations.";
    VkDescriptorSetLayoutBinding *bindings = calloc(count, sizeof *bindings);
    if (count && !bindings)
        return "Cannot allocate Vulkan descriptor bindings.";
    const char *error = nullptr;
    for (uint32_t i = 0; i < count; i++) {
        const struct game_binding_layout *slot = &entries[i];
        bindings[i] = (VkDescriptorSetLayoutBinding){
            .binding = slot->binding,
            .descriptorType = descriptor_type(slot->kind),
            .descriptorCount = 1,
            .stageFlags = stages(slot->visibility),
        };
        if (!bindings[i].stageFlags || bindings[i].descriptorType == VK_DESCRIPTOR_TYPE_MAX_ENUM) {
            error = "Invalid Vulkan descriptor type or visibility.";
            goto done;
        }
        for (uint32_t j = 0; j < i; j++) {
            if (entries[j].binding == slot->binding) {
                error = "Duplicate Vulkan binding declaration.";
                goto done;
            }
        }
    }
    if (count) {
        out->group_layout.entries = calloc(count, sizeof *entries);
        if (!out->group_layout.entries) {
            error = "Cannot retain Vulkan binding declarations.";
            goto done;
        }
        memcpy(out->group_layout.entries, entries, count * sizeof *entries);
    }
    out->group_layout.count = count;
    VkDescriptorSetLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = count,
        .pBindings = bindings,
    };
    VkDescriptorSetLayout layout;
    if (vkCreateDescriptorSetLayout(ctx->game->device, &info, nullptr, &layout) != VK_SUCCESS)
        error = "Cannot create Vulkan descriptor set layout.";
    else
        out->group_layout.layout = layout;
done:
    free(bindings);
    return error;
}

struct descriptor {
    VkDescriptorBufferInfo buffer;
    VkDescriptorImageInfo image;
};

static const char *describe(struct game_vk *ctx, const struct game_binding *entry,
                            enum game_binding_kind kind, struct descriptor *data,
                            VkWriteDescriptorSet *write) {
    VkDescriptorType type = descriptor_type(kind);
    *write = (VkWriteDescriptorSet){
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstBinding = entry->binding,
        .descriptorCount = 1,
        .descriptorType = type,
    };
    const struct game_vk_resource *resource = game_vk_get(ctx, entry->kind, entry->handle);
    if (!resource)
        return "Missing Vulkan binding resource.";
    switch (type) {
    case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
    case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER: {
        const VkPhysicalDeviceLimits *limits = &ctx->game->limits;
        bool uniform = type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        uint32_t usage = uniform ? GAME_UNIFORM_BUFFER : GAME_STORAGE_BUFFER;
        VkDeviceSize alignment = uniform ? limits->minUniformBufferOffsetAlignment
                                         : limits->minStorageBufferOffsetAlignment;
        if (alignment < 256)
            alignment = 256;
        VkDeviceSize bound = uniform ? limits->maxUniformBufferRange : limits->maxStorageBufferRange;
        if (entry->kind != GAME_BUFFER || !(resource->buffer.usage & usage) || !entry->size
            || entry->size > bound || entry->offset > resource->buffer.size
            || entry->size > resource->buffer.size - entry->offset || entry->offset % alignment)
            return "Invalid Vulkan buffer binding, range or alignment.";
        data->buffer = (VkDescriptorBufferInfo){resource->buffer.buffer, entry->offset, entry->size};
        write->pBufferInfo = &data->buffer;
        break;
    }
    case VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE: {
        if (entry->kind != GAME_TEXTURE_VIEW)
            return "Expected a Vulkan texture view.";
        const struct game_vk_resource *source = game_vk_get(ctx, GAME_TEXTURE, resource->view.texture);
        if (!source || !(source->texture.usage & GAME_TEXTURE_BINDING) || source->texture.samples != 1)
            return "Invalid Vulkan sampled image.";
        const struct game_vk_texture *texture = &source->texture;
        if ((kind == GAME_DEPTH_TEXTURE) != !!(texture->aspect & VK_IMAGE_ASPECT_DEPTH_BIT)
            || (kind == GAME_TEXTURE_UINT) != (texture->format == VK_FORMAT_R32_UINT)
            || (kind == GAME_TEXTURE_ARRAY) != texture->array)
            return "Vulkan sampled image does not match the binding type.";
        data->image = (VkDescriptorImageInfo){
            .imageView = resource->view.view,
            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        };
        write->pImageInfo = &data->image;
        break;
    }
    case VK_DESCRIPTOR_TYPE_SAMPLER: {
        bool comparison = false;
#if EXACT_WORLD_PLANT_LIFE
        comparison = resource->comparison;
#endif
        if (entry->kind != GAME_SAMPLER || comparison != (kind == GAME_COMPARISON_SAMPLER))
            return "Vulkan sampler does not match its binding type.";
        data->image = (VkDescriptorImageInfo){.sampler = resource->sampler};
        write->pImageInfo = &data->image;
        break;
    }
    default:
        return "Unsupported Vulkan descriptor.";
    }
    return nullptr;
}

static const char *make_group(struct game_vk *ctx, const struct game_command *cmd,
                              struct game_vk_resource *out) {
    struct game_vk_resource *layout = game_vk_get(ctx, GAME_BIND_GROUP_LAYOUT, cmd->group.layout);
    const struct game_binding *entries = cmd->group.entries;
    uint32_t count = cmd->group.count;
    if (!layout || count != layout->group_layout.count || (count && !entries))
        return "Vulkan group does not match its layout.";
    // A group owns a single pool. The set and its binding records outlive frame storage.
    VkDescriptorPoolSize sizes[4] = {};
    uint32_t types = 0;
    VkWriteDescriptorSet *writes = calloc(count, sizeof *writes);
    struct descriptor *data = calloc(count, sizeof *data);
    const char *error = nullptr;
    if (count) {
        out->group.entries = calloc(count, sizeof *entries);
        if (!out->group.entries || !writes || !data) {
            error = "Cannot allocate Vulkan group descriptors.";
            goto done;
        }
        memcpy(out->group.entries, entries, count * sizeof *entries);
    }
    out->group.count = count;
    out->group.layout = cmd->group.layout;
    for (uint32_t i = 0; i < count; i++) {
        const struct game_binding_layout *slot = nullptr;
        for (uint32_t j = 0; j < count; j++) {
            if (layout->group_layout.entries[j].binding == entries[i].binding)
                slot = &layout->group_layout.entries[j];
            if (j < i && entries[j].binding == entries[i].binding) {
                error = "Duplicate Vulkan group binding.";
                goto done;
            }
        }
        if (!slot) {
            error = "Undeclared Vulkan group binding.";
            goto done;
        }
        error = describe(ctx, &entries[i], slot->kind, &data[i], &writes[i]);
        if (error)
            goto done;
        uint32_t k = 0;
        while (k < types && sizes[k].type != writes[i].descriptorType)
            k++;
        if (k == types)
            sizes[types++].type = writes[i].descriptorType;
        sizes[k].descriptorCount++;
    }
    VkDescriptorPoolCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1,
        .poolSizeCount = types,
        .pPoolSizes = sizes,
    };
    VkDevice device = ctx->game->device;
    VkDescriptorPool pool;
    if (vkCreateDescriptorPool(device, &info, nullptr, &pool) != VK_SUCCESS) {
        error = "Cannot create Vulkan descriptor pool.";
        goto done;
    }
    out->group.pool = pool;
    VkDescriptorSetAllocateInfo request = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &layout->group_layout.layout,
    };
    if (vkAllocateDescriptorSets(device, &request, &out->group.set) != VK_SUCCESS) {
        error = "Cannot allocate Vulkan descriptor set.";
        goto done;
    }
    for (uint32_t i = 0; i < count; i++)
        writes[i].dstSet = out->group.set;
    vkUpdateDescriptorSets(device, count, writes, 0, nullptr);
done:
    free(writes);
    free(data);
    return error;
}

struct descriptor_counts {
    uint32_t uniform, storage, sampler, image, resources;
};

static bool count_descriptor(struct descriptor_counts *counts, const VkPhysicalDeviceLimits *limits,
                             enum game_binding_kind kind, bool stage) {
    if (stage && ++counts->resources > limits->maxPerStageResources)
        return false;
    switch (descriptor_type(kind)) {
    case VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
        return ++counts->uniform <= (stage ? limits->maxPerStageDescriptorUniformBuffers
                                           : limits->maxDescriptorSetUniformBuffers);
    case VK_DESCRIPTOR_TYPE_STORAGE_BUFFER:
        return ++counts->storage <= (stage ? limits->maxPerStageDescriptorStorageBuffers
                                           : limits->maxDescriptorSetStorageBuffers);
    case VK_DESCRIPTOR_TYPE_SAMPLER:
        return ++counts->sampler <= (stage ? limits->maxPerStageDescriptorSamplers
                                           : limits->maxDescriptorSetSamplers);
    case VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
        return ++counts->image <= (stage ? limits->maxPerStageDescriptorSampledImages
                                         : limits->maxDescriptorSetSampledImages);
    default:
        return false;
    }
}

static const char *make_pipeline_layout(struct game_vk *ctx, const struct game_command *cmd,
                                        struct game_vk_resource *out) {
    const VkPhysicalDeviceLimits *limits = &ctx->game->limits;
    uint32_t count = cmd->pipeline_layout.count;
    const uint32_t *groups = cmd->pipeline_layout.groups;
    if (count > limits->maxBoundDescriptorSets || (count && !groups))
        return "Invalid number of Vulkan pipeline descriptor sets.";
    VkDescriptorSetLayout *sets = calloc(count, sizeof *sets);
    const char *error = nullptr;
    if (count) {
        out->pipeline_layout.groups = calloc(count, sizeof *groups);
        if (!sets || !out->pipeline_layout.groups) {
            error = "Cannot allocate Vulkan pipeline groups.";
            goto done;
        }
        memcpy(out->pipeline_layout.groups, groups, count * sizeof *groups);
    }
    out->pipeline_layout.count = count;
    const VkShaderStageFlags masks[] = {
        VK_SHADER_STAGE_VERTEX_BIT, VK_SHADER_STAGE_FRAGMENT_BIT, VK_SHADER_STAGE_COMPUTE_BIT,
    };
    struct descriptor_counts total = {}, per_stage[3] = {};
    for (uint32_t i = 0; i < count; i++) {
        const struct game_vk_resource *group = game_vk_get(ctx, GAME_BIND_GROUP_LAYOUT, groups[i]);
        if (!group) {
            error = "Missing Vulkan group layout.";
            goto done;
        }
        sets[i] = group->group_layout.layout;
        for (uint32_t j = 0; j < group->group_layout.count; j++) {
            const struct game_binding_layout *entry = &group->group_layout.entries[j];
            if (!count_descriptor(&total, limits, entry->kind, false)) {
                error = "Vulkan pipeline layout exceeds the device descriptor limit.";
                goto done;
            }
            for (unsigned s = 0; s < 3; s++) {
                if ((stages(entry->visibility) & masks[s])
                    && !count_descriptor(&per_stage[s], limits, entry->kind, true)) {
                    error = "Vulkan pipeline layout exceeds a shader stage descriptor limit.";
                    goto done;
                }
            }
        }
    }
    VkPipelineLayoutCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = count,
        .pSetLayouts = sets,
    };
    VkPipelineLayout layout;
    if (vkCreatePipelineLayout(ctx->game->device, &info, nullptr, &layout) != VK_SUCCESS)
        error = "Cannot create Vulkan pipeline layout.";
    else
        out->pipeline_layout.layout = layout;
done:
    free(sets);
    return error;
}

// Keep the reflection and Vulkan views of each input in the same order. The
// shader bundle records a digest of the authored order, including instance rates.
struct pipeline_inputs {
    struct world_binding *bindings;
    uint32_t binding_count;
    struct world_vertex_layout *vertices;
    struct world_attribute *attributes;
    VkVertexInputBindingDescription *buffers;
    VkVertexInputAttributeDescription *locations;
    uint32_t attribute_count;
};

static const char *input_bindings(struct game_vk *ctx, const struct game_vk_resource *layout,
                                  struct pipeline_inputs *inputs) {
    for (uint32_t i = 0; i < layout->pipeline_layout.count; i++) {
        uint32_t id = layout->pipeline_layout.groups[i];
        const struct game_vk_resource *group = game_vk_get(ctx, GAME_BIND_GROUP_LAYOUT, id);
        if (!group || group->group_layout.count > UINT32_MAX - inputs->binding_count)
            return "Missing or invalid Vulkan pipeline group layout.";
        inputs->binding_count += group->group_layout.count;
    }
    if (!inputs->binding_count)
        return nullptr;
    inputs->bindings = calloc(inputs->binding_count, sizeof *inputs->bindings);
    if (!inputs->bindings)
        return "Cannot allocate Vulkan shader bindings.";
    uint32_t next = 0;
    for (uint32_t i = 0; i < layout->pipeline_layout.count; i++) {
        uint32_t id = layout->pipeline_layout.groups[i];
        const struct game_vk_resource *group = game_vk_get(ctx, GAME_BIND_GROUP_LAYOUT, id);
        for (uint32_t j = 0; j < group->group_layout.count; j++) {
            const struct game_binding_layout *slot = &group->group_layout.entries[j];
            inputs->bindings[next++] = (struct world_binding){
                i, slot->binding, (enum vulkan_stage)slot->visibility, (enum vulkan_binding_kind)slot->kind,
            };
        }
    }
    return nullptr;
}

static const char *input_vertices(const VkPhysicalDeviceLimits *limits, const struct game_pipeline *desc,
                                  struct pipeline_inputs *inputs) {
    static const VkFormat formats[] = {
        VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32G32_SFLOAT, VK_FORMAT_R32G32B32_SFLOAT,
        VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R32_UINT, VK_FORMAT_R8G8B8A8_UNORM,
    };
    uint32_t count = desc->vertex_count;
    if (!count)
        return nullptr;
    if (!desc->vertices || count > limits->maxVertexInputBindings)
        return "Invalid Vulkan vertex buffer count.";
    for (uint32_t i = 0; i < count; i++) {
        const struct game_vertex_layout *v = &desc->vertices[i];
        if ((v->count && !v->attributes) || v->count > limits->maxVertexInputAttributes - inputs->attribute_count)
            return "Invalid Vulkan vertex attribute count.";
        inputs->attribute_count += v->count;
    }
    inputs->vertices = calloc(count, sizeof *inputs->vertices);
    inputs->buffers = calloc(count, sizeof *inputs->buffers);
    inputs->attributes = calloc(inputs->attribute_count, sizeof *inputs->attributes);
    inputs->locations = calloc(inputs->attribute_count, sizeof *inputs->locations);
    if (!inputs->vertices || !inputs->buffers
        || (inputs->attribute_count && (!inputs->attributes || !inputs->locations)))
        return "Cannot allocate Vulkan vertex descriptions.";
    uint32_t next = 0;
    for (uint32_t i = 0; i < count; i++) {
        const struct game_vertex_layout *v = &desc->vertices[i];
        inputs->vertices[i] = (struct world_vertex_layout){
            v->stride, v->instance, v->count ? &inputs->attributes[next] : nullptr, v->count,
        };
        inputs->buffers[i] = (VkVertexInputBindingDescription){
            .binding = i,
            .stride = (uint32_t)v->stride,
            .inputRate = v->instance ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX,
        };
        for (uint32_t j = 0; j < v->count; j++) {
            const struct game_attribute *a = &v->attributes[j];
            if (a->format > GAME_UNORM8X4)
                return "Unknown Vulkan vertex attribute format.";
            inputs->attributes[next] = (struct world_attribute){
                (enum world_vertex_format)a->format, a->offset, a->location,
            };
            inputs->locations[next++] = (VkVertexInputAttributeDescription){
                .binding = i,
                .location = a->location,
                .offset = (uint32_t)a->offset,
                .format = formats[a->format],
            };
        }
    }
    return nullptr;
}

static bool blend_valid(struct game_blend_component component) {
    return component.src <= GAME_ONE_MINUS_CONSTANT && component.dst <= GAME_ONE_MINUS_CONSTANT
           && component.operation <= VK_BLEND_OP_MAX;
}

static bool reads_constant(struct game_blend_component component) {
    return component.src >= GAME_CONSTANT || component.dst >= GAME_CONSTANT;
}

static VkBlendFactor factor(enum game_blend_factor f) {
    static const VkBlendFactor factors[] = {
        VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE,
        VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
        VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        VK_BLEND_FACTOR_DST_COLOR, VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR,
        VK_BLEND_FACTOR_DST_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA,
        VK_BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR,
    };
    return factors[f];
}

static const char *check_target(struct game_vk *ctx, const struct game_pipeline *desc, VkFormat format) {
    bool color = format != VK_FORMAT_UNDEFINED;
    if ((desc->fragment.length && !color && desc->format != GAME_DEPTH32_FLOAT)
        || (desc->format == GAME_DEPTH32_FLOAT && desc->write_mask)
        || (!color && (!desc->depth || desc->blend))
        || (desc->samples != 1 && desc->samples != 2 && desc->samples != 4)
        || desc->topology > GAME_TRIANGLE_STRIP || desc->cull > VK_CULL_MODE_BACK_BIT
        || desc->compare > GAME_ALWAYS || desc->write_mask > 15
        || (desc->blend && (!blend_valid(desc->color) || !blend_valid(desc->alpha))))
        return "Invalid Vulkan render pipeline description.";
#if EXACT_WORLD_PLANT_LIFE
    if (!isfinite(desc->bias_slope) || (desc->bias_slope != 0 && !desc->depth))
        return "Invalid Vulkan depth bias.";
#endif
    const VkPhysicalDeviceLimits *limits = &ctx->game->limits;
    if ((color && !(limits->framebufferColorSampleCounts & desc->samples))
        || (desc->depth && !(limits->framebufferDepthSampleCounts & desc->samples)))
        return "Unsupported Vulkan pipeline sample count.";
    VkFormatProperties features;
    if (color) {
        vkGetPhysicalDeviceFormatProperties(ctx->gpu->physical, format, &features);
        VkFormatFeatureFlags need = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT;
        if (desc->blend)
            need |= VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;
        if ((features.optimalTilingFeatures & need) != need)
            return "Unsupported Vulkan render target format or blending.";
    }
    if (desc->depth) {
        vkGetPhysicalDeviceFormatProperties(ctx->gpu->physical, VK_FORMAT_D32_SFLOAT, &features);
        if (!(features.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
            return "Unsupported Vulkan depth attachment.";
    }
    return nullptr;
}

static const char *graphics_pipeline(VkDevice device, const struct game_pipeline *desc,
                                     const struct pipeline_inputs *inputs, const struct world_stage *vertex,
                                     const struct world_stage *fragment, VkPipelineLayout layout,
                                     struct game_vk_resource *out) {
    VkPipelineShaderStageCreateInfo shaders[2] = {vertex->info};
    if (fragment)
        shaders[1] = fragment->info;
    VkPipelineVertexInputStateCreateInfo input = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = desc->vertex_count,
        .pVertexBindingDescriptions = inputs->buffers,
        .vertexAttributeDescriptionCount = inputs->attribute_count,
        .pVertexAttributeDescriptions = inputs->locations,
    };
    VkPipelineInputAssemblyStateCreateInfo assembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = (VkPrimitiveTopology)desc->topology,
    };
    VkPipelineViewportStateCreateInfo viewport = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .scissorCount = 1,
    };
    VkPipelineRasterizationStateCreateInfo raster = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = desc->cull,
        .frontFace = desc->clockwise ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
#if EXACT_WORLD_PLANT_LIFE
        .depthBiasEnable = desc->bias_slope != 0,
        .depthBiasSlopeFactor = desc->bias_slope,
#endif
    };
    VkPipelineMultisampleStateCreateInfo samples = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = (VkSampleCountFlagBits)desc->samples,
    };
    VkPipelineDepthStencilStateCreateInfo depth = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = desc->depth && (desc->depth_write || desc->compare != GAME_ALWAYS),
        .depthWriteEnable = desc->depth && desc->depth_write,
        .depthCompareOp = (VkCompareOp)desc->compare,
    };
    VkPipelineColorBlendAttachmentState attachment = {.colorWriteMask = desc->write_mask};
    if (desc->blend) {
        attachment.blendEnable = VK_TRUE;
        attachment.srcColorBlendFactor = factor(desc->color.src);
        attachment.dstColorBlendFactor = factor(desc->color.dst);
        attachment.colorBlendOp = (VkBlendOp)desc->color.operation;
        attachment.srcAlphaBlendFactor = factor(desc->alpha.src);
        attachment.dstAlphaBlendFactor = factor(desc->alpha.dst);
        attachment.alphaBlendOp = (VkBlendOp)desc->alpha.operation;
    }
    bool color = out->pipeline.format != VK_FORMAT_UNDEFINED;
    VkPipelineColorBlendStateCreateInfo blend = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = color ? 1 : 0,
        .pAttachments = color ? &attachment : nullptr,
    };
    out->pipeline.constant = desc->blend && (reads_constant(desc->color) || reads_constant(desc->alpha));
    VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
                               VK_DYNAMIC_STATE_BLEND_CONSTANTS};
    VkPipelineDynamicStateCreateInfo dynamic = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = out->pipeline.constant ? 3 : 2,
        .pDynamicStates = states,
    };
    VkRenderPass pass;
    bool resolve = color && desc->samples > 1;
    if (game_vk_pass_new(device, out->pipeline.format, desc->samples, desc->depth, resolve, nullptr, &pass)
        != VK_SUCCESS)
        return "Cannot create compatible Vulkan render pass.";
    VkGraphicsPipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = fragment ? 2 : 1,
        .pStages = shaders,
        .pVertexInputState = &input,
        .pInputAssemblyState = &assembly,
        .pViewportState = &viewport,
        .pRasterizationState = &raster,
        .pMultisampleState = &samples,
        .pDepthStencilState = &depth,
        .pColorBlendState = &blend,
        .pDynamicState = &dynamic,
        .layout = layout,
        .renderPass = pass,
    };
    VkResult result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr,
                                                &out->pipeline.pipeline);
    vkDestroyRenderPass(device, pass, nullptr);
    if (result != VK_SUCCESS)
        return "Cannot create Vulkan graphics pipeline.";
    out->pipeline.layout = desc->layout;
    out->pipeline.vertex_count = desc->vertex_count;
    out->pipeline.samples = desc->samples;
    out->pipeline.depth = desc->depth;
    out->pipeline.vertex = vertex->reflection;
    out->pipeline.fragment = fragment ? fragment->reflection : nullptr;
    return nullptr;
}

static const char *make_compute_pipeline(struct game_vk *ctx, const struct game_command *cmd,
                                         struct game_vk_resource *out) {
    const struct game_vk_resource *layout = game_vk_get(ctx, GAME_PIPELINE_LAYOUT, cmd->compute_pipeline.layout);
    const struct game_vk_resource *shader = game_vk_get(ctx, GAME_SHADER_MODULE, cmd->compute_pipeline.shader);
    struct slice name = text(cmd->compute_pipeline.entry);
    if (!layout || !shader || !name.length || !name.at)
        return "Missing Vulkan compute pipeline layout, shader or entry point.";
    struct pipeline_inputs inputs = {};
    const char *error = input_bindings(ctx, layout, &inputs);
    const struct world_stage *compute = nullptr;
    if (!error) {
        struct world_shader_layout groups = {inputs.bindings, inputs.binding_count};
        error = world_compute_stage(ctx->gpu->shaders, shader->shader, name, groups, &compute);
    }
    free(inputs.bindings);
    if (error)
        return error;
    VkComputePipelineCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = compute->info,
        .layout = layout->pipeline_layout.layout,
    };
    if (vkCreateComputePipelines(ctx->game->device, VK_NULL_HANDLE, 1, &info, nullptr, &out->pipeline.pipeline)
        != VK_SUCCESS)
        return "Cannot create Vulkan compute pipeline.";
    out->pipeline.layout = cmd->compute_pipeline.layout;
    out->pipeline.vertex = compute->reflection;
    return nullptr;
}

static const char *make_pipeline(struct game_vk *ctx, const struct game_pipeline *desc,
                                 struct game_vk_resource *out) {
    const struct game_vk_resource *layout = game_vk_get(ctx, GAME_PIPELINE_LAYOUT, desc->layout);
    const struct game_vk_resource *shader = game_vk_get(ctx, GAME_SHADER_MODULE, desc->shader);
    if (!layout || !shader || !desc->vertex.length || !desc->vertex.at
        || (desc->fragment.length && !desc->fragment.at))
        return "Missing Vulkan pipeline layout, shader module or entry point.";
    struct slice fragment_name = text(desc->fragment);
    // A shadow pass may discard cutout pixels in a fragment shader without writing color.
    bool color = fragment_name.length && desc->format != GAME_DEPTH32_FLOAT;
    out->pipeline.format = color ? game_vk_format(desc->format) : VK_FORMAT_UNDEFINED;
    const char *error = check_target(ctx, desc, out->pipeline.format);
    if (error)
        return error;
    struct pipeline_inputs inputs = {};
    error = input_bindings(ctx, layout, &inputs);
    if (!error)
        error = input_vertices(&ctx->game->limits, desc, &inputs);
    if (!error) {
        const struct world_stage *vertex, *fragment;
        struct world_shader_layout groups = {inputs.bindings, inputs.binding_count};
        error = world_render_stages(ctx->gpu->shaders, shader->shader, text(desc->vertex),
                                    fragment_name.length ? &fragment_name : nullptr, inputs.vertices,
                                    desc->vertex_count, groups, color ? 1 : 0, &vertex, &fragment);
        if (!error)
            error = graphics_pipeline(ctx->game->device, desc, &inputs, vertex, fragment,
                                      layout->pipeline_layout.layout, out);
    }
    free(inputs.locations);
    free(inputs.attributes);
    free(inputs.buffers);
    free(inputs.vertices);
    free(inputs.bindings);
    return error;
}

const char *game_vk_create_pipeline_resource(struct game_vk *ctx, const struct game_command *cmd,
                                             struct game_vk_resource *resource) {
    switch (cmd->op) {
    case GAME_CREATE_BAKED_SHADER_MODULE: {
        if (!cmd->shader.name.length || !cmd->shader.name.at || (cmd->shader.count && !cmd->shader.words))
            return "Invalid Vulkan shader selection.";
        const struct shader_selection *row = vulkan_bundle_select(ctx->gpu->bundle, text(cmd->shader.name),
                                                                  cmd->shader.words, cmd->shader.count);
        if (!row)
            return "Missing Vulkan shader selection in the game bundle.";
        // Modules belong to world_shaders. The resource borrows its immutable key.
        resource->shader = row->key;
        return nullptr;
    }
    case GAME_CREATE_SAMPLER:
        return make_sampler(ctx, cmd, resource);
    case GAME_CREATE_BIND_GROUP_LAYOUT:
        return make_group_layout(ctx, cmd, resource);
    case GAME_CREATE_BIND_GROUP:
        return make_group(ctx, cmd, resource);
    case GAME_CREATE_PIPELINE_LAYOUT:
        return make_pipeline_layout(ctx, cmd, resource);
    case GAME_CREATE_RENDER_PIPELINE:
        return make_pipeline(ctx, &cmd->pipeline, resource);
    case GAME_CREATE_COMPUTE_PIPELINE:
        return make_compute_pipeline(ctx, cmd, resource);
    default:
        return "Unknown Vulkan pipeline command.";
    }
}

void game_vk_drop_pipeline_resource(VkDevice device, struct game_vk_resource *resource) {
    switch (resource->kind) {
    case GAME_SAMPLER:
        vkDestroySampler(device, resource->sampler, nullptr);
        break;
    case GAME_BIND_GROUP_LAYOUT:
        vkDestroyDescriptorSetLayout(device, resource->group_layout.layout, nullptr);
        free(resource->group_layout.entries);
        break;
    case GAME_BIND_GROUP:
        vkDestroyDescriptorPool(device, resource->group.pool, nullptr);
        free(resource->group.entries);
        break;
    case GAME_PIPELINE_LAYOUT:
        vkDestroyPipelineLayout(device, resource->pipeline_layout.layout, nullptr);
        free(resource->pipeline_layout.groups);
        break;
    case GAME_RENDER_PIPELINE:
    case GAME_COMPUTE_PIPELINE:
        vkDestroyPipeline(device, resource->pipeline.pipeline, nullptr);
        break;
    default:
        break;
    }
}
#endif
