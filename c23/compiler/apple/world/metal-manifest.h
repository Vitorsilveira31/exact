// gpu/surface/src/pipeline.rs and gpu/manifest/src/{file,library,verify}.rs
#ifndef EXACT_APPLE_WORLD_METAL_MANIFEST_H
#define EXACT_APPLE_WORLD_METAL_MANIFEST_H
#include <CommonCrypto/CommonDigest.h>
#include <stdint.h>
#include <string.h>

struct metal_bytes {
    const uint8_t *at;
    size_t size;
};

struct metal_function {
    const char *name;
    struct metal_bytes library;
};

// The meter and the grid each use one WGSL module with one instance layout.
struct metal_program {
    struct metal_function functions[4];
    uint32_t pipelines;
};

static const uint8_t *metal_take(struct metal_bytes *file, size_t length) {
    if (length > file->size)
        return nullptr;
    const uint8_t *data = file->at;
    file->at += length;
    file->size -= length;
    return data;
}

static uint64_t metal_word(struct metal_bytes *file, size_t length) {
    const uint8_t *bytes = metal_take(file, length);
    if (!bytes)
        return UINT64_MAX;
    uint64_t result = 0;
    memcpy(&result, bytes, length);
    return result;
}

static struct metal_bytes metal_blob(struct metal_bytes *file) {
    uint64_t count = metal_word(file, 8);
    const uint8_t *data = metal_take(file, count);
    return (struct metal_bytes){data, data ? count : 0};
}

static bool metal_match(struct metal_bytes *file, const void *expected, size_t size) {
    const uint8_t *data = metal_take(file, size);
    return data && memcmp(data, expected, size) == 0;
}

static bool metal_name(struct metal_bytes *file, const char *name) {
    return metal_word(file, 8) == strlen(name) && metal_match(file, name, strlen(name));
}

// The bake emits one library for each stage. Check the function list before calling Metal.
static bool metal_function_list(struct metal_bytes bytes, const char *name, uint8_t stage) {
    struct metal_bytes header = bytes;
    if (!metal_match(&header, "MTLB", 4) || !metal_take(&header, 20))
        return false;
    uint64_t offset = metal_word(&header, 8);
    uint64_t length = metal_word(&header, 8);
    if (!metal_take(&bytes, offset) || metal_word(&bytes, 4) != 1 || length > bytes.size
        || length < 8 || metal_word(&bytes, 4) != length)
        return false;
    bytes.size = length - 4;
    bool identity = false, kind = false;
    while (bytes.size >= 4) {
        const uint8_t *tag = metal_take(&bytes, 4);
        if (!memcmp(tag, "ENDT", 4))
            return identity && kind;
        uint64_t size = metal_word(&bytes, 2);
        const uint8_t *value = metal_take(&bytes, size);
        if (!value)
            return false;
        if (!memcmp(tag, "NAME", 4))
            identity = size == strlen(name) + 1 && !memcmp(value, name, size);
        if (!memcmp(tag, "TYPE", 4))
            kind = size == 1 && *value == stage;
    }
    return false;
}

static bool metal_layout(struct metal_bytes *file, bool grid) {
    const uint8_t *digest = metal_take(file, 32);
    const uint8_t *begin = file->at;
    const uint8_t bar[] = {3, 5}, cells[] = {4, 5, 5, 4};
    const uint8_t *formats = grid ? cells : bar;
    uint32_t count = grid ? 4 : 2;
    if (!digest || metal_word(file, 8) != 1 || metal_word(file, 8) != (grid ? 16 : 20)
        || metal_word(file, 1) != 1 || metal_word(file, 8) != count)
        return false;
    for (uint32_t i = 0; i < count; ++i)
        if (metal_word(file, 1) != formats[i] || metal_word(file, 8) != i * (grid ? 4 : 16)
            || metal_word(file, 4) != i)
            return false;
    CC_SHA256_CTX hash;
    uint8_t computed[32];
    static const char prefix[] = "exact-gpu-vertex-layouts-v1";
    CC_SHA256_Init(&hash);
    CC_SHA256_Update(&hash, prefix, sizeof prefix);
    CC_SHA256_Update(&hash, begin, (CC_LONG)(file->at - begin));
    CC_SHA256_Final(computed, &hash);
    return memcmp(computed, digest, 32) == 0;
}

static bool metal_reflection(struct metal_bytes *file, const char *name, uint8_t stage,
                             bool grid, uint32_t bindings) {
    if (!metal_name(file, name) || metal_word(file, 1) != stage || metal_word(file, 8) != bindings)
        return false;
    for (uint32_t i = 0; i < bindings; ++i)
        if (metal_word(file, 4) != 0 || metal_word(file, 4) != i || metal_word(file, 1) != stage
            || metal_word(file, 1) != (i ? 11 : 0) || metal_word(file, 8) != (i ? 0 : 128))
            return false;
    uint32_t count = stage ? 0 : grid ? 4 : 2;
    if (metal_word(file, 8) != count)
        return false;
    for (uint32_t i = 0; i < count; ++i) {
        bool integer = grid && (i == 0 || i == 3);
        if (metal_word(file, 4) != i || metal_word(file, 1) != (integer ? 2 : 0))
            return false;
    }
    return true;
}

// Naga pulls instances from slot 29, with their bound byte count in slot 30.
enum { METAL_INSTANCES = 29, METAL_SIZES = 30 };

static bool metal_stage(struct metal_bytes *file, const char *name, uint8_t stage, uint32_t bindings) {
    if (!metal_name(file, name) || !metal_name(file, name) || metal_word(file, 1) != stage
        || metal_word(file, 8) != bindings)
        return false;
    for (uint32_t i = 0; i < bindings; ++i) {
        if (metal_word(file, 4) != 0 || metal_word(file, 4) != i || metal_word(file, 1) != stage)
            return false;
        // The grid uniform occupies buffer 0. Its alpha and colour textures occupy 0 and 1.
        if (metal_word(file, 1) != (i == 0) || (!i && metal_word(file, 1) != 0)
            || metal_word(file, 1) != (i != 0) || (i && metal_word(file, 1) != i - 1)
            || metal_word(file, 1) != 0 || metal_word(file, 1) != 0)
            return false;
    }
    bool vertex = stage == 0;
    return metal_word(file, 8) == vertex && (!vertex || metal_word(file, 1) == METAL_INSTANCES)
           && metal_word(file, 1) == vertex && (!vertex || metal_word(file, 1) == METAL_SIZES)
           && metal_word(file, 8) == vertex
           && (!vertex || (metal_word(file, 1) == 1 && metal_word(file, 1) == METAL_INSTANCES))
           && metal_word(file, 1) == vertex && metal_word(file, 1) == vertex
           && metal_word(file, 1) == (vertex ? METAL_SIZES : 0)
           && metal_word(file, 1) == (bindings == 3 ? 1 : 0) && metal_word(file, 1) == 0
           && metal_word(file, 8) == 0 && metal_word(file, 4) == 0;
}

static inline bool metal_program_read(struct metal_bytes file, bool grid, bool simulator, struct metal_program *program) {
    uint32_t pipelines = grid ? 2 : 1;
    if (metal_word(&file, 4) != pipelines)
        return false;
    const uint8_t *key = metal_take(&file, 32);
    if (!key || (grid && !metal_match(&file, key, 32)) || !metal_match(&file, "EXMTLMNF", 8)
        || metal_word(&file, 4) != 5 || metal_word(&file, 8) != 1)
        return false;
    const uint8_t *seal = metal_take(&file, 32);
    const uint8_t *metadata = file.at;
    if (!seal || !metal_match(&file, key, 32) || !metal_layout(&file, grid)
        || metal_word(&file, 4) != 6 || metal_word(&file, 1) != (simulator ? 2 : 1)
        || !metal_blob(&file).size || !metal_take(&file, 2) || metal_word(&file, 1) > 1
        || metal_word(&file, 1) != 1 || !metal_name(&file, "restrict") || !metal_blob(&file).size
        || !metal_blob(&file).size || !metal_match(&file, key, 32))
        return false;
    const char *names[] = {grid ? "ground" : "corner", "fill", "glyph", "print"};
    const uint32_t bindings[] = {grid, grid, 1, 3};
    uint64_t count = pipelines * 2;
    if (metal_word(&file, 8) != count)
        return false;
    for (uint32_t i = 0; i < count; ++i)
        if (!metal_reflection(&file, names[i], i % 2, grid, bindings[i]))
            return false;
    if (metal_word(&file, 8) != count)
        return false;
    for (uint32_t i = 0; i < count; ++i)
        if (!metal_stage(&file, names[i], i % 2, bindings[i]))
            return false;
    size_t metadata_size = (size_t)(file.at - metadata);
    if (metadata_size > UINT32_MAX || metal_word(&file, 8) != count)
        return false;
    CC_SHA256_CTX hash;
    static const char prefix[] = "exact-metal-manifest-v6";
    CC_SHA256_Init(&hash);
    CC_SHA256_Update(&hash, prefix, sizeof prefix);
    CC_SHA256_Update(&hash, &count, sizeof count);
    uint8_t digest[32];
    for (uint32_t i = 0; i < count; ++i) {
        struct metal_bytes library = metal_blob(&file);
        if (!library.size || library.size > UINT32_MAX || !metal_function_list(library, names[i], i % 2))
            return false;
        CC_SHA256(library.at, (CC_LONG)library.size, digest);
        CC_SHA256_Update(&hash, digest, sizeof digest);
        program->functions[i] = (struct metal_function){names[i], library};
    }
    CC_SHA256_Update(&hash, metadata, (CC_LONG)metadata_size);
    CC_SHA256_Final(digest, &hash);
    program->pipelines = pipelines;
    return file.size == 0 && memcmp(digest, seal, 32) == 0;
}
#endif
