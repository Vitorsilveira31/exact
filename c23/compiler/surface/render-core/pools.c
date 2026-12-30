// game/3d/src/models.rs and model_draw.rs
#if EXACT_WORLD_PLANT_LIFE
#include "pools.h"
#include "../assets/mips.h"
#include "../assets/model.h"
#include <stdlib.h>

enum { POOL_COUNT = 6, LAYERS = 256 };

struct pool {
    const struct game_asset_record *records[LAYERS];
    enum game_asset_encoding encoding;
    uint32_t layers, side;
};

// Colour and linear data each use three size classes. Empty pools need one white texel.
static bool place(struct pool pools[POOL_COUNT], const struct game_asset_family *assets) {
    uint64_t bytes = 0, parts = 0;
    for (size_t i = 0; assets && i < assets->count; ++i) {
        const struct game_asset_entry *e = &assets->entries[i];
        if (e->kind == GAME_ASSET_MODEL) {
            bytes += (uint64_t)e->size[0] * GAME_MODEL_VERTEX + (uint64_t)e->size[1] * 8;
            parts += e->cells[0];
            if (bytes > (512u << 20) || parts >= (1u << 24))
                return false;
        }
        if (e->kind != GAME_ASSET_MODEL_PICTURE)
            continue;
        uint32_t index = game_mip_class(e->size[0]);
        if (index == UINT32_MAX || e->layer >= LAYERS || e->keepers != assets->encoding)
            return false;
        struct pool *pool = &pools[index + (e->border ? 0 : 3)];
        const struct game_asset_record *record = game_asset_record(assets, e->digest);
        if (!record || record->len != 16 + game_mip_length(assets->encoding, e->size[0]))
            return false;
        if (pool->records[e->layer] && pool->records[e->layer]->digest != e->digest)
            return false;
        pool->records[e->layer] = record;
        pool->side = e->size[0];
        pool->encoding = assets->encoding;
        if (pool->layers <= e->layer)
            pool->layers = e->layer + 1;
    }
    for (size_t i = 0; i < POOL_COUNT; ++i) {
        const struct pool *pool = &pools[i];
        bytes += pool->layers ? (uint64_t)pool->layers * game_mip_length(pool->encoding, pool->side) : 4;
    }
    return bytes <= (512u << 20);
}

static bool upload(struct game_frame *frame, const struct pool *pool, uint32_t texture, uint32_t layer) {
    const uint8_t white[] = {255, 255, 255, 255};
    const struct game_asset_record *record = pool->records[layer];
    uint32_t side = pool->side ? pool->side : 1;
    // A sparse catalogue leaves a zeroed mip chain between two placed layers.
    uint8_t *zero = nullptr;
    if (!record && pool->layers) {
        zero = calloc(1, game_mip_pitch(pool->encoding, side) * game_mip_rows(pool->encoding, side));
        if (!zero)
            return false;
    }
    const uint8_t *pixels = record ? record->bytes + 16 : white;
    bool ok = true;
    for (uint32_t level = 0; ok && side; ++level, side >>= 1) {
        uint32_t pitch = game_mip_pitch(pool->encoding, side);
        uint32_t size = pitch * game_mip_rows(pool->encoding, side);
        ok = game_frame_push(frame, (struct game_command){
            .op = GAME_WRITE_TEXTURE,
            .handle = texture,
            .write_texture = {.region = {0, 0, side, side}, .data = zero ? zero : pixels,
                              .size = size, .bytes_per_row = pitch, .layer = layer, .level = level},
        });
        if (record)
            pixels += size;
    }
    free(zero);
    return ok;
}

bool game_model_pools(struct game_frame *frame, const struct game_asset_family *assets,
                      struct game_binding entries[8], uint32_t reads[6]) {
    static const enum game_format formats[][2] = {
        [GAME_ASSET_RGBA8] = {GAME_RGBA8_UNORM, GAME_RGBA8_SRGB},
        [GAME_ASSET_ASTC4X4] = {GAME_ASTC4X4_UNORM, GAME_ASTC4X4_SRGB},
        [GAME_ASSET_ASTC8X8] = {GAME_ASTC8X8_UNORM, GAME_ASTC8X8_SRGB},
        [GAME_ASSET_BC7] = {GAME_BC7_UNORM, GAME_BC7_SRGB},
    };
    struct pool pools[POOL_COUNT] = {};
    if (!place(pools, assets))
        return false;
    for (uint32_t i = 0; i < POOL_COUNT; ++i) {
        const struct pool *pool = &pools[i];
        uint32_t texture = GAME_MODEL_POOLS + 2 * i, view = texture + 1;
        uint32_t side = pool->layers ? pool->side : 1;
        uint32_t levels = pool->layers ? 9 + (i % 3) : 1;
        uint32_t layers = pool->layers ? pool->layers : 1;
        struct game_command create = {
            .op = GAME_CREATE_TEXTURE,
            .handle = texture,
            .texture = {.width = side, .height = side, .format = formats[pool->encoding][i < 3],
                        .usage = GAME_COPY_DST | GAME_TEXTURE_BINDING, .samples = 1,
                        .layers = layers, .levels = levels},
        };
        if (!game_frame_push(frame, create)
            || !game_frame_push(frame, (struct game_command){
                .op = GAME_CREATE_TEXTURE_VIEW, .handle = view, .texture_view = texture,
            }))
            return false;
        for (uint32_t layer = 0; layer < layers; ++layer)
            if (!upload(frame, pool, texture, layer))
                return false;
        reads[i] = texture;
        entries[i] = (struct game_binding){.binding = i + 2, .kind = GAME_TEXTURE_VIEW, .handle = view};
    }
    for (uint32_t i = 0; i < 2; ++i) {
        uint32_t sampler = GAME_MODEL_POOLS + 2 * POOL_COUNT + i;
        struct game_command create = {
            .op = GAME_CREATE_SAMPLER,
            .handle = sampler,
            .sampler = {.address = !i, .mag = 1, .min = 1, .mipmap = 1, .anisotropy = 1},
        };
        if (!game_frame_push(frame, create))
            return false;
        entries[i + 6] = (struct game_binding){.binding = i + 8, .kind = GAME_SAMPLER, .handle = sampler};
    }
    return true;
}
#endif
