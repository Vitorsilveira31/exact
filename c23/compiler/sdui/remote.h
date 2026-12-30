#ifndef COMPILER_SDUI_REMOTE_H
#define COMPILER_SDUI_REMOTE_H
#include "scene.h"

enum {
    SDUI_REMOTE_FRAME_BYTES = 1048576,
    SDUI_REMOTE_STREAM_BYTES = 2097152,
    SDUI_REMOTE_STREAM_FRAMES = 256,
};

struct sdui_stream {
    uint8_t header[4];
    uint32_t header_len;
    struct u8_list payload;
    int32_t error;
};

LIST(sdui_frames, struct sdui_frame);
struct sdui_chunk {
    struct sdui_frames frames;
    uint32_t keepalives;
};
int32_t sdui_read_stream(struct sdui_stream *stream, const uint8_t *bytes, size_t len,
                         bool finite, struct sdui_chunk *out);

struct sdui_checkpoint {
    struct sdui_skeleton *skeleton;
    uint64_t id, last_seq;
    struct sdui_slots slots;
};

struct sdui_island_key {
    struct slice component, slot;
};
static inline int sdui_island_order(const void *a, const void *b) {
    const struct sdui_island_key *left = a, *right = b;
    int order = slice_order(&left->component, &right->component);
    return order ? order : slice_order(&left->slot, &right->slot);
}
MAP(sdui_islands, struct sdui_island_key, struct slice_f64_map, sdui_island_order);

struct sdui_remote {
    struct sdui_checkpoint live, pending;
    struct sdui_scene *scene;
    struct sdui_islands islands;
    uint32_t component_count;
    uint64_t active, rejected, epoch, pending_epoch;
    struct sdui_stream stream;
};
#endif
