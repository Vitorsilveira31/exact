// gpu/manifest/src/{file,verify}.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "bundle.h"
#include "../metal-manifest.h"
#include "../../../surface/shader-reader.h"

struct attributes {
    uint32_t locations;
    uint8_t kinds[32];
};

static bool layouts(struct bundle_reader *r, struct game_metal_variant *variant, struct attributes *supplied) {
    const char *start = r->rest.at;
    variant->layouts = array_for(r, 8, 17, sizeof *variant->layouts, &variant->layout_count);
    if (variant->layout_count > GAME_METAL_BUFFERS)
        return false;
    for (uint32_t i = 0; i < variant->layout_count; ++i) {
        struct game_metal_layout *layout = &variant->layouts[i];
        layout->stride = take_number(r, 8);
        uint64_t step = take_number(r, 1);
        uint64_t count = take_number(r, 8);
        if (step > 1 || count > 32)
            return false;
        layout->instance = step == 1;
        const uint8_t bytes[] = {4, 8, 12, 16, 4, 4};
        for (uint32_t j = 0; j < count; ++j) {
            uint64_t format = take_number(r, 1);
            uint64_t offset = take_number(r, 8);
            uint32_t location = (uint32_t)take_number(r, 4);
            if (r->failed || format >= sizeof bytes || offset > layout->stride
                || bytes[format] > layout->stride - offset || location >= 32
                || (supplied->locations & (1u << location)))
                return false;
            supplied->locations |= 1u << location;
            supplied->kinds[location] = format == 4 ? 2 : 0;
        }
    }
    static const char prefix[] = "exact-gpu-vertex-layouts-v1";
    CC_SHA256_CTX hash;
    uint8_t digest[32];
    CC_SHA256_Init(&hash);
    CC_SHA256_Update(&hash, prefix, sizeof prefix);
    CC_SHA256_Update(&hash, start, (CC_LONG)(r->rest.at - start));
    CC_SHA256_Final(digest, &hash);
    return !r->failed && memcmp(variant->layout_hash.at, digest, 32) == 0;
}

static bool symbol(struct slice name) {
    return name.length && !memchr(name.at, 0, name.length);
}

static bool reflection(struct bundle_reader *r, struct game_metal_variant *variant,
                       const struct attributes *supplied, uint32_t *served) {
    if (!slice_equal(take_bytes(r, 32), variant->key))
        return false;
    variant->stages = array_for(r, 8, 25, sizeof *variant->stages, &variant->stage_count);
    bool vertex = false, conflict = false;
    for (uint32_t i = 0; i < variant->stage_count; ++i) {
        struct game_metal_stage *stage = &variant->stages[i];
        stage->name = take_text(r, 8);
        stage->stage = (uint8_t)take_number(r, 1);
        if (!symbol(stage->name) || stage->stage == 2 || stage->stage > 3)
            return false;
        for (uint32_t j = 0; j < i; ++j) {
            const struct game_metal_stage *prior = &variant->stages[j];
            if (stage->stage == prior->stage && slice_equal(stage->name, prior->name))
                return false;
        }
        stage->bindings = array_for(r, 8, 18, sizeof *stage->bindings, &stage->binding_count);
        if (stage->binding_count > GAME_METAL_BUFFERS + GAME_METAL_TEXTURES + GAME_METAL_SAMPLERS)
            return false;
        for (uint32_t j = 0; j < stage->binding_count; ++j) {
            struct game_metal_binding *b = &stage->bindings[j];
            b->group = (uint32_t)take_number(r, 4);
            b->binding = (uint32_t)take_number(r, 4);
            if (take_number(r, 1) != stage->stage)
                return false;
            b->kind = (uint8_t)take_number(r, 1);
            b->minimum_size = take_number(r, 8);
            if (r->failed || b->kind > 12)
                return false;
            if (b->kind == 0 || b->kind == 1 || b->kind == 7)
                b->space = GAME_METAL_BUFFER;
            else if (b->kind == 3 || b->kind == 5)
                b->space = GAME_METAL_SAMPLER;
            else
                b->space = GAME_METAL_TEXTURE;
        }
        stage->served = true;
        uint64_t inputs = take_number(r, 8);
        if (inputs > r->rest.length / 5)
            return false;
        for (uint32_t j = 0; j < inputs; ++j) {
            uint32_t location = (uint32_t)take_number(r, 4);
            uint8_t kind = (uint8_t)take_number(r, 1);
            if (kind > 2)
                return false;
            if (stage->stage)
                continue;
            if (location >= 32 || !(supplied->locations & (1u << location))) {
                stage->served = false;
            } else if (supplied->kinds[location] != kind) {
                conflict = true;
                stage->served = false;
            }
        }
        if (stage->served) {
            ++*served;
            vertex |= stage->stage == 0;
        }
    }
    return !r->failed && variant->stage_count && (vertex || !conflict);
}

struct occupied {
    uint32_t bits[3];
    uint8_t maximum[3];
};

static bool reserve_slot(struct occupied *used, uint8_t space, uint8_t slot) {
    const uint8_t limits[] = {GAME_METAL_BUFFERS, GAME_METAL_TEXTURES, GAME_METAL_SAMPLERS};
    if (slot >= limits[space] || (used->bits[space] & (1u << slot)))
        return false;
    used->bits[space] |= 1u << slot;
    if (slot > used->maximum[space])
        used->maximum[space] = slot;
    return true;
}

static bool slots(struct bundle_reader *r, struct game_metal_stage *stage) {
    if (!slice_equal(take_text(r, 8), stage->name))
        return false;
    struct slice function = take_text(r, 8);
    if (!symbol(function) || take_number(r, 1) != stage->stage || take_number(r, 8) != stage->binding_count)
        return false;
    stage->function = strndup(function.at, function.length);
    if (!stage->function)
        return false;
    struct occupied used = {};
    for (uint32_t i = 0; i < stage->binding_count; ++i) {
        struct game_metal_binding *b = &stage->bindings[i];
        if (take_number(r, 4) != b->group || take_number(r, 4) != b->binding
            || take_number(r, 1) != stage->stage)
            return false;
        for (uint8_t space = 0; space < 3; ++space) {
            if (take_number(r, 1) != (space == b->space))
                return false;
            if (space == b->space) {
                b->slot = (uint8_t)take_number(r, 1);
                if (!reserve_slot(&used, space, b->slot))
                    return false;
            }
        }
        if (take_number(r, 1) != 0)
            return false;
    }
    uint64_t vertices = take_number(r, 8);
    if (vertices > GAME_METAL_BUFFERS || (vertices && stage->stage))
        return false;
    stage->vertex_count = (uint8_t)vertices;
    for (uint32_t i = 0; i < vertices; ++i) {
        stage->vertices[i] = (uint8_t)take_number(r, 1);
        if (!reserve_slot(&used, GAME_METAL_BUFFER, stage->vertices[i]))
            return false;
    }
    uint64_t sizes = take_number(r, 1);
    if (sizes > 1 || (sizes && take_number(r, 1) != METAL_SIZES) || (vertices && !sizes))
        return false;
    stage->sizes = array_for(r, 8, 1, sizeof *stage->sizes, &stage->size_count);
    if (sizes != (stage->size_count != 0) || stage->size_count > 1024)
        return false;
    for (uint32_t i = 0; i < stage->size_count; ++i) {
        uint64_t present = take_number(r, 1);
        if (present > 1)
            return false;
        uint8_t slot = present ? (uint8_t)take_number(r, 1) : UINT8_MAX;
        if (present && (slot >= GAME_METAL_BUFFERS || !(used.bits[GAME_METAL_BUFFER] & (1u << slot))))
            return false;
        stage->sizes[i] = slot;
    }
    if ((sizes && !reserve_slot(&used, GAME_METAL_BUFFER, METAL_SIZES))
        || take_number(r, 1) != sizes || take_number(r, 1) != (vertices != 0))
        return false;
    for (uint32_t i = 0; i < 3; ++i)
        if (take_number(r, 1) != used.maximum[i])
            return false;
    for (uint32_t i = 0; i < 3; ++i) {
        stage->workgroup[i] = (uint32_t)take_number(r, 4);
        if ((stage->workgroup[i] != 0) != (stage->stage == 3))
            return false;
    }
    return !r->failed;
}

static bool variant_read(struct bundle_reader *r, struct game_metal_variant *variant,
                         bool simulator, struct slice *reflection_bytes) {
    struct slice seal = take_bytes(r, 32);
    const char *metadata = r->rest.at;
    variant->key = take_bytes(r, 32);
    variant->layout_hash = take_bytes(r, 32);
    struct attributes supplied = {};
    if (r->failed || !layouts(r, variant, &supplied) || take_number(r, 4) != 6
        || take_number(r, 1) != (simulator ? 2 : 1) || !take_text(r, 8).length)
        return false;
    take_bytes(r, 2);
    if (take_number(r, 1) > 1 || take_number(r, 1) != 1 || !slice_is(take_text(r, 8), "restrict")
        || !take_text(r, 8).length || !take_text(r, 8).length)
        return false;
    uint32_t served = 0;
    reflection_bytes->at = r->rest.at;
    if (!reflection(r, variant, &supplied, &served))
        return false;
    reflection_bytes->length = (uint32_t)(r->rest.at - reflection_bytes->at);
    if (take_number(r, 8) != served)
        return false;
    for (uint32_t i = 0; i < variant->stage_count; ++i) {
        struct game_metal_stage *stage = &variant->stages[i];
        if (!stage->served)
            continue;
        if (!slots(r, stage))
            return false;
        for (uint32_t j = 0; j < i; ++j) {
            const char *name = variant->stages[j].function;
            if (name && !strcmp(name, stage->function))
                return false;
        }
    }
    uint32_t length = (uint32_t)(r->rest.at - metadata);
    struct slice count = take_bytes(r, 8);
    uint64_t libraries = served;
    if (r->failed || memcmp(count.at, &libraries, 8))
        return false;
    CC_SHA256_CTX hash;
    static const char prefix[] = "exact-metal-manifest-v6";
    CC_SHA256_Init(&hash);
    CC_SHA256_Update(&hash, prefix, sizeof prefix);
    CC_SHA256_Update(&hash, count.at, 8);
    uint8_t digest[32];
    for (uint32_t i = 0; i < variant->stage_count; ++i) {
        struct game_metal_stage *stage = &variant->stages[i];
        if (!stage->served)
            continue;
        stage->library = take_bytes(r, take_number(r, 8));
        struct metal_bytes bytes = {(const uint8_t *)stage->library.at, stage->library.length};
        if (r->failed || !metal_function_list(bytes, stage->function, stage->stage == 3 ? 2 : stage->stage))
            return false;
        CC_SHA256(bytes.at, stage->library.length, digest);
        CC_SHA256_Update(&hash, digest, sizeof digest);
    }
    CC_SHA256_Update(&hash, metadata, length);
    CC_SHA256_Final(digest, &hash);
    return !memcmp(seal.at, digest, 32);
}

void game_metal_bundle_close(struct game_metal_bundle *bundle) {
    shader_keys_close(bundle->rows, bundle->row_count);
    for (uint32_t i = 0; i < bundle->variant_count; ++i) {
        struct game_metal_variant *variant = &bundle->variants[i];
        for (uint32_t j = 0; j < variant->stage_count; ++j) {
            free(variant->stages[j].bindings);
            free(variant->stages[j].function);
            free(variant->stages[j].sizes);
        }
        free(variant->stages);
        free(variant->layouts);
    }
    free(bundle->variants);
    *bundle = (struct game_metal_bundle){};
}

const char *game_metal_bundle_open(struct game_metal_bundle *bundle, const uint8_t *bytes,
                                   size_t length, bool simulator) {
    *bundle = (struct game_metal_bundle){};
    if (!shader_keys(&bytes, &length, &bundle->rows, &bundle->row_count))
        return "Malformed shader key table";
    struct bundle_reader reader = {.rest = {(const char *)bytes, (uint32_t)length}};
    if (!slice_is(take_bytes(&reader, 8), "EXMTLMNF") || take_number(&reader, 4) != 5)
        goto malformed;
    bundle->variants = array_for(&reader, 8, 128, sizeof *bundle->variants, &bundle->variant_count);
    struct slice last = {};
    for (uint32_t i = 0; i < bundle->variant_count; ++i) {
        struct game_metal_variant *now = &bundle->variants[i];
        struct slice reflected = {};
        if (!variant_read(&reader, now, simulator, &reflected))
            goto malformed;
        if (i) {
            int order = slice_compare(now[-1].key, now->key);
            if (order > 0 || (!order && (slice_compare(now[-1].layout_hash, now->layout_hash) >= 0
                                         || !slice_equal(last, reflected))))
                goto malformed;
        }
        last = reflected;
    }
    if (!reader.failed && !reader.rest.length)
        return nullptr;
malformed:
    game_metal_bundle_close(bundle);
    return "Invalid Metal manifest or target. Rebuild the game shaders.";
}

const struct game_metal_stage *game_metal_entry(const struct game_metal_variant *variant,
                                               uint8_t stage, struct slice name) {
    for (uint32_t i = 0; i < variant->stage_count; ++i) {
        const struct game_metal_stage *entry = &variant->stages[i];
        if (entry->served && entry->stage == stage && slice_equal(entry->name, name))
            return entry;
    }
    return nullptr;
}
#endif
