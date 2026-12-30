// gpu/device/src/types.rs and game/render-core/src/frame.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_PLANT_LIFE || EXACT_WORLD_VECTOR_SWARM
#include "../device.h"
#include <stdlib.h>
#include <string.h>

// Command pointers must survive growth of the frame until the device has copied the submission.
struct game_frame_block {
    struct game_frame_block *next;
    size_t used, size;
    alignas(max_align_t) uint8_t data[];
};

static void *store(struct game_frame *frame, const void *data, size_t size, uint32_t count) {
    if (!data || !count || SIZE_MAX / count < size)
        return nullptr;
    size *= count;
    const size_t mask = alignof(max_align_t) - 1;
    if (size > SIZE_MAX - sizeof(struct game_frame_block) - mask)
        return nullptr;
    size_t rounded = (size + mask) & ~mask;
    struct game_frame_block *block = frame->storage;
    if (!block || block->size - block->used < rounded) {
        size_t capacity = rounded < 4096 ? 4096 : rounded;
        block = malloc(sizeof *block + capacity);
        if (!block)
            return nullptr;
        *block = (struct game_frame_block){.size = capacity, .next = frame->storage};
        frame->storage = block;
    }
    void *saved = block->data + block->used;
    block->used += rounded;
    return memcpy(saved, data, size);
}

#define SAVE(field, length)                                                                                  \
    do {                                                                                                     \
        (field) = store(frame, (field), sizeof *(field), (length));                                          \
        if ((length) && !(field))                                                                            \
            return false;                                                                                    \
    } while (0)

bool game_frame_push(struct game_frame *frame, struct game_command command) {
    if (frame->count == frame->capacity) {
        if (frame->capacity > UINT32_MAX / 2)
            return false;
        uint32_t capacity = frame->capacity ? frame->capacity * 2 : 64;
        if (SIZE_MAX / capacity < sizeof *frame->commands)
            return false;
        struct game_command *items = realloc(frame->commands, capacity * sizeof *items);
        if (!items)
            return false;
        frame->commands = items;
        frame->capacity = capacity;
    }
    switch (command.op) {
    case GAME_CREATE_BIND_GROUP_LAYOUT:
        SAVE(command.group_layout.entries, command.group_layout.count);
        break;
    case GAME_CREATE_BIND_GROUP:
        SAVE(command.group.entries, command.group.count);
        break;
    case GAME_CREATE_PIPELINE_LAYOUT:
        SAVE(command.pipeline_layout.groups, command.pipeline_layout.count);
        break;
    case GAME_CREATE_COMPUTE_PIPELINE:
        SAVE(command.compute_pipeline.entry.at, command.compute_pipeline.entry.length);
        break;
    case GAME_CREATE_RENDER_PIPELINE: {
        struct game_pipeline *pipeline = &command.pipeline;
        SAVE(pipeline->vertex.at, pipeline->vertex.length);
        SAVE(pipeline->fragment.at, pipeline->fragment.length);
        struct game_vertex_layout *layouts =
            store(frame, pipeline->vertices, sizeof *layouts, pipeline->vertex_count);
        if (pipeline->vertex_count && !layouts)
            return false;
        for (uint32_t i = 0; i < pipeline->vertex_count; i++)
            SAVE(layouts[i].attributes, layouts[i].count);
        pipeline->vertices = layouts;
        break;
    }
    case GAME_WRITE_BUFFER:
        command.write_buffer.data = store(frame, command.write_buffer.data, 1, command.write_buffer.size);
        if (command.write_buffer.size && !command.write_buffer.data)
            return false;
        break;
    case GAME_WRITE_TEXTURE:
        command.write_texture.data = store(frame, command.write_texture.data, 1, command.write_texture.size);
        if (command.write_texture.size && !command.write_texture.data)
            return false;
        break;
    case GAME_BEGIN_RENDER_PASS:
        SAVE(command.pass.reads, command.pass.read_count);
        break;
    case GAME_CREATE_BAKED_SHADER_MODULE:
        SAVE(command.shader.name.at, command.shader.name.length);
        SAVE(command.shader.words, command.shader.count);
        break;
    default:
        break;
    }
    frame->commands[frame->count++] = command;
    return true;
}

bool game_present(struct game_frame *frame) {
    if (!frame->picture || (frame->count && frame->commands[frame->count - 1].op == GAME_PRESENT))
        return false;
    return game_frame_push(frame, (struct game_command){.op = GAME_PRESENT, .present = {1, frame->picture}});
}

void game_frame_drop(struct game_frame *frame) {
    while (frame->storage) {
        struct game_frame_block *block = frame->storage;
        frame->storage = block->next;
        free(block);
    }
    free(frame->commands);
    *frame = (struct game_frame){};
}
#endif
