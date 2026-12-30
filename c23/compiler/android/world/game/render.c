// gpu/vulkan/src/render.rs and gpu/vulkan/src/ffi/render_pass.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "internal.h"

static VkAttachmentDescription attachment(VkFormat format, uint32_t samples, VkImageLayout layout, bool clear,
                                          bool discard) {
    return (VkAttachmentDescription){
        .format = format,
        .samples = samples,
        .loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = discard ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = layout,
        .finalLayout = layout,
    };
}

VkResult game_vk_pass_new(VkDevice device, VkFormat format, uint32_t samples, bool depth, bool resolve,
                          const struct game_pass *description, VkRenderPass *out) {
    struct game_pass defaults = {};
    const struct game_pass *pass = description ? description : &defaults;
    VkAttachmentDescription attachments[3];
    VkAttachmentReference color, z, target;
    VkSubpassDescription sub = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS};
    uint32_t count = 0;
    if (format != VK_FORMAT_UNDEFINED) {
        color = (VkAttachmentReference){count, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        attachments[count++] = attachment(format, samples, color.layout, pass->clear, pass->discard);
        sub.colorAttachmentCount = 1;
        sub.pColorAttachments = &color;
        if (resolve) {
            target = (VkAttachmentReference){count, color.layout};
            attachments[count] = attachment(format, 1, target.layout, false, false);
            attachments[count++].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            sub.pResolveAttachments = &target;
        }
    }
    if (depth) {
        z = (VkAttachmentReference){count, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        attachments[count++] =
            attachment(VK_FORMAT_D32_SFLOAT, samples, z.layout, pass->clear_depth, pass->discard_depth);
        sub.pDepthStencilAttachment = &z;
    }
    VkRenderPassCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = count,
        .pAttachments = attachments,
        .subpassCount = 1,
        .pSubpasses = &sub,
    };
    return vkCreateRenderPass(device, &info, nullptr, out);
}

struct target {
    VkFormat format;
    VkExtent2D size;
    uint32_t samples;
    bool depth;
};

struct draw_state {
    const struct game_vk_resource *pipeline;
    const struct game_vk_resource **groups;
    bool *vertices;
    uint64_t indices;
    float constant[4];
    bool dirty;
};

static bool valid_binding(struct game_vk *ctx, const struct game_binding *entry) {
    struct game_vk_resource *resource = game_vk_get(ctx, entry->kind, entry->handle);
    if (!resource)
        return false;
    if (entry->kind != GAME_TEXTURE_VIEW)
        return true;
    struct game_vk_resource *texture = game_vk_get(ctx, GAME_TEXTURE, resource->view.texture);
    return texture && texture->texture.layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

// A layout shared by the shadow and lighting passes can contain texture bindings
// that only the lighting stage samples.
static bool stage_bindings(struct game_vk *ctx, const struct vulkan_entry *stage, uint32_t slot,
                           const struct game_vk_resource *group) {
    if (!stage)
        return true;
    for (uint32_t i = 0; i < stage->binding_count; ++i) {
        const struct vulkan_binding *binding = &stage->bindings[i];
        if (binding->group != slot)
            continue;
        bool found = false;
        for (uint32_t j = 0; j < group->group.count; ++j) {
            const struct game_binding *entry = &group->group.entries[j];
            if (entry->binding == binding->binding) {
                found = entry->size >= binding->minimum_size && valid_binding(ctx, entry);
                break;
            }
        }
        if (!found)
            return false;
    }
    return true;
}

// A set can precede the pipeline that consumes it. Resolve the layout at the draw.
static const char *bind(struct game_vk *ctx, struct draw_state *state, VkPipelineBindPoint point) {
    if (!state->pipeline)
        return "Missing Vulkan pipeline for a draw or dispatch.";
    const typeof(state->pipeline->pipeline) *pipeline = &state->pipeline->pipeline;
    const struct game_vk_resource *layout = game_vk_get(ctx, GAME_PIPELINE_LAYOUT, pipeline->layout);
    if (!layout || layout->pipeline_layout.count > ctx->game->limits.maxBoundDescriptorSets)
        return "Missing Vulkan pipeline layout.";
    if (point == VK_PIPELINE_BIND_POINT_GRAPHICS)
        for (uint32_t i = 0; i < pipeline->vertex_count; ++i)
            if (!state->vertices[i])
                return "Missing Vulkan vertex buffer.";
    for (uint32_t i = 0; i < layout->pipeline_layout.count; ++i) {
        const struct game_vk_resource *group = state->groups[i];
        if (!group || layout->pipeline_layout.groups[i] != group->group.layout)
            return "Incompatible Vulkan bind group.";
        if (!stage_bindings(ctx, pipeline->vertex, i, group) ||
            !stage_bindings(ctx, pipeline->fragment, i, group))
            return "A Vulkan binding is absent, too short, or not prepared for sampling.";
        vkCmdBindDescriptorSets(ctx->gpu->command, point, layout->pipeline_layout.layout, i, 1,
                                &group->group.set, 0, nullptr);
    }
    if (point == VK_PIPELINE_BIND_POINT_GRAPHICS && pipeline->constant)
        vkCmdSetBlendConstants(ctx->gpu->command, state->constant);
    state->dirty = false;
    return nullptr;
}

static bool valid_viewport(const struct game_viewport *v, const VkPhysicalDeviceLimits *limits) {
    return v->width > 0 && v->height > 0 && v->width <= limits->maxViewportDimensions[0]
           && v->height <= limits->maxViewportDimensions[1] && v->x >= limits->viewportBoundsRange[0]
           && v->y >= limits->viewportBoundsRange[0] && v->x + v->width <= limits->viewportBoundsRange[1]
           && v->y + v->height <= limits->viewportBoundsRange[1] && v->min_depth >= 0 && v->min_depth <= 1
           && v->max_depth >= 0 && v->max_depth <= 1;
}

static void viewport(VkCommandBuffer command, struct game_viewport view) {
    VkViewport v = {view.x, view.y + view.height, view.width, -view.height, view.min_depth, view.max_depth};
    vkCmdSetViewport(command, 0, 1, &v);
}

static const char *encode(struct game_vk *ctx, struct draw_state *state, struct target target,
                          const struct game_command *cmd) {
    VkCommandBuffer command = ctx->gpu->command;
    const VkPhysicalDeviceLimits *limits = &ctx->game->limits;
    switch (cmd->op) {
    case GAME_SET_PIPELINE: {
        const struct game_vk_resource *r = game_vk_get(ctx, GAME_RENDER_PIPELINE, cmd->handle);
        if (!r || r->pipeline.samples != target.samples || r->pipeline.format != target.format
            || r->pipeline.depth != target.depth || r->pipeline.vertex_count > limits->maxVertexInputBindings)
            return "Vulkan render pipeline does not match the current pass.";
        if (r != state->pipeline) {
            vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, r->pipeline.pipeline);
            state->pipeline = r;
            state->dirty = true;
        }
        break;
    }
    case GAME_SET_BIND_GROUP: {
        const struct game_vk_resource *r = game_vk_get(ctx, GAME_BIND_GROUP, cmd->handle);
        if (!r || cmd->group_index >= limits->maxBoundDescriptorSets)
            return "Missing Vulkan group or invalid group index.";
        if (r != state->groups[cmd->group_index]) {
            state->groups[cmd->group_index] = r;
            state->dirty = true;
        }
        break;
    }
    case GAME_SET_VERTEX_BUFFER:
    case GAME_SET_INDEX_BUFFER: {
        const struct game_vk_resource *r = game_vk_get(ctx, GAME_BUFFER, cmd->handle);
        bool index = cmd->op == GAME_SET_INDEX_BUFFER;
        const typeof(cmd->set_buffer) *b = &cmd->set_buffer;
        if (!r || !(r->buffer.usage & (index ? GAME_INDEX : GAME_VERTEX_BUFFER))
            || b->offset >= r->buffer.size || b->size > r->buffer.size - b->offset)
            return "Invalid Vulkan vertex or index buffer.";
        if (index) {
            uint32_t width = b->index32 ? 4 : 2;
            if (b->offset % width || b->size % width)
                return "Unaligned Vulkan index buffer.";
            state->indices = b->size / width;
            vkCmdBindIndexBuffer(command, r->buffer.buffer, b->offset,
                                 b->index32 ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
        } else {
            if (b->slot >= limits->maxVertexInputBindings)
                return "Invalid Vulkan vertex buffer index.";
            state->vertices[b->slot] = true;
            vkCmdBindVertexBuffers(command, b->slot, 1, &r->buffer.buffer, &b->offset);
        }
        break;
    }
    case GAME_SET_VIEWPORT:
        if (!valid_viewport(&cmd->viewport, limits))
            return "Vulkan viewport exceeds the device limits.";
        viewport(command, cmd->viewport);
        break;
    case GAME_SET_SCISSOR: {
        struct game_rect rect = cmd->scissor;
        if (rect.x > target.size.width || rect.width > target.size.width - rect.x
            || rect.y > target.size.height || rect.height > target.size.height - rect.y)
            return "Vulkan scissor exceeds its render target.";
        VkRect2D clip = {{(int32_t)rect.x, (int32_t)rect.y}, {rect.width, rect.height}};
        vkCmdSetScissor(command, 0, 1, &clip);
        break;
    }
    case GAME_SET_BLEND_CONSTANT:
        memcpy(state->constant, cmd->blend_constant, sizeof state->constant);
        state->dirty = true;
        break;
    case GAME_DRAW:
    case GAME_DRAW_INDEXED:
    case GAME_DRAW_INDEXED_INDIRECT: {
        const typeof(cmd->draw) *draw = &cmd->draw;
        if (state->dirty) {
            const char *error = bind(ctx, state, VK_PIPELINE_BIND_POINT_GRAPHICS);
            if (error)
                return error;
        }
        if (cmd->op == GAME_DRAW_INDEXED_INDIRECT) {
            const struct game_vk_resource *r = game_vk_get(ctx, GAME_BUFFER, cmd->handle);
            const uint32_t stride = sizeof(VkDrawIndexedIndirectCommand);
            enum { INDIRECT_FIRST_INSTANCE = 1 };
            if (!(ctx->gpu->capabilities & INDIRECT_FIRST_INSTANCE) || !state->indices || !r
                || !(r->buffer.usage & GAME_INDIRECT) || cmd->indirect_offset % 4
                || cmd->indirect_offset > r->buffer.size || stride > r->buffer.size - cmd->indirect_offset)
                return "Invalid Vulkan indexed indirect draw.";
            vkCmdDrawIndexedIndirect(command, r->buffer.buffer, cmd->indirect_offset, 1, stride);
        } else if (cmd->op == GAME_DRAW_INDEXED) {
            if (!state->indices || (uint64_t)draw->first + draw->count > state->indices)
                return "Vulkan draw exceeds the index buffer.";
            vkCmdDrawIndexed(command, draw->count, draw->instances, draw->first, draw->base_vertex,
                             draw->first_instance);
        } else {
            vkCmdDraw(command, draw->count, draw->instances, draw->first, draw->first_instance);
        }
        break;
    }
    default:
        return "Unexpected command inside a Vulkan render pass.";
    }
    return nullptr;
}

static struct game_vk_texture *attachment_texture(struct game_vk *ctx, uint32_t id, VkImageView *out) {
    struct game_vk_resource *view = game_vk_get(ctx, GAME_TEXTURE_VIEW, id);
    if (!view)
        return nullptr;
    struct game_vk_resource *r = game_vk_get(ctx, GAME_TEXTURE, view->view.texture);
    if (!r || !(r->texture.usage & GAME_RENDER_ATTACHMENT) || r->texture.layers != 1
        || r->texture.levels != 1)
        return nullptr;
    *out = view->view.view;
    return &r->texture;
}

static bool same_size(const struct game_vk_texture *a, const struct game_vk_texture *b) {
    return a->size.width == b->size.width && a->size.height == b->size.height;
}

static const char *begin(struct game_vk *ctx, struct game_pass pass, struct target *target) {
    VkImageView views[3];
    VkClearValue values[3] = {};
    uint32_t count = 0;
    struct game_vk_texture *color = pass.view ? attachment_texture(ctx, pass.view, &views[count++]) : nullptr;
    struct game_vk_texture *resolve =
        pass.resolve ? attachment_texture(ctx, pass.resolve, &views[count++]) : nullptr;
    struct game_vk_texture *depth =
        pass.depth ? attachment_texture(ctx, pass.depth, &views[count++]) : nullptr;
    if ((!color && !depth) || (pass.view && !color) || (pass.depth && !depth) || (pass.resolve && !resolve)
        || (color && color->aspect != VK_IMAGE_ASPECT_COLOR_BIT)
        || (depth && depth->aspect != VK_IMAGE_ASPECT_DEPTH_BIT))
        return "Missing or incompatible Vulkan render attachment.";
    if (color && depth && (!same_size(color, depth) || color->samples != depth->samples))
        return "Vulkan color and depth targets have different extents or samples.";
    if (resolve
        && (!color || color->samples == 1 || resolve->samples != 1 || !same_size(color, resolve)
            || color->format != resolve->format))
        return "Incompatible Vulkan resolve target.";
    struct game_vk_texture *first = color ? color : depth;
    *target = (struct target){color ? color->format : VK_FORMAT_UNDEFINED, first->size, first->samples,
                              depth != nullptr};
    if (target->size.width > ctx->game->limits.maxFramebufferWidth
        || target->size.height > ctx->game->limits.maxFramebufferHeight)
        return "Vulkan framebuffer exceeds device limits.";
    if (pass.read_count && !pass.reads)
        return "Missing Vulkan render pass texture list.";
    for (uint32_t i = 0; i < pass.read_count; ++i) {
        struct game_vk_resource *resource = game_vk_get(ctx, GAME_TEXTURE, pass.reads[i]);
        if (!resource || &resource->texture == color || &resource->texture == resolve
            || &resource->texture == depth)
            return "Invalid read in Vulkan render pass.";
        const char *error = game_vk_sample(ctx, &resource->texture);
        if (error)
            return error;
    }
    if (color) {
        game_vk_transition(ctx, color, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        if (pass.clear)
            memcpy(values[0].color.float32, pass.color, sizeof pass.color);
        pass.clear |= !color->initialized;
        color->initialized = !pass.discard;
    }
    if (resolve) {
        game_vk_transition(ctx, resolve, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        resolve->initialized = true;
    }
    if (depth) {
        game_vk_transition(ctx, depth, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        if (pass.clear_depth)
            values[count - 1].depthStencil.depth = pass.depth_value;
        pass.clear_depth |= !depth->initialized;
        depth->initialized = !pass.discard_depth;
    }
    struct game_vk_pass *active = calloc(1, sizeof *active);
    if (!active)
        return "Cannot allocate Vulkan render pass record.";
    active->next = ctx->flight->passes;
    ctx->flight->passes = active;
    VkDevice device = ctx->game->device;
    VkRenderPass raw;
    if (game_vk_pass_new(device, target->format, target->samples, target->depth, resolve != nullptr, &pass,
                         &raw)
        != VK_SUCCESS)
        return "Cannot create Vulkan game render pass.";
    active->pass = raw;
    VkFramebufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = raw,
        .attachmentCount = count,
        .pAttachments = views,
        .width = target->size.width,
        .height = target->size.height,
        .layers = 1,
    };
    VkFramebuffer framebuffer;
    if (vkCreateFramebuffer(device, &info, nullptr, &framebuffer) != VK_SUCCESS)
        return "Cannot create Vulkan game framebuffer.";
    active->framebuffer = framebuffer;
    VkRect2D area = {.extent = target->size};
    VkRenderPassBeginInfo start = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = raw,
        .framebuffer = framebuffer,
        .renderArea = area,
        .clearValueCount = count,
        .pClearValues = values,
    };
    vkCmdBeginRenderPass(ctx->gpu->command, &start, VK_SUBPASS_CONTENTS_INLINE);
    viewport(ctx->gpu->command, (struct game_viewport){0, 0, target->size.width, target->size.height, 0, 1});
    vkCmdSetScissor(ctx->gpu->command, 0, 1, &area);
    return nullptr;
}

const char *game_vk_render(struct game_vk *ctx, uint32_t *cursor) {
    const VkPhysicalDeviceLimits *limits = &ctx->game->limits;
    struct draw_state state = {.dirty = true};
    state.groups = calloc(limits->maxBoundDescriptorSets, sizeof *state.groups);
    state.vertices = calloc(limits->maxVertexInputBindings, sizeof *state.vertices);
    struct target target;
    const char *error = !state.groups || !state.vertices
                            ? "Cannot allocate Vulkan draw bindings."
                            : begin(ctx, ctx->frame->commands[*cursor].pass, &target);
    if (!error) {
        bool closed = false;
        while (++*cursor < ctx->frame->count) {
            const struct game_command *cmd = &ctx->frame->commands[*cursor];
            if (cmd->op == GAME_END_RENDER_PASS) {
                closed = true;
                break;
            }
            error = encode(ctx, &state, target, cmd);
            if (error)
                break;
        }
        vkCmdEndRenderPass(ctx->gpu->command);
        if (!error && !closed)
            error = "Unclosed Vulkan render pass.";
    }
    free(state.groups);
    free(state.vertices);
    return error;
}

static void compute_barrier(VkCommandBuffer command, bool before) {
    VkMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = before ? VK_ACCESS_MEMORY_WRITE_BIT : VK_ACCESS_SHADER_WRITE_BIT,
        .dstAccessMask = before ? VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
                                : VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
    };
    vkCmdPipelineBarrier(command,
                         before ? VK_PIPELINE_STAGE_ALL_COMMANDS_BIT : VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         before ? VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 1, &barrier, 0, nullptr, 0, nullptr);
}

static const char *dispatch(struct game_vk *ctx, struct draw_state *state, const struct game_command *cmd) {
    VkCommandBuffer command = ctx->gpu->command;
    const VkPhysicalDeviceLimits *limits = &ctx->game->limits;
    switch (cmd->op) {
    case GAME_SET_COMPUTE_PIPELINE:
        state->pipeline = game_vk_get(ctx, GAME_COMPUTE_PIPELINE, cmd->handle);
        if (!state->pipeline)
            return "Missing Vulkan compute pipeline.";
        vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_COMPUTE, state->pipeline->pipeline.pipeline);
        state->dirty = true;
        return nullptr;
    case GAME_SET_COMPUTE_BIND_GROUP: {
        const struct game_vk_resource *group = game_vk_get(ctx, GAME_BIND_GROUP, cmd->handle);
        if (!group || cmd->group_index >= limits->maxBoundDescriptorSets)
            return "Invalid Vulkan compute group.";
        state->groups[cmd->group_index] = group;
        state->dirty = true;
        return nullptr;
    }
    case GAME_DISPATCH_WORKGROUPS:
        if (cmd->dispatch.x > limits->maxComputeWorkGroupCount[0]
            || cmd->dispatch.y > limits->maxComputeWorkGroupCount[1]
            || cmd->dispatch.z > limits->maxComputeWorkGroupCount[2])
            return "Vulkan dispatch exceeds the device workgroup limit.";
        if (state->dirty) {
            const char *error = bind(ctx, state, VK_PIPELINE_BIND_POINT_COMPUTE);
            if (error)
                return error;
        }
        // The cull shader writes the next draw's instance buffer and indirect arguments.
        compute_barrier(command, true);
        vkCmdDispatch(command, cmd->dispatch.x, cmd->dispatch.y, cmd->dispatch.z);
        compute_barrier(command, false);
        return nullptr;
    default:
        return "Unexpected command in a Vulkan compute pass.";
    }
}

const char *game_vk_compute(struct game_vk *ctx, uint32_t *cursor) {
    struct draw_state state = {.dirty = true};
    state.groups = calloc(ctx->game->limits.maxBoundDescriptorSets, sizeof *state.groups);
    if (!state.groups)
        return "Cannot allocate Vulkan compute bindings.";
    const char *error = nullptr;
    while (++*cursor < ctx->frame->count) {
        const struct game_command *cmd = &ctx->frame->commands[*cursor];
        if (cmd->op == GAME_END_COMPUTE_PASS)
            break;
        error = dispatch(ctx, &state, cmd);
        if (error)
            break;
    }
    free(state.groups);
    return *cursor == ctx->frame->count ? "Unclosed Vulkan compute pass." : error;
}
#endif
