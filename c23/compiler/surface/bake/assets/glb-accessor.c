// game/asset-bake/src/gltf_accessor.rs
#include "glb-accessor.h"

static struct glb_source source(const struct glb *doc, struct json item, uint32_t count, uint32_t size,
                                uint32_t width, bool packed) {
    struct json view = element(field(doc->root, "bufferViews"), integer(field(item, "bufferView")));
    if (integer(field(view, "buffer"))) stop("buffer view names another buffer");
    uint32_t start = integer_or(field(view, "byteOffset"), 0);
    uint32_t length = integer(field(view, "byteLength"));
    uint32_t stride = integer_or(field(view, "byteStride"), 0);
    if (stride && (stride < 4 || stride > 252 || stride % 4)) stop("invalid byte stride");
    if (start > doc->length || length > doc->length - start) stop("buffer view past buffer");
    if (packed && stride) stop("sparse data cannot be interleaved");
    if (!stride) stride = size;
    uint32_t offset = integer_or(field(item, "byteOffset"), 0);
    if (stride < size || offset % width || stride % width) stop("misaligned accessor");
    uint64_t span = (uint64_t)(count - 1) * stride + size;
    if (offset > length || span > length - offset) stop("accessor past its view");
    return (struct glb_source){doc->bin + start + offset, stride};
}

static uint32_t component_width(uint32_t kind) {
    switch (kind) {
    case 5120: case 5121: return 1;
    case 5122: case 5123: return 2;
    case 5125: case 5126: return 4;
    default: stop("unknown accessor component type");
    }
}

static uint32_t unsigned_component(const uint8_t *p, uint32_t width) {
    uint32_t value = 0;
    memcpy(&value, p, width);
    return value;
}

static uint32_t sparse_index(const struct glb_accessor *a, uint32_t i) {
    uint32_t width = a->sparse_indices.stride;
    return unsigned_component(a->sparse_indices.bytes + i * width, width);
}

struct glb_accessor glb_access(const struct glb *doc, struct json index) {
    struct json item = element(field(doc->root, "accessors"), integer(index));
    struct glb_accessor a = {.count = integer(field(item, "count"))};
    if (!a.count || a.count > GAME_MODEL_MAX_BYTES / 4) stop("accessor count outside its bound");
    a.kind = integer(field(item, "componentType"));
    a.width = component_width(a.kind);
    struct slice type = string_value(field(item, "type"));
    if (slice_is(type, "SCALAR")) a.components = 1;
    else if (slice_is(type, "VEC2")) a.components = 2;
    else if (slice_is(type, "VEC3")) a.components = 3;
    else if (slice_is(type, "VEC4")) a.components = 4;
    else stop("attribute is not a scalar or vector");
    a.normalized = flag_value(field(item, "normalized"));
    if (a.normalized && a.kind >= 5125) stop("invalid normalized component type");
    uint32_t size = a.components * a.width;
    if (!absent(field(item, "bufferView")))
        a.base = source(doc, item, a.count, size, a.width, false);
    struct json sparse = field(item, "sparse");
    if (absent(sparse)) return a;
    a.sparse_count = integer(field(sparse, "count"));
    if (!a.sparse_count || a.sparse_count > a.count) stop("sparse count past accessor");
    struct json indices = field(sparse, "indices");
    uint32_t kind = integer(field(indices, "componentType"));
    if (kind != 5121 && kind != 5123 && kind != 5125) stop("invalid sparse index component");
    uint32_t width = component_width(kind);
    a.sparse_indices = source(doc, indices, a.sparse_count, width, width, true);
    a.sparse_values = source(doc, field(sparse, "values"), a.sparse_count, size, a.width, true);
    uint32_t previous = 0;
    for (uint32_t i = 0; i < a.sparse_count; i++) {
        uint32_t key = sparse_index(&a, i);
        if (key >= a.count || (i && key <= previous)) stop("sparse indices must be ordered within accessor");
        previous = key;
    }
    return a;
}

static const uint8_t *row(const struct glb_accessor *a, uint32_t index) {
    if (index >= a->count) stop("accessor index out of range");
    uint32_t lo = 0, hi = a->sparse_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        uint32_t key = sparse_index(a, mid);
        if (key < index) lo = mid + 1;
        else if (key > index) hi = mid;
        else return a->sparse_values.bytes + mid * a->sparse_values.stride;
    }
    return a->base.bytes ? a->base.bytes + index * a->base.stride : nullptr;
}

uint32_t glb_index(const struct glb_accessor *a, uint32_t i) {
    const uint8_t *p = row(a, i);
    return p ? unsigned_component(p, a->width) : 0;
}

void glb_vector(const struct glb_accessor *a, uint32_t i, float *out) {
    const uint8_t *p = row(a, i);
    for (unsigned j = 0; j < a->components; j++) {
        float v = 0;
        if (p) {
            if (a->kind == 5126) memcpy(&v, p, 4);
            else if (a->kind == 5121 || a->kind == 5123) {
                v = unsigned_component(p, a->width);
                if (a->normalized) v /= a->width == 1 ? 255.f : 65535.f;
            } else stop("invalid vector component");
            p += a->width;
        }
        if (!isfinite(v)) stop("non-finite attribute");
        out[j] = v;
    }
}
