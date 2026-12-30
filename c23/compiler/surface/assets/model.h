// game/asset/src/model.rs (LLP 1183.007 L6)
#ifndef COMPILER_SURFACE_ASSETS_MODEL_H
#define COMPILER_SURFACE_ASSETS_MODEL_H
#include "bundle.h"

enum {
    GAME_MODEL_HEADER = 40, GAME_MODEL_VERTEX = 36, GAME_MODEL_PART = 48,
    GAME_MODEL_MATERIAL = 96, GAME_MODEL_NODE = 80, GAME_MODEL_MAX_BYTES = 128 << 20,
};
#define GAME_MODEL_NONE UINT32_MAX

struct game_model_vertex {
    float position[3], normal[3];
    uint8_t color[4];
    float uv[2];
};

struct game_model_part {
    uint32_t vertices[2], indices[2], material;
    float bounds[2][3];
};

struct game_model_material {
    float base[4], emissive[3], metallic, roughness, cutoff;
    uint32_t flags;
    float normal_scale, occlusion_strength;
    uint32_t pictures[5][2];
};

struct game_model_node {
    uint64_t name;
    uint32_t parent, mesh;
    float matrix[16];
};

// Sections borrow little-endian bytes from the asset record. Counts follow the same order.
struct game_model {
    const uint8_t *vertices, *indices, *parts, *materials, *nodes, *pictures;
    uint32_t counts[6];
};

// Decode returns a refusal code, or null once the whole model has passed validation.
const char *game_model_decode(const uint8_t *bytes, size_t len, struct game_model *out);
bool game_model_read(const struct game_asset_record *record, struct game_model *out);
bool game_model_vertex(const struct game_model *model, uint32_t index, struct game_model_vertex *out);
bool game_model_index(const struct game_model *model, uint32_t index, uint32_t *out);
bool game_model_part(const struct game_model *model, uint32_t index, struct game_model_part *out);
bool game_model_material(const struct game_model *model, uint32_t index, struct game_model_material *out);
bool game_model_node(const struct game_model *model, uint32_t index, struct game_model_node *out);
bool game_model_picture(const struct game_model *model, uint32_t index, uint64_t *out);
#endif
