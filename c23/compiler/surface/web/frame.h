// game/web/src/lib.rs and gpu/device/src/wire.rs
#ifndef EXACT_WEB_GAME_FRAME_H
#define EXACT_WEB_GAME_FRAME_H
#include "../device.h"

struct web_indices {
    struct index_page *pages;
    uint32_t count, capacity, highest, generation;
    bool remap;
};

struct web_encoded {
    uint8_t *bytes;
    size_t length;
    uint32_t arena_len, staged, capacity;
    struct web_indices indices;
};

// Initialize once to zero. Encoding reuses the previous frame's storage.
bool web_encode_frame(const struct game_frame *frame, struct web_encoded *out);
bool web_encode_owned(const struct game_frame *frame, struct web_encoded *out);
void web_encoded_detach(struct web_encoded *out);
void web_encoded_drop(struct web_encoded *out);
#endif
