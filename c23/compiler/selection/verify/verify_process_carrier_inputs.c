// engine/carrier/src/build.rs::Inputs and carrier_digest; the Rust crate graph
// traversal is delegated to the existing C modules/local/rust.c helpers.
#include "verify_process_carrier_inputs.h"

#include "../../base/file.h"
#include "../../base/outside.h"
#include "../../modules/modules.h"

#include <stdlib.h>
#include <string.h>

struct pending_crate {
    struct slice path;
};
struct pending_crate_list {
    struct pending_crate *at;
    uint32_t count, room;
};

static bool read_manifest(struct slice folder, struct json *out, struct slice *error) {
    return rust_read(path_join(folder, TEXT("Cargo.toml")), out, error);
}

static void add_workspace_manifest(struct slice folder, const struct json *manifest,
                                   struct slice_set *files, struct slice *error, bool *ok) {
    struct slice_json_pair_option workspace = {};
    if (!rust_workspace(folder, manifest, &workspace, error)) {
        *ok = false;
        return;
    }
    if (!rust_inherits(manifest)) return;
    if (!workspace.some) {
        *error = format("{}/Cargo.toml inherits from a workspace that is not above it", folder);
        *ok = false;
        return;
    }
    slice_set_add(files, path_join(workspace.value.first, TEXT("Cargo.toml")));
}

static struct json *workspace_dependencies(struct slice folder, const struct json *manifest,
                                           struct slice *base, struct slice_set *files,
                                           struct slice *error) {
    struct slice_json_pair_option workspace = {};
    if (!rust_workspace(folder, manifest, &workspace, error)) return NULL;
    if (!workspace.some) return NULL;
    *base = workspace.value.first;
    slice_set_add(files, path_join(*base, TEXT("Cargo.toml")));
    return json_get(&workspace.value.second, TEXT("dependencies"));
}

static bool dependencies_from_manifest(struct slice folder, struct json *manifest, bool root,
                                       struct slice_set *files, struct pending_crate_list *pending,
                                       struct slice *error) {
    bool ok = true;
    add_workspace_manifest(folder, manifest, files, error, &ok);
    if (!ok) return false;
    struct slice_json_mut_pair_list tables = rust_dependencies(manifest);
    EACH (table, tables) {
        if (slice_is(table->first, "workspace")) continue;
        if (!root && slice_in(table->first, "patch", "dev-dependencies")) continue;
        struct slice_json_map *entries = json_is_object(table->second);
        if (entries == NULL) continue;
        EACH (entry, *entries) {
            struct json *optional_value = json_get(&entry->value, TEXT("optional"));
            bool optional = false;
            if (optional_value != NULL) (void)json_is_bool(optional_value, &optional);

            struct slice base = folder;
            struct json *spec = &entry->value;
            if (json_get(&entry->value, TEXT("workspace")) != NULL) {
                struct json *shared = workspace_dependencies(folder, manifest, &base, files, error);
                if (error->length) return false;
                spec = shared == NULL ? NULL : json_get(shared, entry->key);
                if (spec == NULL) continue;
            }
            struct slice local_path;
            struct json *path = json_get(spec, TEXT("path"));
            if (path == NULL || !json_is_text(path, &local_path)) continue;
            struct slice crate = path_join(base, local_path);
            if (!optional || path_is_file(path_join(crate, TEXT("Cargo.toml"))))
                PUSH(pending, ((struct pending_crate){crate}));
        }
    }
    return true;
}

static bool dependency_path(struct slice folder, const struct json *manifest,
                            struct slice name, struct slice *path, struct slice *error) {
    struct json *mutable_manifest = (struct json *)manifest;
    struct slice_json_mut_pair_list tables = rust_dependencies(mutable_manifest);
    EACH (table, tables) {
        struct slice_json_map *entries = json_is_object(table->second);
        if (entries == NULL) continue;
        struct json *spec = NULL;
        EACH (entry, *entries)
            if (slice_equal(entry->key, name)) {
                spec = &entry->value;
                break;
            }
        if (spec == NULL) continue;
        struct json *path_value = json_get(spec, TEXT("path"));
        if (path_value == NULL || !json_is_text(path_value, path)) continue;
        *path = path_join(folder, *path);
        return rust_absolute(*path, path, error);
    }
    return true;
}

static struct slice path_real_or_self(struct slice path) {
    struct slice canonical = {};
    struct file_error io = {};
    return path_canonical(path, &canonical, &io) ? canonical : path;
}

static struct slice named_tree(struct slice data, struct slice tree, struct slice *error) {
    struct json manifest = {};
    if (!read_manifest(data, &manifest, error)) return tree;
    struct slice seam = {};
    if (!dependency_path(data, &manifest, TEXT("exact-data-seam"), &seam, error)
        || !seam.length) return tree;
    struct slice_list ancestors = path_ancestors(seam);
    if (ancestors.count < 3 || !slice_is(ancestors.at[0], "seam")
        || !slice_is(ancestors.at[1], "data")
        || !slice_is(ancestors.at[2], "exact-data-seam")) return tree;
    struct slice named = ancestors.at[2];
    if (!path_same(named, tree) && path_same(path_real_or_self(named), tree)) return named;
    return tree;
}

static bool collect_crates(struct slice generated_folder,
                           struct slice generated_manifest, struct slice_set *crates,
                           struct slice_set *files, struct slice *error) {
    struct pending_crate_list pending = {};
    struct json root = {};
    if (!toml_parse(generated_manifest, &root, error)) return false;
    if (root.kind != JSON_OBJECT) {
        *error = TEXT("generated Cargo.toml is not a table");
        return false;
    }
    if (!dependencies_from_manifest(generated_folder, &root, true, files, &pending, error))
        return false;
    struct slice_set seen = {};
    while (pending.count) {
        struct pending_crate next = pending.at[--pending.count];
        struct slice absolute;
        if (!rust_absolute(next.path, &absolute, error)) return false;
        if (!slice_set_add(&seen, absolute)) continue;
        slice_set_add(crates, absolute);
        struct json manifest = {};
        if (!read_manifest(absolute, &manifest, error)) return false;
        if (!dependencies_from_manifest(absolute, &manifest, false, files, &pending, error))
            return false;
    }
    return true;
}

static bool cargo_settings(struct slice data, struct slice_list *ordered, struct slice *error) {
    if (!rust_settings(data, TEXT(""), ordered, error)) return false;
    struct slice_option cargo_home = environment(TEXT("CARGO_HOME"));
    if (cargo_home.some && cargo_home.value.length) {
        struct slice home = path_join(data, cargo_home.value);
        for (size_t i = 0; i < 2; ++i) {
            struct slice name = i == 0 ? TEXT("config.toml") : TEXT("config");
            if (!rust_configuration(path_join(home, name), ordered, error)) return false;
        }
    } else {
        struct slice_option home = environment(TEXT("HOME"));
        if (home.some && home.value.length) {
            struct slice cargo = path_join(home.value, TEXT(".cargo"));
            for (size_t i = 0; i < 2; ++i) {
                struct slice name = i == 0 ? TEXT("config.toml") : TEXT("config");
                if (!rust_configuration(path_join(cargo, name), ordered, error)) return false;
            }
        }
    }
    return true;
}

bool verify_carrier_inputs_new(const struct verify_carrier_module *module, struct slice tree,
                               struct slice generated_manifest,
                               struct verify_carrier_inputs *out, struct slice *error) {
    struct verify_carrier_inputs inputs = {
        .data = module->data,
        .tree = tree,
        .manifest = generated_manifest,
    };
    struct json data_manifest = {};
    if (!read_manifest(module->data, &data_manifest, error)) return false;
    struct slice_json_pair_option workspace = {};
    if (!rust_workspace(module->data, &data_manifest, &workspace, error)) return false;
    inputs.lock_folder = workspace.some ? workspace.value.first : module->data;
    struct slice exact_lock_path = path_join(tree, TEXT("Cargo.lock"));
    struct file_error io = {};
    if (!file_read_text(exact_lock_path, &inputs.exact_lock, &io)) {
        *error = format("{}: {}", exact_lock_path, io.text);
        return false;
    }
    struct slice app_lock_path = path_join(inputs.lock_folder, TEXT("Cargo.lock"));
    struct file_information app_lock_info = {};
    bool app_lock_exists = file_status(app_lock_path, &app_lock_info, &io);
    if (!path_same(inputs.lock_folder, tree) && app_lock_exists) {
        if (!file_read_text(app_lock_path, &inputs.app_lock, &io)) {
            *error = format("{}: {}", app_lock_path, io.text);
            return false;
        }
        inputs.has_app_lock = true;
    } else if (!path_same(inputs.lock_folder, tree) && io.kind != FILE_NOT_FOUND) {
        *error = format("{}: {}", app_lock_path, io.text);
        return false;
    }

    struct slice_list settings = {};
    if (!cargo_settings(module->data, &settings, error)) return false;
    for (uint32_t i = 0; i < settings.count; ++i)
        slice_set_add(&inputs.files, settings.at[i]);
    struct slice generated_folder = path_join(module->app, TEXT(".exact/carrier/input"));
    if (!collect_crates(generated_folder, generated_manifest, &inputs.crates,
                        &inputs.files, error)) return false;
    struct slice named = named_tree(module->data, tree, error);
    if (error->length) return false;
    struct slice exact_seam = path_real_or_self(path_join(tree, TEXT("data/seam")));
    struct slice named_seam = path_join(named, TEXT("data/seam"));
    for (uint32_t i = 0; i < inputs.crates.count; ++i) {
        struct json manifest = {};
        if (!read_manifest(inputs.crates.at[i], &manifest, error)) return false;
        struct slice other = {};
        if (!dependency_path(inputs.crates.at[i], &manifest, TEXT("exact-data-seam"),
                             &other, error)) return false;
        if (other.length && !path_same(other, named_seam)
            && path_same(path_real_or_self(other), exact_seam)) {
            *error = format("{} takes exact-data-seam from a second path {}",
                            path_join(inputs.crates.at[i], TEXT("Cargo.toml")), other);
            return false;
        }
    }
    *out = inputs;
    return true;
}

static void frame(struct sha256 *hash, struct slice bytes) {
    uint8_t length[8];
    uint64_t count = bytes.length;
    for (size_t i = 0; i < sizeof length; ++i) length[i] = (uint8_t)(count >> (8 * i));
    sha256_add(hash, (struct slice){(const char *)length, sizeof length});
    sha256_add(hash, bytes);
}

static bool hash_dir(struct sha256 *hash, struct slice root, struct slice folder,
                     struct slice_list *linked_ancestors, uint32_t depth, struct slice *error) {
    if (depth > 128) {
        *error = format("{} is too deep", folder);
        return false;
    }
    struct directory_entry_list entries = {};
    struct file_error io = {};
    if (!directory_entries(folder, &entries, &io)) {
        *error = format("{}: {}", folder, io.text);
        return false;
    }
    // directory_entries order is host order; insertion-sort by path to match Rust walk.
    for (uint32_t i = 1; i < entries.count; ++i) {
        struct directory_entry value = entries.at[i];
        uint32_t j = i;
        while (j && path_order(entries.at[j - 1].path, value.path) > 0) {
            entries.at[j] = entries.at[j - 1];
            --j;
        }
        entries.at[j] = value;
    }
    for (uint32_t i = 0; i < entries.count; ++i) {
        struct directory_entry entry = entries.at[i];
        if (entry.name.length && (entry.name.at[0] == '.' || slice_is(entry.name, "target")))
            continue;
        struct file_information info = {};
        if (!file_status(entry.path, &info, &io)) {
            *error = format("{}: {}", entry.path, io.text);
            return false;
        }
        if (info.kind != FILE_DIRECTORY && info.kind != FILE_REGULAR) continue;
        struct slice relative = path_strip_prefix(entry.path, root).some
                                    ? path_strip_prefix(entry.path, root).value
                                    : entry.path;
        bool directory = info.kind == FILE_DIRECTORY;
        bool linked_directory = entry.kind == FILE_LINK && directory;
        struct slice canonical = {};
        if (linked_directory) {
            if (!path_canonical(entry.path, &canonical, &io)) {
                *error = format("{}: {}", entry.path, io.text);
                return false;
            }
            bool cycle = false;
            EACH (ancestor, *linked_ancestors)
                if (path_same(*ancestor, canonical)) cycle = true;
            if (cycle) continue;
            PUSH(linked_ancestors, canonical);
        }
        frame(hash, directory ? TEXT("dir") : TEXT("file"));
        frame(hash, relative);
        if (directory) {
            if (!hash_dir(hash, root, entry.path, linked_ancestors, depth + 1, error)) return false;
        } else {
            struct u8_list bytes = {};
            if (!file_read(entry.path, &bytes, &io)) {
                *error = format("{}: {}", entry.path, io.text);
                return false;
            }
            frame(hash, text_of_bytes(bytes));
        }
        if (linked_directory) --linked_ancestors->count;
    }
    return true;
}

bool verify_carrier_inputs_digest(const struct verify_carrier_inputs *inputs, struct slice source,
                                  struct slice *out, struct slice *error) {
    struct sha256 hash = sha256_start();
    frame(&hash, TEXT("exact-carrier-v3"));
    uint8_t drawing = 0;
    frame(&hash, (struct slice){(const char *)&drawing, 1});
    frame(&hash, source);

    struct slice executable;
    struct file_error io = {};
    struct file_information executable_info = {};
    if (!program_path(&executable, &io) || !file_status(executable, &executable_info, &io)) {
        *error = format("the session's own executable: {}", io.text);
        return false;
    }
    uint8_t length[8];
    uint64_t size = executable_info.size;
    for (size_t i = 0; i < sizeof length; ++i) length[i] = (uint8_t)(size >> (8 * i));
    frame(&hash, (struct slice){(const char *)length, sizeof length});
    frame(&hash, format("modified-ns={}", executable_info.modified));
    frame(&hash, inputs->manifest);
    frame(&hash, inputs->exact_lock);
    frame(&hash, inputs->has_app_lock ? inputs->app_lock : TEXT(""));

    EACH (file, inputs->files) {
        frame(&hash, *file);
        struct u8_list bytes = {};
        if (!file_read(*file, &bytes, &io)) {
            *error = format("{}: {}", *file, io.text);
            return false;
        }
        frame(&hash, text_of_bytes(bytes));
    }
    struct slice toolchain = path_join(inputs->tree, TEXT("rust-toolchain.toml"));
    struct u8_list toolchain_bytes = {};
    if (!file_read(toolchain, &toolchain_bytes, &io)) {
        *error = format("{}: {}", toolchain, io.text);
        return false;
    }
    frame(&hash, toolchain);
    frame(&hash, text_of_bytes(toolchain_bytes));
    EACH (crate, inputs->crates) {
        frame(&hash, TEXT("crate"));
        frame(&hash, *crate);
        struct slice_list linked_ancestors = {};
        PUSH(&linked_ancestors, *crate);
        if (!hash_dir(&hash, *crate, *crate, &linked_ancestors, 0, error)) return false;
    }
    // C23's environment API can query a named variable but cannot enumerate
    // CARGO_TARGET_*/RUSTC_*/CFLAGS-style names. Hash the exact-name subset here;
    // see PORT-NOTES.md for the remaining cache-key limitation.
    frame(&hash, TEXT("carrier-env"));
    static const char *const names[] = {"ICU4X_DATA_DIR", "LIBC_BUILD_VERBOSE",
                                        "RUSTC_BOOTSTRAP", "RUST_LIBC_UNSTABLE_FREEBSD_VERSION",
                                        "RUSTC", "CC", "AR", "CXX", "CARGO_INCREMENTAL",
                                        "RUSTFLAGS", "RUSTDOCFLAGS", "SOURCE_DATE_EPOCH",
                                        "CARGO_ENCODED_RUSTFLAGS", "SDKROOT", "DEVELOPER_DIR",
                                        "MACOSX_DEPLOYMENT_TARGET", "IPHONEOS_DEPLOYMENT_TARGET"};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i) {
        struct slice_option value = environment(slice_of(names[i]));
        if (!value.some) continue;
        frame(&hash, slice_of(names[i]));
        frame(&hash, value.value);
    }
    struct u8_x32 digest = sha256_finish(&hash);
    static const char hex[] = "0123456789abcdef";
    char *text = allocate(65);
    for (size_t i = 0; i < sizeof digest.at; ++i) {
        text[2 * i] = hex[digest.at[i] >> 4];
        text[2 * i + 1] = hex[digest.at[i] & 15];
    }
    text[64] = '\0';
    *out = (struct slice){text, 64};
    return true;
}
