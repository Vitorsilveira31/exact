// game/fixtures/plant-life/examples/bake_shaders.rs and gpu/manifest/src/file.rs
#include "plant.h"
#include "../plant-life/shader-words.h"
#include <stdlib.h>
#include <string.h>

enum { VERTEX, FRAGMENT, COMPUTE = 3 };
enum { UNIFORM, STORAGE, TEXTURE, SAMPLER, DEPTH, COMPARISON, ARRAY, WRITABLE, LOAD_ONLY = 11 };
enum { FLOAT, FLOAT2, FLOAT3, RGBA8 = 5 };
enum { UNUSED = UINT8_MAX };
#define COUNT(items) (sizeof(items) / sizeof((items)[0]))

static const struct entry cull[] = {
    {"cull_ambient_main", COMPUTE, 4, {{0, 0, UNIFORM, 16}, {0, 1, STORAGE, 32},
                                        {0, 2, WRITABLE, 32}, {0, 3, WRITABLE, 20}},
     .sizes = {1, 2}, .size_count = 2, .workgroup = {64, 1, 1}},
};

static const struct entry mote[] = {
    {"vs_ambient_mote", VERTEX, 2, {{0, 0, UNIFORM, 16}, {0, 1, STORAGE, 32}},
     .sizes = {1, 29}, .size_count = 2, .attributes = 1},
    {.name = "fs_ambient_mote", .stage = FRAGMENT},
};

#define SCENE {0, 0, UNIFORM, 352}
#define POSE SCENE, {0, 1, STORAGE, 4}, {0, 2, STORAGE, 4}, {0, 3, STORAGE, 20}, {0, 4, STORAGE, 4}

static const struct entry particles[] = {
    {"p3d_vertex", VERTEX, 6, {POSE, {1, 0, STORAGE, 160}}, .sizes = {1, 2, 3, 4, 5, 29}, .size_count = 6},
    {.name = "p3d_fragment", .stage = FRAGMENT},
};

// Metal indexes the size table by runtime array declaration, including arrays
// a stage does not read. The final slot holds the vertex buffer's byte count.
#define MATERIAL {1, 0, STORAGE, 128}
#define ATLAS {1, 2, ARRAY, 0}, {1, 3, ARRAY, 0}, {1, 4, ARRAY, 0}, {1, 5, ARRAY, 0}, \
              {1, 6, ARRAY, 0}, {1, 7, ARRAY, 0}, {1, 8, SAMPLER, 0}, {1, 9, SAMPLER, 0}
#define LIGHTS {1, 10, STORAGE, 176}, {1, 11, STORAGE, 64}
#define LIT_SIZES .sizes = {UNUSED, UNUSED, UNUSED, UNUSED, 1, 2, 3, UNUSED}, .size_count = 8
#define MATERIAL_SIZES .sizes = {UNUSED, UNUSED, UNUSED, UNUSED, 1, UNUSED, UNUSED, UNUSED}, .size_count = 8
#define LIT(name) {name, FRAGMENT, 12, {SCENE, MATERIAL, ATLAS, LIGHTS}, LIT_SIZES}
#define SUN(name) {name, FRAGMENT, 15, {SCENE, MATERIAL, {1, 1, COMPARISON, 0}, ATLAS, LIGHTS, \
                                       {2, 0, DEPTH, 0}, {2, 1, DEPTH, 0}}, LIT_SIZES}
#define LIT_VERTEX(name, inputs) {name, VERTEX, 6, {POSE, MATERIAL}, \
                                  .sizes = {1, 2, 3, 4, 5, UNUSED, UNUSED, 29}, .size_count = 8, .attributes = inputs}

static const struct entry solids[] = {
    LIT_VERTEX("lit_vertex", 3),
    LIT("lit_opaque"),
    LIT("lit_cutout"),
    {"lit_cutout_depth", FRAGMENT, 9, {MATERIAL, ATLAS},
     .sizes = {UNUSED, UNUSED, UNUSED, UNUSED, 0, UNUSED, UNUSED, UNUSED}, .size_count = 8},
    {.name = "lit_sky_vertex", .stage = VERTEX,
     .sizes = {UNUSED, UNUSED, UNUSED, UNUSED, UNUSED, UNUSED, UNUSED, 29}, .size_count = 8, .attributes = 1},
    {"lit_sky_fragment", FRAGMENT, 2, {SCENE, MATERIAL}, MATERIAL_SIZES},
    SUN("lit_opaque_sun"),
    SUN("lit_cutout_sun"),
    LIT("lit_blended"),
    SUN("lit_blended_sun"),
    {"fx_opaque_depth", FRAGMENT, 2, {SCENE, MATERIAL}, MATERIAL_SIZES},
    {"fx_cutout_depth", FRAGMENT, 10, {SCENE, MATERIAL, ATLAS}, MATERIAL_SIZES},
    LIT_VERTEX("model_vertex", 4),
    {"model_missing_vertex", VERTEX, 5, {POSE},
     .sizes = {1, 2, 3, 4, UNUSED, UNUSED, UNUSED, 29}, .size_count = 8, .attributes = 4},
};

#define VIEW {0, 0, UNIFORM, 336}
#define PARAMS VIEW, {1, 0, STORAGE, 272}
#define COLOUR {2, 0, LOAD_ONLY, 0}
#define Z {2, 1, DEPTH, 0}
#define FILTER {2, 6, SAMPLER, 0}
#define POST_SIZES .sizes = {UNUSED, UNUSED, UNUSED, UNUSED, 1, UNUSED}, .size_count = 6
#define POST(name) {name, FRAGMENT, 3, {PARAMS, COLOUR}, POST_SIZES}
#define POST_DEPTH(name) {name, FRAGMENT, 4, {PARAMS, COLOUR, Z}, POST_SIZES}
#define POST_VERTEX(name) {name, VERTEX, 2, {{0, 3, STORAGE, 20}, {0, 4, STORAGE, 4}}, \
                           .sizes = {UNUSED, UNUSED, 0, 1, UNUSED, 29}, .size_count = 6}

static const struct entry post[] = {
    POST_VERTEX("post_vertex"),
    POST_DEPTH("post_fragment_0"),
    POST_DEPTH("post_fragment_1"),
    POST_DEPTH("post_fragment_2"),
    POST_DEPTH("post_fragment_3"),
    POST("post_fragment_6"),
    POST("post_fragment_7"),
    POST("post_fragment_8"),
    POST_DEPTH("ao_single"),
    {"ao_trace", FRAGMENT, 3, {PARAMS, Z}, POST_SIZES},
    {"ao_blur_h", FRAGMENT, 2, {VIEW, COLOUR}, .size_count = 0},
    {"ao_composite", FRAGMENT, 5, {PARAMS, COLOUR, Z, {2, 2, LOAD_ONLY, 0}}, POST_SIZES},
    POST_VERTEX("bloom_vertex"),
    POST("bloom_extract"),
    {"bloom_reduce", FRAGMENT, 2, {{2, 0, TEXTURE, 0}, FILTER}, .size_count = 0},
    {"bloom_expand", FRAGMENT, 4, {PARAMS, {2, 0, TEXTURE, 0}, FILTER}, POST_SIZES},
    POST("bloom_single"),
    {"bloom_compose", FRAGMENT, 5, {PARAMS, COLOUR, {2, 2, TEXTURE, 0}, FILTER}, POST_SIZES},
};

struct layout {
    uint8_t stride, count, formats[4], offsets[4];
};

static struct writer vertex_layout(struct layout v) {
    struct writer out = {};
    u64(&out, v.stride != 0);
    if (v.stride) {
        u64(&out, v.stride);
        byte(&out, 0);
        u64(&out, v.count);
        for (uint8_t i = 0; i < v.count; ++i) {
            byte(&out, v.formats[i]);
            u64(&out, v.offsets[i]);
            u32(&out, i);
        }
    }
    return out;
}

static char *ambient_cull(const char *root) {
    return plant_file(root, "fixtures/plant-life/src/cull_ambient.wgsl");
}

static char *ambient_mote(const char *root) {
    return plant_file(root, "fixtures/plant-life/src/ambient_mote.wgsl");
}

static const uint32_t particles_words[] = {PLANT_PARTICLES_WORDS};
static const uint32_t cull_words[] = {PLANT_CULL_WORDS};
static const uint32_t mote_words[] = {PLANT_MOTE_WORDS};
static const uint32_t post_words[] = {PLANT_POST_WORDS};
static const uint32_t solids_words[] = {PLANT_SOLIDS_WORDS};

struct module {
    const char *name, *identity;
    char *(*source)(const char *root);
    const struct entry *entries;
    uint32_t count;
    const uint32_t *words;
    uint32_t word_count, variants;
    struct layout layouts[3];
};

#define MODULE(stage) stage, COUNT(stage), stage##_words, COUNT(stage##_words)

static const struct module modules[] = {
    {"particles3d", "75fcdee65c5453fde625a77cac733170c657bbdaec4af5101a342a0251acfa7d",
     plant_particles, MODULE(particles), 2, {{4, 1, {FLOAT}, {0}}, {}}},
    {"plant-life.ambient-cull", "16e22829f357d9c220ab7f0b0eec43c5b84e5e8876a5a8d9c63ca852120fdd26",
     ambient_cull, MODULE(cull), 1, {}},
    {"plant-life.ambient-mote", "9e173d3ee0947196e1abb22d55acd5698209d5c8d6dd714fcccfffd91c339c7b",
     ambient_mote, MODULE(mote), 1, {{8, 1, {FLOAT2}, {0}}}},
    {"post", "71cceb4d71e4ec7744c4cfebd560fcd396684f4e21f234b87807bb8c12a4e758",
     plant_post, MODULE(post), 1, {{4, 1, {FLOAT}, {0}}}},
    {"solids", "612b8fb641e959ff770f4df4fc215e5436b1fd2e52c2633009d7305e806fcaec",
     plant_solids, MODULE(solids), 3, {{8, 1, {FLOAT2}, {0}},
                                      {36, 4, {FLOAT3, FLOAT3, RGBA8, FLOAT2}, {0, 12, 24, 28}},
                                      {28, 3, {FLOAT3, FLOAT3, RGBA8}, {0, 12, 24}}}},
};

void plant_sources(struct shader *shaders, const char *root) {
    static_assert(COUNT(modules) == PLANT_MODULES);
    for (size_t i = 0; i < PLANT_MODULES; ++i) {
        const struct module *m = &modules[i];
        struct shader *s = &shaders[i];
        s->name = strdup(m->name);
        s->variants = calloc(m->variants, sizeof *s->variants);
        if (!s->name || !s->variants)
            stop("Cannot allocate Plant Life shader declarations");
        s->variant_count = m->variants;
        for (uint32_t j = 0; j < m->variants; ++j)
            s->variants[j] = vertex_layout(m->layouts[j]);
        s->entries = m->entries;
        s->entry_count = m->count;
        s->words = m->words;
        s->word_count = m->word_count;
        char *source = m->source(root);
        shader_identity(s, source, strlen(source), m->identity);
        free(source);
        shader_reflect(s, 0, nullptr);
    }
}
