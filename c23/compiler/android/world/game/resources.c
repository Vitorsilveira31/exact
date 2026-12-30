// gpu/vulkan/src/ffi/{buffer,resources,transient}.rs and gpu/vulkan/src/transfer.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "internal.h"

VkFormat game_vk_format(enum game_format format) {
    static const VkFormat formats[] = {
        VK_FORMAT_R8G8B8A8_UNORM,
        VK_FORMAT_R8G8B8A8_SRGB,
        VK_FORMAT_B8G8R8A8_UNORM,
        VK_FORMAT_B8G8R8A8_SRGB,
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_R8_UNORM,
        VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_FORMAT_R16G16_SFLOAT,
        VK_FORMAT_R32_UINT,
        VK_FORMAT_R32_SFLOAT,
#if EXACT_WORLD_PLANT_LIFE
        [GAME_ASTC4X4_UNORM] = VK_FORMAT_ASTC_4x4_UNORM_BLOCK,
        [GAME_ASTC4X4_SRGB] = VK_FORMAT_ASTC_4x4_SRGB_BLOCK,
        [GAME_ASTC8X8_UNORM] = VK_FORMAT_ASTC_8x8_UNORM_BLOCK,
        [GAME_ASTC8X8_SRGB] = VK_FORMAT_ASTC_8x8_SRGB_BLOCK,
        [GAME_BC7_UNORM] = VK_FORMAT_BC7_UNORM_BLOCK,
        [GAME_BC7_SRGB] = VK_FORMAT_BC7_SRGB_BLOCK,
#endif
    };
    return format < sizeof formats / sizeof *formats ? formats[format] : VK_FORMAT_UNDEFINED;
}

static uint32_t block_side(VkFormat format) {
#if EXACT_WORLD_PLANT_LIFE
    if (format == VK_FORMAT_ASTC_8x8_UNORM_BLOCK || format == VK_FORMAT_ASTC_8x8_SRGB_BLOCK)
        return 8;
    if (format == VK_FORMAT_ASTC_4x4_UNORM_BLOCK || format == VK_FORMAT_ASTC_4x4_SRGB_BLOCK
        || format == VK_FORMAT_BC7_UNORM_BLOCK || format == VK_FORMAT_BC7_SRGB_BLOCK)
        return 4;
#else
    (void)format;
#endif
    return 1;
}

static VkExtent2D mip_size(VkExtent2D size, uint32_t level) {
    uint32_t w = size.width >> level, h = size.height >> level;
    return (VkExtent2D){w ? w : 1, h ? h : 1};
}

static uint32_t pixel_bytes(VkFormat format) {
    if (format == VK_FORMAT_R8_UNORM)
        return 1;
    if (format == VK_FORMAT_R16G16B16A16_SFLOAT)
        return 8;
    return 4;
}

static bool game_memory(struct game_vk *ctx, VkMemoryRequirements needs, VkMemoryPropertyFlags required,
                        VkMemoryPropertyFlags prefer, VkDeviceMemory *memory) {
    const VkPhysicalDeviceMemoryProperties *types = &ctx->game->memory;
    uint32_t index = UINT32_MAX;
    for (uint32_t i = 0; i < types->memoryTypeCount; ++i) {
        VkMemoryPropertyFlags flags = types->memoryTypes[i].propertyFlags;
        if (!(needs.memoryTypeBits & (1u << i)) || (flags & required) != required)
            continue;
        index = i;
        if ((flags & prefer) == prefer)
            break;
    }
    if (index == UINT32_MAX)
        return false;
    VkMemoryAllocateInfo info = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                 .allocationSize = needs.size,
                                 .memoryTypeIndex = index};
    VkDeviceMemory allocation;
    if (vkAllocateMemory(ctx->game->device, &info, nullptr, &allocation) != VK_SUCCESS)
        return false;
    *memory = allocation;
    return true;
}

void game_vk_drop_data(VkDevice device, struct game_vk_resource *resource) {
    if (resource->kind == GAME_TEXTURE_VIEW) {
        vkDestroyImageView(device, resource->view.view, nullptr);
    } else if (resource->kind == GAME_TEXTURE) {
        vkDestroyImage(device, resource->texture.image, nullptr);
        vkFreeMemory(device, resource->texture.memory, nullptr);
    } else {
        vkDestroyBuffer(device, resource->buffer.buffer, nullptr);
        vkFreeMemory(device, resource->buffer.memory, nullptr);
    }
}

static const char *buffer_new(struct game_vk *ctx, struct game_vk_buffer *buffer, uint64_t size,
                              uint32_t usage, bool upload) {
    if (!size || size > UINT64_MAX - 3)
        return "Invalid Vulkan buffer size.";
    VkBufferUsageFlags flags = upload ? VK_BUFFER_USAGE_TRANSFER_SRC_BIT : VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (usage & GAME_COPY_SRC)
        flags |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    if (usage & GAME_VERTEX_BUFFER)
        flags |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    if (usage & GAME_INDEX)
        flags |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    if (usage & GAME_INDIRECT)
        flags |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
    if (usage & GAME_STORAGE_BUFFER)
        flags |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    if (usage & GAME_UNIFORM_BUFFER)
        flags |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    VkDevice device = ctx->game->device;
    VkBufferCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = (size + 3) & ~UINT64_C(3), .usage = flags};
    VkBuffer raw;
    if (vkCreateBuffer(device, &info, nullptr, &raw) != VK_SUCCESS)
        return "Cannot create a Vulkan buffer.";
    *buffer = (struct game_vk_buffer){.buffer = raw, .size = size, .usage = usage};
    VkMemoryRequirements needs;
    vkGetBufferMemoryRequirements(device, raw, &needs);
    VkMemoryPropertyFlags required = upload ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT : 0;
    VkMemoryPropertyFlags prefer =
        upload ? VK_MEMORY_PROPERTY_HOST_COHERENT_BIT : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    if (!game_memory(ctx, needs, required, prefer, &buffer->memory)
        || vkBindBufferMemory(device, raw, buffer->memory, 0) != VK_SUCCESS)
        return "Cannot allocate Vulkan buffer memory.";
    return nullptr;
}

static const char *texture_new(struct game_vk *ctx, struct game_vk_texture *texture,
                               const struct game_command *cmd) {
    const typeof(cmd->texture) *t = &cmd->texture;
    VkFormat format = game_vk_format(t->format);
    bool depth = format == VK_FORMAT_D32_SFLOAT;
    uint32_t layers = t->layers ? t->layers : 1;
    uint32_t samples = t->samples ? t->samples : 1;
    uint32_t levels = 1;
#if EXACT_WORLD_PLANT_LIFE
    levels = t->levels ? t->levels : 1;
#endif
    VkPhysicalDeviceLimits *limits = &ctx->game->limits;
    if (!format || !t->width || !t->height || t->width > limits->maxImageDimension2D
        || t->height > limits->maxImageDimension2D || layers > limits->maxImageArrayLayers
        || (samples != 1 && samples != 4) || levels > 32 || (samples > 1 && levels != 1)
        || !((t->width | t->height) >> (levels - 1)))
        return "Invalid Vulkan texture description.";
    uint32_t usage = t->usage;
    // The final image may need a rotated or scaled presentation draw.
    if (cmd->handle && cmd->handle == ctx->frame->picture)
        usage |= GAME_TEXTURE_BINDING | GAME_COPY_SRC;
    bool transient = (usage & GAME_TRANSIENT) != 0;
    VkImageUsageFlags flags = 0;
    if (usage & GAME_RENDER_ATTACHMENT)
        flags |= depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (transient) {
        if (!flags || (usage & (GAME_TEXTURE_BINDING | GAME_COPY_SRC | GAME_COPY_DST)))
            return "Invalid use of a transient Vulkan texture.";
        flags |= VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
    } else {
        if (usage & GAME_TEXTURE_BINDING)
            flags |= VK_IMAGE_USAGE_SAMPLED_BIT;
        if (usage & GAME_COPY_SRC)
            flags |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        if (samples == 1)
            flags |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
    VkImageFormatProperties support;
    if (vkGetPhysicalDeviceImageFormatProperties(ctx->gpu->physical, format, VK_IMAGE_TYPE_2D,
                                                 VK_IMAGE_TILING_OPTIMAL, flags, 0, &support)
            != VK_SUCCESS
        || !(support.sampleCounts & samples) || layers > support.maxArrayLayers
        || levels > support.maxMipLevels || t->width > support.maxExtent.width
        || t->height > support.maxExtent.height)
        return "Vulkan device does not support this game texture.";
    VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = {t->width, t->height, 1},
        .mipLevels = levels,
        .arrayLayers = layers,
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = flags,
    };
    VkDevice device = ctx->game->device;
    VkImage raw;
    if (vkCreateImage(device, &info, nullptr, &raw) != VK_SUCCESS)
        return "Cannot create a Vulkan game image.";
    *texture = (struct game_vk_texture){
        .image = raw,
        .format = format,
        .aspect = depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT,
        .size = {t->width, t->height},
        .layers = layers,
        .levels = levels,
        .array = t->layers != 0,
        .samples = samples,
        .usage = usage,
    };
    VkMemoryRequirements needs;
    vkGetImageMemoryRequirements(device, raw, &needs);
    VkMemoryPropertyFlags prefer = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    if (transient)
        prefer |= VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT;
    if (!game_memory(ctx, needs, 0, prefer, &texture->memory)
        || vkBindImageMemory(device, raw, texture->memory, 0) != VK_SUCCESS)
        return "Cannot allocate Vulkan game image memory.";
    return nullptr;
}

static void buffer_barrier(struct game_vk *ctx, bool before) {
    VkMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = before ? VK_ACCESS_MEMORY_WRITE_BIT : VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask =
            before ? VK_ACCESS_TRANSFER_WRITE_BIT : VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
    };
    vkCmdPipelineBarrier(ctx->gpu->command,
                         before ? VK_PIPELINE_STAGE_ALL_COMMANDS_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT,
                         before ? VK_PIPELINE_STAGE_TRANSFER_BIT : VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1,
                         &barrier, 0, nullptr, 0, nullptr);
}

const char *game_vk_create_data(struct game_vk *ctx, const struct game_command *cmd,
                                struct game_vk_resource *resource) {
    if (resource->kind == GAME_BUFFER) {
        const char *error = buffer_new(ctx, &resource->buffer, cmd->buffer.size, cmd->buffer.usage, false);
        if (error)
            return error;
        vkCmdFillBuffer(ctx->gpu->command, resource->buffer.buffer, 0, VK_WHOLE_SIZE, 0);
        buffer_barrier(ctx, false);
        return nullptr;
    }
    if (resource->kind == GAME_TEXTURE)
        return texture_new(ctx, &resource->texture, cmd);
    struct game_vk_resource *source = game_vk_get(ctx, GAME_TEXTURE, cmd->texture_view);
    if (!source || !(source->texture.usage & (GAME_TEXTURE_BINDING | GAME_RENDER_ATTACHMENT)))
        return "Missing or incompatible Vulkan view texture.";
    struct game_vk_texture *t = &source->texture;
    VkImageViewCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = t->image,
        .viewType = t->array ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
        .format = t->format,
        .subresourceRange = {t->aspect, 0, t->levels, 0, t->layers},
    };
    VkImageView view;
    if (vkCreateImageView(ctx->game->device, &info, nullptr, &view) != VK_SUCCESS)
        return "Cannot create Vulkan game texture view.";
    resource->view.view = view;
    resource->view.texture = cmd->texture_view;
    return nullptr;
}

void game_vk_transition(struct game_vk *ctx, struct game_vk_texture *texture, VkImageLayout layout) {
    if (layout == texture->layout
        && (layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
            || layout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL))
        return;
    bool fresh = texture->layout == VK_IMAGE_LAYOUT_UNDEFINED;
    VkImageMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = fresh ? 0 : VK_ACCESS_MEMORY_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
        .oldLayout = texture->layout,
        .newLayout = layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = texture->image,
        .subresourceRange = {texture->aspect, 0, texture->levels ? texture->levels : 1, 0, texture->layers},
    };
    vkCmdPipelineBarrier(ctx->gpu->command,
                         fresh ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    texture->layout = layout;
}

struct upload {
    VkBuffer buffer;
    uint64_t offset;
    uint8_t *bytes;
};

const char *game_vk_flush(struct game_vk *ctx) {
    if (!ctx->mapped)
        return nullptr;
    VkDevice device = ctx->game->device;
    VkMappedMemoryRange range = {.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
                                 .memory = ctx->staging->memory,
                                 .size = VK_WHOLE_SIZE};
    VkResult result = vkFlushMappedMemoryRanges(device, 1, &range);
    vkUnmapMemory(device, ctx->staging->memory);
    ctx->staging = nullptr;
    ctx->mapped = nullptr;
    ctx->staged = 0;
    return result == VK_SUCCESS ? nullptr : "Cannot flush the Vulkan upload.";
}

// All mip levels and layers share staging blocks until this submission retires.
static const char *reserve_upload(struct game_vk *ctx, uint64_t size, struct upload *out) {
    uint64_t offset = (ctx->staged + 15) & ~UINT64_C(15);
    if (!ctx->mapped || offset > ctx->staging->size || size > ctx->staging->size - offset) {
        const char *error = game_vk_flush(ctx);
        if (error)
            return error;
        struct game_vk_resource *staging = game_vk_temporary(ctx, GAME_BUFFER);
        if (!staging)
            return "Cannot allocate Vulkan upload record.";
        uint64_t capacity = size < (256u << 10) ? 256u << 10 : size;
        error = buffer_new(ctx, &staging->buffer, capacity, 0, true);
        if (error)
            return error;
        void *mapped;
        if (vkMapMemory(ctx->game->device, staging->buffer.memory, 0, VK_WHOLE_SIZE, 0, &mapped)
            != VK_SUCCESS)
            return "Cannot map the Vulkan upload.";
        ctx->staging = &staging->buffer;
        ctx->mapped = mapped;
        offset = 0;
    }
    ctx->staged = offset + size;
    *out = (struct upload){ctx->staging->buffer, offset, ctx->mapped + offset};
    return nullptr;
}

#if EXACT_WORLD_PLANT_LIFE
// Compressed images cannot be cleared with vkCmdClearColorImage. Each smaller mip
// can reuse the first mip's transparent blocks (LLP 1226.001 D1).
static const char *clear_compressed(struct game_vk *ctx, struct game_vk_texture *t, uint32_t side) {
    static const uint8_t astc[16] = {0xfc, 0xfd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    static const uint8_t bc7[16] = {0xc0};
    const uint8_t *block =
        t->format == VK_FORMAT_BC7_UNORM_BLOCK || t->format == VK_FORMAT_BC7_SRGB_BLOCK ? bc7 : astc;
    uint64_t width = ((uint64_t)t->size.width + side - 1) / side;
    uint64_t height = ((uint64_t)t->size.height + side - 1) / side;
    if (width > SIZE_MAX / 16 / height)
        return "Vulkan compressed texture exceeds host limits.";
    size_t size = (size_t)(width * height * 16);
    struct upload upload;
    const char *error = reserve_upload(ctx, size, &upload);
    if (error)
        return error;
    for (size_t offset = 0; offset < size; offset += 16)
        memcpy(upload.bytes + offset, block, 16);
    for (uint32_t level = 0; level < t->levels; ++level) {
        VkExtent2D mip = mip_size(t->size, level);
        VkBufferImageCopy copy = {.bufferOffset = upload.offset,
                                  .imageSubresource = {t->aspect, level, 0, 1},
                                  .imageExtent = {mip.width, mip.height, 1}};
        for (uint32_t layer = 0; layer < t->layers; ++layer) {
            copy.imageSubresource.baseArrayLayer = layer;
            vkCmdCopyBufferToImage(ctx->gpu->command, upload.buffer, t->image, t->layout, 1, &copy);
        }
    }
    t->initialized = true;
    return nullptr;
}
#endif

// A partial upload must leave the other texels at the device's defined initial value.
static const char *initialize(struct game_vk *ctx, struct game_vk_texture *t) {
    if (t->initialized)
        return nullptr;
    if (t->samples != 1 || (t->usage & GAME_TRANSIENT))
        return "Cannot read an uninitialized multisample or transient image.";
    VkImageLayout dst = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    game_vk_transition(ctx, t, dst);
#if EXACT_WORLD_PLANT_LIFE
    uint32_t side = block_side(t->format);
    if (side != 1)
        return clear_compressed(ctx, t, side);
#endif
    VkImageSubresourceRange range = {t->aspect, 0, t->levels, 0, t->layers};
    if (t->aspect == VK_IMAGE_ASPECT_DEPTH_BIT) {
        VkClearDepthStencilValue depth = {};
        vkCmdClearDepthStencilImage(ctx->gpu->command, t->image, dst, &depth, 1, &range);
    } else {
        VkClearColorValue color = {};
        vkCmdClearColorImage(ctx->gpu->command, t->image, dst, &color, 1, &range);
    }
    t->initialized = true;
    return nullptr;
}

const char *game_vk_sample(struct game_vk *ctx, struct game_vk_texture *texture) {
    if (!(texture->usage & GAME_TEXTURE_BINDING))
        return "Vulkan sample requires a texture binding.";
    const char *error = initialize(ctx, texture);
    if (error)
        return error;
    game_vk_transition(ctx, texture, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    return nullptr;
}

static bool fits(VkExtent2D size, struct game_rect area) {
    return area.width && area.height && area.x <= size.width && area.width <= size.width - area.x
           && area.y <= size.height && area.height <= size.height - area.y;
}

static bool covers(const struct game_vk_texture *t, struct game_rect area) {
    return t->layers == 1 && t->levels == 1 && area.width == t->size.width && area.height == t->size.height;
}

static const char *write_buffer(struct game_vk *ctx, const struct game_command *cmd) {
    struct game_vk_resource *r = game_vk_get(ctx, GAME_BUFFER, cmd->handle);
    const typeof(cmd->write_buffer) *write = &cmd->write_buffer;
    if (!r || !(r->buffer.usage & GAME_COPY_DST) || write->offset > r->buffer.size
        || write->size > r->buffer.size - write->offset || (write->size && !write->data))
        return "Invalid Vulkan buffer upload.";
    if (!write->size)
        return nullptr;
    VkCommandBuffer command = ctx->gpu->command;
    buffer_barrier(ctx, true);
    if (write->size <= 65536 && !((write->size | write->offset | (uintptr_t)write->data) & 3)) {
        vkCmdUpdateBuffer(command, r->buffer.buffer, write->offset, write->size, write->data);
    } else {
        struct upload staging;
        const char *error = reserve_upload(ctx, write->size, &staging);
        if (error)
            return error;
        memcpy(staging.bytes, write->data, write->size);
        VkBufferCopy region = {.srcOffset = staging.offset, .dstOffset = write->offset, .size = write->size};
        vkCmdCopyBuffer(command, staging.buffer, r->buffer.buffer, 1, &region);
    }
    buffer_barrier(ctx, false);
    return nullptr;
}

static const char *write_texture(struct game_vk *ctx, const struct game_command *cmd) {
    struct game_vk_resource *r = game_vk_get(ctx, GAME_TEXTURE, cmd->handle);
    const typeof(cmd->write_texture) *write = &cmd->write_texture;
    if (!r || !(r->texture.usage & GAME_COPY_DST) || r->texture.samples != 1
        || write->layer >= r->texture.layers || !fits(r->texture.size, write->region) || !write->data)
        return "Invalid Vulkan texture upload.";
    struct game_vk_texture *t = &r->texture;
    struct game_rect region = write->region;
    uint32_t level = 0;
#if EXACT_WORLD_PLANT_LIFE
    level = write->level;
#endif
    if (level >= t->levels)
        return "Invalid Vulkan mip level.";
    VkExtent2D mip = mip_size(t->size, level);
    uint32_t side = block_side(t->format);
    if (!fits(mip, region) || region.x % side || region.y % side
        || (region.width % side && region.x + region.width != mip.width)
        || (region.height % side && region.y + region.height != mip.height))
        return "Invalid Vulkan texture region or compressed block alignment.";
    uint32_t bytes = side == 1 ? pixel_bytes(t->format) : 16;
    uint64_t row = ((uint64_t)region.width + side - 1) / side * bytes;
    uint64_t rows = ((uint64_t)region.height + side - 1) / side;
    uint64_t pitch = write->bytes_per_row ? write->bytes_per_row : row;
    if (pitch % bytes || pitch < row || pitch * (rows - 1) + row > write->size)
        return "Invalid Vulkan upload stride or length.";
    struct upload staging;
    const char *error = reserve_upload(ctx, write->size, &staging);
    if (error)
        return error;
    memcpy(staging.bytes, write->data, write->size);
    if (!covers(t, region) && (error = initialize(ctx, t)))
        return error;
    game_vk_transition(ctx, t, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {
        .bufferOffset = staging.offset,
        .bufferRowLength = pitch == row ? 0 : (uint32_t)(pitch / bytes * side),
        .imageSubresource = {t->aspect, level, write->layer, 1},
        .imageOffset = {(int32_t)region.x, (int32_t)region.y, 0},
        .imageExtent = {region.width, region.height, 1},
    };
    vkCmdCopyBufferToImage(ctx->gpu->command, staging.buffer, t->image, t->layout, 1, &copy);
    t->initialized = true;
    return nullptr;
}

static const char *copy_texture(struct game_vk *ctx, const struct game_command *cmd) {
    const typeof(cmd->copy) *copy = &cmd->copy;
    struct game_vk_resource *source = game_vk_get(ctx, GAME_TEXTURE, copy->source);
    struct game_vk_resource *target = game_vk_get(ctx, GAME_TEXTURE, copy->target);
    struct game_rect from = copy->region;
    struct game_rect to = {copy->x, copy->y, from.width, from.height};
    if (!source || !target || source == target)
        return "Missing or aliased Vulkan copy texture.";
    struct game_vk_texture *src = &source->texture, *dst = &target->texture;
    if (!(src->usage & GAME_COPY_SRC) || !(dst->usage & GAME_COPY_DST) || src->format != dst->format
        || src->samples != 1 || dst->samples != 1 || !fits(src->size, from) || !fits(dst->size, to))
        return "Incompatible Vulkan copy textures or regions.";
    const char *error = initialize(ctx, src);
    if (error)
        return error;
    if (!covers(dst, to) && (error = initialize(ctx, dst)))
        return error;
    game_vk_transition(ctx, src, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    game_vk_transition(ctx, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageCopy region = {
        .srcSubresource = {src->aspect, 0, 0, 1},
        .dstSubresource = {dst->aspect, 0, 0, 1},
        .srcOffset = {(int32_t)from.x, (int32_t)from.y, 0},
        .dstOffset = {(int32_t)to.x, (int32_t)to.y, 0},
        .extent = {from.width, from.height, 1},
    };
    vkCmdCopyImage(ctx->gpu->command, src->image, src->layout, dst->image, dst->layout, 1, &region);
    dst->initialized = true;
    return nullptr;
}

const char *game_vk_transfer(struct game_vk *ctx, const struct game_command *cmd) {
    if (cmd->op == GAME_WRITE_BUFFER)
        return write_buffer(ctx, cmd);
    if (cmd->op == GAME_WRITE_TEXTURE)
        return write_texture(ctx, cmd);
    return copy_texture(ctx, cmd);
}
#endif
