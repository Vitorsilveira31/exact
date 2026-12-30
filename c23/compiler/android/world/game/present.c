// gpu/vulkan/src/ffi/present_draw.rs and encode.rs (LLP 1187.001 B3, 1226.002 D1)
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "internal.h"

// The precompiled fullscreen triangle and linear sampling fragment shader.
static const uint32_t PRESENT_VS_SPV[] = {
    119734787, 66304, 28, 89, 0, 131089, 1, 393227, 1, 1280527431, 1685353262, 808793134, 0,
    196622, 0, 1, 589839, 0, 39, 1834972022, 7235937, 29, 32, 34, 36, 327752, 8, 0, 35, 0, 327752,
    8, 1, 35, 16, 262215, 29, 11, 42, 262215, 32, 11, 0, 262215, 34, 30, 0, 262215, 36, 11, 1,
    131091, 2, 196630, 4, 32, 589849, 3, 4, 1, 0, 0, 0, 1, 0, 131098, 5, 262167, 6, 4, 4, 262167,
    7, 4, 2, 262174, 8, 6, 7, 262165, 9, 32, 0, 327713, 11, 9, 9, 9, 131092, 15, 262187, 9, 16, 0,
    262187, 9, 18, 1, 262176, 30, 1, 9, 262203, 30, 29, 1, 262176, 33, 3, 6, 262203, 33, 32, 3,
    262176, 35, 3, 7, 262203, 35, 34, 3, 262176, 37, 3, 4, 262203, 37, 36, 3, 262187, 4, 38,
    1065353216, 196641, 40, 2, 262187, 9, 41, 3, 262187, 4, 42, 0, 262187, 4, 43, 1073741824,
    262187, 9, 44, 2, 262176, 46, 7, 7, 196654, 7, 47, 262176, 49, 7, 8, 196654, 8, 50, 262176, 77,
    7, 6, 327734, 9, 10, 0, 11, 196663, 9, 12, 196663, 9, 13, 131320, 14, 327850, 15, 17, 13, 16,
    393385, 9, 19, 17, 18, 13, 327814, 9, 20, 12, 19, 131326, 20, 65592, 327734, 9, 21, 0, 11,
    196663, 9, 22, 196663, 9, 23, 131320, 24, 327850, 15, 25, 23, 16, 393385, 9, 26, 25, 18, 23,
    327817, 9, 27, 22, 26, 131326, 27, 65592, 327734, 2, 39, 0, 40, 131320, 28, 327739, 46, 45, 7,
    47, 327739, 49, 48, 7, 50, 262205, 9, 31, 29, 196670, 36, 38, 131321, 51, 131320, 51, 393273,
    9, 52, 10, 31, 41, 393273, 9, 53, 21, 31, 41, 327850, 15, 54, 53, 18, 393385, 4, 55, 54, 43,
    42, 327850, 15, 56, 53, 44, 393385, 4, 57, 56, 43, 42, 327760, 7, 58, 55, 57, 196670, 45, 58,
    327850, 15, 59, 52, 18, 196855, 60, 0, 262394, 59, 61, 62, 131320, 61, 327811, 4, 63, 38, 57,
    327760, 7, 64, 63, 55, 196670, 45, 64, 131321, 60, 131320, 62, 327850, 15, 65, 52, 44, 196855,
    66, 0, 262394, 65, 67, 68, 131320, 67, 327811, 4, 69, 38, 55, 327811, 4, 70, 38, 57, 327760, 7,
    71, 69, 70, 196670, 45, 71, 131321, 66, 131320, 68, 327850, 15, 72, 52, 41, 196855, 73, 0,
    262394, 72, 74, 73, 131320, 74, 327811, 4, 75, 38, 55, 327760, 7, 76, 57, 75, 196670, 45, 76,
    131321, 73, 131320, 73, 131321, 66, 131320, 66, 131321, 60, 131320, 60, 327813, 4, 78, 55, 43,
    327811, 4, 79, 78, 38, 327813, 4, 80, 57, 43, 327811, 4, 81, 80, 38, 458832, 6, 82, 79, 81, 42,
    38, 327745, 77, 83, 48, 16, 196670, 83, 82, 262205, 7, 84, 45, 327745, 46, 85, 48, 18, 196670,
    85, 84, 262205, 8, 86, 48, 327761, 6, 87, 86, 0, 196670, 32, 87, 327761, 7, 88, 86, 1, 196670,
    34, 88, 65789, 65592,
};

static const uint32_t PRESENT_FS_SPV[] = {
    119734787, 66304, 28, 33, 0, 131089, 1, 393227, 1, 1280527431, 1685353262, 808793134, 0,
    196622, 0, 1, 524303, 4, 24, 1834972006, 7235937, 16, 19, 22, 196624, 24, 7, 327752, 8, 0, 35,
    0, 327752, 8, 1, 35, 16, 262215, 10, 34, 0, 262215, 10, 33, 0, 262215, 12, 34, 0, 262215, 12,
    33, 1, 262215, 16, 11, 15, 262215, 19, 30, 0, 262215, 22, 30, 0, 131091, 2, 196630, 4, 32,
    589849, 3, 4, 1, 0, 0, 0, 1, 0, 131098, 5, 262167, 6, 4, 4, 262167, 7, 4, 2, 262174, 8, 6, 7,
    262165, 9, 32, 0, 262176, 11, 0, 3, 262203, 11, 10, 0, 262176, 13, 0, 5, 262203, 13, 12, 0,
    262176, 17, 1, 6, 262203, 17, 16, 1, 262176, 20, 1, 7, 262203, 20, 19, 1, 262176, 23, 3, 6,
    262203, 23, 22, 3, 196641, 25, 2, 196635, 30, 3, 327734, 2, 24, 0, 25, 131320, 14, 262205, 6,
    18, 16, 262205, 7, 21, 19, 327760, 8, 15, 18, 21, 262205, 3, 26, 10, 262205, 5, 27, 12, 131321,
    28, 131320, 28, 327761, 7, 29, 15, 1, 327766, 30, 31, 26, 27, 327767, 6, 32, 31, 29, 196670,
    22, 32, 65789, 65592,
};

struct game_vk_drawer {
    VkSampler sampler;
    VkDescriptorSetLayout set_layout;
    VkPipelineLayout layout;
    VkDescriptorPool pool;
    VkDescriptorSet sets[WORLD_GPU_SLOTS];
    VkRenderPass pass;
    VkPipeline pipeline;
};

void game_vk_drawer_close(struct world_game_executor *game) {
    struct game_vk_drawer *drawer = game->drawer;
    if (!drawer)
        return;
    VkDevice device = game->device;
    vkDestroyPipeline(device, drawer->pipeline, nullptr);
    vkDestroyRenderPass(device, drawer->pass, nullptr);
    vkDestroyDescriptorPool(device, drawer->pool, nullptr);
    vkDestroyPipelineLayout(device, drawer->layout, nullptr);
    vkDestroyDescriptorSetLayout(device, drawer->set_layout, nullptr);
    vkDestroySampler(device, drawer->sampler, nullptr);
    free(drawer);
    game->drawer = nullptr;
}

static VkResult descriptors(VkDevice device, struct game_vk_drawer *drawer) {
    VkSamplerCreateInfo sampler = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
    };
    VkSampler made_sampler;
    VkResult result = vkCreateSampler(device, &sampler, nullptr, &made_sampler);
    if (result != VK_SUCCESS)
        return result;
    drawer->sampler = made_sampler;
    const VkDescriptorSetLayoutBinding bindings[] = {
        {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .descriptorCount = 1,
         .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT},
        {.binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .descriptorCount = 1,
         .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT},
    };
    VkDescriptorSetLayoutCreateInfo set_info = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 2, .pBindings = bindings,
    };
    VkDescriptorSetLayout set_layout;
    result = vkCreateDescriptorSetLayout(device, &set_info, nullptr, &set_layout);
    if (result != VK_SUCCESS)
        return result;
    drawer->set_layout = set_layout;
    VkPipelineLayoutCreateInfo layout = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &drawer->set_layout,
    };
    VkPipelineLayout made_layout;
    result = vkCreatePipelineLayout(device, &layout, nullptr, &made_layout);
    if (result != VK_SUCCESS)
        return result;
    drawer->layout = made_layout;
    // The executor accepts one final present per frame. A slot is idle before its set is updated.
    const VkDescriptorPoolSize sizes[] = {
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, WORLD_GPU_SLOTS},
        {VK_DESCRIPTOR_TYPE_SAMPLER, WORLD_GPU_SLOTS},
    };
    VkDescriptorPoolCreateInfo pool = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = WORLD_GPU_SLOTS,
        .poolSizeCount = 2, .pPoolSizes = sizes,
    };
    VkDescriptorPool made_pool;
    result = vkCreateDescriptorPool(device, &pool, nullptr, &made_pool);
    if (result != VK_SUCCESS)
        return result;
    drawer->pool = made_pool;
    VkDescriptorSetLayout layouts[WORLD_GPU_SLOTS];
    for (uint32_t i = 0; i < WORLD_GPU_SLOTS; ++i)
        layouts[i] = drawer->set_layout;
    VkDescriptorSetAllocateInfo allocate = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = drawer->pool, .descriptorSetCount = WORLD_GPU_SLOTS, .pSetLayouts = layouts,
    };
    return vkAllocateDescriptorSets(device, &allocate, drawer->sets);
}

static VkResult present_pass(VkDevice device, VkFormat format, VkRenderPass *pass) {
    VkAttachmentDescription attachment = {
        .format = format, .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };
    VkAttachmentReference color = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass = {
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &color,
    };
    VkRenderPassCreateInfo create = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1, .pAttachments = &attachment, .subpassCount = 1, .pSubpasses = &subpass,
    };
    VkRenderPass made;
    VkResult result = vkCreateRenderPass(device, &create, nullptr, &made);
    if (result == VK_SUCCESS)
        *pass = made;
    return result;
}

static VkResult present_pipeline(VkDevice device, struct game_vk_drawer *drawer,
                                 VkShaderModule vertex, VkShaderModule fragment) {
    VkPipelineShaderStageCreateInfo stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT,
         .module = vertex, .pName = "vs_main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
         .module = fragment, .pName = "fs_main"},
    };
    VkPipelineVertexInputStateCreateInfo input = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo assembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    VkPipelineViewportStateCreateInfo viewport = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1,
    };
    VkPipelineRasterizationStateCreateInfo raster = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1,
    };
    VkPipelineMultisampleStateCreateInfo samples = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    VkPipelineColorBlendAttachmentState attachment = {
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT
                          | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };
    VkPipelineColorBlendStateCreateInfo blend = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 1, .pAttachments = &attachment,
    };
    VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = states,
    };
    VkGraphicsPipelineCreateInfo create = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2, .pStages = stages,
        .pVertexInputState = &input, .pInputAssemblyState = &assembly, .pViewportState = &viewport,
        .pRasterizationState = &raster, .pMultisampleState = &samples, .pColorBlendState = &blend,
        .pDynamicState = &dynamic, .layout = drawer->layout, .renderPass = drawer->pass,
    };
    VkPipeline made;
    VkResult result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &create, nullptr, &made);
    if (result == VK_SUCCESS)
        drawer->pipeline = made;
    return result;
}

static VkShaderModule present_shader(VkDevice device, const uint32_t *words, size_t bytes) {
    VkShaderModuleCreateInfo create = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = bytes, .pCode = words,
    };
    VkShaderModule made;
    return vkCreateShaderModule(device, &create, nullptr, &made) == VK_SUCCESS ? made : VK_NULL_HANDLE;
}

static bool prepare_drawer(struct game_vk *ctx) {
    struct world_game_executor *game = ctx->game;
    if (game->drawer)
        return true;
    struct game_vk_drawer *drawer = calloc(1, sizeof *drawer);
    if (!drawer)
        return false;
    game->drawer = drawer;
    VkDevice device = game->device;
    VkShaderModule vertex = present_shader(device, PRESENT_VS_SPV, sizeof PRESENT_VS_SPV);
    VkShaderModule fragment = present_shader(device, PRESENT_FS_SPV, sizeof PRESENT_FS_SPV);
    bool ok = vertex && fragment && descriptors(device, drawer) == VK_SUCCESS
              && present_pass(device, ctx->gpu->format, &drawer->pass) == VK_SUCCESS
              && present_pipeline(device, drawer, vertex, fragment) == VK_SUCCESS;
    vkDestroyShaderModule(device, fragment, nullptr);
    vkDestroyShaderModule(device, vertex, nullptr);
    if (!ok)
        game_vk_drawer_close(game);
    return ok;
}

static VkImageView color_view(struct game_vk *ctx, const struct game_vk_texture *texture) {
    struct game_vk_resource *view = game_vk_temporary(ctx, GAME_TEXTURE_VIEW);
    if (!view)
        return VK_NULL_HANDLE;
    VkImageViewCreateInfo create = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = texture->image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = texture->format,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    VkImageView made;
    if (vkCreateImageView(ctx->game->device, &create, nullptr, &made) != VK_SUCCESS)
        return VK_NULL_HANDLE;
    view->view.view = made;
    return made;
}

static VkFramebuffer framebuffer(struct game_vk *ctx, VkImageView target) {
    VkFramebufferCreateInfo create = {
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = ctx->game->drawer->pass,
        .attachmentCount = 1, .pAttachments = &target, .layers = 1,
        .width = ctx->gpu->extent.width, .height = ctx->gpu->extent.height,
    };
    struct game_vk_pass *held = calloc(1, sizeof *held);
    if (!held)
        return VK_NULL_HANDLE;
    if (vkCreateFramebuffer(ctx->game->device, &create, nullptr, &held->framebuffer) != VK_SUCCESS) {
        free(held);
        return VK_NULL_HANDLE;
    }
    // The drawer owns the render pass. Only the framebuffer retires with this submission.
    held->next = ctx->flight->passes;
    ctx->flight->passes = held;
    return held->framebuffer;
}

static VkDescriptorSet bind_picture(struct game_vk *ctx, VkImageView view) {
    struct game_vk_drawer *drawer = ctx->game->drawer;
    VkDescriptorSet set = drawer->sets[ctx->gpu->slot];
    VkDescriptorImageInfo image = {.imageView = view, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo sampler = {.sampler = drawer->sampler};
    VkWriteDescriptorSet writes[] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .pImageInfo = &image},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 1,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &sampler},
    };
    vkUpdateDescriptorSets(ctx->game->device, 2, writes, 0, nullptr);
    return set;
}

static const char *draw_picture(struct game_vk *ctx, struct game_vk_texture *source,
                                struct game_vk_texture *target, VkImageView target_view, uint32_t first) {
    if (!prepare_drawer(ctx))
        return "Cannot create the Vulkan presentation pipeline.";
    const char *error = game_vk_sample(ctx, source);
    if (error)
        return error;
    struct game_vk_resource *view = game_vk_get(ctx, GAME_TEXTURE_VIEW, ctx->frame->view);
    VkImageView sampled = view && view->view.texture == ctx->frame->picture
                              ? view->view.view : color_view(ctx, source);
    if (!sampled)
        return "Cannot create the source view for Vulkan presentation.";
    VkFramebuffer output = framebuffer(ctx, target_view);
    if (!output)
        return "Cannot create the Vulkan presentation framebuffer.";
    VkDescriptorSet set = bind_picture(ctx, sampled);
    struct game_vk_drawer *drawer = ctx->game->drawer;
    VkCommandBuffer command = ctx->gpu->command;
    VkRect2D area = {.extent = ctx->gpu->extent};
    VkViewport viewport = {.width = (float)area.extent.width, .height = (float)area.extent.height, .maxDepth = 1};
    VkRenderPassBeginInfo pass = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = drawer->pass,
        .framebuffer = output, .renderArea = area,
    };
    if (target->layout != VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL)
        game_vk_transition(ctx, target, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    vkCmdBeginRenderPass(command, &pass, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, drawer->pipeline);
    vkCmdSetViewport(command, 0, 1, &viewport);
    vkCmdSetScissor(command, 0, 1, &area);
    vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_GRAPHICS, drawer->layout, 0, 1, &set, 0, nullptr);
    vkCmdDraw(command, 3, 1, first, 0);
    vkCmdEndRenderPass(command);
    target->initialized = true;
    return nullptr;
}

static const char *copy_picture(struct game_vk *ctx, struct game_vk_texture *source, struct game_vk_texture *target) {
    if (!(source->usage & GAME_COPY_SRC) || !(ctx->gpu->usage & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
        return "Vulkan presentation requires image transfer support.";
    if (!source->initialized) {
        const char *error = game_vk_sample(ctx, source);
        if (error)
            return error;
    }
    if (source->format != target->format) {
        VkFormatProperties from, to;
        vkGetPhysicalDeviceFormatProperties(ctx->gpu->physical, source->format, &from);
        vkGetPhysicalDeviceFormatProperties(ctx->gpu->physical, target->format, &to);
        if (!(from.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_SRC_BIT)
            || !(to.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT))
            return "Unsupported Vulkan presentation format conversion.";
    }
    game_vk_transition(ctx, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    if (target->layout != VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        game_vk_transition(ctx, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageSubresourceLayers layer = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .layerCount = 1};
    VkExtent2D size = ctx->gpu->extent;
    if (source->format == target->format) {
        VkImageCopy copy = {.srcSubresource = layer, .dstSubresource = layer, .extent = {size.width, size.height, 1}};
        vkCmdCopyImage(ctx->gpu->command, source->image, source->layout, target->image, target->layout, 1, &copy);
    } else {
        VkOffset3D end = {(int32_t)size.width, (int32_t)size.height, 1};
        VkImageBlit blit = {.srcSubresource = layer, .dstSubresource = layer,
                            .srcOffsets[1] = end, .dstOffsets[1] = end};
        vkCmdBlitImage(ctx->gpu->command, source->image, source->layout, target->image, target->layout,
                       1, &blit, VK_FILTER_NEAREST);
    }
    return nullptr;
}

const char *game_vk_present(struct game_vk *ctx, const struct game_command *cmd) {
    const struct world_gpu_frame *gpu = ctx->gpu;
    struct game_vk_resource *resource = game_vk_get(ctx, GAME_TEXTURE, cmd->present.texture);
    if (!resource || !gpu->image || !gpu->extent.width || !gpu->extent.height
        || gpu->format != VK_FORMAT_R8G8B8A8_UNORM)
        return "Missing or incompatible Vulkan presentation target.";
    struct game_vk_texture *source = &resource->texture;
    if (source->layers != 1 || source->samples != 1 || source->image == gpu->image
        || (source->format != VK_FORMAT_R8G8B8A8_UNORM && source->format != VK_FORMAT_B8G8R8A8_UNORM))
        return "Vulkan presentation requires a single-layer, single-sample RGBA or BGRA image.";
    // The vertex shader looks up each destination pixel in the source using the inverse turn.
    uint32_t first;
    switch (gpu->transform) {
    case VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR:
    case VK_SURFACE_TRANSFORM_INHERIT_BIT_KHR:
        first = 0;
        break;
    case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR:
        first = 9;
        break;
    case VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR:
        first = 6;
        break;
    case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR:
        first = 3;
        break;
    default:
        return "Unsupported Vulkan presentation transform.";
    }
    struct game_vk_texture swap = {
        .image = gpu->image, .layout = gpu->layout, .format = gpu->format, .aspect = VK_IMAGE_ASPECT_COLOR_BIT,
        .size = gpu->extent, .layers = 1, .samples = 1,
    };
    const char *error;
    if (!first && source->size.width == gpu->extent.width && source->size.height == gpu->extent.height) {
        error = copy_picture(ctx, source, &swap);
    } else if (gpu->view && (gpu->usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)) {
        error = draw_picture(ctx, source, &swap, gpu->view, first);
    } else {
        // Transfer-only windows receive the finished scaled image from a temporary attachment.
        struct game_vk_resource *intermediate = game_vk_temporary(ctx, GAME_TEXTURE);
        if (!intermediate)
            return "Cannot allocate the Vulkan presentation attachment.";
        struct game_command create = {
            .op = GAME_CREATE_TEXTURE,
            .texture = {.width = gpu->extent.width, .height = gpu->extent.height, .format = GAME_RGBA8_UNORM,
                        .usage = GAME_RENDER_ATTACHMENT | GAME_COPY_SRC, .samples = 1},
        };
        error = game_vk_create_data(ctx, &create, intermediate);
        if (error)
            return error;
        struct game_vk_texture *target = &intermediate->texture;
        VkImageView view = color_view(ctx, target);
        if (!view)
            return "Cannot create the Vulkan presentation attachment view.";
        error = draw_picture(ctx, source, target, view, first);
        if (!error)
            error = copy_picture(ctx, target, &swap);
    }
    if (swap.layout != gpu->layout)
        game_vk_transition(ctx, &swap, gpu->layout);
    return error;
}
#endif
