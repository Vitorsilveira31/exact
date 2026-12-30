#ifndef EXACT_GAME_MODEL_POOLS_H
#define EXACT_GAME_MODEL_POOLS_H
#include "../device.h"
#include "../assets/bundle.h"

// These handles belong to the uploaded asset family across view attachments.
enum {
    GAME_MODEL_POOLS = 0x07000000,
    GAME_MODEL_BUFFERS = 0x07010000,
    GAME_MODEL_END = 0x08000000,
};

static inline bool game_model_resident(uint32_t handle) {
    return handle >= GAME_MODEL_POOLS && handle < GAME_MODEL_END;
}

// An incremental upload owns two buffers per mesh, followed by the normal texture pools.
struct game_model_upload {
    uint32_t generation, first_buffer, mesh_count;
    struct game_binding pools[8];
    uint32_t reads[6];
};

bool game_model_pools(struct game_frame *frame, const struct game_asset_family *assets,
                      struct game_binding entries[8], uint32_t reads[6]);
#endif
