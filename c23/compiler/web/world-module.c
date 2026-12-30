// apple/tool/src/build/surface/web.rs, surface.rs and world.rs (LLP 1009 D17)
#include "world-module.h"
#include "../base/command.h"

struct slice web_surface_type(const struct sites *sites, uint32_t id, uint32_t index) {
    if (!sites || !sites->surface_signatures.some)
        return TEXT("");
    const struct surface_type_list *types =
        u32_surface_type_list_map_get(sites->surface_signatures.value, id);
    if (!types || index >= types->count)
        return TEXT("");
    switch (types->at[index].kind) {
    case SURFACE_TYPE_NUMBER:
        return TEXT("number");
    case SURFACE_TYPE_STRING:
    case SURFACE_TYPE_ENUM:
        return TEXT("string");
    case SURFACE_TYPE_BOOL:
        return TEXT("boolean");
    case SURFACE_TYPE_OPTION:
        return TEXT("value that may be absent");
    case SURFACE_TYPE_LIST:
    case SURFACE_TYPE_NESTED_LIST:
        return TEXT("list");
    case SURFACE_TYPE_RECORD:
    case SURFACE_TYPE_NESTED_RECORD:
        return TEXT("record");
    case SURFACE_TYPE_UNIT:
    case SURFACE_TYPE_ACTION:
        return TEXT("unit");
    case SURFACE_TYPE_UNKNOWN:
        return TEXT("");
    }
    UNREACHABLE("surface argument type");
}

struct surface_build {
    struct slice sdk, app, out, lock;
    struct slice metal, cache;
    struct json patches;
    struct slice_slice_map rows;
    const struct plan *plan;
    const struct sites *sites;
};

struct surface_crate {
    struct slice directory, package, engine;
};
MAP(surface_crates, struct slice, struct surface_crate, slice_order);

static bool io_error(struct slice path, struct file_error failure, struct slice *error) {
    *error = format("{}: {}", path, failure.text);
    return false;
}

static bool load_manifest(struct slice dir, struct json *manifest, struct slice *error) {
    struct slice file = path_join(dir, TEXT("Cargo.toml")), text;
    struct file_error failure;
    if (!file_read_text(file, &text, &failure))
        return io_error(file, failure, error);
    if (!toml_parse(text, manifest, error)) {
        *error = format("{}: {}", file, *error);
        return false;
    }
    return true;
}

static struct slice field(struct json table, struct slice key) {
    struct json value = json_member(&table, key);
    return value.kind == JSON_STRING ? value.string : TEXT("");
}

static struct slice package_name(struct json manifest) {
    return field(json_member(&manifest, TEXT("package")), TEXT("name"));
}

static struct slice dependency(struct json manifest, struct slice dir, struct slice name) {
    struct json deps = json_member(&manifest, TEXT("dependencies"));
    struct slice path = field(json_member(&deps, name), TEXT("path"));
    return path.length ? path_join(dir, path) : TEXT("");
}

static struct slice crate_name(struct slice package) {
    return slice_replace(package, TEXT("-"), TEXT("_"));
}

static bool drawer(struct slice path, struct slice *crate) {
    struct slice_list parts = slice_split(path, TEXT("::"));
    if (parts.count < 2)
        return false;
    EACH (part, parts) {
        if (!part->length || (!is_ascii_letter(part->at[0]) && part->at[0] != '_'))
            return false;
        for (uint32_t i = 1; i < part->length; i++)
            if (!is_ascii_alphanumeric(part->at[i]) && part->at[i] != '_')
                return false;
    }
    *crate = parts.at[0];
    return true;
}

static struct slice resolve_directory(struct surface_build *build, struct json app, struct json workspace,
                                      struct slice crate) {
    if (slice_equal(crate_name(package_name(app)), crate))
        return build->app;
    struct json deps = json_member(&app, TEXT("dependencies"));
    if (deps.kind == JSON_OBJECT)
        EACH (dep, deps.object) {
            if (slice_equal(crate_name(dep->key), crate)) {
                struct slice dir = dependency(app, build->app, dep->key);
                if (dir.length)
                    return dir;
            }
        }
    struct slice game = path_join(build->sdk, TEXT("game"));
    struct slice dir = dependency(workspace, game, crate);
    if (dir.length)
        return dir;
    struct json members = json_member(&workspace, TEXT("members"));
    if (members.kind == JSON_ARRAY)
        EACH (member, members.array) {
            if (member->kind != JSON_STRING)
                continue;
            struct slice candidate = path_join(game, member->string), ignored;
            struct json manifest;
            if (load_manifest(candidate, &manifest, &ignored)
                && slice_equal(crate_name(package_name(manifest)), crate))
                return candidate;
        }
    return TEXT("");
}

// Cargo distinguishes a checkout reached through a symlink from the same checkout by its real path.
static struct slice engine(struct slice sdk, struct slice dir, struct json manifest) {
    struct slice path = dependency(manifest, dir, TEXT("exact-gpu-surface")), actual, expected;
    if (path_ends_with(path, TEXT("gpu/surface")) && path_canonical(path, &actual, nullptr)
        && path_canonical(path_join(sdk, TEXT("gpu/surface")), &expected, nullptr)
        && slice_equal(actual, expected))
        return path_parent(path_parent(path).value).value;
    return sdk;
}

static bool linked(struct surface_build *build, struct surface_crates *crates, struct slice *error) {
    struct json app = json_object(), game = json_object();
    if (path_is_file(path_join(build->app, TEXT("Cargo.toml"))))
        TRY(load_manifest(build->app, &app, error));
    struct slice ignored;
    load_manifest(path_join(build->sdk, TEXT("game")), &game, &ignored);
    struct json workspace = json_member(&game, TEXT("workspace"));
    EACH (row, build->rows) {
        struct slice name;
        if (!drawer(row->value, &name)) {
            *error = format("surfaces.{} must name a crate and its type, such as meter_view::Meter",
                            row->key);
            return false;
        }
        if (surface_crates_get(*crates, name))
            continue;
        struct slice dir = resolve_directory(build, app, workspace, name);
        if (!dir.length) {
            *error = format("surfaces.{} needs a path dependency for {} in Cargo.toml", row->key, name);
            return false;
        }
        struct json manifest;
        TRY(load_manifest(dir, &manifest, error));
        struct slice package = package_name(manifest);
        struct surface_crate krate = {dir, package.length ? package : name,
                                      engine(build->sdk, dir, manifest)};
        surface_crates_put(crates, name, krate);
    }
    build->patches = json_member(&app, TEXT("patch"));
    if (build->patches.kind == JSON_OBJECT)
        EACH (registry, build->patches.object) {
            if (registry->value.kind != JSON_OBJECT)
                continue;
            EACH (patch, registry->value.object) {
                struct slice dir = field(patch->value, TEXT("path"));
                if (dir.length)
                    json_set(&patch->value, TEXT("path"), json_text(path_join(build->app, dir)));
            }
        }
    struct slice lock = path_join(build->app, TEXT("Cargo.lock"));
    if (!path_is_file(lock))
        lock = path_join(build->sdk, TEXT("game/Cargo.lock"));
    if (path_is_file(lock))
        build->lock = lock;
    return true;
}

static bool write_changed(struct slice path, struct slice text, struct slice *error) {
    struct slice old;
    if (file_read_text(path, &old, nullptr) && slice_equal(old, text))
        return true;
    struct file_error failure;
    return file_write_text(path, text, &failure) || io_error(path, failure, error);
}

static struct json path_dependency(struct slice path) {
    return OBJECT({TEXT("path"), json_text(path)});
}

static void link_drawer(struct json *deps, struct slice name, struct surface_crate crate) {
    struct json item = path_dependency(crate.directory);
    json_set(&item, TEXT("package"), json_text(crate.package));
    json_set(deps, name, item);
}

static bool write_crate(const struct surface_build *build, struct slice dir, bool checker, struct json deps,
                        struct slice source, struct slice *error) {
    struct file_error failure;
    if (!directory_make_all(dir, &failure))
        return io_error(dir, failure, error);
    struct slice package = checker ? TEXT("exact-surface-bake") : TEXT("exact-surface-module");
    struct json metadata = OBJECT({TEXT("name"), json_text(package)},
                                  {TEXT("version"), json_text(TEXT("0.1.0"))},
                                  {TEXT("edition"), json_text(TEXT("2021"))},
                                  {TEXT("publish"), json_bool(false)});
    struct json manifest = OBJECT({TEXT("workspace"), json_object()},
                                  {TEXT("package"), metadata},
                                  {TEXT("dependencies"), deps});
    if (build->patches.kind == JSON_OBJECT)
        json_set(&manifest, TEXT("patch"), build->patches);
    if (checker) {
        struct json bin = OBJECT({TEXT("name"), json_text(package)},
                                 {TEXT("path"), json_text(TEXT("main.rs"))});
        json_set(&manifest, TEXT("bin"), JSON_LIST(bin));
    } else {
        struct json lib = OBJECT({TEXT("path"), json_text(TEXT("lib.rs"))},
                                 {TEXT("crate-type"), JSON_LIST(json_text(TEXT("cdylib")))});
        struct json release = OBJECT({TEXT("opt-level"), json_text(TEXT("s"))},
                                     {TEXT("panic"), json_text(TEXT("abort"))},
                                     {TEXT("lto"), json_bool(true)},
                                     {TEXT("codegen-units"), json_u64(1)},
                                     {TEXT("strip"), json_bool(true)});
        json_set(&manifest, TEXT("lib"), lib);
        json_set(&manifest, TEXT("profile"), OBJECT({TEXT("release"), release}));
    }
    struct slice text;
    TRY(toml_print(&manifest, &text, error));
    TRY(write_changed(path_join(dir, TEXT("Cargo.toml")), text, error));
    TRY(write_changed(path_join(dir, checker ? TEXT("main.rs") : TEXT("lib.rs")), source, error));
    struct slice local = path_join(dir, TEXT("Cargo.lock"));
    if (build->lock.length && !path_exists(local) && !file_copy(build->lock, local, &failure))
        return io_error(local, failure, error);
    return true;
}

static bool run(struct slice sdk, struct slice_list words, struct slice why, struct slice *error) {
    struct process command = {.directory = sdk, .words = words, .output = PROCESS_CAPTURED};
    struct process_result result;
    struct file_error failure;
    if (!process_run(&command, &result, &failure))
        return io_error(words.at[0], failure, error);
    if (result.code == 0)
        return true;
    struct slice output = slice_trim(result.output);
    *error = output.length ? output : why;
    return false;
}

static struct slice calls(const struct surface_build *build, struct slice name) {
    struct slice_set signatures = {};
    const struct plan *plan = build->plan;
    EACH (node, plan->nodes) {
        if (!node->surface.some || node->node_type != GENERATED_NODE_TYPE_CANVAS)
            continue;
        uint32_t id = node->surface.value;
        const struct surfaces_row *surface = plan_surface(plan, id);
        if (!slice_equal(name, plan_str(plan, surface->name)))
            continue;
        struct builder call = {};
        put(&call, TEXT("&["));
        struct u32_list args = surface_args_range_iter(surface->args);
        for (uint32_t i = 0; i < args.count; i++) {
            const struct surface_args_row *arg = plan_surface_arg(plan, args.at[i]);
            if (i)
                put(&call, TEXT(", "));
            put_format(&call, "({:?}, {:?})", plan_str(plan, arg->name),
                       web_surface_type(build->sites, id, i));
        }
        put(&call, TEXT("], "));
        slice_set_add(&signatures, built(&call));
    }
    struct builder all = {};
    EACH (signature, signatures)
        put(&all, *signature);
    return built(&all);
}

static bool check_shaders(const struct surface_build *build, struct slice name, struct surface_crate crate,
                          struct slice *error) {
    struct json deps = json_object();
    link_drawer(&deps, name, crate);
    json_set(&deps, TEXT("exact-gpu-bake"), path_dependency(path_join(crate.engine, TEXT("gpu/bake"))));
    json_set(&deps, TEXT("exact-gpu-manifest"),
             path_dependency(path_join(crate.engine, TEXT("gpu/manifest"))));
    struct builder source = {};
    put(&source, TEXT("fn main() -> std::process::ExitCode {\n    exact_gpu_bake::write_surfaces([\n"));
    struct slice prefix = format("{}::", name);
    for (uint32_t i = 0; i < build->rows.count; i++) {
        const struct slice_slice_map_entry *row = &build->rows.at[i];
        if (!slice_starts(row->value, prefix))
            continue;
        struct slice file = path_join(build->out, format("surface-{}.shaders", i));
        if (build->metal.length)
            put_format(&source, "        ({:?}, exact_gpu_bake::bake_surface::<{}>({:?}, {:?}, "
                                "exact_gpu_manifest::MetalTarget::{}, &[{}])),\n",
                       file, row->value, row->key, name, build->metal, calls(build, row->key));
        else
            put_format(&source, "        ({:?}, exact_gpu_bake::check_surface::<{}>({:?}, {:?}, &[{}])"
                                ".map(|()| Vec::new())),\n",
                       file, row->value, row->key, name, calls(build, row->key));
    }
    put(&source, TEXT("    ])\n}\n"));
    struct slice dir = path_join(build->out, format("bake-{}", name));
    TRY(write_crate(build, dir, true, deps, built(&source), error));
    struct slice_list words = {};
#ifndef _WIN32
    // Only the host checker needs to discard flags intended for the device.
    words = TEXTS(TEXT("env"), TEXT("-u"), TEXT("CARGO_ENCODED_RUSTFLAGS"), TEXT("-u"), TEXT("RUSTFLAGS"),
                  TEXT("-u"), TEXT("CARGO_BUILD_TARGET"));
#endif
    EXTEND(&words, TEXTS(TEXT("cargo"), TEXT("run"), TEXT("--quiet"), TEXT("--offline"),
                         TEXT("--manifest-path"), path_join(dir, TEXT("Cargo.toml")),
                         TEXT("--target-dir"),
                         build->cache.length ? build->cache : path_join(build->out, TEXT("target"))));
    return run(build->sdk, words,
               format("{} must also build on this machine, which checks its shaders.", name), error);
}

bool surface_metal_bake(struct slice sdk, struct slice app, struct slice out, struct slice cache,
                        const struct plan *plan, const struct sites *sites, struct slice_slice_map rows,
                        bool simulator, struct json *dependencies, struct json *patches, struct slice *error) {
    struct surface_build build = {.sdk = sdk, .app = app, .out = out, .cache = cache, .plan = plan,
                                  .sites = sites, .metal = simulator ? TEXT("IosSimulator") : TEXT("Ios")};
    EACH (row, rows)
        if (slice_contains(row->value, TEXT("::")))
            slice_slice_map_put(&build.rows, row->key, row->value);
    struct surface_crates crates = {};
    TRY(linked(&build, &crates, error));
    *patches = build.patches;
    // Shader filenames are numbered over the whole table, including games.
    build.rows = rows;
    EACH (entry, crates) {
        link_drawer(dependencies, entry->key, entry->value);
        TRY(check_shaders(&build, entry->key, entry->value, error));
    }
    return true;
}

static bool compile_module(const struct surface_build *build, struct surface_crates crates,
                           struct slice *wasm, struct slice *error) {
    struct json deps = json_object();
    struct slice sdk = build->sdk;
    EACH (entry, crates) {
        link_drawer(&deps, entry->key, entry->value);
        if (slice_equal(sdk, build->sdk))
            sdk = entry->value.engine;
    }
    json_set(&deps, TEXT("exact-web-surface"), path_dependency(path_join(sdk, TEXT("gpu/surface/web"))));
    struct builder table = {};
    put(&table, TEXT("exact_web_surface::surface_table! {\n"));
    EACH (row, build->rows)
        put_format(&table, "    {:?} => {},\n", row->key, row->value);
    put(&table, TEXT("}\n"));
    TRY(write_crate(build, build->out, false, deps, built(&table), error));
    EACH (entry, crates)
        TRY(check_shaders(build, entry->key, entry->value, error));

    struct slice target = path_join(build->out, TEXT("target"));
    struct slice_list words = TEXTS(TEXT("cargo"), TEXT("build"), TEXT("--release"), TEXT("--offline"),
                                    TEXT("--target"), TEXT("wasm32-unknown-unknown"),
                                    TEXT("--manifest-path"), path_join(build->out, TEXT("Cargo.toml")),
                                    TEXT("--target-dir"), target);
    TRY(run(build->sdk, words, TEXT("The app's surfaces did not build for the web. "
                                    "Install the Rust target with rustup target add wasm32-unknown-unknown."),
            error));
    *wasm = path_join(target, TEXT("wasm32-unknown-unknown/release/exact_surface_module.wasm"));
    return true;
}

static bool collect(struct slice dir, struct slice prefix, struct slice_slice_map *files,
                    struct slice *error) {
    struct directory_entry_list entries;
    struct file_error failure;
    if (!directory_entries(dir, &entries, &failure))
        return io_error(dir, failure, error);
    EACH (entry, entries) {
        struct slice key = format("{}{}", prefix, entry->name);
        if (entry->kind == FILE_DIRECTORY) {
            TRY(collect(entry->path, format("{}/", key), files, error));
        } else if (entry->kind == FILE_REGULAR && !slice_is(key, "surface.js")) {
            struct u8_list bytes;
            if (!file_read(entry->path, &bytes, &failure))
                return io_error(entry->path, failure, error);
            slice_slice_map_put(files, key, text_of_bytes(bytes));
        }
    }
    return true;
}

static struct slice bindgen_version(struct slice out) {
    struct slice text, ignored;
    struct json lock;
    if (file_read_text(path_join(out, TEXT("Cargo.lock")), &text, nullptr)
        && toml_parse(text, &lock, &ignored)) {
        struct json packages = json_member(&lock, TEXT("package"));
        if (packages.kind == JSON_ARRAY)
            EACH (package, packages.array) {
                if (slice_is(field(*package, TEXT("name")), "wasm-bindgen"))
                    return field(*package, TEXT("version"));
            }
    }
    return TEXT("<the one in Cargo.lock>");
}

static bool module_files(const struct surface_build *build, struct slice wasm, struct slice_slice_map *files,
                         struct slice *error) {
    struct u8_list bytes;
    struct file_error failure;
    if (!file_read(wasm, &bytes, &failure))
        return io_error(wasm, failure, error);
    struct slice module = text_of_bytes(bytes);
    if (slice_contains(module, TEXT("__wasm_bindgen_unstable"))) {
        struct temporary_options options = {.directory = build->out, .prefix = TEXT("glue-")};
        struct slice glue;
        if (!temporary_directory_new(options, &glue, &failure))
            return io_error(build->out, failure, error);
        struct slice_list words = TEXTS(TEXT("wasm-bindgen"), wasm, TEXT("--target"), TEXT("bundler"),
                                        TEXT("--no-typescript"), TEXT("--out-name"), TEXT("surface"),
                                        TEXT("--out-dir"), glue);
        bool ok = run(build->sdk, words, TEXT("wasm-bindgen did not run"), error);
        if (ok)
            ok = collect(glue, TEXT(""), files, error);
        else
            *error = format("{}. Install it with cargo install --locked wasm-bindgen-cli --version {}",
                            *error, bindgen_version(build->out));
        directory_remove_all(glue, nullptr);
        if (!ok)
            return false;
        if (!slice_slice_map_remove(files, TEXT("surface_bg.wasm"), &module)) {
            *error = TEXT("wasm-bindgen wrote no module");
            return false;
        }
    }
    slice_slice_map_put(files, TEXT("surface.wasm"), module);
    return true;
}

static bool runtime_files(struct slice sdk, struct slice_slice_map *files, struct slice *error) {
    static const struct {
        const char *dir, *name;
    } runtime[] = {
        {"gpu/surface/web", "embed.mjs"},
        {"gpu/surface/web", "worker.mjs"},
        {"gpu/surface/web", "glyphs.mjs"},
        {"gpu/ring", "ring.mjs"},
        {"gpu/ring", "command-reader.mjs"},
        {"gpu/ring", "frame-schema.mjs"},
        {"gpu/ring", "reply-schema.mjs"},
        {"gpu/web", "shared/replies.mjs"},
    };
    for (size_t i = 0; i < sizeof runtime / sizeof *runtime; i++) {
        struct slice name = slice_of(runtime[i].name);
        struct slice path = path_join(path_join(sdk, slice_of(runtime[i].dir)), name), text;
        struct file_error failure;
        if (!file_read_text(path, &text, &failure))
            return io_error(path, failure, error);
        slice_slice_map_put(files, name, text);
    }
    return true;
}

// Cargo's dependency record includes assets imported with include_bytes! as well as source files.
static bool source_inputs(const struct surface_build *build, struct slice wasm, struct slice_slice_map *inputs,
                          struct slice *error) {
    struct slice record = path_with_extension(wasm, TEXT("d")), text, target, files;
    struct file_error failure;
    if (!file_read_text(record, &text, &failure))
        return io_error(record, failure, error);
    if (!slice_split_once(text, TEXT(": "), &target, &files))
        return true;
    files = slice_replace(slice_trim_end(files), TEXT("\\ "), TEXT("\0"));
    EACH (word, slice_split(files, TEXT(" "))) {
        struct slice path = slice_replace(*word, TEXT("\0"), TEXT(" ")), actual;
        if (!path_canonical(path, &actual, nullptr) || path_starts_with(actual, build->out))
            continue;
        struct slice_option name = path_strip_prefix(actual, build->app);
        struct u8_list bytes;
        if (name.some && file_read(actual, &bytes, nullptr))
            slice_slice_map_put(inputs, name.value, text_of_bytes(bytes));
    }
    return true;
}

#if defined(EXACT_SURFACE_METER_WASM) || defined(EXACT_SURFACE_TERMINAL_WASM)
// The worker and the host use the same signature. Reject stale app sources before publishing a bundle.
static bool surface_signature(const struct surface_build *build, struct slice_list keys,
                              struct slice kind, struct slice *error) {
    const struct plan *plan = build->plan;
    struct slice takes = slice_join(keys, TEXT(" and "));
    EACH (node, plan->nodes) {
        if (!node->surface.some || node->node_type != GENERATED_NODE_TYPE_CANVAS)
            continue;
        uint32_t id = node->surface.value;
        const struct surfaces_row *surface = plan_surface(plan, id);
        struct slice name = plan_str(plan, surface->name);
        if (!slice_equal(name, build->rows.at[0].key))
            continue;
        struct slice_size_map passed = {};
        for (uint32_t i = 0; i < surface->args.len; i++) {
            const struct surface_args_row *arg = plan_surface_arg(plan, surface->args.start + i);
            *slice_size_map_entry(&passed, plan_str(plan, arg->name), nullptr) += 1;
        }
        for (uint32_t i = 0; i < surface->args.len; i++) {
            const struct surface_args_row *arg = plan_surface_arg(plan, surface->args.start + i);
            struct slice key = plan_str(plan, arg->name), type = web_surface_type(build->sites, id, i);
            if (!key.length)
                *error = format("surface {} takes {}, each by its name.", name, takes);
            else if (!slice_list_has(keys, key))
                *error = format("surface {} takes {}, not {}.", name, takes, key);
            else if (type.length && !slice_equal(type, kind))
                *error = format("surface {} takes {} as a {}, not a {}.", name, key, kind, type);
            else if (*slice_size_map_get(passed, key) > 1)
                *error = format("surface {} takes {} once.", name, key);
            else
                continue;
            return false;
        }
        EACH (key, keys) {
            if (!slice_size_map_has(passed, *key)) {
                *error = format("surface {} takes {}. Pass {}.", name, takes, *key);
                return false;
            }
        }
    }
    return true;
}
#endif

#ifdef EXACT_SURFACE_METER_WASM
static bool meter_bundle(const struct surface_build *build, struct slice_slice_map *files,
                         struct slice_slice_map *inputs, struct slice *error) {
    static const char wasm[] = {
#embed EXACT_SURFACE_METER_WASM
    };
    static const char source[] = {
#embed "../../../apps/surface-meter/src/bar.wgsl"
    };
    TRY(surface_signature(build, TEXTS(TEXT("level")), TEXT("number"), error));
    struct slice name = TEXT("src/bar.wgsl");
    struct slice path = path_join(build->app, name), actual, shader;
    struct file_error failure;
    if (!path_canonical(path, &actual, &failure))
        return io_error(path, failure, error);
    if (!path_starts_with(actual, build->app)) {
        *error = TEXT("The meter shader must be inside the app directory.");
        return false;
    }
    if (!file_read_text(actual, &shader, &failure))
        return io_error(actual, failure, error);
    if (!slice_equal(shader, (struct slice){source, sizeof source})) {
        *error = TEXT("The meter shader differs from the compiled surface. Rebuild the surface with src/bar.wgsl.");
        return false;
    }
    TRY(runtime_files(build->sdk, files, error));
    slice_slice_map_put(files, TEXT("surface.wasm"), (struct slice){wasm, sizeof wasm});
    if (inputs)
        slice_slice_map_put(inputs, name, shader);
    return true;
}
#endif

#ifdef EXACT_SURFACE_TERMINAL_WASM
static bool terminal_bundle(const struct surface_build *build, struct slice_slice_map *files,
                            struct slice *error) {
    static const char wasm[] = {
#embed EXACT_SURFACE_TERMINAL_WASM
    };
    TRY(surface_signature(build, TEXTS(TEXT("name"), TEXT("work")), TEXT("string"), error));
    TRY(runtime_files(build->sdk, files, error));
    slice_slice_map_put(files, TEXT("surface.wasm"), (struct slice){wasm, sizeof wasm});
    return true;
}
#endif

bool web_world_module(struct slice directory, struct slice app_id, const struct plan *plan, const struct sites *sites,
                      struct slice_slice_map rows, struct slice_slice_map *files, struct slice_slice_map *inputs,
                      struct slice *error) {
    if (!rows.count)
        return true;
    struct surface_build build = {.plan = plan, .sites = sites, .rows = rows};
    struct file_error failure;
    struct slice sdk = root_sdk_root();
    if (!path_canonical(sdk, &build.sdk, &failure))
        return io_error(sdk, failure, error);
    if (!path_canonical(directory, &build.app, &failure))
        return io_error(directory, failure, error);
#ifdef EXACT_SURFACE_METER_WASM
    if (slice_is(app_id, "org.exact3.surface-meter") && rows.count == 1
        && slice_is(rows.at[0].value, "meter_view::Meter"))
        return meter_bundle(&build, files, inputs, error);
#endif
#ifdef EXACT_SURFACE_TERMINAL_WASM
    if (slice_is(app_id, "org.exact3.surface-terminal") && rows.count == 1
        && slice_is(rows.at[0].value, "terminal_view::Terminal"))
        return terminal_bundle(&build, files, error);
#endif
#if !defined(EXACT_SURFACE_METER_WASM) && !defined(EXACT_SURFACE_TERMINAL_WASM)
    (void)app_id;
#endif
    struct slice target = path_join(build.app, TEXT("target"));
    struct slice_option named = environment(TEXT("CARGO_TARGET_DIR"));
    if (named.some && named.value.length) {
        // A shared Cargo cache can serve several apps whose generated packages have the same name.
        struct slice cwd;
        if (!directory_current(&cwd, &failure))
            return io_error(named.value, failure, error);
        struct u8_x32 hash = sha256(build.app);
        target = path_join(path_join(cwd, named.value), hex_text(hash.at, 12));
    }
    struct surface_crates crates = {};
    TRY(linked(&build, &crates, error));
    struct slice out = path_join(target, TEXT("exact-web/surface"));
    if (!directory_make_all(out, &failure) || !path_canonical(out, &build.out, &failure))
        return io_error(out, failure, error);
    struct slice wasm;
    TRY(compile_module(&build, crates, &wasm, error));
    if (inputs)
        TRY(source_inputs(&build, wasm, inputs, error));
    struct slice_slice_map bundle = {};
    TRY(module_files(&build, wasm, &bundle, error));
    TRY(runtime_files(build.sdk, &bundle, error));
    EACH (entry, bundle)
        slice_slice_map_put(files, entry->key, entry->value);
    return true;
}
