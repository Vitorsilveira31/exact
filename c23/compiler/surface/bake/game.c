// game/fixtures/{chronobounce,vector-swarm}/examples/bake_shaders.rs
#include "game.h"
#include "plant.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { VERTEX, FRAGMENT, COMPUTE = 3 };
enum { UNIFORM, STORAGE, TEXTURE, SAMPLER, WRITABLE = 7, LOAD_ONLY = 11 };
enum { FLOAT, FLOAT2, FLOAT3, FLOAT4, UINT };
enum { BACKDROP, PAINTER, GLYPH, BLUR, CULL, MESH, MODULES };

static const struct entry sprites[] = {
    {"sprite_vertex", VERTEX, 6, {{0, 0, UNIFORM, 336}, {0, 1, STORAGE, 4}, {0, 2, STORAGE, 4},
                                  {0, 3, STORAGE, 20}, {0, 4, STORAGE, 4}, {1, 0, STORAGE, 48}},
     .sizes = {1, 2, 3, 4, 5, 29}, .size_count = 6},
    {"sprite_fragment", FRAGMENT, 2, {{1, 1, TEXTURE, 0}, {1, 2, SAMPLER, 0}}, .size_count = 0},
};
static const struct entry painter[] = {
    {"vs_main", VERTEX, 1, {{0, 0, UNIFORM, 16}}, .sizes = {29}, .size_count = 1},
    {"fs_main", FRAGMENT, 1, {{0, 1, LOAD_ONLY, 0}}, .size_count = 0},
};
static const struct entry glyph[] = {
    {"vs_glyph", VERTEX, 1, {{0, 0, UNIFORM, 16}}, .sizes = {29}, .size_count = 1},
    {"fs_glyph_alpha", FRAGMENT, 1, {{0, 1, LOAD_ONLY, 0}}, .size_count = 0},
    {"fs_glyph_color", FRAGMENT, 1, {{0, 2, LOAD_ONLY, 0}}, .size_count = 0},
};
static const struct entry blur[] = {
    {"vs_blur", VERTEX, 1, {{0, 0, UNIFORM, 208}}, .size_count = 0},
    {"fs_blur_h", FRAGMENT, 2, {{0, 0, UNIFORM, 208}, {0, 1, LOAD_ONLY, 0}}, .size_count = 0},
    {"fs_blur_v", FRAGMENT, 2, {{0, 0, UNIFORM, 208}, {0, 1, LOAD_ONLY, 0}}, .size_count = 0},
    {"fs_blur_v_masked", FRAGMENT, 4, {{0, 0, UNIFORM, 208}, {0, 1, LOAD_ONLY, 0},
                                        {0, 2, LOAD_ONLY, 0}, {0, 3, LOAD_ONLY, 0}}, .size_count = 0},
};
static const struct entry cull[] = {
    {"cull_main", COMPUTE, 4, {{0, 0, UNIFORM, 16}, {0, 1, STORAGE, 32},
                                {0, 2, WRITABLE, 32}, {0, 3, WRITABLE, 20}},
     .sizes = {1, 2}, .size_count = 2, .workgroup = {64, 1, 1}},
};
static const struct entry mesh[] = {
    {"vs_drone", VERTEX, 2, {{0, 0, UNIFORM, 16}, {0, 1, STORAGE, 32}}, .sizes = {1, 29}, .size_count = 2},
    {.name = "fs_drone", .stage = FRAGMENT},
};

struct module {
    const char *name, *source, *identity;
    const struct entry *entries;
    uint32_t count;
    uint8_t word, stride, attributes, formats[3], offsets[3];
};

// These identities pin the WGSL declarations implemented by the Metal and Vulkan stages.
// Refuse a change to the source until the native implementations have been reviewed.
static const struct module modules[] = {
    [BACKDROP] = {"sprites", nullptr, "bbe58f5a42b1fbc9339759c21bbb8680ba5d713502a95b32126465ec7fd499fc",
                  sprites, 2, 1, 8, 1, {FLOAT2}, {0}},
    [PAINTER] = {"painter", "gpu/painter/src/shaders.rs",
                 "3562b79f7c0ae887cf84fed505f3b17e5099ae242d158b9298582a6c950fe908",
                 painter, 2, 1, 36, 3, {FLOAT4, UINT, FLOAT4}, {0, 16, 20}},
    [GLYPH] = {"glyph", "gpu/painter/src/glyph.wgsl",
               "f350b9996c673daf3e97b5d9e2c006792a2f7b11e82115aae666ac7eed1100c2",
               glyph, 3, 1, 36, 3, {FLOAT4, UINT, FLOAT4}, {0, 16, 20}},
    [BLUR] = {"blur", "gpu/painter/src/blur.wgsl",
              "456e97c33918ab6a50c7ef9fbef247c9a0788183f62dd1b32815b42cfcddb068",
              blur, 4, 1, .stride = 0},
    [CULL] = {"cull", "game/fixtures/vector-swarm/src/cull_swarm.wgsl",
              "8589dbe3285703e52d4d2222fcd5bc230f77bf5a2925d1e52f0f41c2fdf925d1",
              cull, 1, 64, .stride = 0},
    [MESH] = {"mesh", "game/fixtures/vector-swarm/src/swarm_mesh.wgsl",
              "c941fc706bf2e566f40a247c1d0ee11a800e883a6221ccf47f52e70ceeda264e",
              mesh, 2, 18, 12, 2, {FLOAT2, FLOAT}, {0, 8}},
};

static void tagged(uint8_t hash[32], const char *tag, size_t tag_size, const void *data, size_t length) {
    struct writer key = {}, result = {};
    raw(&key, tag, tag_size);
    raw(&key, data, length);
    digest(&result, key.data, key.size);
    memcpy(hash, result.data, 32);
    free(result.data);
    free(key.data);
}

static void source_key(struct shader *shader, const struct module *m, const char *root) {
    char *owned, *source;
    size_t length;
    if (m->source) {
        char *path = nullptr;
        if (asprintf(&path, "%s/%s", root, m->source) < 0)
            stop("Cannot allocate WGSL path");
        struct writer file = read_file(path);
        free(path);
        owned = source = (char *)file.data;
        length = file.size;
        if (m == &modules[PAINTER]) {
            char *declaration = strstr(source, "macro_rules! painter_wgsl");
            char *start = declaration ? strstr(declaration, "r#\"") : nullptr;
            char *end = start ? strstr(start + 3, "\"#") : nullptr;
            if (!end)
                stop("Missing painter WGSL literal");
            source = start + 3;
            length = end - source;
        }
    } else {
        owned = source = backdrop_wgsl(root);
        if (!source)
            stop("Cannot assemble sprite shader");
        length = strlen(source);
    }
    shader_identity(shader, source, length, m->identity);
    free(owned);
}

void shader_identity(struct shader *shader, const char *source, size_t length, const char *expected) {
    static const char tag[] = "exact-gpu-shader-v1\0naga-30.0.2";
    tagged(shader->key, tag, sizeof tag, source, length);
    char hex[65];
    for (size_t i = 0; i < 32; ++i)
        snprintf(hex + i * 2, 3, "%02x", shader->key[i]);
    if (strcmp(expected, hex)) {
        fprintf(stderr, "%s WGSL changed (%s)\n", shader->name, hex);
        stop("Update the native shader and its reflection before baking");
    }
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < length; ++i)
        hash = (hash ^ (uint8_t)source[i]) * UINT64_C(0x100000001b3);
    shader->text_digest = hash;
}

static void reflect(struct shader *shader, const struct module *m) {
    struct writer *layout = &shader->layout;
    u64(layout, m->stride != 0);
    if (m->stride) {
        u64(layout, m->stride);
        byte(layout, m == &modules[PAINTER] || m == &modules[GLYPH]);
        u64(layout, m->attributes);
        for (uint32_t i = 0; i < m->attributes; ++i) {
            byte(layout, m->formats[i]);
            u64(layout, m->offsets[i]);
            u32(layout, i);
        }
    }
    shader->variant_count = 1;
    shader->variants = layout;
    shader_reflect(shader, m->attributes, m->formats);
}

void shader_reflect(struct shader *shader, uint8_t attributes, const uint8_t *formats) {
    struct writer *out = &shader->reflection;
    raw(out, shader->key, 32);
    u64(out, shader->entry_count);
    for (uint32_t j = 0; j < shader->entry_count; ++j) {
        const struct entry *entry = &shader->entries[j];
        text(out, entry->name);
        byte(out, entry->stage);
        u64(out, entry->count);
        for (uint8_t i = 0; i < entry->count; ++i) {
            struct binding b = entry->bindings[i];
            u32(out, b.group);
            u32(out, b.index);
            byte(out, entry->stage);
            byte(out, b.kind);
            u64(out, b.minimum);
        }
        uint32_t inputs = entry->stage == VERTEX ? (formats ? attributes : entry->attributes) : 0;
        u64(out, inputs);
        for (uint32_t i = 0; i < inputs; ++i) {
            u32(out, i);
            byte(out, formats && formats[i] == UINT ? 2 : 0);
        }
    }
}

static void hash_layouts(struct shader *s) {
    static const char tag[] = "exact-gpu-vertex-layouts-v1";
    s->hashes = calloc(s->variant_count, sizeof *s->hashes);
    if (!s->hashes || !s->variant_count)
        stop("Missing shader layouts");
    for (size_t i = 0; i < s->variant_count; ++i) {
        struct writer layout = s->variants[i];
        uint8_t hash[32];
        tagged(hash, tag, sizeof tag, layout.data, layout.size);
        size_t j = i;
        while (j && memcmp(s->hashes[j - 1], hash, 32) > 0) {
            memcpy(s->hashes[j], s->hashes[j - 1], 32);
            s->variants[j] = s->variants[j - 1];
            --j;
        }
        if (j && !memcmp(s->hashes[j - 1], hash, 32))
            stop("Duplicate shader layout");
        memcpy(s->hashes[j], hash, 32);
        s->variants[j] = layout;
    }
    memcpy(s->layout_hash, s->hashes[0], 32);
}

static int by_key(const void *a, const void *b) {
    return memcmp(((const struct shader *)a)->key, ((const struct shader *)b)->key, 32);
}

static struct writer selections(struct shader *shaders, size_t count) {
    struct writer keys = {};
    raw(&keys, "EXGSKEY1", 8);
    u32(&keys, count);
    size_t order[MODULES];
    for (size_t i = 0; i < count; ++i) {
        size_t j = i;
        while (j && strcmp(shaders[order[j - 1]].name, shaders[i].name) > 0) {
            order[j] = order[j - 1];
            --j;
        }
        order[j] = i;
    }
    for (size_t j = 0; j < count; ++j) {
        size_t i = order[j];
        const struct shader *s = &shaders[i];
        u32(&keys, strlen(s->name));
        raw(&keys, s->name, strlen(s->name));
        u32(&keys, s->word_count);
        raw(&keys, s->words, s->word_count * sizeof *s->words);
        raw(&keys, s->key, 32);
        u64(&keys, s->text_digest);
    }
    qsort(shaders, count, sizeof *shaders, by_key);
    for (size_t i = 0; i < count; ++i)
        if (shaders[i].layout.data)
            shaders[i].variants = &shaders[i].layout;
    return keys;
}

int main(int argc, const char **argv) {
    if (argc < 5)
        stop("Expected a shader target, world, bundle path and source root");
    const char *target = argv[1], *world = argv[2], *output = argv[3], *root = argv[4];
    bool vector = !strcmp(world, "vector-swarm");
    bool plant = !strcmp(world, "plant-life");
    if (!vector && !plant && strcmp(world, "chronobounce"))
        stop("Unsupported shader selection");
    bool verify = !strcmp(target, "--verify");
    size_t count = plant ? PLANT_MODULES : vector ? MODULES : CULL;
    struct shader shaders[MODULES] = {};
    static_assert(PLANT_MODULES <= MODULES);
#if EXACT_BAKE_PLANT
    if (plant)
        plant_sources(shaders, root);
#else
    if (plant)
        stop("The shader baker does not include Plant Life");
#endif
    uint32_t words[MODULES][3] = {};
    for (size_t i = 0; !plant && i < count; ++i) {
        const struct module *m = &modules[i];
        char *name;
        if (asprintf(&name, "%s%s%s", i ? world : "", i ? "." : "", m->name) < 0)
            stop("Cannot allocate shader selection");
        struct shader *s = &shaders[i];
        s->name = name;
        s->entries = m->entries;
        s->entry_count = m->count;
        words[i][0] = m->word;
        if (i == BACKDROP)
            words[i][1] = 1;
        s->words = words[i];
        s->word_count = i == BACKDROP ? 3 : 1;
        source_key(s, m, root);
        reflect(s, m);
    }
    int next = 6;
    for (size_t i = 0; i < count; ++i) {
        struct shader *s = &shaders[i];
        hash_layouts(s);
        if (!verify) {
            if (next + (int)s->entry_count > argc)
                stop("Missing shader stage");
            s->paths = argv + next;
            next += s->entry_count;
        }
    }
#if !EXACT_BAKE_VULKAN
    // The three extra libraries specialize the solids vertex inputs for a second stride.
    if (plant)
        next += 3;
#endif
    if (argc != (verify ? 5 : next))
        stop("Unexpected shader arguments");
    struct writer keys = selections(shaders, count), bundle = {};
    raw(&bundle, keys.data, keys.size);
#if EXACT_BAKE_VULKAN
    if (verify) {
        free(bundle.data);
        bundle = read_file(output);
        verify_vulkan(bundle, keys, shaders, count, world, nullptr);
    } else {
        if (strcmp(target, "android"))
            stop("Expected the Android shader target");
        vulkan_manifest(&bundle, shaders, count);
        verify_vulkan(bundle, keys, shaders, count, world, argv[5]);
    }
#else
    bool simulator = !strcmp(target, "iphonesimulator");
    if (!simulator && strcmp(target, "iphoneos"))
        stop("Expected an iOS shader target");
    metal_manifest(&bundle, shaders, count, simulator, argv[5]);
#endif
    if (!verify)
        publish(output, bundle);
    free(keys.data);
    free(bundle.data);
    for (size_t i = 0; i < count; ++i) {
        free((char *)shaders[i].name);
        free(shaders[i].reflection.data);
        for (uint32_t j = 0; j < shaders[i].variant_count; ++j)
            free(shaders[i].variants[j].data);
        if (plant)
            free(shaders[i].variants);
        free(shaders[i].hashes);
    }
}
