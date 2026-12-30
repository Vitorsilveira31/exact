// game/asset/src/{bundle,catalogue}.rs
#ifndef COMPILER_SURFACE_ASSETS_BUNDLE_H
#define COMPILER_SURFACE_ASSETS_BUNDLE_H

#include <stddef.h>
#include <stdint.h>

enum game_asset_encoding {
    GAME_ASSET_RGBA8,
    GAME_ASSET_ASTC4X4,
    GAME_ASSET_ASTC8X8,
    GAME_ASSET_BC7,
};

enum game_asset_kind {
    GAME_ASSET_PICTURE = 1,
    GAME_ASSET_SOUND = 2,
    GAME_ASSET_MODEL = 5,
    GAME_ASSET_MODEL_PICTURE = 6,
};

struct game_asset_entry {
    uint64_t handle, digest, group;
    uint32_t bytes;
    uint8_t kind, place, sampling;
    uint32_t border, layer, origin[2], size[2], cells[2], keepers;
};

struct game_asset_record {
    uint64_t digest;
    const uint8_t *bytes;
    size_t len;
};

struct game_asset_family {
    enum game_asset_encoding encoding;
    struct game_asset_entry *entries;
    size_t count;
    struct game_asset_record *records;
    size_t record_count;
    const uint8_t *catalogue;
    size_t catalogue_len;
#ifdef __wasm__
    const struct game_model_upload *uploaded;
#endif
};

// The family owns its catalogue and selected records. A null result means success.
const char *game_select_assets(const uint8_t *bytes, size_t len, bool astc, struct game_asset_family **out);
// Decode loose entries. Return a refusal code on error. The caller supplies the records later.
const char *game_asset_catalogue(const uint8_t *bytes, size_t len, enum game_asset_encoding encoding,
                                 struct game_asset_family **out);
void game_assets_drop(struct game_asset_family *family);
const struct game_asset_entry *game_asset_find(const struct game_asset_family *family, uint64_t handle);
const struct game_asset_record *game_asset_record(const struct game_asset_family *family, uint64_t digest);
uint64_t game_asset_digest(const uint8_t *bytes, size_t len);
uint64_t game_asset_hash(const uint8_t *bytes, size_t len);

#endif
