// apple/tool/src/build/world.rs. Runs on the build machine only.
#if EXACT_WORLD_BUILD
#include "../web/world-module.h"
#include "../base/command.h"

struct world_build {
    struct slice sdk, app, out, cache, target, platform;
    struct slice_slice_map rows;
    struct json dependencies;
    struct slice_list bundles;
    bool simulator, drawers, contacts;
};

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool run(struct slice root, struct slice_list words, struct slice *output, struct slice *error) {
    struct process cmd = {.directory = root, .words = words, .output = output ? PROCESS_CAPTURED : PROCESS_SHARED};
    struct process_result result;
    struct file_error failure;
    if (!process_run(&cmd, &result, &failure))
        return refuse(error, failure.text);
    if (result.code)
        return refuse(error, format("{} exited with code {}", words.at[0], result.code));
    if (output)
        *output = slice_trim(result.output);
    return true;
}

static bool write_input(struct slice path, struct slice text, struct slice *error) {
    struct slice old;
    if (file_read_text(path, &old, nullptr) && slice_equal(old, text))
        return true;
    struct file_error failure;
    return file_write_text(path, text, &failure) || refuse(error, failure.text);
}

static bool cargo_manifest(struct slice dir, struct json *out, struct slice *error) {
    struct slice path = path_join(dir, TEXT("Cargo.toml"));
    struct slice text;
    struct file_error failure;
    if (!file_read_text(path, &text, &failure))
        return refuse(error, format("{}: {}", path, failure.text));
    return toml_parse(text, out, error);
}

static struct json table(struct json value, const char *key) {
    return json_member(&value, slice_of(key));
}

static bool game_dir(struct world_build *build, struct slice name, struct slice *path, struct json *config,
                     struct slice *error) {
    struct slice game = path_join(build->sdk, TEXT("game"));
    struct json root;
    TRY(cargo_manifest(game, &root, error));
    struct json members = table(table(root, "workspace"), "members");
    if (members.kind == JSON_ARRAY)
        EACH (member, members.array) {
            if (member->kind != JSON_STRING)
                continue;
            struct slice dir = path_join(game, member->string);
            struct json manifest;
            TRY(cargo_manifest(dir, &manifest, error));
            struct json package = table(manifest, "package");
            struct json declared = table(package, "name");
            if (declared.kind == JSON_STRING && slice_equal(declared.string, name)) {
                *path = dir;
                *config = manifest;
                return true;
            }
        }
    return refuse(error, format("Game package {} is missing from game/Cargo.toml", name));
}

static bool bake_game(struct world_build *build, struct slice package, struct slice mode, struct slice file,
                      struct slice metadata, struct slice assets, struct slice *error) {
    struct slice_list words = TEXTS(TEXT("env"), TEXT("-u"), TEXT("CARGO_ENCODED_RUSTFLAGS"), TEXT("-u"),
                                   TEXT("RUSTFLAGS"), TEXT("cargo"), TEXT("run"), TEXT("--offline"),
                                   TEXT("--locked"), TEXT("--target-dir"), build->cache,
                                   TEXT("--manifest-path"), path_join(build->sdk, TEXT("game/Cargo.toml")),
                                   TEXT("-p"), package, TEXT("--example"), TEXT("bake_shaders"), TEXT("--"), mode);
    if (!slice_is(mode, "--bake-assets"))
        PUSH(&words, build->simulator ? TEXT("ios-sim") : TEXT("ios"));
    PUSH(&words, file);
    if (metadata.length)
        EXTEND(&words, TEXTS(TEXT("--meta"), metadata));
    if (assets.length)
        EXTEND(&words, TEXTS(TEXT("--assets"), assets));
    return run(build->sdk, words, nullptr, error);
}

static bool game_row(struct world_build *build, uint32_t index, struct builder *source, struct slice *error) {
    struct slice_slice_map_entry row = build->rows.at[index];
    struct slice krate = slice_replace(row.value, TEXT("-"), TEXT("_"));
    for (uint32_t i = 0; i < krate.length; i++) {
        char c = krate.at[i];
        if (!is_ascii_letter(c) && c != '_' && !(i && is_ascii_digit(c)))
            return refuse(error, format("Invalid game package {}", row.value));
    }
    struct slice dir;
    struct json config;
    TRY(game_dir(build, row.value, &dir, &config, error));
    struct json world = table(table(table(table(config, "package"), "metadata"), "exact"), "world");
    struct json dep = OBJECT({TEXT("path"), json_text(dir)});
    json_set(&build->dependencies, row.value, dep);
    put_format(source, "    {:?} => {}::apple_world", row.key, krate);
    struct json renderer = table(world, "renderer"), assets = table(world, "assets");
    bool bake = path_is_file(path_join(dir, TEXT("examples/bake_shaders.rs")));
    struct json examples = table(config, "example");
    if (examples.kind == JSON_ARRAY)
        EACH (example, examples.array) {
            struct json name = table(*example, "name");
            bake |= name.kind == JSON_STRING && slice_is(name.string, "bake_shaders");
        }
    if (renderer.kind == JSON_STRING && !slice_in(renderer.string, "none", "baked"))
        return refuse(error, format("Declare the renderer of game {}", row.value));
    if (renderer.kind == JSON_STRING && slice_is(renderer.string, "baked") && !bake)
        return refuse(error, format("Game {} needs a bake_shaders example", row.value));
    if (renderer.kind == JSON_STRING && slice_is(renderer.string, "none"))
        bake = false;
    struct json deps = table(config, "dependencies");
    if (!bake && (json_get(&deps, TEXT("exact-game-hosted")) || json_get(&deps, TEXT("exact-game-render-core"))))
        return refuse(error, format("Game {} needs a renderer with baked shaders", row.value));
    if (bake) {
        if (json_get(&world, TEXT("assets")) && assets.kind != JSON_BOOL)
            return refuse(error, format("Declare assets as a boolean for game {}", row.value));
        struct slice shaders = path_join(build->out, format("world-{}.shaders", index));
        struct slice meta = path_join(build->out, format("world-{}.meta.json", index));
        struct slice bundle = {};
        if (assets.kind == JSON_BOOL && assets.boolean) {
            bundle = path_join(build->out, format("world-{}.assets", index));
            TRY(bake_game(build, row.value, TEXT("--bake-assets"), bundle, TEXT(""), TEXT(""), error));
            struct u8_list bytes;
            if (!file_read(bundle, &bytes, nullptr) || !slice_starts(text_of_bytes(bytes), TEXT("EXASBND1")))
                return refuse(error, format("Invalid asset bundle for game {}", row.value));
            PUSH(&build->bundles, bundle);
        }
        TRY(bake_game(build, row.value, TEXT("--contract"), shaders, meta, bundle, error));
        TRY(bake_game(build, row.value, TEXT("--verify"), shaders, TEXT(""), bundle, error));
        PUSH(&build->bundles, shaders);
        put_format(source, " => include_bytes!({:?})", shaders);
        if (bundle.length)
            put_format(source, " => include_bytes!({:?})", bundle);
    }
    put(source, TEXT(",\n"));
    return true;
}

static bool fonts(const struct plan *plan, struct slice out, struct slice *error) {
    struct builder source = {};
    put(&source, TEXT("&[\n"));
    EACH (family, plan->families) {
        for (uint32_t i = 0; i < family->faces.len; ++i) {
            const struct faces_row *face = plan_face(plan, family->faces.start + i);
            put_format(&source, "    exact_apple_world::surface::Face {{ family: {:?}, source: {:?}, "
                                "weights: [{}, {}], italic: {} }},\n",
                       plan_str(plan, family->name), slice_trim(plan_str(plan, face->source)),
                       face->weight, face->weight_max, face->italic ? TEXT("true") : TEXT("false"));
        }
    }
    put(&source, TEXT("]\n"));
    return write_input(path_join(out, TEXT("surface-fonts.rs")), built(&source), error);
}

static bool world_table(struct world_build *build, const struct plan *plan, const struct sites *sites,
                        struct slice *error) {
    struct builder source = {};
    put(&source, TEXT("exact_apple_world::world_table! {\n"));
    struct json patches = {};
    uint32_t drawers = 0;
    for (uint32_t i = 0; i < build->rows.count; i++) {
        if (slice_contains(build->rows.at[i].value, TEXT("::")))
            ++drawers;
        else
            TRY(game_row(build, i, &source, error));
    }
    struct slice host = path_join(build->sdk, TEXT("apple/world"));
    struct json dep = OBJECT({TEXT("path"), json_text(host)});
    bool only_drawers = drawers == build->rows.count;
    if (drawers) {
        build->drawers = true;
        TRY(surface_metal_bake(build->sdk, build->app, build->out, build->cache, plan, sites, build->rows,
                               build->simulator, &build->dependencies, &patches, error));
        TRY(fonts(plan, build->out, error));
        json_set(&dep, TEXT("features"), JSON_LIST(json_text(TEXT("surface"))));
        if (only_drawers)
            json_set(&dep, TEXT("default-features"), json_bool(false));
        put(&source, TEXT("    ;\n"));
        for (uint32_t i = 0; i < build->rows.count; i++) {
            struct slice_slice_map_entry row = build->rows.at[i];
            if (slice_contains(row.value, TEXT("::"))) {
                PUSH(&build->bundles, path_join(build->out, format("surface-{}.shaders", i)));
                put_format(&source, "    {:?} => {} => include_bytes!(\"surface-{}.shaders\")"
                                    " => include!(\"surface-fonts.rs\"),\n", row.key, row.value, i);
            }
        }
    }
    put(&source, TEXT("}\n"));
    json_set(&build->dependencies, TEXT("exact-apple-world"), dep);
    struct json package = OBJECT({TEXT("name"), json_text(TEXT("exact-apple-world-table"))},
                                 {TEXT("edition"), json_text(TEXT("2021"))},
                                 {TEXT("version"), json_text(TEXT("0.1.0"))},
                                 {TEXT("publish"), json_bool(false)});
    struct json lib = OBJECT({TEXT("path"), json_text(TEXT("lib.rs"))},
                             {TEXT("crate-type"), JSON_LIST(json_text(TEXT("staticlib")))});
    struct json release = OBJECT({TEXT("overflow-checks"), json_bool(true)},
                                 {TEXT("panic"), json_text(TEXT("unwind"))},
                                 {TEXT("codegen-units"), json_u64(1)});
    if (only_drawers)
        json_set(&release, TEXT("lto"), json_text(TEXT("fat")));
    struct json manifest = OBJECT({TEXT("workspace"), json_object()}, {TEXT("package"), package},
                                  {TEXT("lib"), lib}, {TEXT("dependencies"), build->dependencies},
                                  {TEXT("profile"), OBJECT({TEXT("release"), release})});
    if (patches.kind == JSON_OBJECT)
        json_set(&manifest, TEXT("patch"), patches);
    struct slice text;
    TRY(toml_print(&manifest, &text, error));
    TRY(write_input(path_join(build->out, TEXT("Cargo.toml")), text, error));
    TRY(write_input(path_join(build->out, TEXT("lib.rs")), built(&source), error));
    struct slice lock = path_join(build->app, TEXT("Cargo.lock"));
    if (!path_is_file(lock))
        lock = path_join(build->sdk, TEXT("game/Cargo.lock"));
    struct slice local = path_join(build->out, TEXT("Cargo.lock"));
    struct file_error failure;
    if (!path_exists(local) && !file_copy(lock, local, &failure))
        return refuse(error, failure.text);
    return true;
}

#include "world-audit.h"

static struct slice rust_flags(bool contacts) {
    struct slice_option encoded = environment(TEXT("CARGO_ENCODED_RUSTFLAGS"));
    struct slice_option plain = environment(TEXT("RUSTFLAGS"));
    struct slice_list flags = {};
    if (encoded.some && encoded.value.length) {
        EACH (flag, slice_split(encoded.value, TEXT("\x1f")))
            if (flag->length)
                PUSH(&flags, *flag);
    } else if (plain.some)
        flags = slice_split_ascii_whitespace(plain.value);
    PUSH(&flags, TEXT("--cfg=exact_baked_shaders"));
    if (contacts)
        PUSH(&flags, TEXT("--cfg=exact_game_two_contacts"));
    return format("CARGO_ENCODED_RUSTFLAGS={}", slice_join(flags, TEXT("\x1f")));
}

static bool compile(struct world_build *build, struct slice sdk, struct slice object, struct slice *error) {
    struct slice target_dir = path_join(build->out, TEXT("target"));
    // Native dependencies otherwise inherit the SDK version as their deployment minimum.
    struct slice minimum = TEXT("16.0");
    struct slice_list cargo = TEXTS(TEXT("env"), format("IPHONEOS_DEPLOYMENT_TARGET={}", minimum),
                                   rust_flags(build->contacts),
                                   TEXT("cargo"), TEXT("build"), TEXT("--release"), TEXT("--offline"),
                                   TEXT("--manifest-path"), path_join(build->out, TEXT("Cargo.toml")),
                                   TEXT("--target"), build->target, TEXT("--target-dir"), target_dir);
    TRY(run(build->sdk, cargo, nullptr, error));
    struct slice version;
    TRY(run(build->sdk, TEXTS(TEXT("xcrun"), TEXT("--sdk"), sdk, TEXT("--show-sdk-version")), &version, error));
    struct slice archive = path_join(path_join(target_dir, build->target),
                                     TEXT("release/libexact_apple_world_table.a"));
    TRY(archive_symbols(build, archive, error));
    // Only the Swift-facing API escapes. The game owns an independent Rust allocator and panic runtime.
    struct slice_list linker = TEXTS(TEXT("xcrun"), TEXT("ld"), TEXT("-r"), TEXT("-arch"), TEXT("arm64"),
                                    TEXT("-platform_version"), build->platform, minimum, version,
                                    TEXT("-exported_symbol"), TEXT("_exact_world_*"), TEXT("-force_load"),
                                    archive, TEXT("-o"), object);
    TRY(run(build->sdk, linker, nullptr, error));
    TRY(check_exports(build, object, error));
    return audit_bytes(build, object, error);
}

static bool build_worlds(struct slice app, struct slice destination, struct slice sdk, struct slice cache,
                         struct slice *error) {
    struct world_build build = {.dependencies = json_object(), .simulator = slice_is(sdk, "iphonesimulator")};
    if (!build.simulator && !slice_is(sdk, "iphoneos"))
        return refuse(error, TEXT("Expected an iOS device or simulator SDK"));
    build.target = build.simulator ? TEXT("aarch64-apple-ios-sim") : TEXT("aarch64-apple-ios");
    build.platform = build.simulator ? TEXT("ios-simulator") : TEXT("ios");
    struct file_error failure;
    struct slice out = path_join(destination, TEXT("world-table"));
    if (!directory_make_all(out, &failure) || !directory_make_all(cache, &failure)
        || !path_canonical(out, &build.out, &failure) || !path_canonical(cache, &build.cache, &failure)
        || !path_canonical(app, &build.app, &failure) || !path_canonical(root_sdk_root(), &build.sdk, &failure))
        return refuse(error, failure.text);
    struct slice contract = path_join(build.app, TEXT("app.contract")), target = TEXT("ios");
    struct compile_session session = compile_session_for_target((struct slice_option){true, target});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    if (!compile_session_compile_path_ported_for_target(&session, contract, target, &compiled, &errors)) {
        EACH (e, errors)
            print_error(format("{}:{}:{} [{}] {}\n", contract, e->span.line, e->span.col, e->id, e->message));
        return refuse(error, TEXT("Could not compile the world table's Contract"));
    }
    if (compiled.kind != PORT_COMPILED_ORDINARY)
        return refuse(error, TEXT("Expected one Contract plan"));
    const struct sources_sources *sources = compiled.ordinary.second.sources;
    if (!sources || !sources->manifest.some)
        return refuse(error, TEXT("Expected an app manifest declaring the surfaces"));
    struct json manifest = sources->manifest.value.json;
    EACH (key, TEXTS(TEXT("worlds"), TEXT("surfaces"))) {
        const struct json *rows = json_get(&manifest, *key);
        if (!rows)
            continue;
        if (rows->kind != JSON_OBJECT)
            return refuse(error, format("{} must be an object in app.json", *key));
        EACH (row, rows->object) {
            if (row->value.kind != JSON_STRING || !row->key.length || !row->value.string.length ||
                slice_slice_map_has(build.rows, row->key) ||
                slice_is(*key, "surfaces") != slice_contains(row->value.string, TEXT("::")))
                return refuse(error, format("Invalid declaration of {}.{}", *key, row->key));
            slice_slice_map_put(&build.rows, row->key, row->value.string);
        }
    }
    if (!build.rows.count)
        return refuse(error, TEXT("No world or surface was selected"));
    struct json apple = table(manifest, "apple");
    const struct json *contacts = json_get(&apple, TEXT("twoFingerWorlds"));
    if (contacts) {
        if (contacts->kind != JSON_ARRAY)
            return refuse(error, TEXT("apple.twoFingerWorlds requires an array of game names"));
        struct slice_set seen = {};
        EACH (item, contacts->array) {
            const struct slice *game = item->kind == JSON_STRING ? slice_slice_map_get(build.rows, item->string)
                                                                 : nullptr;
            if (!game || slice_contains(*game, TEXT("::")) || !slice_set_add(&seen, item->string))
                return refuse(error, TEXT("Name each game once in apple.twoFingerWorlds"));
        }
        build.contacts = seen.count != 0;
    }
    TRY(world_table(&build, &compiled.ordinary.first, compiled.ordinary.second.sites, error));
    struct slice object = path_join(path_parent(build.out).value, TEXT("world-table-isolated.o"));
    return compile(&build, sdk, object, error);
}

int main(int argc, char **argv) {
    if (argc != 5)
        return 2;
    struct arena *arena = arena_begin();
    struct slice error = {};
    bool ok = build_worlds(slice_of(argv[1]), slice_of(argv[2]), slice_of(argv[3]), slice_of(argv[4]), &error);
    if (!ok)
        print_error(format("{}\n", error));
    arena_end(arena);
    return ok ? 0 : 1;
}
#endif
