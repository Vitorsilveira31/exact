// gpu/manifest/src/lib.rs
#ifndef EXACT_GAME_METAL_BUNDLE_H
#define EXACT_GAME_METAL_BUNDLE_H
#include "../../../surface/shader-keys.h"

enum { GAME_METAL_BUFFERS = 31, GAME_METAL_TEXTURES = 31, GAME_METAL_SAMPLERS = 16 };
enum game_metal_namespace : uint8_t { GAME_METAL_BUFFER, GAME_METAL_TEXTURE, GAME_METAL_SAMPLER };

struct game_metal_binding {
    uint32_t group, binding;
    uint64_t minimum_size;
    uint8_t kind, slot;
    enum game_metal_namespace space;
};

struct game_metal_stage {
    struct slice name, library;
    char *function;
    struct game_metal_binding *bindings;
    uint32_t binding_count;
    uint8_t *sizes;
    uint32_t size_count;
    uint32_t workgroup[3];
    uint8_t stage, vertex_count, vertices[GAME_METAL_BUFFERS];
    bool served;
};

struct game_metal_layout {
    uint64_t stride;
    bool instance;
};

struct game_metal_variant {
    struct slice key, layout_hash;
    struct game_metal_layout *layouts;
    uint32_t layout_count;
    struct game_metal_stage *stages;
    uint32_t stage_count;
};

struct game_metal_bundle {
    struct shader_selection *rows;
    uint32_t row_count;
    struct game_metal_variant *variants;
    uint32_t variant_count;
};

// The caller owns the shader bytes and keeps them until close.
const char *game_metal_bundle_open(struct game_metal_bundle *bundle, const uint8_t *bytes,
                                   size_t length, bool simulator);
void game_metal_bundle_close(struct game_metal_bundle *bundle);
const struct game_metal_stage *game_metal_entry(const struct game_metal_variant *variant,
                                               uint8_t stage, struct slice name);
#endif
