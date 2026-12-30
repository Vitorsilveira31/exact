// game/asset/src/model.rs (LLP 1183.007 L6)
#include "model.h"

static_assert(sizeof(float) == 4 && sizeof(struct game_model_vertex) == GAME_MODEL_VERTEX);

static uint32_t word(const uint8_t *p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t wide(const uint8_t *p) {
    return word(p) | (uint64_t)word(p + 4) << 32;
}

static float number(const uint8_t *p) {
    uint32_t bits = word(p);
    float value;
    __builtin_memcpy(&value, &bits, sizeof value);
    return value;
}

static void numbers(const uint8_t *bytes, float *out, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        out[i] = number(bytes + i * 4);
}

bool game_model_vertex(const struct game_model *model, uint32_t index, struct game_model_vertex *out) {
    if (index >= model->counts[0])
        return false;
    const uint8_t *v = model->vertices + index * GAME_MODEL_VERTEX;
    numbers(v, out->position, 3);
    numbers(v + 12, out->normal, 3);
    __builtin_memcpy(out->color, v + 24, 4);
    numbers(v + 28, out->uv, 2);
    return true;
}

bool game_model_index(const struct game_model *model, uint32_t index, uint32_t *out) {
    if (index >= model->counts[1])
        return false;
    *out = word(model->indices + index * 4);
    return true;
}

bool game_model_part(const struct game_model *model, uint32_t index, struct game_model_part *out) {
    if (index >= model->counts[2])
        return false;
    const uint8_t *p = model->parts + index * GAME_MODEL_PART;
    out->vertices[0] = word(p);
    out->vertices[1] = word(p + 4);
    out->indices[0] = word(p + 8);
    out->indices[1] = word(p + 12);
    out->material = word(p + 16);
    numbers(p + 24, out->bounds[0], 3);
    numbers(p + 36, out->bounds[1], 3);
    return true;
}

bool game_model_material(const struct game_model *model, uint32_t index, struct game_model_material *out) {
    if (index >= model->counts[3])
        return false;
    const uint8_t *m = model->materials + index * GAME_MODEL_MATERIAL;
    numbers(m, out->base, 4);
    numbers(m + 16, out->emissive, 3);
    out->metallic = number(m + 28);
    out->roughness = number(m + 32);
    out->cutoff = number(m + 36);
    out->flags = word(m + 40);
    for (unsigned i = 0; i < 5; ++i) {
        out->pictures[i][0] = word(m + 48 + i * 8);
        out->pictures[i][1] = word(m + 52 + i * 8);
    }
    out->normal_scale = m[44] ? number(m + 88) : 1;
    out->occlusion_strength = m[44] ? number(m + 92) : 1;
    return true;
}

bool game_model_node(const struct game_model *model, uint32_t index, struct game_model_node *out) {
    if (index >= model->counts[4])
        return false;
    const uint8_t *node = model->nodes + index * GAME_MODEL_NODE;
    out->name = wide(node);
    out->parent = word(node + 8);
    out->mesh = word(node + 12);
    numbers(node + 16, out->matrix, 16);
    return true;
}

bool game_model_picture(const struct game_model *model, uint32_t index, uint64_t *out) {
    if (index >= model->counts[5])
        return false;
    *out = wide(model->pictures + index * 8);
    return true;
}

static bool finite_values(const float *values, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        if (!__builtin_isfinite(values[i]))
            return false;
    return true;
}

static const char *check_geometry(const struct game_model *model) {
    for (uint32_t i = 0; i < model->counts[0]; ++i) {
        struct game_model_vertex v;
        if (!game_model_vertex(model, i, &v))
            return "E0834";
        if (!finite_values(v.position, 3) || !finite_values(v.normal, 3) || !finite_values(v.uv, 2))
            return "E0824";
        float squared = 0;
        for (unsigned axis = 0; axis < 3; ++axis)
            squared += v.normal[axis] * v.normal[axis];
        if (!(squared >= 0.998f && squared <= 1.0021f))
            return "E0824";
    }

    uint32_t vertex = 0, index = 0;
    for (uint32_t i = 0; i < model->counts[2]; ++i) {
        struct game_model_part part;
        if (!game_model_part(model, i, &part) || part.material >= model->counts[3]
            || !part.vertices[1] || !part.indices[1])
            return "E0834";
        // Every part continues both ranges. Its indices are relative to its own first vertex.
        if (part.vertices[0] != vertex || part.indices[0] != index
            || part.vertices[1] > model->counts[0] - vertex || part.indices[1] > model->counts[1] - index
            || part.indices[1] % 3 || word(model->parts + i * GAME_MODEL_PART + 20))
            return "E0827";
        uint32_t end_index = index + part.indices[1];
        for (; index < end_index; ++index)
            if (word(model->indices + index * 4) >= part.vertices[1])
                return "E0834";
        if (!finite_values(part.bounds[0], 3) || !finite_values(part.bounds[1], 3))
            return "E0824";
        uint32_t end_vertex = vertex + part.vertices[1];
        for (; vertex < end_vertex; ++vertex) {
            const uint8_t *v = model->vertices + vertex * GAME_MODEL_VERTEX;
            for (unsigned axis = 0; axis < 3; ++axis) {
                float position = number(v + axis * 4);
                if (position < part.bounds[0][axis] || position > part.bounds[1][axis])
                    return "E0829";
            }
        }
    }
    return vertex == model->counts[0] && index == model->counts[1] ? nullptr : "E0827";
}

static bool unit(float value) {
    return value >= 0 && value <= 1;
}

static const char *check_materials(const struct game_model *model) {
    for (uint32_t i = 0; i < model->counts[3]; ++i) {
        struct game_model_material m;
        if (!game_model_material(model, i, &m))
            return "E0834";
        for (unsigned j = 0; j < 4; ++j)
            if (!unit(m.base[j]))
                return "E0824";
        for (unsigned j = 0; j < 3; ++j)
            if (!__builtin_isfinite(m.emissive[j]) || m.emissive[j] < 0)
                return "E0824";
        const uint8_t *row = model->materials + i * GAME_MODEL_MATERIAL;
        uint32_t factors = word(row + 44);
        if (!unit(m.metallic) || !unit(m.roughness) || !unit(m.cutoff) || m.flags > 7 || (m.flags & 3) == 3
            || factors > 1 || (!factors && wide(row + 88)) || !__builtin_isfinite(m.normal_scale)
            || !unit(m.occlusion_strength))
            return "E0824";
        for (unsigned slot = 0; slot < 5; ++slot) {
            uint32_t picture = m.pictures[slot][0], address = m.pictures[slot][1];
            if (picture != GAME_MODEL_NONE && picture >= model->counts[5])
                return "E0832";
            if (address > 10 || (address & 3) == 3 || address >> 2 == 3)
                return "E0824";
        }
    }
    return nullptr;
}

static const char *check_nodes(const struct game_model *model) {
    for (uint32_t i = 0; i < model->counts[4]; ++i) {
        struct game_model_node node;
        if (!game_model_node(model, i, &node))
            return "E0834";
        if (node.parent != GAME_MODEL_NONE && node.parent >= i)
            return "E0831";
        if (!finite_values(node.matrix, 16) || node.matrix[3] != 0 || node.matrix[7] != 0
            || node.matrix[11] != 0 || node.matrix[15] != 1)
            return "E0824";
    }
    return nullptr;
}

const char *game_model_decode(const uint8_t *bytes, size_t len, struct game_model *out) {
    if (!bytes || len < GAME_MODEL_HEADER)
        return "E0820";
    if (bytes[0] != 'E' || bytes[1] != 'X' || bytes[2] != 'A' || bytes[3] != 'R')
        return "E0821";
    if (bytes[4] != GAME_ASSET_MODEL)
        return "E0822";
    if (bytes[5] != 1)
        return "E0823";
    if (bytes[6] || bytes[7] || wide(bytes + 32))
        return "E0824";

    struct game_model model;
    uint32_t *count = model.counts;
    for (unsigned i = 0; i < 6; ++i)
        count[i] = word(bytes + 8 + i * 4);
    if (!count[0] || !count[1] || !count[2] || !count[3] || count[2] > 256 || count[3] > 65535 || count[4] > 65535)
        return "E0838";
    static const uint32_t strides[] = {GAME_MODEL_VERTEX, 4, GAME_MODEL_PART, GAME_MODEL_MATERIAL, GAME_MODEL_NODE, 8};
    uint64_t size = GAME_MODEL_HEADER;
    for (unsigned i = 0; i < 6; ++i)
        size += (uint64_t)count[i] * strides[i];
    if (size != len || size > GAME_MODEL_MAX_BYTES)
        return "E0827";

    model.vertices = bytes + GAME_MODEL_HEADER;
    model.indices = model.vertices + count[0] * GAME_MODEL_VERTEX;
    model.parts = model.indices + count[1] * 4;
    model.materials = model.parts + count[2] * GAME_MODEL_PART;
    model.nodes = model.materials + count[3] * GAME_MODEL_MATERIAL;
    model.pictures = model.nodes + count[4] * GAME_MODEL_NODE;
    const char *error = check_geometry(&model);
    if (!error)
        error = check_materials(&model);
    if (!error)
        error = check_nodes(&model);
    if (!error)
        *out = model;
    return error;
}

bool game_model_read(const struct game_asset_record *record, struct game_model *out) {
    return record && !game_model_decode(record->bytes, record->len, out);
}
