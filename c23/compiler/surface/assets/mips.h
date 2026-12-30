// game/asset/src/model_picture.rs
#ifndef EXACT_GAME_ASSET_MIPS_H
#define EXACT_GAME_ASSET_MIPS_H
#include "bundle.h"

static inline uint32_t game_asset_block(enum game_asset_encoding encoding) {
    return encoding == GAME_ASSET_RGBA8 ? 1 : encoding == GAME_ASSET_ASTC8X8 ? 8 : 4;
}

static inline uint32_t game_mip_rows(enum game_asset_encoding encoding, uint32_t side) {
    uint32_t block = game_asset_block(encoding);
    return (side + block - 1) / block;
}

static inline uint32_t game_mip_pitch(enum game_asset_encoding encoding, uint32_t side) {
    return game_mip_rows(encoding, side) * (encoding == GAME_ASSET_RGBA8 ? 4 : 16);
}

static inline uint32_t game_mip_length(enum game_asset_encoding encoding, uint32_t side) {
    uint32_t total = 0;
    for (; side; side >>= 1)
        total += game_mip_pitch(encoding, side) * game_mip_rows(encoding, side);
    return total;
}

static inline uint32_t game_mip_class(uint32_t side) {
    return side == 256 ? 0 : side == 512 ? 1 : side == 1024 ? 2 : UINT32_MAX;
}

#endif
