// game/asset/src/model.rs
#ifndef EXACT_BAKE_MODEL_H
#define EXACT_BAKE_MODEL_H
#include "assets.h"

struct game_model_data {
    struct game_model_vertex *vertices;
    uint32_t *indices;
    struct game_model_part *parts;
    struct game_model_material *materials;
    struct game_model_node *nodes;
    uint64_t *pictures;
    uint32_t counts[6];
};

struct writer game_model_encode(const struct game_model_data *data);
#endif
