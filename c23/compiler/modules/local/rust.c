// modules/schema/src/local/rust.rs
#include "../modules.h"

#define FOLDER TEXT("rust")
static const struct slice TOOLCHAINS_1[] = {TEXT("rust-toolchain.toml"), TEXT("rust-toolchain")};
static const struct slice_list TOOLCHAINS = {(void *)TOOLCHAINS_1, 2, 0};
static const struct slice RUST_KEPT_1[] = {TEXT(".git"), TEXT(".DS_Store"), TEXT(".exact"), TEXT(".exact3"),
                                           TEXT("target")};
const struct slice_list RUST_KEPT = {(void *)RUST_KEPT_1, 5, 0};
static const struct slice CARGO_CONFIGS[] = {TEXT(".cargo/config.toml"), TEXT(".cargo/config")};

// The order of `BTreeSet<(PathBuf, bool)>`: by path, then by the flag.
static int by_crate(const void *a, const void *b) {
    const struct slice_bool_pair *x = a, *y = b;
    int order = path_order(x->first, y->first);
    return order ? order : (int)x->second - (int)y->second;
}
SET(rust_seen, struct slice_bool_pair, by_crate);

static bool rust_provider_manifest(struct slice dir, struct json_option *out, struct slice *error);
static bool rust_local_crates(struct slice dir, struct json *manifest, struct slice_set *files, bool runs,
                              struct slice_bool_pair_list *out, struct slice *error);
static bool rust_taken_crates(struct slice dir, struct json *manifest, struct slice_set *files, bool runs,
                              struct slice_bool_pair_list *out, struct slice *error);
static bool rust_uncompiled(struct slice path, struct slice name, uint8_t depth);

// The `Skip` of `tree`, with its context unused.
static bool skip_foreign(void *context, struct slice path, struct slice name, uint8_t depth) {
    (void)context;
    return rust_foreign(path, name, depth);
}
static bool skip_generated(void *context, struct slice path, struct slice name, uint8_t depth) {
    (void)context;
    return rust_generated(path, name, depth);
}
static bool skip_uncompiled(void *context, struct slice path, struct slice name, uint8_t depth) {
    (void)context;
    return rust_uncompiled(path, name, depth);
}

// `Path::try_exists`: only a refusal other than "not found" is an error.
static bool rust_try_exists(struct slice path, bool *out, struct slice *error) {
    struct file_information info;
    struct file_error failure;
    if (file_status(path, &info, &failure)) {
        *out = true;
        return true;
    }
    if (failure.kind != FILE_NOT_FOUND) {
        *error = failure.text;
        return false;
    }
    *out = false;
    return true;
}

// The last component of a path text: what follows its last separator.
static struct slice rust_name_of(struct slice path) {
    uint32_t start = path.length;
    while (start && path.at[start - 1] != '/' && path.at[start - 1] != '\\')
        start--;
    return (struct slice){path.at + start, path.length - start};
}

// rust.rs:26-73
bool rust_inputs(struct slice root, struct slice_set *out, struct slice *error) {
    struct slice_set files = {};
    bool exists;
    TRY(rust_try_exists(path_join(root, RUST_ENTRY), &exists, error));
    if (!exists) {
        *out = files;
        return true;
    }
    // The build names the library, and the release its files, by their real place in the app.
    if (path_is_link(root)) {
        *error = format("{}: a module with a provider in {}/ cannot be a link. Copy the module here", root,
                        FOLDER);
        return false;
    }
    struct slice child_folder, dir;
    TRY(local_child(root, FOLDER, &child_folder, error));
    TRY(rust_absolute(child_folder, &dir, error));
    TRY(rust_tree(dir, &files, 0, skip_foreign, nullptr, error));
    struct json_option provider;
    TRY(rust_provider_manifest(dir, &provider, error));
    struct slice_bool_pair_list crates = {};
    if (provider.some) {
        struct slice lock, ignored;
        if (!local_child(dir, TEXT("Cargo.lock"), &lock, &ignored)) {
            struct slice manifest = path_join(dir, TEXT("Cargo.toml"));
            *error = format("{} needs a lock. Run cargo generate-lockfile --manifest-path \"{}\"", manifest,
                            manifest);
            return false;
        }
        slice_set_add(&files, lock);
        // With Cargo's first resolver, a crate that only the provider's own tests use can turn on
        // features of the others.
        TRY(rust_local_crates(dir, &provider.value, &files, false, &crates, error));
    }
    struct rust_seen seen = {};
    struct slice_bool_pair *popped;
    while ((popped = POP(&crates))) {
        struct slice_bool_pair next = *popped;
        struct slice next_dir;
        TRY(rust_absolute(next.first, &next_dir, error));
        if (!rust_seen_add(&seen, (struct slice_bool_pair){next_dir, next.second}))
            continue;
        struct json manifest;
        TRY(rust_read(path_join(next_dir, TEXT("Cargo.toml")), &manifest, error));
        // Cargo takes `proc-macro` as a key or as a crate type, also with an underscore.
        bool runs = next.second;
        struct json *lib = json_get(&manifest, TEXT("lib"));
        if (!runs && lib)
            runs = slice_contains(slice_replace(json_print(*lib), TEXT("_"), TEXT("-")), TEXT("proc-macro"));
        bool generated_only = runs || rust_scripted(next_dir, &manifest);
        TRY(rust_tree(next_dir, &files, 0, generated_only ? skip_generated : skip_uncompiled, nullptr,
                      error));
        struct slice_bool_pair_list taken = {};
        TRY(rust_taken_crates(next_dir, &manifest, &files, runs, &taken, error));
        EXTEND(&crates, taken);
    }
    // Cargo runs in the provider's folder, where these files of each folder above it apply too.
    struct slice home;
    TRY(rust_home(dir, files, &home, error));
    struct slice_list settings_files = {};
    TRY(rust_settings(dir, home, &settings_files, error));
    EACH (file, settings_files)
        slice_set_add(&files, *file);
    *out = files;
    return true;
}

// rust.rs:129-143
bool rust_settings(struct slice dir, struct slice top, struct slice_list *out, struct slice *error) {
    struct slice_list files = {};
    struct slice_list toolchains = {};
    EACH (folder, path_ancestors(dir)) {
        for (size_t i = 0; i < sizeof CARGO_CONFIGS / sizeof *CARGO_CONFIGS; i++)
            TRY(rust_configuration(path_join(*folder, CARGO_CONFIGS[i]), &files, error));
        EACH (name, TOOLCHAINS)
            PUSH(&toolchains, path_join(*folder, *name));
        if (path_same(*folder, top))
            break;
    }
    EACH (file, toolchains)
        if (path_is_file(*file))
            PUSH(&files, *file);
    *out = files;
    return true;
}

// rust.rs:150-168
bool rust_configuration(struct slice file, struct slice_list *files, struct slice *error) {
    struct slice_option parent = path_parent(file);
    struct slice_option name = path_file_name(file);
    if (!parent.some || !name.some || !path_is_file(file))
        return true;
    struct slice folder;
    TRY(rust_absolute(parent.value, &folder, error));
    struct slice path = path_join(folder, name.value);
    for (uint32_t i = 0; i < files->count; i++)
        if (path_same(files->at[i], path))
            return true;
    struct json settings;
    TRY(rust_read(path, &settings, error));
    PUSH(files, path);
    struct json *include_array = json_get(&settings, TEXT("include"));
    struct json_list *array = include_array ? json_is_array(include_array) : nullptr;
    struct json_list includes = array ? *array : (struct json_list){};
    EACH_BACK (include, includes) {
        struct json *include_path = json_get(include, TEXT("path"));
        if (!include_path)
            include_path = include;
        struct slice text;
        if (json_is_text(include_path, &text))
            TRY(rust_configuration(path_join(folder, text), files, error));
    }
    return true;
}

// rust.rs:195-205
bool rust_home(struct slice dir, struct slice_set inputs, struct slice *out, struct slice *error) {
    struct slice absolute_dir;
    TRY(rust_absolute(dir, &absolute_dir, error));
    struct slice_list ancestors = path_ancestors(absolute_dir);
    for (uint32_t i = 3; i < ancestors.count; i++) {
        struct slice folder = ancestors.at[i];
        bool all = true;
        for (uint32_t j = 0; j < inputs.count && all; j++)
            if (path_ends_with(inputs.at[j], TEXT("Cargo.toml")) && !path_starts_with(inputs.at[j], folder))
                all = false;
        if (all) {
            *out = folder;
            return true;
        }
    }
    *error = format("{} and its crates share no folder", dir);
    return false;
}

// rust.rs:251-256
bool rust_read(struct slice file, struct json *out, struct slice *error) {
    struct slice text;
    struct file_error failure = {};
    if (!file_read_text(file, &text, &failure)) {
        *error = format("{}: {}", file, failure.text);
        return false;
    }
    struct slice toml_error;
    if (!toml_parse(text, out, &toml_error)) {
        *error = format("{}: {}", file, toml_error);
        return false;
    }
    return true;
}

// rust.rs:259-277
// The provider's own manifest. The build moves it, so it cannot depend on where it was.
static bool rust_provider_manifest(struct slice dir, struct json_option *out, struct slice *error) {
    struct slice manifest_path = path_join(dir, TEXT("Cargo.toml"));
    if (!path_exists(manifest_path)) {
        *out = (struct json_option){};
        return true;
    }
    struct slice child_path;
    struct json manifest;
    TRY(local_child(dir, TEXT("Cargo.toml"), &child_path, error));
    TRY(rust_read(child_path, &manifest, error));
    struct json *package = json_get(&manifest, TEXT("package"));
    bool has_package = package && json_is_object(package);
    const char *refusal;
    if (!has_package)
        refusal = "needs a [package]";
    else if (json_get(package, TEXT("workspace"))
             || (!json_get(&manifest, TEXT("workspace")) && rust_inherits(&manifest)))
        refusal = "cannot inherit from a workspace. Write the value here";
    else if (rust_scripted(dir, &manifest))
        refusal = "cannot run a build script. Move it to a crate that this one depends on";
    else {
        *out = (struct json_option){true, manifest};
        return true;
    }
    *error = format("{}/Cargo.toml {}", dir, refusal);
    return false;
}

// rust.rs:280-285
bool rust_scripted(struct slice dir, const struct json *manifest) {
    struct json *package = json_get(manifest, TEXT("package"));
    struct json *script = package ? json_get(package, TEXT("build")) : nullptr;
    if (!script)
        return path_exists(path_join(dir, TEXT("build.rs")));
    bool flag = false;
    return !json_is_bool(script, &flag) || flag;
}

// rust.rs:289-305
struct slice_json_mut_pair_list rust_dependencies(struct json *manifest) {
    struct slice_json_mut_pair_list found = {};
    EACH (table, rust_tables(manifest)) {
        struct slice kind = slice_replace(table->first, TEXT("_"), TEXT("-"));
        if (slice_in(kind, "dependencies", "build-dependencies", "dev-dependencies")) {
            PUSH(&found, {kind, table->second});
        } else if (slice_is(kind, "target")) {
            EACH (nested, rust_tables(table->second))
                EXTEND(&found, rust_dependencies(nested->second));
        } else if (slice_is(kind, "patch")) {
            EACH (nested, rust_tables(table->second))
                PUSH(&found, {kind, nested->second});
        } else if (slice_is(kind, "workspace")) {
            struct json *shared = json_get(table->second, TEXT("dependencies"));
            if (shared && json_is_object(shared))
                PUSH(&found, {kind, shared});
        }
    }
    return found;
}

// rust.rs:307-310
struct slice_json_mut_pair_list rust_tables(struct json *table) {
    struct slice_json_mut_pair_list found = {};
    struct slice_json_map *entries = json_is_object(table);
    if (!entries)
        return found;
    EACH (entry, *entries)
        if (json_is_object(&entry->value))
            PUSH(&found, {entry->key, &entry->value});
    return found;
}

// rust.rs:314-359
// The folders of the crates that the crate in `dir` names, each with whether its code can run in
// the build: for a build script, for a crate that `runs` there or in place of a downloaded one.
static bool rust_local_crates(struct slice dir, struct json *manifest, struct slice_set *files, bool runs,
                              struct slice_bool_pair_list *out, struct slice *error) {
    struct slice root = dir;
    struct json shared = json_object();
    if (rust_inherits(manifest)) {
        struct slice_json_pair_option workspace = {};
        TRY(rust_workspace(dir, manifest, &workspace, error));
        if (!workspace.some) {
            *error = format("{}/Cargo.toml inherits from a workspace that is not above it", dir);
            return false;
        }
        root = workspace.value.first;
        shared = workspace.value.second;
        slice_set_add(files, path_join(root, TEXT("Cargo.toml")));
    }
    struct slice_bool_pair_list found = {};
    EACH (pair, rust_dependencies(manifest)) {
        // A crate that a workspace shares counts where another one takes it.
        if (slice_is(pair->first, "workspace"))
            continue;
        bool kind_runs = slice_in(pair->first, "dependencies", "dev-dependencies") ? runs : true;
        struct slice_json_map *entries = json_is_object(pair->second);
        if (!entries)
            continue;
        EACH (entry, *entries) {
            bool optional = false, flag = false;
            struct json *optional_value = json_get(&entry->value, TEXT("optional"));
            if (optional_value && json_is_bool(optional_value, &flag))
                optional = flag;
            struct slice base = dir;
            struct json *spec = &entry->value;
            if (json_get(&entry->value, TEXT("workspace"))) {
                struct json *deps = json_get(&shared, TEXT("dependencies"));
                spec = deps ? json_get(deps, entry->key) : nullptr;
                if (!spec)
                    continue;
                base = root;
            }
            struct slice path_text;
            struct json *path_value = json_get(spec, TEXT("path"));
            if (path_value && json_is_text(path_value, &path_text)) {
                struct slice local = path_join(base, path_text);
                // An optional crate can be absent while no feature takes it.
                if (!optional || path_exists(path_join(local, TEXT("Cargo.toml"))))
                    PUSH(&found, {local, kind_runs});
            }
        }
    }
    *out = found;
    return true;
}

// rust.rs:363-375
// The local crates of a crate that another one takes. Cargo does not read its patches then, nor
// what its own tests use.
static bool rust_taken_crates(struct slice dir, struct json *manifest, struct slice_set *files, bool runs,
                              struct slice_bool_pair_list *out, struct slice *error) {
    EACH (pair, rust_dependencies(manifest)) {
        if (slice_in(pair->first, "patch", "dev-dependencies"))
            pair->second->object.count = 0;
    }
    return rust_local_crates(dir, manifest, files, runs, out, error);
}

// The workspace table of a manifest, copied, when it has one.
static bool rust_shared(const struct json *manifest, struct json *out) {
    struct json *table = json_get(manifest, TEXT("workspace"));
    if (!table || !json_is_object(table))
        return false;
    *out = json_clone(*table);
    return true;
}

// Whether one of the paths under `key` of a workspace table is a folder that `dir` is in.
static bool rust_lists(const struct json *table, struct slice key, struct slice dir, struct slice root) {
    struct json *paths = json_get(table, key);
    struct json_list *list = paths ? json_is_array(paths) : nullptr;
    if (!list)
        return false;
    for (uint32_t i = 0; i < list->count; i++) {
        struct slice path;
        if (json_is_text(&list->at[i], &path) && path_starts_with(dir, path_join(root, path)))
            return true;
    }
    return false;
}

// rust.rs:378-405
// The folder and `[workspace]` table of the workspace that the crate in `dir` belongs to.
bool rust_workspace(struct slice dir, const struct json *manifest, struct slice_json_pair_option *out,
                    struct slice *error) {
    struct json shared;
    if (rust_shared(manifest, &shared)) {
        *out = (struct slice_json_pair_option){true, {dir, shared}};
        return true;
    }
    struct slice_bool_pair_list candidates = {};
    struct json *package = json_get(manifest, TEXT("package"));
    struct json *named = package ? json_get(package, TEXT("workspace")) : nullptr;
    struct slice named_path;
    if (named && json_is_text(named, &named_path))
        PUSH(&candidates, {path_join(dir, named_path), true});
    struct slice_list ancestors = path_ancestors(dir);
    for (uint32_t i = 1; i < ancestors.count; i++)
        PUSH(&candidates, {ancestors.at[i], false});
    EACH (candidate, candidates) {
        struct slice root = candidate->first;
        struct slice manifest_path = path_join(root, TEXT("Cargo.toml"));
        if (!path_exists(manifest_path))
            continue;
        struct json read_manifest;
        TRY(rust_read(manifest_path, &read_manifest, error));
        struct json table;
        if (!rust_shared(&read_manifest, &table))
            continue;
        if (candidate->second || !rust_lists(&table, TEXT("exclude"), dir, root)
            || rust_lists(&table, TEXT("members"), dir, root)) {
            struct slice absolute_root;
            TRY(rust_absolute(root, &absolute_root, error));
            *out = (struct slice_json_pair_option){true, {absolute_root, table}};
            return true;
        }
    }
    *out = (struct slice_json_pair_option){};
    return true;
}

// rust.rs:408-416
// Whether a manifest, or a part of one, takes a value from its workspace.
bool rust_inherits(const struct json *value) {
    struct slice_json_map *table = json_is_object(value);
    if (!table)
        return false;
    struct json *workspace = json_get(value, TEXT("workspace"));
    bool flag = false;
    if (workspace && json_is_bool(workspace, &flag) && flag)
        return true;
    EACH (entry, *table)
        if (rust_inherits(&entry->value))
            return true;
    return false;
}

// rust.rs:423-428
bool rust_foreign(struct slice path, struct slice name, uint8_t depth) {
    return (slice_starts(name, TEXT(".")) && !slice_is(name, ".cargo")) || rust_generated(path, name, depth)
           || (slice_is(name, "Cargo.lock") && path_exists(path_with_file_name(path, TEXT("Cargo.toml"))))
           || path_exists(path_join(path, TEXT("Cargo.toml")));
}

// rust.rs:431-433
// What a local crate does not compile: also the targets that only its own tests build.
static bool rust_uncompiled(struct slice path, struct slice name, uint8_t depth) {
    return rust_foreign(path, name, depth) || (depth == 0 && slice_in(name, "tests", "benches", "examples"));
}

// rust.rs:439-441
bool rust_generated(struct slice path, struct slice name, uint8_t arg2) {
    (void)arg2;
    return slice_list_has(RUST_KEPT, name)
           && (!slice_is(name, "target") || path_exists(path_with_file_name(path, TEXT("Cargo.toml"))));
}

// rust.rs:445-469
bool rust_tree(struct slice dir, struct slice_set *files, uint8_t depth,
               bool (*skip)(void *context, struct slice, struct slice, uint8_t), void *context,
               struct slice *error) {
    if (depth >= 64) {
        *error = format("{} is too deep", dir);
        return false;
    }
    // A walk that leaves out files by their names leaves out hidden ones.
    if (path_is_link(dir) || !skip(context, path_join(dir, TEXT(".new")), TEXT(".new"), depth))
        slice_set_add(files, dir);
    struct directory_entry_list entries = {};
    struct file_error failure;
    if (!directory_entries(dir, &entries, &failure)) {
        *error = format("{}: {}", dir, failure.text);
        return false;
    }
    EACH (entry, entries) {
        struct slice path = entry->path;
        if (!text_is_utf8(path)) {
            *error = format("{} is not UTF-8", path);
            return false;
        }
        struct slice name = rust_name_of(path);
        if (skip(context, path, name, depth))
            continue;
        if (path_is_directory(path))
            TRY(rust_tree(path, files, (uint8_t)(depth + 1), skip, context, error));
        else
            slice_set_add(files, path);
    }
    return true;
}

// rust.rs:471-474
bool rust_absolute(struct slice path, struct slice *out, struct slice *error) {
    // Cargo and the linker on Windows take the plain form of a path.
    struct file_error failure;
    if (path_canonical(path, out, &failure))
        return true;
    *error = format("{}: {}", path, failure.text);
    return false;
}

// rust.rs:476-479
bool rust_utf8(struct slice path, struct slice *out, struct slice *error) {
    if (text_is_utf8(path)) {
        *out = path;
        return true;
    }
    *error = format("{} is not UTF-8", path);
    return false;
}
