// game/asset-bake/src/gltf_accessor.rs
#ifndef EXACT_BAKE_GLB_ACCESSOR_H
#define EXACT_BAKE_GLB_ACCESSOR_H
#include "glb.h"

struct glb_source {
    const uint8_t *bytes;
    uint32_t stride;
};

struct glb_accessor {
    struct glb_source base, sparse_indices, sparse_values;
    uint32_t count, sparse_count, components, kind, width;
    bool normalized;
};

struct glb_accessor glb_access(const struct glb *doc, struct json index);
uint32_t glb_index(const struct glb_accessor *a, uint32_t i);
void glb_vector(const struct glb_accessor *a, uint32_t i, float *out);
#endif
