// android/tool/src/world_table.rs (LLP 1225.001 D2)
#include "apk-world.h"
#include "../base/file.h"
#include "../base/outside.h"

struct android_world {
    struct slice package, stem, directory, baker;
    struct slice_list dependencies;
    bool multi_touch, with_assets;
};

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool document(struct slice path, bool (*parse)(struct slice, struct json *, struct slice *),
                     struct json *out, struct slice *error) {
    struct slice text, problem;
    struct file_error io;
    if (!file_read_text(path, &text, &io))
        return refuse(error, format("read {}: {}", path, io.text));
    if (!parse(text, out, &problem))
        return refuse(error, format("parse {}: {}", path, problem));
    return true;
}

static bool valid_package(struct slice name) {
    if (!name.length || (!is_ascii_letter(name.at[0]) && name.at[0] != '_'))
        return false;
    for (uint32_t i = 1; i < name.length; i++)
        if (!is_ascii_alphanumeric(name.at[i]) && name.at[i] != '-' && name.at[i] != '_')
            return false;
    return true;
}

static bool declaration(const struct json *manifest, struct android_world *world, struct slice *error) {
    struct json worlds = json_member(manifest, TEXT("worlds"));
    if (worlds.kind == JSON_NULL)
        return true;
    if (worlds.kind != JSON_OBJECT)
        return refuse(error, format("app.json `worlds` must be a JSON object mapping \"world\" "
                                    "to a package name, got {}",
                                    json_print(worlds)));
    if (!worlds.object.count)
        return true;
    if (worlds.object.count > 1) {
        struct slice_list keys = {};
        EACH (entry, worlds.object)
            PUSH(&keys, entry->key);
        struct builder names = {};
        slice_list_debug(&names, keys);
        return refuse(error, format("Android embedded apps support at most one surface named \"world\" "
                                    "(rules/DEFERRED.md); found worlds keys {}",
                                    names));
    }
    struct slice_json_map_entry entry = worlds.object.at[0];
    if (!slice_is(entry.key, "world"))
        return refuse(error, format("unsupported Android worlds key {:?}; Android embedded apps "
                                    "require sole surface key \"world\"",
                                    entry.key));
    if (entry.value.kind != JSON_STRING)
        return refuse(error, format("app.json `worlds.world` must be a package name string, got {}",
                                    json_print(entry.value)));
    struct slice name = slice_trim(entry.value.string);
    if (!name.length)
        return refuse(error, TEXT("app.json `worlds.world` must not be empty"));
    if (!valid_package(name))
        return refuse(error,
                      format("invalid world package name {:?}; use an ASCII Cargo package name", name));
    world->package = name;
    world->stem = name;
    slice_strip_prefix(name, TEXT("exact-game-"), &world->stem);
    if (!world->stem.length)
        return refuse(error, format("world package {:?} produces an invalid shader/world stem \"\"", name));
    struct json names = json_member(manifest, TEXT("multiTouchWorlds"));
    if (names.kind == JSON_ARRAY)
        EACH (surface, names.array)
            if (surface->kind == JSON_STRING && slice_is(surface->string, "world"))
                world->multi_touch = true;
    return true;
}

static struct slice field(struct json table, const char *key) {
    struct json value = json_member(&table, slice_of(key));
    return value.kind == JSON_STRING ? value.string : TEXT("");
}

static bool declares(struct json doc, struct slice name) {
    return slice_equal(field(json_member(&doc, TEXT("package")), "name"), name);
}

static struct slice dependency_name(const struct slice_json_map_entry *dep) {
    struct json package = json_member(&dep->value, TEXT("package"));
    return package.kind == JSON_STRING ? package.string : dep->key;
}

static bool package_dir(struct slice root, struct slice app, struct slice name, struct slice *out,
                        struct slice *error) {
    struct slice path = path_join(app, TEXT("Cargo.toml"));
    struct json doc;
    if (app.length && path_is_file(path)) {
        TRY(document(path, toml_parse, &doc, error));
        if (declares(doc, name)) {
            *out = app;
            return true;
        }
        struct json dependencies = json_member(&doc, TEXT("dependencies"));
        if (dependencies.kind == JSON_OBJECT)
            EACH (dep, dependencies.object) {
                struct json relative = json_member(&dep->value, TEXT("path"));
                if (slice_equal(dependency_name(dep), name) && relative.kind == JSON_STRING) {
                    *out = path_join(app, relative.string);
                    return true;
                }
            }
    }
    struct slice game = path_join(root, TEXT("game"));
    TRY(document(path_join(game, TEXT("Cargo.toml")), toml_parse, &doc, error));
    struct json workspace = json_member(&doc, TEXT("workspace"));
    struct json members = json_member(&workspace, TEXT("members"));
    if (members.kind != JSON_ARRAY)
        return refuse(error, TEXT("missing workspace members in game/Cargo.toml"));
    EACH (member, members.array) {
        if (member->kind != JSON_STRING)
            continue;
        struct slice dir = path_join(game, member->string), ignored;
        if (document(path_join(dir, TEXT("Cargo.toml")), toml_parse, &doc, &ignored) && declares(doc, name)) {
            *out = dir;
            return true;
        }
    }
    return refuse(error,
                  format("world package {:?} was not found in app Cargo.toml or game/Cargo.toml", name));
}

static bool has_baker(struct slice dir, struct json doc) {
    struct json examples = json_member(&doc, TEXT("example"));
    struct json package = json_member(&doc, TEXT("package"));
    struct json automatic = json_member(&package, TEXT("autoexamples"));
    bool enabled = automatic.kind != JSON_BOOL || automatic.boolean;
    if (examples.kind == JSON_ARRAY)
        EACH (example, examples.array) {
            if (!slice_is(field(*example, "name"), "bake_shaders"))
                continue;
            struct json path = json_member(example, TEXT("path"));
            if (path.kind == JSON_STRING)
                return path_is_file(path_join(dir, path.string));
            enabled = true;
            break;
        }
    return enabled
           && (path_is_file(path_join(dir, TEXT("examples/bake_shaders.rs")))
               || path_is_file(path_join(dir, TEXT("examples/bake_shaders/main.rs"))));
}

static bool flag(struct json table, struct slice package, struct slice key, bool *out, struct slice *error) {
    struct json value = json_member(&table, key);
    if (value.kind != JSON_NULL && value.kind != JSON_BOOL)
        return refuse(error,
                      format("world {} needs a boolean for [package.metadata.exact.world].{}", package, key));
    *out = value.kind == JSON_BOOL && value.boolean;
    return true;
}

static bool workspace(struct slice *root, struct slice *error) {
    struct slice_option named = environment(TEXT("EXACT_ROOT"));
    struct slice source = named.some ? named.value : root_sdk_root();
    struct file_error io;
    if (!path_canonical(source, root, &io))
        return refuse(error, format("canonicalize workspace {}: {}", source, io.text));
    return true;
}

static bool resolve(struct slice root, struct slice app, struct android_world *world, struct slice *error) {
    struct slice name = world->package, source;
    if (slice_is(name, "exact-android-world-table"))
        return refuse(
            error, format("world package name {:?} is reserved for the generated Android world table", name));
    TRY(package_dir(root, app, name, &source, error));
    struct file_error io;
    if (!path_canonical(source, &world->directory, &io))
        return refuse(error, format("resolve world {} at {}: {}", name, source, io.text));
    struct slice path = path_join(world->directory, TEXT("Cargo.toml"));
    struct json doc;
    if (!document(path, toml_parse, &doc, error))
        return refuse(error, format("world {}: {}", name, *error));
    if (!declares(doc, name))
        return refuse(error, format("{} must declare package {}", path, name));
    struct json dependencies = json_member(&doc, TEXT("dependencies"));
    if (dependencies.kind == JSON_OBJECT)
        EACH (dep, dependencies.object) {
            struct json optional = json_member(&dep->value, TEXT("optional"));
            if (optional.kind != JSON_BOOL || !optional.boolean)
                PUSH(&world->dependencies, dependency_name(dep));
        }
    struct json package = json_member(&doc, TEXT("package"));
    struct json metadata = json_member(&package, TEXT("metadata"));
    struct json exact = json_member(&metadata, TEXT("exact"));
    struct json config = json_member(&exact, TEXT("world"));
    if (config.kind == JSON_NULL
        && path_same(world->directory, path_join(root, TEXT("game/fixtures/drift")))) {
        world->baker = TEXT("standalone");
        return true;
    }
    if (!slice_is(field(config, "renderer"), "baked"))
        return refuse(error, format("Android world {} requires renderer = \"baked\" "
                                    "in [package.metadata.exact.world]",
                                    name));
    if (!has_baker(world->directory, doc))
        return refuse(error, format("world {} needs a bake_shaders example. "
                                    "Add examples/bake_shaders.rs using exact-game-bake",
                                    name));
    bool assets, capabilities;
    TRY(flag(config, name, TEXT("assets"), &assets, error));
    TRY(flag(config, name, TEXT("capabilities"), &capabilities, error));
    world->baker = assets ? TEXT("assets") : TEXT("shaders");
    world->with_assets = assets || capabilities;
    return true;
}

struct slice_list apk_builtin_worlds(void) {
    static const struct slice worlds[] = {TEXT("exact-game-plant-life"), TEXT("exact-game-vector-swarm"),
                                          TEXT("chronobounce"), TEXT("exact-game-drift"),
                                          TEXT("exact-game-greybox")};
    return LIST_AT(struct slice_list, worlds);
}

bool apk_resolve_world(const struct apk_options *options, struct apk_expected *expected,
                       struct slice *error) {
    struct android_world world = {};
    if (expected->manifest)
        TRY(declaration(&expected->manifest->json, &world, error));
    if (options->world_override.some) {
        struct slice requested = options->world_override.value;
        if (!requested.length)
            world = (struct android_world){};
        else if (!slice_equal(requested, world.stem)) {
            world = (struct android_world){};
            EACH (name, apk_builtin_worlds()) {
                struct slice stem = *name;
                slice_strip_prefix(*name, TEXT("exact-game-"), &stem);
                if (slice_equal(stem, requested)) {
                    world.package = *name;
                    world.stem = stem;
                    break;
                }
            }
            if (!world.package.length)
                return refuse(error, format("declare world {:?} in app.json and pass --app-dir", requested));
        }
    }
    struct slice root = {};
    if (world.package.length) {
        TRY(workspace(&root, error));
        TRY(resolve(root, options->app_dir, &world, error));
    }
    expected->world = world.stem;
    expected->world_package = world.package;
    expected->world_dependencies = world.dependencies;
    expected->world_workspace = root;
    expected->world_directory = world.directory;
    expected->world_baker = world.baker;
    return true;
}

static struct slice table_manifest(struct slice root, const struct android_world *world) {
    return format("[workspace]\n"
                  "\n"
                  "[package]\n"
                  "name = \"exact-android-world-table\"\n"
                  "version = \"0.1.0\"\n"
                  "edition = \"2021\"\n"
                  "publish = false\n"
                  "\n"
                  "[lib]\n"
                  "name = \"exact_surface\"\n"
                  "crate-type = [\"cdylib\"]\n"
                  "\n"
                  "[dependencies]\n"
                  "exact-game-android = {{ path = {:?} }}\n"
                  "exact-game-android-surface-ffi = {{ path = {:?} }}\n"
                  "exact-game-host = {{ path = {:?} }}\n"
                  "exact-gpu-vulkan = {{ path = {:?}, features = [\"frame-pacing\"] }}\n"
                  "{} = {{ path = {:?} }}\n"
                  "\n"
                  "[lints.rust]\n"
                  "unexpected_cfgs = {{ level = \"warn\", check-cfg = ['cfg(exact_baked_shaders)'] }}\n"
                  "\n"
                  "[profile.release]\n"
                  "overflow-checks = true\n"
                  "codegen-units = 1\n"
                  "panic = \"unwind\"\n",
                  path_join(root, TEXT("game/android")), path_join(root, TEXT("game/android/surface-ffi")),
                  path_join(root, TEXT("game/host")), path_join(root, TEXT("gpu/vulkan")), world->package,
                  world->directory);
}

static struct slice table_library(const struct android_world *world) {
    struct slice crate = slice_replace(world->package, TEXT("-"), TEXT("_"));
    struct slice assets =
        world->with_assets ? format("Some({}::hosted_world_with_assets)", crate) : TEXT("None");
    return format("//! Generated per-app Android world table for `{}` (LLP 1225.001 D2, LLP 1226.001 D3).\n"
                  "#![deny(unsafe_code)]\n"
                  "#![cfg(target_os = \"android\")]\n"
                  "\n"
                  "use exact_game_android::{{Library, Owner, Registered}};\n"
                  "use exact_game_android_surface_ffi::{{\n"
                  "    android_window, api_level, jni_on_load, open_aaudio_stream, RawJavaVm,\n"
                  "}};\n"
                  "use exact_game_host::{{AudioPull, MobileAudioStream, Refusal}};\n"
                  "use exact_gpu_vulkan::AndroidWindow;\n"
                  "use std::ffi::c_void;\n"
                  "use std::sync::Arc;\n"
                  "\n"
                  "#[cfg(exact_baked_shaders)]\n"
                  "const BUNDLE_SHA256: Option<&'static str> = Some(env!(\"EXACT_VULKAN_BUNDLE_SHA256\"));\n"
                  "#[cfg(not(exact_baked_shaders))]\n"
                  "const BUNDLE_SHA256: Option<&'static str> = option_env!(\"EXACT_VULKAN_BUNDLE_SHA256\");\n"
                  "\n"
                  "pub struct AppWorld;\n"
                  "\n"
                  "impl Library for AppWorld {{\n"
                  "    const GAMES: &'static [Registered] = &[Registered {{\n"
                  "        name: {:?},\n"
                  "        hosted: {}::hosted_world,\n"
                  "        bundle_sha256: BUNDLE_SHA256,\n"
                  "        hosted_with_assets: {},\n"
                  "    }}];\n"
                  "\n"
                  "    fn window(owner: &Owner) -> AndroidWindow {{\n"
                  "        android_window(owner)\n"
                  "    }}\n"
                  "\n"
                  "    fn api_level() -> u32 {{\n"
                  "        api_level()\n"
                  "    }}\n"
                  "\n"
                  "    fn open_audio(\n"
                  "        pull: Arc<dyn AudioPull>,\n"
                  "        wake: Arc<dyn Fn() + Send + Sync>,\n"
                  "    ) -> Result<Option<Box<dyn MobileAudioStream>>, Refusal> {{\n"
                  "        open_aaudio_stream(pull, wake).map(Some)\n"
                  "    }}\n"
                  "}}\n"
                  "\n"
                  "/// Registers the shell's native methods for this app's sole world.\n"
                  "///\n"
                  "/// # Safety\n"
                  "/// The platform loader calls `JNI_OnLoad` once with its live `JavaVM`.\n"
                  "#[unsafe(no_mangle)]\n"
                  "#[allow(unsafe_code)]\n"
                  "pub unsafe extern \"system\" fn JNI_OnLoad(vm: *mut RawJavaVm, _: *mut c_void) -> i32 {{\n"
                  "    // SAFETY: the loader passes its live virtual machine on the loading thread.\n"
                  "    unsafe {{ jni_on_load::<AppWorld>(vm) }}\n"
                  "}}\n",
                  world->package, world->stem, crate, assets);
}

static bool write_table(struct slice root, struct slice app, struct slice destination,
                        const struct android_world *world, struct slice *error) {
    struct slice src = path_join(destination, TEXT("src"));
    struct slice manifest = path_join(destination, TEXT("Cargo.toml"));
    struct slice library = path_join(src, TEXT("lib.rs"));
    struct file_error io;
    if (!directory_make_all(src, &io))
        return refuse(error, format("create {}: {}", src, io.text));
    if (!file_write_text(manifest, table_manifest(root, world), &io))
        return refuse(error, format("write {}: {}", manifest, io.text));
    if (!file_write_text(library, table_library(world), &io))
        return refuse(error, format("write {}: {}", library, io.text));
    struct slice lock = path_join(app, TEXT("Cargo.lock"));
    if (!path_is_file(lock))
        lock = path_join(root, TEXT("game/Cargo.lock"));
    if (path_is_file(lock) && !file_copy(lock, path_join(destination, TEXT("Cargo.lock")), &io))
        return refuse(error, format("copy {} -> Cargo.lock: {}", lock, io.text));
    return true;
}

bool android_world_table(struct slice app, struct slice destination, struct slice *metadata,
                         struct slice *error) {
    struct android_world world = {};
    struct slice path = path_join(app, TEXT("app.json"));
    if (path_is_file(path)) {
        struct json manifest;
        TRY(document(path, json_parse, &manifest, error));
        TRY(declaration(&manifest, &world, error));
    }
    if (!world.package.length) {
        *metadata = TEXT("world_none=1\n");
        return true;
    }
    struct slice root;
    TRY(workspace(&root, error));
    TRY(resolve(root, app, &world, error));
    TRY(write_table(root, app, destination, &world, error));
    *metadata = format("world_baker={}\nworld_manifest={}\nworld_package={}\nworld_stem={}\n"
                       "world_multi_touch={}\nmanifest={}\n",
                       world.baker, path_join(world.directory, TEXT("Cargo.toml")), world.package, world.stem,
                       (unsigned)world.multi_touch, path_join(destination, TEXT("Cargo.toml")));
    return true;
}
