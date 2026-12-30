// gpu/metal/src/{transfer,ffi/encode}.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "runtime.h"

MESSAGE(void, copy_buffer, void *, size_t, void *, size_t, size_t);
MESSAGE(void, upload, void *, size_t, size_t, size_t, struct metal_point, void *, size_t, size_t,
        struct metal_point);
MESSAGE(void, copy_region, void *, size_t, size_t, struct metal_point, struct metal_point,
        void *, size_t, size_t, struct metal_point);

static bool contains(const struct resource *texture, struct game_rect rect, uint32_t level) {
    if (!texture || texture->texture.samples != 1 || level >= texture->texture.levels)
        return false;
    uint32_t width = texture->texture.width >> level, height = texture->texture.height >> level;
    if (!width)
        width = 1;
    if (!height)
        height = 1;
    return rect.x <= width && rect.y <= height && rect.width <= width - rect.x
           && rect.height <= height - rect.y && rect.width && rect.height;
}

static void copy_texture(void *blit, void *from, struct game_rect rect, void *to, uint32_t x, uint32_t y) {
    struct metal_point src = {rect.x, rect.y, 0}, dst = {x, y, 0}, size = {rect.width, rect.height, 1};
    SEL copy = SEL_FOR("copyFromTexture:sourceSlice:sourceLevel:sourceOrigin:sourceSize:"
                       "toTexture:destinationSlice:destinationLevel:destinationOrigin:");
    copy_region(blit, copy, from, 0, 0, src, size, to, 0, 0, dst);
}

const char *metal_copy(void *command, void *from, struct game_rect rect, void *to, uint32_t x, uint32_t y) {
    void *blit = GET(command, "blitCommandEncoder");
    if (!blit)
        return "Could not open Metal texture copy encoder";
    copy_texture(blit, from, rect, to, x, y);
    send(blit, SEL_FOR("endEncoding"));
    return nullptr;
}

enum { CHUNK = 1 << 20, RUN = 2 * CHUNK };

// The command slot owns the chunks until its GPU work completes. Keep only the last batch's demand.
void metal_recycle(struct metal_uploads *uploads, bool closing) {
    size_t keep = closing ? 0 : uploads->used;
    while (uploads->count > keep) {
        --uploads->count;
        RELEASE(uploads->chunks[uploads->count].buffer);
    }
    if (!keep) {
        free(uploads->chunks);
        uploads->chunks = nullptr;
    }
    uploads->used = uploads->cursor = 0;
}

static struct metal_chunk *reserve(struct world_metal *gpu, size_t length, size_t alignment, size_t *offset) {
    struct metal_uploads *uploads = &gpu->uploads[gpu->flight];
    size_t start = (uploads->cursor + alignment - 1) & ~(alignment - 1);
    if (uploads->used) {
        struct metal_chunk *last = &uploads->chunks[uploads->used - 1];
        if (start + length <= last->room) {
            *offset = start;
            uploads->cursor = start + length;
            return last;
        }
    }
    if (uploads->used == uploads->count) {
        void *more = realloc(uploads->chunks, (uploads->count + 1) * sizeof *uploads->chunks);
        if (!more)
            return nullptr;
        uploads->chunks = more;
        uploads->chunks[uploads->count++] = (struct metal_chunk){};
    }
    struct metal_chunk *chunk = &uploads->chunks[uploads->used];
    size_t room = length < CHUNK ? CHUNK : length;
    if (chunk->room != room) {
        void *buffer = new_buffer(gpu->device, SEL_FOR("newBufferWithLength:options:"), room, 0);
        uint8_t *data = GET(buffer, "contents");
        if (!data) {
            RELEASE(buffer);
            return nullptr;
        }
        RELEASE(chunk->buffer);
        *chunk = (struct metal_chunk){buffer, data, room};
    }
    ++uploads->used;
    uploads->cursor = length;
    *offset = 0;
    return chunk;
}

static bool write_buffer(struct world_metal *gpu, void *blit, const struct game_command *cmd) {
    const struct resource *to = metal_resource(gpu, GAME_BUFFER, cmd->handle);
    uint64_t offset = cmd->write_buffer.offset;
    uint32_t size = cmd->write_buffer.size;
    if (!to || !(to->buffer.usage & GAME_COPY_DST) || offset > to->buffer.size
        || size > to->buffer.size - offset || ((size | offset) & 3))
        return false;
    const uint8_t *data = cmd->write_buffer.data;
    for (size_t i = 0; i < size; i += RUN) {
        size_t length = size - i > RUN ? RUN : size - i;
        size_t start;
        struct metal_chunk *chunk = reserve(gpu, length, 4, &start);
        if (!chunk)
            return false;
        memcpy(chunk->data + start, data + i, length);
        copy_buffer(blit, SEL_FOR("copyFromBuffer:sourceOffset:toBuffer:destinationOffset:size:"),
                    chunk->buffer, start, to->native, offset + i, length);
    }
    return true;
}

static bool write_texture(struct world_metal *gpu, void *blit, const struct game_command *cmd) {
    const struct resource *to = metal_resource(gpu, GAME_TEXTURE, cmd->handle);
    struct game_rect rect = cmd->write_texture.region;
    uint32_t level = 0;
#if EXACT_WORLD_PLANT_LIFE
    level = cmd->write_texture.level;
#endif
    if (!contains(to, rect, level) || !(to->texture.usage & GAME_COPY_DST)
        || cmd->write_texture.layer >= (to->texture.layers ? to->texture.layers : 1))
        return false;
    enum game_format format = to->texture.format;
    size_t texel = format == GAME_R8_UNORM ? 1 : format == GAME_RGBA16_FLOAT ? 8 : 4;
    size_t block = 1;
    if (format >= GAME_ASTC4X4_UNORM) {
        block = format == GAME_ASTC8X8_UNORM || format == GAME_ASTC8X8_SRGB ? 8 : 4;
        texel = 16;
        if (rect.x % block || rect.y % block)
            return false;
    }
    size_t row = (rect.width + block - 1) / block * texel;
    size_t total = (rect.height + block - 1) / block;
    size_t stride = cmd->write_texture.bytes_per_row;
    if (row > stride || (total - 1) * stride + row > cmd->write_texture.size)
        return false;
    size_t pitch = (row + 255) & ~(size_t)255;
    const uint8_t *data = cmd->write_texture.data;
    SEL copy = SEL_FOR("copyFromBuffer:sourceOffset:sourceBytesPerRow:sourceBytesPerImage:sourceSize:"
                       "toTexture:destinationSlice:destinationLevel:destinationOrigin:");
    size_t run = RUN / pitch;
    for (size_t y = 0; y < total; y += run) {
        size_t rows = total - y > run ? run : total - y;
        size_t start;
        struct metal_chunk *chunk = reserve(gpu, pitch * rows, 256, &start);
        if (!chunk)
            return false;
        if (stride == row && pitch == row) {
            memcpy(chunk->data + start, data + y * stride, rows * row);
        } else {
            for (size_t i = 0; i < rows; ++i)
                memcpy(chunk->data + start + i * pitch, data + (y + i) * stride, row);
        }
        size_t height = rect.height - y * block;
        if (height > rows * block)
            height = rows * block;
        struct metal_point area = {rect.width, height, 1}, origin = {rect.x, rect.y + y * block, 0};
        upload(blit, copy, chunk->buffer, start, pitch, 0, area, to->native,
               cmd->write_texture.layer, level, origin);
    }
    return true;
}

static const char *transfer(struct world_metal *gpu, void *blit, const struct game_command *cmd) {
    if (cmd->op == GAME_COPY_TEXTURE) {
        const struct resource *from = metal_resource(gpu, GAME_TEXTURE, cmd->copy.source);
        const struct resource *to = metal_resource(gpu, GAME_TEXTURE, cmd->copy.target);
        struct game_rect region = cmd->copy.region;
        struct game_rect dest = {cmd->copy.x, cmd->copy.y, region.width, region.height};
        if (!contains(from, region, 0) || !contains(to, dest, 0) || from == to
            || !(from->texture.usage & GAME_COPY_SRC) || !(to->texture.usage & GAME_COPY_DST)
            || from->texture.format != to->texture.format)
            return "Invalid Metal texture copy";
        copy_texture(blit, from->native, region, to->native, dest.x, dest.y);
        return nullptr;
    }
    bool uploaded = cmd->op == GAME_WRITE_BUFFER ? write_buffer(gpu, blit, cmd) : write_texture(gpu, blit, cmd);
    return uploaded ? nullptr : "Metal upload failed";
}

const char *metal_transfer(struct world_metal *gpu, void *command, const struct game_frame *frame, uint32_t *at) {
    void *blit = GET(command, "blitCommandEncoder");
    if (!blit)
        return "Could not open Metal upload encoder";
    const char *error;
    for (;;) {
        error = transfer(gpu, blit, &frame->commands[*at]);
        if (error || *at + 1 == frame->count)
            break;
        enum game_op next = frame->commands[*at + 1].op;
        if (next != GAME_WRITE_BUFFER && next != GAME_WRITE_TEXTURE && next != GAME_COPY_TEXTURE)
            break;
        ++*at;
    }
    send(blit, SEL_FOR("endEncoding"));
    return error;
}
#endif
