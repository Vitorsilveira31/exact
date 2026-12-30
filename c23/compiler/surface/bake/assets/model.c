// game/asset/src/model.rs
#include "model.h"
#include <stdlib.h>

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
static_assert(sizeof(struct game_model_vertex) == GAME_MODEL_VERTEX);
static_assert(sizeof(struct game_model_node) == GAME_MODEL_NODE);

struct writer game_model_encode(const struct game_model_data *data) {
    const uint32_t *counts = data->counts;
    static const uint32_t strides[] = {GAME_MODEL_VERTEX, 4, GAME_MODEL_PART, GAME_MODEL_MATERIAL, GAME_MODEL_NODE, 8};
    uint64_t size = GAME_MODEL_HEADER;
    for (unsigned i = 0; i < 6; i++)
        size += (uint64_t)counts[i] * strides[i];
    if (size > GAME_MODEL_MAX_BYTES) stop("flattened model exceeds 128 MiB");
    struct writer out = {.data = malloc(size), .capacity = size};
    if (!out.data) stop("cannot allocate model record");
    raw(&out, "EXAR\x05\x01\0\0", 8);
    raw(&out, counts, sizeof data->counts);
    u64(&out, 0);
    if (counts[0]) raw(&out, data->vertices, counts[0] * GAME_MODEL_VERTEX);
    if (counts[1]) raw(&out, data->indices, counts[1] * 4);
    for (uint32_t i = 0; i < counts[2]; i++) {
        const struct game_model_part *p = &data->parts[i];
        raw(&out, p->vertices, sizeof p->vertices);
        raw(&out, p->indices, sizeof p->indices);
        u32(&out, p->material);
        u32(&out, 0);
        raw(&out, p->bounds, sizeof p->bounds);
    }
    for (uint32_t i = 0; i < counts[3]; i++) {
        const struct game_model_material *m = &data->materials[i];
        raw(&out, m->base, sizeof m->base);
        raw(&out, m->emissive, sizeof m->emissive);
        raw(&out, &m->metallic, sizeof(float));
        raw(&out, &m->roughness, sizeof(float));
        raw(&out, &m->cutoff, sizeof(float));
        u32(&out, m->flags);
        bool factors = m->normal_scale != 1 || m->occlusion_strength != 1;
        u32(&out, factors);
        raw(&out, m->pictures, sizeof m->pictures);
        if (factors) {
            raw(&out, &m->normal_scale, sizeof(float));
            raw(&out, &m->occlusion_strength, sizeof(float));
        } else u64(&out, 0);
    }
    if (counts[4]) raw(&out, data->nodes, counts[4] * GAME_MODEL_NODE);
    if (counts[5]) raw(&out, data->pictures, counts[5] * 8);
    struct game_model decoded;
    if (game_model_decode(out.data, out.size, &decoded)) stop("flattened record violates its limits");
    return out;
}
