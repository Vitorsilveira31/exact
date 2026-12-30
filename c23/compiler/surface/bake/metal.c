// gpu/bake/src/metal.rs and gpu/manifest/src/file.rs
#include "game.h"
#include "../../apple/world/game/bundle.h"
#include "../../apple/world/metal-manifest.h"
#include <stdlib.h>

static void option(struct writer *out, bool present, uint8_t value) {
    byte(out, present);
    if (present)
        byte(out, value);
}

static void slots(struct writer *out, const struct entry *entry, bool pulling) {
    text(out, entry->name);
    text(out, entry->name);
    byte(out, entry->stage);
    u64(out, entry->count);
    uint8_t next[3] = {};
    for (uint8_t i = 0; i < entry->count; ++i) {
        struct binding b = entry->bindings[i];
        u32(out, b.group);
        u32(out, b.index);
        byte(out, entry->stage);
        uint8_t space = GAME_METAL_TEXTURE;
        if (b.kind == 0 || b.kind == 1 || b.kind == 7)
            space = GAME_METAL_BUFFER;
        if (b.kind == 3 || b.kind == 5)
            space = GAME_METAL_SAMPLER;
        for (uint8_t j = 0; j < 3; ++j)
            option(out, space == j, next[j]);
        ++next[space];
        byte(out, 0);
    }
    u64(out, pulling);
    if (pulling)
        byte(out, METAL_INSTANCES);
    option(out, entry->size_count, METAL_SIZES);
    u64(out, entry->size_count);
    for (uint8_t i = 0; i < entry->size_count; ++i)
        option(out, entry->sizes[i] != UINT8_MAX, entry->sizes[i]);
    byte(out, entry->size_count != 0);
    byte(out, pulling);
    if (entry->size_count)
        next[GAME_METAL_BUFFER] = METAL_SIZES + 1;
    for (uint8_t j = 0; j < 3; ++j)
        byte(out, next[j] ? next[j] - 1 : 0);
    for (uint8_t j = 0; j < 3; ++j)
        u32(out, entry->workgroup[j]);
}

static const char *library(const struct shader *s, uint32_t i, uint64_t stride) {
    // The extra libraries follow the default entries in the solids module.
    if (!strcmp(s->entries[i].name, "lit_vertex") && stride == 36)
        return s->paths[s->entry_count];
    if (!strcmp(s->entries[i].name, "lit_sky_vertex") && stride != 8)
        return s->paths[s->entry_count + (stride == 28 ? 1 : 2)];
    return s->paths[i];
}

static void variant(struct writer *out, const struct shader *s, uint32_t index,
                    bool simulator, const char *compiler) {
    const struct writer layout = s->variants[index];
    uint64_t stride = 0, attributes = 0;
    // Each game uses zero or one vertex buffer with consecutive locations.
    if (layout.size > 8) {
        memcpy(&stride, layout.data + 8, sizeof stride);
        memcpy(&attributes, layout.data + 17, sizeof attributes);
    }
    uint32_t served = 0;
    for (uint32_t i = 0; i < s->entry_count; ++i)
        served += s->entries[i].attributes <= attributes;
    struct writer metadata = {}, sealed = {}, libraries = {};
    raw(&metadata, s->key, 32);
    raw(&metadata, s->hashes[index], 32);
    raw(&metadata, layout.data, layout.size);
    u32(&metadata, 6);
    byte(&metadata, simulator ? 2 : 1);
    text(&metadata, "16.0");
    byte(&metadata, 2);
    byte(&metadata, 4);
    byte(&metadata, 0);
    byte(&metadata, 1);
    text(&metadata, "restrict");
    text(&metadata, "exact-game-msl-1");
    text(&metadata, compiler);
    raw(&metadata, s->reflection.data, s->reflection.size);
    u64(&metadata, served);
    static const char tag[] = "exact-metal-manifest-v6";
    raw(&sealed, tag, sizeof tag);
    u64(&sealed, served);
    u64(&libraries, served);
    for (uint32_t i = 0; i < s->entry_count; ++i) {
        struct entry entry = s->entries[i];
        if (entry.attributes > attributes)
            continue;
        if (!stride && !entry.stage && entry.size_count && entry.sizes[entry.size_count - 1] == METAL_INSTANCES)
            --entry.size_count;
        slots(&metadata, &entry, entry.stage == 0 && stride);
        struct writer bytes = read_file(library(s, i, stride));
        digest(&sealed, bytes.data, bytes.size);
        u64(&libraries, bytes.size);
        raw(&libraries, bytes.data, bytes.size);
        free(bytes.data);
    }
    raw(&sealed, metadata.data, metadata.size);
    digest(out, sealed.data, sealed.size);
    raw(out, metadata.data, metadata.size);
    raw(out, libraries.data, libraries.size);
    free(metadata.data);
    free(sealed.data);
    free(libraries.data);
}

void metal_manifest(struct writer *out, const struct shader *shaders, size_t count,
                    bool simulator, const char *compiler) {
    raw(out, "EXMTLMNF", 8);
    u32(out, 5);
    size_t variants = 0;
    for (size_t i = 0; i < count; ++i)
        variants += shaders[i].variant_count;
    u64(out, variants);
    for (size_t i = 0; i < count; ++i)
        for (uint32_t j = 0; j < shaders[i].variant_count; ++j)
            variant(out, &shaders[i], j, simulator, compiler);
    struct game_metal_bundle bundle;
    const char *error = game_metal_bundle_open(&bundle, out->data, out->size, simulator);
    if (error)
        stop(error);
    game_metal_bundle_close(&bundle);
}
