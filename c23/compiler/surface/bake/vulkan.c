// gpu/bake/src/{reflect,vulkan}.rs and gpu/manifest/src/{vulkan_file,vulkan/mod}.rs
#include "game.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);

static const char abi[] =
    "vulkan-1.1/spirv-1.3/one-entry-point-modules/naga-30.0.2/spirv-tools-2025.1/"
    "restrict/negative-viewport/wgsl-invariance/typed-vertex-inputs";

static void validator(const char *path, FILE *file, bool version) {
    pid_t child = fork();
    if (child < 0)
        stop("Cannot start spirv-val.");
    if (child == 0) {
        if (dup2(fileno(file), version ? STDOUT_FILENO : STDIN_FILENO) < 0)
            _exit(126);
        if (version)
            execl(path, path, "--version", (char *)nullptr);
        else
            execl(path, path, "--target-env", "vulkan1.1", "-", (char *)nullptr);
        _exit(127);
    }
    int status;
    pid_t waited;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited != child || !WIFEXITED(status) || WEXITSTATUS(status))
        stop(version ? "Cannot run spirv-val --version." : "spirv-val rejected the Vulkan 1.1 module.");
}

void validate_spirv(const uint32_t *words, uint32_t word_count) {
    const char *path = getenv("EXACT_SPIRV_VAL");
    if (!path || !*path)
        stop("Set EXACT_SPIRV_VAL to the SPIRV-Tools 2025.1 validator.");
    FILE *file = tmpfile();
    if (!file)
        stop("Cannot read the SPIR-V validator version.");
    validator(path, file, true);
    static const char expected[] = "SPIRV-Tools v2025.1 ";
    char version[sizeof expected - 1];
    if (fseek(file, 0, SEEK_SET) || fread(version, 1, sizeof version, file) != sizeof version
        || memcmp(version, expected, sizeof version))
        stop("SPIR-V validator version mismatch. Install SPIRV-Tools 2025.1.");
    fclose(file);

    file = tmpfile();
    if (!file || fwrite(words, sizeof *words, word_count, file) != word_count || fseek(file, 0, SEEK_SET))
        stop("Cannot send the SPIR-V module to spirv-val.");
    validator(path, file, false);
    fclose(file);
}

enum {
    OP_ENTRY_POINT = 15,
    OP_TYPE_INT = 21,
    OP_TYPE_FLOAT = 22,
    OP_TYPE_VECTOR = 23,
    OP_TYPE_POINTER = 32,
    OP_VARIABLE = 59,
    OP_DECORATE = 71,
    OP_MEMBER_DECORATE = 72,
    DECORATION_LOCATION = 30,
    STORAGE_INPUT = 1,
    STORAGE_OUTPUT = 3,
};

// glslc emits a single entry named main. Its nul-terminated string occupies two
// words, immediately followed by the IDs in this stage's interface.
static struct writer rename_entry(const struct entry *entry, const char *path) {
    struct writer file = read_file(path);
    const uint32_t *words = (const uint32_t *)file.data;
    size_t size = file.size / 4;
    if (size < 5 || file.size % 4 || words[0] != 0x07230203 || words[1] != 0x00010300
        || !words[3] || words[4])
        stop("Expected a little-endian SPIR-V 1.3 module.");
    uint32_t model;
    switch (entry->stage) {
    case 0: model = 0; break;
    case 1: model = 4; break;
    case 3: model = 5; break;
    default: stop("Unsupported Vulkan execution model.");
    }
    size_t at = 0;
    for (size_t i = 5; i < size;) {
        uint32_t length = words[i] >> 16;
        if (!length || length > size - i)
            stop("Malformed SPIR-V instruction word count.");
        if ((words[i] & 0xffff) == OP_ENTRY_POINT) {
            if (at || length < 5 || words[i + 1] != model || memcmp(words + i + 3, "main\0\0\0", 8))
                stop("Expected one glslc entry named main in the reflected stage.");
            at = i;
        }
        i += length;
    }
    if (!at || !entry->name || !entry->name[0])
        stop("Missing SPIR-V entry point.");
    size_t name = strlen(entry->name), padded = name / 4 + 1;
    size_t length = (words[at] >> 16) - 2 + padded;
    if (length > UINT16_MAX)
        stop("SPIR-V entry point name is too long.");
    struct writer result = {};
    raw(&result, words, at * 4);
    u32(&result, ((uint32_t)length << 16) | OP_ENTRY_POINT);
    raw(&result, words + at + 1, 8);
    raw(&result, entry->name, name);
    raw(&result, "\0\0\0", padded * 4 - name);
    if (size > at + 5)
        raw(&result, words + at + 5, (size - at - 5) * 4);
    free(file.data);
    validate_spirv((const uint32_t *)result.data, (uint32_t)(result.size / 4));
    return result;
}

struct varying {
    uint32_t location, components;
    uint8_t kind;
};

static int by_location(const void *a, const void *b) {
    const struct varying *x = a, *y = b;
    return (x->location > y->location) - (x->location < y->location);
}

static void varying_list(struct writer *out, struct varying *values, size_t count) {
    qsort(values, count, sizeof *values, by_location);
    u64(out, count);
    for (size_t i = 0; i < count; ++i) {
        if (i && values[i - 1].location == values[i].location)
            stop("Duplicate location in Vulkan stage interface.");
        u32(out, values[i].location);
        byte(out, values[i].kind);
        u32(out, values[i].components);
    }
}

struct id {
    const uint32_t *definition;
    uint32_t location;
    bool located;
};

static struct varying varying_type(const struct id *ids, const struct id *variable) {
    const uint32_t *pointer = ids[variable->definition[1]].definition;
    if (!pointer || (pointer[0] & 0xffff) != OP_TYPE_POINTER)
        stop("Missing Vulkan interface pointer.");
    const uint32_t *type = ids[pointer[3]].definition;
    struct varying value = {.location = variable->location, .components = 1};
    if (type && (type[0] & 0xffff) == OP_TYPE_VECTOR) {
        value.components = type[3];
        type = ids[type[2]].definition;
    }
    if (!type || !value.components || value.components > 4)
        stop("Unsupported Vulkan stage interface type.");
    switch (type[0] & 0xffff) {
    case OP_TYPE_FLOAT: value.kind = 0; break;
    case OP_TYPE_INT: value.kind = type[3] ? 1 : 2; break;
    default: stop("Unsupported Vulkan stage interface scalar.");
    }
    return value;
}

// Only walk a validated single-entry module. The vertex attributes belong to
// reflection, while a stage interface carries fragment inputs and stage outputs.
void vulkan_stage_interface(struct writer *out, const struct entry *entry, const struct writer *module) {
    const uint32_t *words = (const uint32_t *)module->data;
    struct id *ids = calloc(words[3], sizeof *ids);
    if (!ids)
        stop("Cannot index SPIR-V definitions.");
    const uint32_t *ports = nullptr;
    size_t count = 0;
    for (size_t i = 5; i < module->size / 4; i += words[i] >> 16) {
        const uint32_t *op = words + i;
        switch (op[0] & 0xffff) {
        case OP_ENTRY_POINT: {
            size_t name = strlen(entry->name);
            size_t first = 3 + name / 4 + 1;
            if (ports || first > (op[0] >> 16) || memcmp(op + 3, entry->name, name + 1))
                stop("SPIR-V entry point differs from the reflected name.");
            ports = op + first;
            count = (op[0] >> 16) - first;
            break;
        }
        case OP_DECORATE:
            if (op[2] == DECORATION_LOCATION) {
                ids[op[1]].located = true;
                ids[op[1]].location = op[3];
            }
            break;
        case OP_MEMBER_DECORATE:
            if (op[3] == DECORATION_LOCATION)
                stop("Use individual location variables in the Vulkan stage.");
            break;
        case OP_TYPE_INT:
        case OP_TYPE_FLOAT:
        case OP_TYPE_VECTOR:
        case OP_TYPE_POINTER:
            ids[op[1]].definition = op;
            break;
        case OP_VARIABLE:
            ids[op[2]].definition = op;
            break;
        }
    }
    struct varying *values = calloc(count ? count : 1, sizeof *values);
    if (!values)
        stop("Cannot allocate Vulkan stage interface.");
    for (uint32_t side = 0; side < 2; ++side) {
        uint32_t storage = side == 0 ? STORAGE_INPUT : STORAGE_OUTPUT;
        size_t n = 0;
        for (size_t i = 0; i < count; ++i) {
            const struct id *variable = ids + ports[i];
            if (variable->located && variable->definition && variable->definition[3] == storage
                && (side || entry->stage == 1))
                values[n++] = varying_type(ids, variable);
        }
        varying_list(out, values, n);
    }
    free(values);
    free(ids);
}

static void shader_record(struct writer *out, const struct shader *shader) {
    if (!shader->entry_count || shader->reflection.size < 40
        || memcmp(shader->reflection.data, shader->key, 32))
        stop("Missing Vulkan shader reflection.");
    struct writer interfaces = {}, modules = {}, seal = {};
    if (!shader->variant_count || !shader->hashes)
        stop("Missing Vulkan shader layouts.");
    u64(&interfaces, shader->variant_count);
    for (uint32_t i = 0; i < shader->variant_count; ++i) {
        if (i && memcmp(shader->hashes[i - 1], shader->hashes[i], 32) >= 0)
            stop("Duplicate or unordered Vulkan shader layouts.");
        raw(&interfaces, shader->hashes[i], 32);
    }
    u64(&interfaces, shader->entry_count);
    u64(&modules, shader->entry_count);
    static const char tag[] = "exact-vulkan-shader-v4";
    raw(&seal, tag, sizeof tag);
    text(&seal, abi);
    raw(&seal, shader->reflection.data, shader->reflection.size);
    u64(&seal, shader->entry_count);
    for (uint32_t i = 0; i < shader->entry_count; ++i) {
        const struct entry *entry = &shader->entries[i];
        struct writer module = rename_entry(entry, shader->paths[i]);
        vulkan_stage_interface(&interfaces, entry, &module);
        u64(&modules, module.size / 4);
        raw(&modules, module.data, module.size);
        digest(&seal, module.data, module.size);
        free(module.data);
    }
    raw(&seal, interfaces.data, interfaces.size);
    digest(out, seal.data, seal.size);
    raw(out, shader->reflection.data, shader->reflection.size);
    raw(out, interfaces.data, interfaces.size);
    raw(out, modules.data, modules.size);
    free(seal.data);
    free(interfaces.data);
    free(modules.data);
}

void vulkan_manifest(struct writer *out, const struct shader *shaders, size_t count) {
    if (!count)
        stop("Cannot bake an empty Vulkan manifest.");
    raw(out, "EXVKMNF1", 8);
    text(out, abi);
    u64(out, count);
    for (size_t i = 0; i < count; ++i) {
        if (i && memcmp(shaders[i - 1].key, shaders[i].key, 32) >= 0)
            stop("Duplicate or unordered Vulkan shader keys.");
        shader_record(out, &shaders[i]);
    }
}
