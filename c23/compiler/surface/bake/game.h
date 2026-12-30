// game/bake and gpu/manifest
#ifndef EXACT_BAKE_GAME_H
#define EXACT_BAKE_GAME_H
#include <stdint.h>
#include <stddef.h>

struct writer {
    uint8_t *data;
    size_t size, capacity;
};

struct binding {
    uint8_t group, index, kind;
    uint32_t minimum;
};

struct entry {
    const char *name;
    uint8_t stage, count;
    struct binding bindings[16];
    uint8_t sizes[16], size_count;
    uint32_t workgroup[3];
    uint8_t attributes;
};

struct shader {
    const char *name;
    uint8_t key[32], layout_hash[32];
    uint64_t text_digest;
    struct writer layout, reflection;
    uint32_t entry_count;
    const struct entry *entries;
    // One path per stage in declaration order.
    const char **paths;
    const uint32_t *words;
    uint32_t word_count, variant_count;
    struct writer *variants;
    uint8_t (*hashes)[32];
};

void shader_identity(struct shader *shader, const char *source, size_t length, const char *expected);
void shader_reflect(struct shader *shader, uint8_t attributes, const uint8_t *formats);
_Noreturn void stop(const char *message);
void raw(struct writer *out, const void *data, size_t size);
void byte(struct writer *out, uint8_t value);
void u32(struct writer *out, uint32_t value);
void u64(struct writer *out, uint64_t value);
void text(struct writer *out, const char *value);
void digest(struct writer *out, const void *data, size_t size);
struct writer read_file(const char *path);
void validate_spirv(const uint32_t *words, uint32_t word_count);
void vulkan_stage_interface(struct writer *out, const struct entry *entry, const struct writer *module);
void verify_vulkan(struct writer bytes, struct writer keys, const struct shader *shaders, size_t count,
                   const char *world, const char *meta);
void publish(const char *path, struct writer out);
void vulkan_manifest(struct writer *out, const struct shader *shaders, size_t count);
void metal_manifest(struct writer *out, const struct shader *shaders, size_t count,
                    bool simulator, const char *compiler);
char *backdrop_wgsl(const char *repo_root);
char *game_assemble_wgsl(const char *body, bool with_time);
#endif
