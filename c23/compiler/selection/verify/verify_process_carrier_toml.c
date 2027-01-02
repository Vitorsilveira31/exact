// engine/carrier/src/build.rs::{drawing_module,Generated::manifest,patches}.
#include "verify_process_carrier_toml.h"

#include "../../base/file.h"
#include "../../modules/modules.h"
#include "../../base/outside.h"

#include <string.h>

#define FIX "an app's sources are answered by its data crate: a Cargo package at `data/` whose src/lib.rs has one line `impl DataSource for <type>`, or whose Cargo.toml names the type under [package.metadata.exact], such as data-source = \"feeds::Feeds\""

static bool read_toml(struct slice path, struct json *out, struct slice *error) {
    struct slice text;
    struct file_error io = {};
    if (!file_read_text(path, &text, &io)) {
        *error = format("{}: {}", path, io.text);
        return false;
    }
    struct slice problem = {};
    if (!toml_parse(text, out, &problem)) {
        *error = format("{}: {}", path, problem);
        return false;
    }
    if (out->kind != JSON_OBJECT) {
        *error = format("{}: expected a TOML table", path);
        return false;
    }
    return true;
}

static bool type_path(struct slice path) {
    if (!path.length) return false;
    uint32_t at = 0;
    while (at < path.length) {
        uint32_t first = at;
        while (at < path.length && path.at[at] != ':') {
            uint8_t c = (uint8_t)path.at[at];
            if (c >= 0x80) {
                // Rust char::is_alphanumeric accepts Unicode. The C port does not
                // silently narrow that contract: unsupported code points refuse.
                return false;
            }
            bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
            bool digit = c >= '0' && c <= '9';
            if (!(alpha || digit || c == '_')) return false;
            if (at == first && digit) return false;
            ++at;
        }
        if (at == first) return false;
        if (at == path.length) return true;
        if (at + 1 >= path.length || path.at[at + 1] != ':') return false;
        at += 2;
    }
    return false;
}

static bool source_from_lib(struct slice lib, struct slice *source, struct slice *error) {
    static const char prefix[] = "impl DataSource for ";
    uint32_t count = 0;
    struct slice found = {};
    for (uint32_t start = 0; start < lib.length;) {
        uint32_t end = start;
        while (end < lib.length && lib.at[end] != '\n') ++end;
        uint32_t at = start;
        while (at < end && (lib.at[at] == ' ' || lib.at[at] == '\t' || lib.at[at] == '\r')) ++at;
        if (end - at >= sizeof prefix - 1 &&
            memcmp(lib.at + at, prefix, sizeof prefix - 1) == 0) {
            at += sizeof prefix - 1;
            uint32_t tail = at;
            while (tail < end && lib.at[tail] != ' ' && lib.at[tail] != '{' &&
                   lib.at[tail] != '\t' && lib.at[tail] != '\r') ++tail;
            found = (struct slice){lib.at + at, tail - at};
            ++count;
        }
        start = end + (end < lib.length);
    }
    if (count != 1) {
        *error = format("data/src/lib.rs implements DataSource {} times, not once; {}",
                        (uint64_t)count, TEXT(FIX));
        return false;
    }
    *source = found;
    return true;
}

bool verify_carrier_module_read(struct slice app, struct verify_carrier_module *out,
                                struct slice *error) {
    struct file_error io = {};
    struct slice app_root;
    if (!path_canonical(app, &app_root, &io)) {
        *error = format("{}: {}", app, io.text);
        return false;
    }
    struct slice data_input = path_join(app_root, TEXT("data"));
    struct slice manifest_input = path_join(data_input, TEXT("Cargo.toml"));
    struct file_information manifest_info = {};
    if (!file_status(manifest_input, &manifest_info, &io)) {
        if (io.kind == FILE_NOT_FOUND)
            return false; // The caller distinguishes this exact absent-manifest case.
        *error = format("{}: {}; {}", manifest_input, io.text, TEXT(FIX));
        return false;
    }

    struct slice data;
    if (!path_canonical(data_input, &data, &io)) {
        *error = format("{}: {}; {}", manifest_input, io.text, TEXT(FIX));
        return false;
    }
    struct slice manifest_path = path_join(data, TEXT("Cargo.toml"));
    struct json manifest = {};
    if (!read_toml(manifest_path, &manifest, error)) return false;

    struct json package = json_member(&manifest, TEXT("package"));
    struct json name = json_member(&package, TEXT("name"));
    if (name.kind != JSON_STRING || !name.string.length) {
        *error = format("data/Cargo.toml names no package; {}", TEXT(FIX));
        return false;
    }

    struct json metadata = json_member(&package, TEXT("metadata"));
    struct json exact = json_member(&metadata, TEXT("exact"));
    struct json declared = json_member(&exact, TEXT("data-source"));
    struct slice source = {};
    if (declared.kind != JSON_NULL) {
        if (declared.kind != JSON_STRING || !type_path(declared.string)) {
            *error = format("data/Cargo.toml: data-source = {} is not the path of a type in the crate, such as \"feeds::Feeds\"",
                            json_print(declared));
            return false;
        }
        source = declared.string;
    } else {
        struct slice lib_path = path_join(data, TEXT("src/lib.rs"));
        struct slice lib = {};
        if (path_is_file(lib_path)) (void)file_read_text(lib_path, &lib, &io);
        if (!source_from_lib(lib, &source, error)) return false;
    }
    *out = (struct verify_carrier_module){app_root, data, name.string, source};
    return true;
}

static struct json absolute_patch_section(const struct json *manifest, struct slice folder,
                                          struct slice *error) {
    struct json patches = json_member(manifest, TEXT("patch"));
    if (patches.kind != JSON_OBJECT) return json_object();
    struct json out = json_object();
    EACH (registry, patches.object) {
        if (registry->value.kind != JSON_OBJECT) {
            *error = format("Cargo requires a table for {} patches", registry->key);
            return json_null();
        }
        struct json entries = json_object();
        EACH (entry, registry->value.object) {
            if (entry->value.kind != JSON_OBJECT) {
                json_set(&entries, entry->key, entry->value);
                continue;
            }
            struct json patch = json_clone(entry->value);
            struct json *path = json_get(&patch, TEXT("path"));
            if (path != NULL) {
                if (path->kind != JSON_STRING) {
                    *error = TEXT("Cargo patch paths must be strings");
                    return json_null();
                }
                *path = json_text(path_join(folder, path->string));
            }
            json_set(&entries, entry->key, patch);
        }
        json_set(&out, registry->key, entries);
    }
    return out;
}

static void merge_patch_first(struct json *out, const struct json *patches) {
    if (patches->kind != JSON_OBJECT) return;
    EACH (registry, patches->object) {
        struct json *kept = json_get(out, registry->key);
        if (kept == NULL) {
            json_set(out, registry->key, json_object());
            kept = json_get(out, registry->key);
        }
        if (kept->kind != JSON_OBJECT || registry->value.kind != JSON_OBJECT) continue;
        EACH (entry, registry->value.object)
            if (json_get(kept, entry->key) == NULL) json_set(kept, entry->key, entry->value);
    }
}

bool verify_carrier_manifest(const struct verify_carrier_module *module, struct slice checkout,
                             struct slice *out, struct slice *error) {
    struct slice exact_manifest_path = path_join(checkout, TEXT("Cargo.toml"));
    struct json exact_manifest = {};
    if (!read_toml(exact_manifest_path, &exact_manifest, error)) return false;

    struct slice lock_folder = module->data;
    // rust::lock_folder(data): use the same workspace membership resolver as the
    // C Rust module port, not an ancestor-name heuristic.
    struct json data_manifest = {};
    if (!read_toml(path_join(module->data, TEXT("Cargo.toml")), &data_manifest, error)) return false;
    struct slice_json_pair_option workspace = {};
    if (!rust_workspace(module->data, &data_manifest, &workspace, error)) return false;
    if (workspace.some) lock_folder = workspace.value.first;
    bool use_app_patches = !path_same(lock_folder, checkout);

    struct json merged = json_object();
    struct json exact_patches =
        absolute_patch_section(&exact_manifest, checkout, error);
    if (error->length) return false;
    merge_patch_first(&merged, &exact_patches);
    if (use_app_patches) {
        struct json app_root = {};
        if (!read_toml(path_join(lock_folder, TEXT("Cargo.toml")), &app_root, error)) return false;
        struct json app_patches = absolute_patch_section(&app_root, lock_folder, error);
        if (error->length) return false;
        merge_patch_first(&merged, &app_patches);
    }

    struct json app_data = OBJECT({TEXT("path"), json_text(module->data)},
                                  {TEXT("package"), json_text(module->package)});
    struct json exact_engine = OBJECT({TEXT("path"), json_text(path_join(checkout, TEXT("engine/carrier")))},
                                      {TEXT("features"), json_array((struct json_list){})});
    struct json dependencies = OBJECT({TEXT("app-data"), app_data},
                                      {TEXT("exact-engine-carrier"), exact_engine});
    struct json package = OBJECT({TEXT("name"), json_text(TEXT("exact-carrier"))},
                                 {TEXT("version"), json_text(TEXT("0.0.0"))},
                                 {TEXT("edition"), json_text(TEXT("2021"))},
                                 {TEXT("publish"), json_bool(false)});
    struct json binary = OBJECT({TEXT("name"), json_text(TEXT("exact-carrier"))},
                                {TEXT("path"), json_text(TEXT("main.rs"))});
    struct json generated = OBJECT({TEXT("package"), package},
                                   {TEXT("bin"), JSON_LIST(binary)},
                                   {TEXT("dependencies"), dependencies},
                                   {TEXT("workspace"), json_object()});
    if (merged.object.count) json_set(&generated, TEXT("patch"), merged);
    return toml_print(&generated, out, error);
}
