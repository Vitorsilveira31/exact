// game/asset-bake/src/gltf.rs
#include "glb-accessor.h"

struct primitive {
    struct glb_accessor position, normal, colour, uv, indices;
    uint32_t material;
};

struct mesh {
    struct primitive *primitives;
    uint32_t count;
};

static struct glb_accessor attribute(const struct glb *doc, struct json number, uint32_t count, bool colour) {
    if (absent(number)) return (struct glb_accessor){};
    struct glb_accessor a = glb_access(doc, number);
    bool vector = colour ? a.components == 3 || a.components == 4 : a.components == 2;
    bool type = a.kind == 5126 || ((a.kind == 5121 || a.kind == 5123) && a.normalized);
    if (!vector || !type || a.count != count) stop("invalid colour or texture coordinate accessor");
    return a;
}

static struct primitive primitive(const struct glb *doc, struct json row, const struct game_model_data *model) {
    if (integer_or(field(row, "mode"), 4) != 4 || !absent(field(row, "targets")))
        stop("export triangles without morph targets");
    struct json attrs = field(row, "attributes");
    if (!absent(field(attrs, "JOINTS_0")) || !absent(field(attrs, "WEIGHTS_0")))
        stop("export rigid geometry without joint or weight attributes");
    struct primitive p = {
        .position = glb_access(doc, field(attrs, "POSITION")),
        .normal = glb_access(doc, field(attrs, "NORMAL")),
    };
    if (p.position.kind != 5126 || p.position.components != 3 || p.normal.kind != 5126 ||
        p.normal.components != 3 || p.normal.count != p.position.count)
        stop("POSITION and NORMAL must be matching float VEC3 accessors");
    p.colour = attribute(doc, field(attrs, "COLOR_0"), p.position.count, true);
    p.uv = attribute(doc, field(attrs, "TEXCOORD_0"), p.position.count, false);
    p.material = integer_or(field(row, "material"), model->counts[3] - 1);
    if (p.material >= model->counts[3]) stop("material index past materials");
    for (unsigned i = 0; i < 5; i++)
        if (model->materials[p.material].pictures[i][0] != GAME_MODEL_NONE && !p.uv.count)
            stop("material names TEXCOORD_0 but its mesh lacks it");
    p.indices = glb_access(doc, field(row, "indices"));
    uint32_t kind = p.indices.kind;
    if ((kind != 5121 && kind != 5123 && kind != 5125) || p.indices.components != 1 ||
        p.indices.normalized || p.indices.count % 3)
        stop("indices must be unsigned triangle indices");
    for (uint32_t i = 0; i < p.indices.count; i++)
        if (glb_index(&p.indices, i) >= p.position.count) stop("index past its vertices");
    return p;
}

static void local_matrix(struct json row, float m[16]) {
    struct json translation = field(row, "translation"), scale = field(row, "scale");
    struct json rotation = field(row, "rotation"), matrix = field(row, "matrix");
    if (!absent(matrix)) {
        if (!absent(translation) || !absent(scale) || !absent(rotation)) stop("node mixes matrix and TRS");
        floats(matrix, m, 16);
        if (m[3] || m[7] || m[11] || m[15] != 1) stop("node matrix is not affine");
    } else {
        float t[3] = {}, s[3] = {1, 1, 1}, q[4] = {0, 0, 0, 1};
        floats(translation, t, 3);
        floats(scale, s, 3);
        floats(rotation, q, 4);
        float x = q[0], y = q[1], z = q[2], w = q[3];
        float length = x*x + y*y + z*z + w*w;
        if (!(length >= 0.998f && length <= 1.0021f)) stop("node quaternion is not unit length");
        float trs[16] = {
            1 - 2*(y*y + z*z), 2*(x*y + z*w), 2*(x*z - y*w), 0,
            2*(x*y - z*w), 1 - 2*(x*x + z*z), 2*(y*z + x*w), 0,
            2*(x*z + y*w), 2*(y*z - x*w), 1 - 2*(x*x + y*y), 0,
            t[0], t[1], t[2], 1,
        };
        for (unsigned j = 0; j < 3; j++)
            for (unsigned i = 0; i < 3; i++) trs[j * 4 + i] *= s[j];
        memcpy(m, trs, sizeof trs);
    }
    for (unsigned i = 0; i < 16; i++)
        if (m[i] == 0) m[i] = 0;
}

struct transform { float values[16]; };

static struct transform multiply(const float *parent, const float *local) {
    struct transform out;
    for (unsigned i = 0; i < 16; i++) {
        float value = -0.f;
        for (unsigned k = 0; k < 4; k++)
            value += parent[k * 4 + i % 4] * local[i / 4 * 4 + k];
        out.values[i] = value;
    }
    return out;
}

static struct transform *hierarchy(struct json root, struct game_model_data *model, uint32_t mesh_count) {
    static const float identity[] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    struct json_list source = items(field(root, "nodes"));
    if (source.count > 65535) stop("too many nodes");
    struct json scene = element(field(root, "scenes"), integer_or(field(root, "scene"), 0));
    struct json_list roots = items(field(scene, "nodes"));
    if (roots.count > source.count) stop("node edges exceed a tree");
    struct edge { uint32_t index, parent; };
    struct edge *stack = allocate(source.count * sizeof *stack);
    struct transform *worlds = allocate(source.count * sizeof *worlds);
    bool *seen = allocate(source.count * sizeof *seen);
    model->nodes = allocate(source.count * sizeof *model->nodes);
    uint32_t count = 0;
    for (uint32_t i = roots.count; i; i--)
        stack[count++] = (struct edge){integer(roots.at[i - 1]), GAME_MODEL_NONE};
    while (count) {
        struct edge edge = stack[--count];
        if (edge.index >= source.count) stop("node index past nodes");
        if (seen[edge.index]) stop("node has a cycle or more than one parent");
        seen[edge.index] = true;
        struct json row = source.at[edge.index];
        if (!absent(field(row, "skin")) || !absent(field(row, "weights")))
            stop("rigid nodes cannot name a skin or morph weights");
        uint32_t index = model->counts[4]++;
        struct game_model_node *node = &model->nodes[index];
        node->parent = edge.parent;
        node->mesh = integer_or(field(row, "mesh"), GAME_MODEL_NONE);
        if (node->mesh != GAME_MODEL_NONE && node->mesh >= mesh_count) stop("node names a missing mesh");
        local_matrix(row, node->matrix);
        const float *parent = edge.parent == GAME_MODEL_NONE ? identity : worlds[edge.parent].values;
        worlds[index] = multiply(parent, node->matrix);
        if (!absent(field(row, "name"))) {
            struct slice name = string_value(field(row, "name"));
            node->name = game_asset_hash((const uint8_t *)name.at, name.length);
        }
        struct json_list children = optional_items(field(row, "children"));
        if (children.count > source.count - count) stop("node edges exceed a tree");
        for (uint32_t i = children.count; i; i--)
            stack[count++] = (struct edge){integer(children.at[i - 1]), index};
    }
    return worlds;
}

// Normals use the transpose of the inverse. A reflected transform reverses the triangle winding.
static bool inverse(const float *m, float out[9]) {
    float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], i = m[10];
    float determinant = a * (e*i - f*h) - b * (d*i - f*g) + c * (d*h - e*g);
    if (!isfinite(determinant) || !determinant) stop("singular node transform");
    float cofactors[9] = {
        e*i - f*h, f*g - d*i, d*h - e*g,
        c*h - b*i, a*i - c*g, b*g - a*h,
        b*f - c*e, c*d - a*f, a*e - b*d,
    };
    for (unsigned j = 0; j < 9; j++) out[j] = cofactors[j] / determinant;
    return determinant < 0;
}

static void vertex(struct game_model_vertex *out, const struct primitive *p, uint32_t i,
                   const float *m, const float *inv, float bounds[2][3]) {
    float at[3], normal[3], colour[4] = {1, 1, 1, 1};
    glb_vector(&p->position, i, at);
    glb_vector(&p->normal, i, normal);
    float squared = 0;
    for (unsigned j = 0; j < 3; j++) {
        float x = m[j] * at[0] + m[j + 4] * at[1] + m[j + 8] * at[2] + m[j + 12];
        if (!isfinite(x)) stop("degenerate or non-finite transformed vertex");
        out->position[j] = x;
        if (x < bounds[0][j]) bounds[0][j] = x;
        if (x > bounds[1][j]) bounds[1][j] = x;
        const float *r = inv + j * 3;
        float n = r[0] * normal[0] + r[1] * normal[1] + r[2] * normal[2];
        out->normal[j] = n;
        squared += n * n;
    }
    float length = sqrtf(squared);
    if (!isfinite(length) || !length) stop("degenerate or non-finite transformed vertex");
    for (unsigned j = 0; j < 3; j++) out->normal[j] /= length;
    if (p->colour.count) glb_vector(&p->colour, i, colour);
    for (unsigned j = 0; j < 4; j++) {
        float c = colour[j];
        out->color[j] = (uint8_t)((c < 0 ? 0 : c > 1 ? 1 : c) * 255 + 0.5f);
    }
    if (p->uv.count) glb_vector(&p->uv, i, out->uv);
}

static void geometry(struct game_model_data *model, struct mesh *meshes, struct transform *worlds) {
    // Count each material's contiguous ranges before allocating vertices or indices.
    struct game_model_part *groups = allocate(model->counts[3] * sizeof *groups);
    uint64_t size = GAME_MODEL_HEADER + (uint64_t)model->counts[3] * (GAME_MODEL_PART + GAME_MODEL_MATERIAL)
                  + (uint64_t)model->counts[4] * GAME_MODEL_NODE + (uint64_t)model->counts[5] * 8;
    for (uint32_t i = 0; i < model->counts[4]; i++) {
        uint32_t index = model->nodes[i].mesh;
        if (index == GAME_MODEL_NONE) continue;
        struct mesh mesh = meshes[index];
        for (uint32_t j = 0; j < mesh.count; j++) {
            struct primitive *p = &mesh.primitives[j];
            size += (uint64_t)p->position.count * GAME_MODEL_VERTEX + (uint64_t)p->indices.count * 4;
            if (size > GAME_MODEL_MAX_BYTES) stop("flattened model exceeds 128 MiB or has no geometry");
            groups[p->material].vertices[1] += p->position.count;
            groups[p->material].indices[1] += p->indices.count;
        }
    }
    for (uint32_t g = 0; g < model->counts[3]; g++) {
        struct game_model_part *part = &groups[g];
        if (!part->vertices[1]) continue;
        part->vertices[0] = model->counts[0];
        part->indices[0] = model->counts[1];
        model->counts[0] += part->vertices[1];
        model->counts[1] += part->indices[1];
        part->vertices[1] = part->indices[1] = 0;
        part->material = g;
        for (unsigned j = 0; j < 3; j++) {
            part->bounds[0][j] = INFINITY;
            part->bounds[1][j] = -INFINITY;
        }
    }
    if (!model->counts[0]) stop("flattened model exceeds 128 MiB or has no geometry");
    model->vertices = allocate(model->counts[0] * sizeof *model->vertices);
    model->indices = allocate(model->counts[1] * sizeof *model->indices);
    for (uint32_t i = 0; i < model->counts[4]; i++) {
        uint32_t index = model->nodes[i].mesh;
        if (index == GAME_MODEL_NONE) continue;
        struct mesh mesh = meshes[index];
        const float *m = worlds[i].values;
        float inv[9];
        bool reflect = inverse(m, inv);
        for (uint32_t j = 0; j < mesh.count; j++) {
            const struct primitive *p = &mesh.primitives[j];
            struct game_model_part *part = &groups[p->material];
            uint32_t base = part->vertices[1];
            for (uint32_t k = 0; k < p->position.count; k++) {
                uint32_t v = part->vertices[0] + part->vertices[1]++;
                vertex(&model->vertices[v], p, k, m, inv, part->bounds);
            }
            for (uint32_t k = 0; k < p->indices.count; k += 3) {
                uint32_t *ix = model->indices + part->indices[0] + part->indices[1];
                ix[0] = base + glb_index(&p->indices, k);
                ix[1] = base + glb_index(&p->indices, k + (reflect ? 2 : 1));
                ix[2] = base + glb_index(&p->indices, k + (reflect ? 1 : 2));
                part->indices[1] += 3;
            }
        }
    }
    model->parts = groups;
    for (uint32_t g = 0; g < model->counts[3]; g++)
        if (groups[g].vertices[1]) model->parts[model->counts[2]++] = groups[g];
}

struct baked_model bake_glb(struct writer source, const char *path) {
    struct arena arena = {};
    arena_open(&arena);
    struct glb doc = glb_document(source);
    struct game_model_data model = {};
    struct baked_model out = {};
    glb_materials(doc.root, path, &model, &out);
    struct json_list rows = items(field(doc.root, "meshes"));
    struct mesh *meshes = allocate(rows.count * sizeof *meshes);
    for (uint32_t i = 0; i < rows.count; i++) {
        struct json_list primitives = items(field(rows.at[i], "primitives"));
        meshes[i].count = primitives.count;
        meshes[i].primitives = allocate(primitives.count * sizeof(struct primitive));
        for (uint32_t j = 0; j < primitives.count; j++)
            meshes[i].primitives[j] = primitive(&doc, primitives.at[j], &model);
    }
    struct transform *worlds = hierarchy(doc.root, &model, rows.count);
    geometry(&model, meshes, worlds);
    out.record = game_model_encode(&model);
    arena_close(&arena);
    arena_free(&arena);
    return out;
}
