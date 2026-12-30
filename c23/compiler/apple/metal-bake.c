// gpu/bake/src/{compiler,metal,surface}.rs and gpu/manifest/src/{file,hash}.rs
#if EXACT_METAL_BAKE
#include "world/metal-manifest.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

struct writer {
    uint8_t *data;
    size_t size, capacity;
};

static void stop(const char *message) {
    fprintf(stderr, "%s\n", message);
    exit(EXIT_FAILURE);
}

static void raw(struct writer *out, const void *data, size_t size) {
    if (size > UINT32_MAX - out->size)
        stop("Metal bundle exceeds the host digest limit");
    if (out->size + size > out->capacity) {
        out->capacity = 2 * (out->size + size);
        out->data = realloc(out->data, out->capacity);
        if (!out->data)
            stop("Cannot allocate the Metal bundle");
    }
    memcpy(out->data + out->size, data, size);
    out->size += size;
}

static void byte(struct writer *out, uint8_t value) {
    raw(out, &value, sizeof value);
}

static void u32(struct writer *out, uint32_t value) {
    raw(out, &value, sizeof value);
}

static void u64(struct writer *out, uint64_t value) {
    raw(out, &value, sizeof value);
}

static void text(struct writer *out, const char *value) {
    u64(out, strlen(value));
    raw(out, value, strlen(value));
}

static void digest(struct writer *out, const void *data, size_t size) {
    uint8_t hash[32];
    CC_SHA256(data, (CC_LONG)size, hash);
    raw(out, hash, sizeof hash);
}

static struct metal_bytes read_bytes(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file || fseek(file, 0, SEEK_END))
        stop(path);
    long size = ftell(file);
    if (size <= 0 || size > UINT32_MAX || fseek(file, 0, SEEK_SET))
        stop(path);
    uint8_t *data = malloc(size);
    if (!data || fread(data, 1, size, file) != (size_t)size || fclose(file))
        stop(path);
    return (struct metal_bytes){data, size};
}

static void shader_key(const char *source, bool grid, uint8_t key[32]) {
    struct metal_bytes wgsl = read_bytes(source);
    // Each MSL implementation and its reflection correspond to one reviewed WGSL source.
    const char *expected = grid ? "6f1bf4643edf26f24b943cee497d94d083424dfa00d1b0bb118716dc7652d791"
                                : "bb368f3201f36e2ba6473ef80d6a07e472e77d88066b596fa867875297a78e1c";
    uint8_t hash[32];
    CC_SHA256(wgsl.at, (CC_LONG)wgsl.size, hash);
    char hex[65];
    for (size_t i = 0; i < sizeof hash; i++)
        snprintf(hex + 2 * i, 3, "%02x", hash[i]);
    if (strcmp(hex, expected))
        stop("The surface WGSL changed. Update its Metal implementation and reflection before baking.");

    // shader_text_key uses this namespace for the WGSL identity. The ABI names the MSL producer.
    static const char tag[] = "exact-gpu-shader-v1\0naga-30.0.2";
    CC_SHA256_CTX ctx;
    CC_SHA256_Init(&ctx);
    CC_SHA256_Update(&ctx, tag, sizeof tag);
    CC_SHA256_Update(&ctx, wgsl.at, (CC_LONG)wgsl.size);
    CC_SHA256_Final(key, &ctx);
    free((void *)wgsl.at);
}

static void layout(struct writer *out, bool grid) {
    static const char tag[] = "exact-gpu-vertex-layouts-v1";
    struct writer record = {};
    raw(&record, tag, sizeof tag);
    u64(&record, 1);
    u64(&record, grid ? 16 : 20);
    byte(&record, 1); // Instance
    const uint8_t cells[] = {4, 5, 5, 4}, bar[] = {3, 5};
    uint32_t count = grid ? 4 : 2;
    u64(&record, count);
    for (uint32_t i = 0; i < count; i++) {
        byte(&record, grid ? cells[i] : bar[i]);
        u64(&record, i * (grid ? 4 : 16));
        u32(&record, i);
    }
    digest(out, record.data, record.size);
    raw(out, record.data + sizeof tag, record.size - sizeof tag);
    free(record.data);
}

static void reflection(struct writer *out, const char *name, uint8_t stage, bool grid, uint32_t bindings) {
    text(out, name);
    byte(out, stage);
    u64(out, bindings);
    for (uint32_t i = 0; i < bindings; i++) {
        u32(out, 0);
        u32(out, i);
        byte(out, stage);
        byte(out, i ? 11 : 0); // TextureUnfilterable or Uniform
        u64(out, i ? 0 : 128);
    }
    uint32_t inputs = stage ? 0 : grid ? 4 : 2;
    u64(out, inputs);
    for (uint32_t i = 0; i < inputs; i++) {
        u32(out, i);
        byte(out, grid && (i == 0 || i == 3) ? 2 : 0); // Uint or Float
    }
}

static void slot(struct writer *out, bool present, uint8_t index) {
    byte(out, present);
    if (present)
        byte(out, index);
}

static void stage_slots(struct writer *out, const char *name, uint8_t stage, uint32_t bindings) {
    text(out, name);
    text(out, name);
    byte(out, stage);
    u64(out, bindings);
    for (uint32_t i = 0; i < bindings; i++) {
        u32(out, 0);
        u32(out, i);
        byte(out, stage);
        slot(out, i == 0, 0);
        slot(out, i != 0, i - 1);
        byte(out, 0); // sampler
        byte(out, 0); // binding array
    }
    bool vertex = stage == 0;
    u64(out, vertex);
    if (vertex)
        byte(out, METAL_INSTANCES);
    slot(out, vertex, METAL_SIZES);
    u64(out, vertex);
    if (vertex)
        slot(out, true, METAL_INSTANCES);
    byte(out, vertex); // size table
    byte(out, vertex); // vertex pulling
    byte(out, vertex ? METAL_SIZES : 0);
    byte(out, bindings == 3 ? 1 : 0);
    byte(out, 0);
    for (int i = 0; i < 3; i++)
        u32(out, 0); // Non-compute entries have no workgroup.
}

static struct writer bundle(bool grid, bool simulator, const char *compiler, const uint8_t key[32],
                            char **paths) {
    static const char seal_tag[] = "exact-metal-manifest-v6";
    uint32_t pipelines = grid ? 2 : 1;
    uint32_t count = 2 * pipelines;
    const char *names[] = {grid ? "ground" : "corner", "fill", "glyph", "print"};
    const uint32_t bindings[] = {grid, grid, 1, 3};

    struct writer metadata = {};
    raw(&metadata, key, 32);
    layout(&metadata, grid);
    u32(&metadata, 6);
    byte(&metadata, simulator ? 2 : 1);
    text(&metadata, "16.0");
    byte(&metadata, 2);
    byte(&metadata, 4);
    byte(&metadata, 0); // DefaultFast
    byte(&metadata, 1); // preserve invariance
    text(&metadata, "restrict");
    text(&metadata, "exact-surface-msl-1");
    text(&metadata, compiler);
    raw(&metadata, key, 32);
    u64(&metadata, count);
    for (uint32_t i = 0; i < count; i++)
        reflection(&metadata, names[i], i % 2, grid, bindings[i]);
    u64(&metadata, count);
    for (uint32_t i = 0; i < count; i++)
        stage_slots(&metadata, names[i], i % 2, bindings[i]);

    struct writer record = {}, libraries = {};
    raw(&record, seal_tag, sizeof seal_tag);
    u64(&record, count);
    u64(&libraries, count);
    for (uint32_t i = 0; i < count; i++) {
        struct metal_bytes library = read_bytes(paths[i]);
        digest(&record, library.at, library.size);
        u64(&libraries, library.size);
        raw(&libraries, library.at, library.size);
        free((void *)library.at);
    }
    raw(&record, metadata.data, metadata.size);

    struct writer out = {};
    u32(&out, pipelines);
    for (uint32_t i = 0; i < pipelines; i++)
        raw(&out, key, 32);
    raw(&out, "EXMTLMNF", 8);
    u32(&out, 5);
    u64(&out, 1);
    digest(&out, record.data, record.size);
    raw(&out, metadata.data, metadata.size);
    raw(&out, libraries.data, libraries.size);
    free(libraries.data);
    free(record.data);
    free(metadata.data);
    return out;
}

static void publish(const char *path, struct writer out) {
    char *tmp;
    if (asprintf(&tmp, "%s.XXXXXX", path) < 0)
        stop("Cannot allocate Metal output path");
    int fd = mkstemp(tmp);
    if (fd < 0)
        stop(path);
    FILE *file = fdopen(fd, "wb");
    bool ok = file && fwrite(out.data, 1, out.size, file) == out.size && !fflush(file) && !fsync(fd);
    if (file ? fclose(file) : close(fd))
        ok = false;
    if (!ok || rename(tmp, path)) {
        unlink(tmp);
        stop(path);
    }
    free(tmp);
}

int main(int argc, char **argv) {
    if (argc < 6)
        return 2;
    bool grid = !strcmp(argv[1], "surface-terminal");
    bool simulator = !strcmp(argv[2], "iphonesimulator");
    if ((!grid && strcmp(argv[1], "surface-meter")) || (!simulator && strcmp(argv[2], "iphoneos"))
        || !argv[3][0] || argc != (grid ? 10 : 8))
        stop(
            "Expected a surface profile, SDK, compiler version, WGSL path, output and one library per stage");
    uint8_t key[32];
    shader_key(argv[4], grid, key);
    struct writer out = bundle(grid, simulator, argv[3], key, argv + 6);
    struct metal_program program;
    if (!metal_program_read((struct metal_bytes){out.data, out.size}, grid, simulator, &program))
        stop("The baked Metal manifest did not match the surface pipeline");
    publish(argv[5], out);
    free(out.data);
    return 0;
}
#endif
