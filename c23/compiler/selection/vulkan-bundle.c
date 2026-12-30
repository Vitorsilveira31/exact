// gpu/manifest/src/{file,vulkan_file,vulkan/mod}.rs
#include "vulkan-bundle.h"
#include "../base/outside.h"
#include "../surface/shader-reader.h"

static const char vulkan_abi[] =
    "vulkan-1.1/spirv-1.3/one-entry-point-modules/naga-30.0.2/spirv-tools-2025.1/"
    "restrict/negative-viewport/wgsl-invariance/typed-vertex-inputs";

const struct shader_selection *vulkan_bundle_select(const struct vulkan_bundle *bundle, struct slice name,
                                                    const uint32_t *words, uint32_t count) {
    return shader_select(bundle->rows, bundle->row_count, name, words, count);
}

const struct vulkan_shader *vulkan_bundle_shader(const struct vulkan_bundle *bundle, struct slice key) {
    uint32_t lo = 0, hi = bundle->shader_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        int order = slice_compare(bundle->shaders[mid].key, key);
        if (!order)
            return &bundle->shaders[mid];
        if (order < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return nullptr;
}

static bool varying_list(struct bundle_reader *r, struct vulkan_interface *list, bool attributes) {
    list->at = array_for(r, 8, attributes ? 5 : 9, sizeof *list->at, &list->count);
    for (uint32_t i = 0; i < list->count; i++) {
        struct vulkan_varying *v = &list->at[i];
        v->location = (uint32_t)take_number(r, 4);
        v->kind = (enum vulkan_scalar)take_number(r, 1);
        if (r->failed || v->kind > VULKAN_UINT)
            return false;
        if (!attributes) {
            v->components = (uint32_t)take_number(r, 4);
            if (v->components < 1 || v->components > 4 || (i && v[-1].location >= v->location))
                return false;
        }
    }
    return !r->failed;
}

static bool reflection_entry(struct bundle_reader *r, struct vulkan_entry *entry) {
    entry->name = take_text(r, 8);
    entry->stage = (enum vulkan_stage)take_number(r, 1);
    if (r->failed || !entry->name.length || memchr(entry->name.at, 0, entry->name.length)
        || entry->stage == VULKAN_VERTEX_FRAGMENT || entry->stage > VULKAN_COMPUTE)
        return false;
    entry->bindings = array_for(r, 8, 18, sizeof *entry->bindings, &entry->binding_count);
    uint64_t previous = 0;
    for (uint32_t i = 0; i < entry->binding_count; i++) {
        struct vulkan_binding *b = &entry->bindings[i];
        b->group = (uint32_t)take_number(r, 4);
        b->binding = (uint32_t)take_number(r, 4);
        uint64_t slot = ((uint64_t)b->group << 32) | b->binding;
        if ((i && previous >= slot) || take_number(r, 1) != entry->stage)
            return false;
        previous = slot;
        b->kind = (enum vulkan_binding_kind)take_number(r, 1);
        b->minimum_size = take_number(r, 8);
        if (r->failed || b->kind > VULKAN_TEXTURE_UINT)
            return false;
    }
    return varying_list(r, &entry->attributes, true);
}

static int by_identity(const void *lhs, const void *rhs) {
    const struct vulkan_entry *a = *(const struct vulkan_entry *const *)lhs;
    const struct vulkan_entry *b = *(const struct vulkan_entry *const *)rhs;
    return a->stage == b->stage ? slice_compare(a->name, b->name) : (int)a->stage - (int)b->stage;
}

static bool unique_entries(const struct vulkan_shader *shader) {
    const struct vulkan_entry **sorted = calloc(shader->entry_count, sizeof *sorted);
    if (!sorted)
        return false;
    for (uint32_t i = 0; i < shader->entry_count; i++)
        sorted[i] = &shader->entries[i];
    qsort(sorted, shader->entry_count, sizeof *sorted, by_identity);
    bool unique = true;
    for (uint32_t i = 1; i < shader->entry_count; i++)
        if (!by_identity(&sorted[i - 1], &sorted[i])) {
            unique = false;
            break;
        }
    free(sorted);
    return unique;
}

static bool spirv_name(const uint32_t *words, uint32_t count, struct slice name) {
    if (name.length >= (uint64_t)count * 4)
        return false;
    for (uint32_t i = 0; i <= name.length; i++) {
        uint8_t byte = words[i / 4] >> ((i % 4) * 8);
        if (byte != (i < name.length ? (uint8_t)name.at[i] : 0))
            return false;
    }
    return true;
}

static bool spirv_header(const struct vulkan_entry *entry) {
    return entry->word_count >= 5 && entry->words[0] == 0x07230203 && entry->words[1] == 0x00010300;
}

static const char *instructions(struct vulkan_entry *entry) {
    const uint32_t *words = entry->words;
    if (!spirv_header(entry) || !words[3] || words[4])
        return "Malformed SPIR-V header.";
    uint32_t model = entry->stage == VULKAN_VERTEX ? 0 : entry->stage == VULKAN_FRAGMENT ? 4 : 5;
    bool found = false;
    for (uint32_t i = 5; i < entry->word_count;) {
        uint32_t count = words[i] >> 16, opcode = words[i] & 65535;
        if (!count || count > entry->word_count - i)
            return "Malformed SPIR-V instruction word count.";
        switch (opcode) {
        case 17: // OpCapability
            switch (count > 1 ? words[i + 1] : 0) {
            case 9:
            case 4433:
            case 4434:
                entry->requires_f16 = true;
                break;
            case 1:
            case 43:
            case 44:
            case 50:
            case 51:
                break;
            default:
                return "Unsupported SPIR-V capability.";
            }
            break;
        case 11: // OpExtInstImport
            if (count < 3 || !spirv_name(&words[i + 2], count - 2, TEXT("GLSL.std.450")))
                return "Unsupported SPIR-V extended instruction set.";
            break;
        case 15: // OpEntryPoint
            if (found || count < 4 || words[i + 1] != model
                || !spirv_name(&words[i + 3], count - 3, entry->name))
                return "SPIR-V entry point disagrees with the reflected stage.";
            found = true;
            break;
        }
        i += count;
    }
    return found ? nullptr : "Missing reflected SPIR-V entry point.";
}

const char *vulkan_compute_size(const struct vulkan_entry *entry, uint32_t size[3]) {
    if (!spirv_header(entry))
        return "Malformed SPIR-V header.";
    uint32_t compute_id = 0, size_id = 0;
    bool found = false, has_size = false;
    const uint32_t *words = entry->words;
    for (uint32_t i = 5; i < entry->word_count;) {
        uint32_t count = words[i] >> 16, opcode = words[i] & 65535;
        if (!count || count > entry->word_count - i)
            return "Malformed SPIR-V instruction word count.";
        if (opcode == 15 && count >= 4 && words[i + 1] == 5) {
            compute_id = words[i + 2];
            found = true;
        }
        if (opcode == 16 && count == 6 && words[i + 2] == 17) {
            size_id = words[i + 1];
            has_size = true;
            memcpy(size, words + i + 3, 3 * sizeof *size);
        }
        i += count;
    }
    if (!found)
        return "Missing GLCompute entry point.";
    if (!has_size || size_id != compute_id || !size[0] || !size[1] || !size[2])
        return "Missing non-zero OpExecutionMode LocalSize for the compute shader.";
    return nullptr;
}

const char *vulkan_pair(const struct vulkan_entry *vertex, const struct vulkan_entry *fragment,
                        const uint32_t limits[3], uint32_t targets) {
    if (vertex->stage != VULKAN_VERTEX || (fragment && fragment->stage != VULKAN_FRAGMENT))
        return "Vulkan pipeline entries have the wrong stage.";
    struct vulkan_interface outputs = vertex->outputs;
    struct vulkan_interface inputs = fragment ? fragment->inputs : (struct vulkan_interface){};
    uint32_t at = 0;
    for (uint32_t i = 0; i < inputs.count; i++) {
        const struct vulkan_varying *input = &inputs.at[i];
        while (at < outputs.count && outputs.at[at].location < input->location)
            at++;
        if (at == outputs.count || outputs.at[at].location != input->location
            || outputs.at[at].kind != input->kind || outputs.at[at].components < input->components)
            return "A Vulkan fragment input does not match its vertex output.";
    }
    if ((outputs.count && outputs.at[outputs.count - 1].location >= limits[0] / 4)
        || (inputs.count && inputs.at[inputs.count - 1].location >= limits[1] / 4))
        return "Vulkan stage interface exceeds the device limits.";
    if (fragment)
        for (uint32_t i = 0; i < fragment->outputs.count; i++) {
            const struct vulkan_varying *o = &fragment->outputs.at[i];
            if (o->location >= limits[2] || (o->location < targets && o->kind != VULKAN_FLOAT))
                return "Vulkan output exceeds the attachment limit or uses the wrong target type.";
        }
    return nullptr;
}

// file::shader_digest uses the encoded reflection, layouts and interfaces verbatim.
// The binary list contributes its count and each module's SHA-256, without word counts.
static const char *decode_shader(struct bundle_reader *r, struct slice encoded_abi,
                                 struct vulkan_shader *shader) {
    shader->seal = take_bytes(r, 32);
    struct slice reflection = r->rest;
    shader->key = take_bytes(r, 32);
    shader->entries = array_for(r, 8, 25, sizeof *shader->entries, &shader->entry_count);
    if (!shader->entry_count)
        return "Empty or invalid Vulkan shader reflection.";
    bool compute_only = true;
    for (uint32_t i = 0; i < shader->entry_count; i++) {
        struct vulkan_entry *entry = &shader->entries[i];
        if (!reflection_entry(r, entry))
            return "Invalid Vulkan stage map.";
        compute_only &= entry->stage == VULKAN_COMPUTE;
    }
    if (!unique_entries(shader))
        return "Duplicate Vulkan entry identity.";
    reflection.length -= r->rest.length;

    struct slice interfaces = r->rest;
    uint64_t layouts = take_number(r, 8);
    if (r->failed || layouts > r->rest.length / 32 || (!compute_only && !layouts))
        return "Empty or invalid Vulkan vertex layouts.";
    shader->layouts = take_bytes(r, layouts * 32);
    for (uint32_t i = 1; i < layouts; i++)
        if (memcmp(shader->layouts.at + (i - 1) * 32, shader->layouts.at + i * 32, 32) >= 0)
            return "Unordered Vulkan vertex layouts.";
    if (take_number(r, 8) != shader->entry_count)
        return "Missing Vulkan stage interfaces.";
    for (uint32_t i = 0; i < shader->entry_count; i++) {
        struct vulkan_entry *entry = &shader->entries[i];
        if (!varying_list(r, &entry->inputs, false) || !varying_list(r, &entry->outputs, false)
            || (entry->stage == VULKAN_VERTEX && entry->inputs.count)
            || (entry->stage == VULKAN_COMPUTE && (entry->inputs.count || entry->outputs.count)))
            return "Invalid Vulkan stage interface.";
    }
    interfaces.length -= r->rest.length;
    struct slice modules = r->rest;
    if (take_number(r, 8) != shader->entry_count)
        return "Expected one SPIR-V module per reflected entry.";
    struct sha256 seal = sha256_start();
    sha256_add(&seal, TEXT("exact-vulkan-shader-v4\0"));
    sha256_add(&seal, encoded_abi);
    sha256_add(&seal, reflection);
    sha256_add(&seal, (struct slice){modules.at, 8});
    for (uint32_t i = 0; i < shader->entry_count; i++) {
        struct vulkan_entry *entry = &shader->entries[i];
        struct slice raw = r->rest;
        entry->words = take_words(r, 8, &entry->word_count);
        if (r->failed)
            return "Invalid SPIR-V module length.";
        const char *error = instructions(entry);
        if (error)
            return error;
        struct u8_x32 digest = sha256((struct slice){raw.at + 8, entry->word_count * 4});
        sha256_add(&seal, (struct slice){(const char *)digest.at, 32});
    }
    sha256_add(&seal, interfaces);
    struct u8_x32 digest = sha256_finish(&seal);
    return memcmp(shader->seal.at, digest.at, 32) ? "Vulkan manifest SHA-256 mismatch." : nullptr;
}

static const char *decode_bundle(struct bundle_reader *r, struct vulkan_bundle *bundle) {
    const uint8_t *bytes = (const uint8_t *)r->rest.at;
    size_t length = r->rest.length;
    if (!shader_keys(&bytes, &length, &bundle->rows, &bundle->row_count) || !bundle->row_count)
        return "Malformed EXGSKEY1 shader selection table.";
    r->rest = (struct slice){(const char *)bytes, (uint32_t)length};
    bundle->manifest = r->rest;
    if (!slice_is(take_bytes(r, 8), "EXVKMNF1"))
        return "Invalid Vulkan manifest magic.";
    struct slice encoded_abi = r->rest;
    if (!slice_is(take_text(r, 8), vulkan_abi))
        return "Unsupported Vulkan shader ABI.";
    encoded_abi.length -= r->rest.length;
    bundle->shaders = array_for(r, 8, 96, sizeof *bundle->shaders, &bundle->shader_count);
    if (!bundle->shader_count)
        return "Empty or invalid Vulkan manifest.";
    for (uint32_t i = 0; i < bundle->shader_count; i++) {
        struct vulkan_shader *shader = &bundle->shaders[i];
        const char *error = decode_shader(r, encoded_abi, shader);
        if (error)
            return error;
        if (i && slice_compare(shader[-1].key, shader->key) >= 0)
            return "Duplicate or reordered Vulkan shader key.";
    }
    if (r->rest.length)
        return "Extended Vulkan manifest file.";
    for (uint32_t i = 0; i < bundle->row_count; i++)
        if (!vulkan_bundle_shader(bundle, bundle->rows[i].key))
            return "A shader selection is absent from the Vulkan manifest.";
    return nullptr;
}

void vulkan_bundle_close(struct vulkan_bundle *bundle) {
    shader_keys_close(bundle->rows, bundle->row_count);
    for (uint32_t i = 0; i < bundle->shader_count; i++) {
        struct vulkan_shader *shader = &bundle->shaders[i];
        for (uint32_t j = 0; j < shader->entry_count; j++) {
            struct vulkan_entry *entry = &shader->entries[j];
            free(entry->attributes.at);
            free(entry->inputs.at);
            free(entry->outputs.at);
            free(entry->bindings);
            free(entry->words);
        }
        free(shader->entries);
    }
    free(bundle->shaders);
    *bundle = (struct vulkan_bundle){};
}

const char *vulkan_bundle_open(struct slice bytes, struct vulkan_bundle *out) {
    struct bundle_reader reader = {.rest = bytes};
    *out = (struct vulkan_bundle){};
    const char *error = decode_bundle(&reader, out);
    if (error)
        vulkan_bundle_close(out);
    return error;
}
