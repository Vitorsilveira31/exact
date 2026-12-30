// game/bake/src/lib.rs, verify_bundle_with_captured and BakeReport::meta_text.
#include "game.h"
#include "../../base/outside.h"
#include "../../selection/vulkan-bundle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check_bindings(const struct vulkan_shader *actual, const struct shader *source) {
    // The decoder borrows the key at the start of the reflection and the layout hashes
    // just after it. The intervening u64 is the number of layout hashes.
    size_t reflection_size = (size_t)(actual->layouts.at - actual->key.at) - sizeof(uint64_t);
    if (actual->entry_count != source->entry_count || reflection_size != source->reflection.size
        || memcmp(actual->key.at, source->reflection.data, reflection_size))
        stop("Vulkan shader reflection disagrees with the captured WGSL.");
    if (!source->variant_count || !source->hashes
        || actual->layouts.length != source->variant_count * sizeof *source->hashes
        || memcmp(actual->layouts.at, source->hashes, actual->layouts.length))
        stop("Vulkan vertex layouts disagree with the captured shader.");
}

static void check_fragment(const struct vulkan_shader *shader, const struct vulkan_entry *fragment,
                           const char *name) {
    // The lighting passes ending in _depth write only depth. Every color pass
    // writes one float4 at location zero.
    static const char suffix[] = "_depth";
    size_t length = strlen(name);
    bool depth = length >= sizeof suffix - 1 && !strcmp(name + length - (sizeof suffix - 1), suffix);
    uint32_t targets = depth ? 0 : 1;
    if (fragment->outputs.count != targets || (targets && fragment->outputs.at[0].components != 4))
        stop("Unexpected Vulkan fragment attachments.");

    // A module can hold independent vertex interfaces for geometry and sky,
    // or for post-processing and bloom. Every fragment needs a compatible one.
    const uint32_t limits[] = {UINT32_MAX, UINT32_MAX, targets};
    for (uint32_t i = 0; i < shader->entry_count; ++i) {
        const struct vulkan_entry *vertex = &shader->entries[i];
        if (vertex->stage == VULKAN_VERTEX && vertex->outputs.count == fragment->inputs.count
            && !vulkan_pair(vertex, fragment, limits, targets))
            return;
    }
    stop("No compatible vertex stage for the Vulkan fragment.");
}

static void check_stages(const struct vulkan_shader *actual, const struct shader *source) {
    struct writer interfaces = {};
    u64(&interfaces, actual->entry_count);
    size_t encoded_size = sizeof(uint64_t);
    for (uint32_t i = 0; i < actual->entry_count; ++i) {
        const struct vulkan_entry *stage = &actual->entries[i];
        const struct entry *expected = &source->entries[i];
        if (expected->stage != stage->stage || !slice_is(stage->name, expected->name))
            stop("Unexpected Vulkan shader entry.");
        validate_spirv(stage->words, stage->word_count);
        if (stage->stage == VULKAN_FRAGMENT) {
            check_fragment(actual, stage, expected->name);
        } else if (stage->stage == VULKAN_COMPUTE) {
            uint32_t size[3];
            const char *error = vulkan_compute_size(stage, size);
            if (error)
                stop(error);
            if (memcmp(size, expected->workgroup, sizeof size))
                stop("Vulkan workgroup size disagrees with the captured compute shader.");
        }
        struct writer module = {.data = (uint8_t *)stage->words, .size = 4u * stage->word_count};
        vulkan_stage_interface(&interfaces, expected, &module);
        // A stage has two u64 counts and nine bytes per varying (location, kind, components).
        encoded_size += 2 * sizeof(uint64_t) + 9u * (stage->inputs.count + stage->outputs.count);
    }
    const char *wire = actual->layouts.at + actual->layouts.length;
    if (interfaces.size != encoded_size || memcmp(wire, interfaces.data, encoded_size))
        stop("Vulkan stage interfaces disagree with their SPIR-V modules.");
    free(interfaces.data);
}

static void write_meta(const char *path, const char *world, struct slice bytes, const struct vulkan_bundle *bundle) {
    struct u8_x32 whole = sha256(bytes), manifest = sha256(bundle->manifest);
    struct slice bundle_hex = hex_text(whole.at, sizeof whole.at);
    struct slice manifest_hex = hex_text(manifest.at, sizeof manifest.at);
    size_t layout_count = 0;
    for (uint32_t i = 0; i < bundle->shader_count; ++i)
        layout_count += bundle->shaders[i].layouts.length / 32;
    char *body;
    int length = asprintf(&body,
        "renderer=baked\nworld=%s\ntarget=vulkan\n"
        "bundle_sha256=%.64s\nmanifest_sha256=%.64s\n"
        "key_rows=%u\nshader_count=%u\nlayout_count=%zu\n",
        world, bundle_hex.at, manifest_hex.at, bundle->row_count, bundle->shader_count, layout_count);
    release((void *)bundle_hex.at);
    release((void *)manifest_hex.at);
    if (length < 0)
        stop("Cannot allocate Vulkan bundle metadata.");
    publish(path, (struct writer){.data = (uint8_t *)body, .size = (size_t)length});
    free(body);
}

void verify_vulkan(struct writer bytes, struct writer keys, const struct shader *shaders, size_t count,
                   const char *world, const char *meta) {
    if (bytes.size > UINT32_MAX || !bytes.size || !bytes.data)
        stop("Invalid Vulkan bundle length.");
    struct slice encoded = {(const char *)bytes.data, (uint32_t)bytes.size};
    struct vulkan_bundle bundle;
    const char *error = vulkan_bundle_open(encoded, &bundle);
    if (error)
        stop(error);
    // Compare the entire selection table, including each word vector and text digest.
    if (keys.size != bytes.size - bundle.manifest.length || memcmp(bytes.data, keys.data, keys.size))
        stop("EXGSKEY1 shader key table disagrees with the captured WGSL.");
    if (bundle.shader_count != count || bundle.row_count != count)
        stop("Unexpected Vulkan shader count.");
    for (size_t i = 0; i < count; ++i) {
        const struct shader *source = &shaders[i];
        struct slice key = {(const char *)source->key, sizeof source->key};
        const struct vulkan_shader *actual = vulkan_bundle_shader(&bundle, key);
        if (!actual)
            stop("Missing shader in the Vulkan manifest.");
        bool selected = false;
        for (uint32_t j = 0; j < bundle.row_count; ++j) {
            const struct shader_selection *row = &bundle.rows[j];
            if (slice_equal(row->key, key) && slice_is(row->name, source->name)
                && row->text_digest == source->text_digest)
                selected = true;
        }
        if (!selected)
            stop("Vulkan shader has no matching source selection.");
        check_bindings(actual, source);
        check_stages(actual, source);
    }
    if (meta)
        write_meta(meta, world, encoded, &bundle);
    vulkan_bundle_close(&bundle);
}
