// android/tool/src/hybrid_verify.rs and game.rs
#include "apk-world.h"
#include "apk.h"
#include "vulkan-bundle.h"
#include "../surface/assets/bundle.h"
#include "../base/command.h"

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool asset_bundle(struct slice bytes) {
    return bytes.length >= 13 && slice_starts(bytes, TEXT("EXASBND1")) && (uint8_t)bytes.at[8] > 0;
}

static bool cargo_channel(struct slice root, struct slice *channel, struct slice *error) {
    struct file_error io;
    struct slice pin, problem;
    struct json doc;
    if (!file_read_text(path_join(root, TEXT("rust-toolchain.toml")), &pin, &io))
        return refuse(error, format("read workspace rust-toolchain.toml: {}", io.text));
    if (!toml_parse(pin, &doc, &problem))
        return refuse(error, format("read workspace Rust toolchain pin: {}", problem));
    struct json toolchain = json_member(&doc, TEXT("toolchain"));
    struct json version = json_member(&toolchain, TEXT("channel"));
    if (version.kind != JSON_STRING || !version.string.length)
        return refuse(error,
                      TEXT("workspace Rust toolchain channel is missing; set it in rust-toolchain.toml"));
    *channel = format("+{}", version.string);
    return true;
}

static bool verify_shader_bundle(const struct apk_expected *expected, struct slice scratch,
                                 struct slice shaders, struct slice assets, struct slice *error) {
    struct slice root = expected->world_workspace;
    struct slice step;
    struct slice path = path_join(scratch, format("{}.shaders", expected->world));
    struct file_error io;
    if (!file_write(path, bytes_of_text(shaders), &io))
        return refuse(error,
                      format("extract hybrid APK entry assets/{}.shaders: {}", expected->world, io.text));

    struct slice_list words;
    struct slice_option baker = environment(TEXT("EXACT_GAME_BAKER"));
    if (baker.some) {
        if (!baker.value.length || baker.value.at[0] != '/' || !path_is_file(baker.value))
            return refuse(error, TEXT("EXACT_GAME_BAKER must name an absolute path to the shader baker"));
        struct slice_option validator = environment(TEXT("EXACT_SPIRV_VAL"));
        if (!validator.some || !validator.value.length || validator.value.at[0] != '/' ||
            !path_is_file(validator.value))
            return refuse(error, TEXT("EXACT_SPIRV_VAL must name an absolute path to spirv-val"));
        if (assets.length) {
            for (int astc = 0; astc <= 1; ++astc) {
                struct game_asset_family *family = nullptr;
                const char *failure = game_select_assets((const uint8_t *)assets.at, assets.length, astc, &family);
                if (failure)
                    return refuse(error, format("Invalid game assets: {}", slice_of(failure)));
                bool matches = family->encoding == (astc ? GAME_ASSET_ASTC4X4 : GAME_ASSET_RGBA8);
                game_assets_drop(family);
                if (!matches)
                    return refuse(error, TEXT("The game needs RGBA8 and ASTC 4x4 asset families"));
            }
        }
        step = TEXT("verify Vulkan shader bundle and SPIR-V modules");
        words = TEXTS(baker.value, TEXT("--verify"), expected->world, path, root);
    } else {
        struct slice channel;
        TRY(cargo_channel(root, &channel, error));
        words = TEXTS(TEXT("cargo"), channel, TEXT("run"));
        bool standalone = slice_is(expected->world_baker, "standalone");
        if (!standalone)
            PUSH(&words, TEXT("--offline"));
        struct slice manifest =
            standalone ? TEXT("game/Cargo.toml") : path_join(expected->world_directory, TEXT("Cargo.toml"));
        struct slice package = standalone ? TEXT("exact-game-android") : expected->world_package;
        EXTEND(&words, TEXTS(TEXT("--locked"), TEXT("--manifest-path"), manifest, TEXT("-p"), package,
                             TEXT("--example"), TEXT("bake_shaders"), TEXT("--"), TEXT("--verify")));
        if (standalone) {
            step = TEXT("decode the games' Vulkan bundles as the host registers them");
        } else {
            step = TEXT("verify Vulkan shader bundle and SPIR-V modules");
            PUSH(&words, TEXT("vulkan"));
        }
        PUSH(&words, path);
        if (assets.length) {
            struct slice file = path_join(scratch, format("{}.assets", expected->world));
            if (!file_write(file, bytes_of_text(assets), &io))
                return refuse(
                    error, format("extract hybrid APK entry assets/{}.assets: {}", expected->world, io.text));
            EXTEND(&words, TEXTS(TEXT("--assets"), file));
        }
    }
    struct process command = {.words = words,
                              .directory = root,
                              .input = {true, TEXT("")},
                              .output = PROCESS_CAPTURED,
                              .errors = PROCESS_CAPTURED};
    struct process_result result;
    if (!process_run(&command, &result, &io))
        return refuse(error, format("{}: {}", step, io.text));
    if (result.code)
        return refuse(error, format("{} failed (exit status: {}): {}{}", step, result.code, result.errors,
                                    result.output));
    if (!text_is_utf8(result.output))
        return refuse(error, format("{}: invalid UTF-8 output", step));
    return true;
}

static bool stored(const struct apk_entry *entry, struct slice *data, struct slice *error) {
    if (entry->method)
        return refuse(error, format("{} must be stored uncompressed", entry->name));
    return apk_extract(entry, data, error);
}

bool apk_check_world(const struct apk_options *options, const struct apk_expected *expected,
                     struct slice *error) {
    (void)options;
    struct slice world = expected->world, package = expected->world_package;
    if (!world.length)
        return true;
    const struct apk_archive *apk = expected->apk;
    const struct apk_entry *name = apk_find(apk, TEXT("assets/world.name"));
    if (!name)
        return refuse(error, format("world app {:?} is missing assets/world.name", world));
    struct slice actual;
    TRY(stored(name, &actual, error));
    if (!text_is_utf8(actual))
        return refuse(error, TEXT("assets/world.name is not valid UTF-8"));
    actual = slice_trim(actual);
    if (!slice_equal(world, actual))
        return refuse(error, format("assets/world.name contains {:?}, expected {:?}", actual, world));
    const struct apk_entry *shader = apk_find(apk, format("assets/{}.shaders", world));
    if (!shader)
        return refuse(error, format("{} is missing assets/{}.shaders", package, world));
    struct slice shaders, assets = {};
    TRY(stored(shader, &shaders, error));
    struct vulkan_bundle bundle;
    const char *failure = vulkan_bundle_open(shaders, &bundle);
    if (failure)
        return refuse(error, format("{}: {} is not a baked Vulkan bundle (a shader key table, then a Vulkan "
                                    "manifest); rebake it. {}",
                                    package, shader->name, slice_of(failure)));
    vulkan_bundle_close(&bundle);
    const struct apk_entry *asset = apk_find(apk, format("assets/{}.assets", world));
    if (slice_is(expected->world_baker, "assets") != (asset != nullptr))
        return refuse(error, format("{}: assets/{}.assets must match [package.metadata.exact.world].assets",
                                    package, world));
    if (asset) {
        TRY(stored(asset, &assets, error));
        if (!asset_bundle(assets))
            return refuse(error, format("{} is not a valid EXASBND1 multi-family asset bundle; rebake it",
                                        asset->name));
    }

    struct slice scratch, problem;
    struct file_error io;
    if (!temporary_directory_new((struct temporary_options){.prefix = TEXT("exact-apk-")}, &scratch, &io))
        return refuse(error, format("{}: create world verification directory: {}", package, io.text));
    bool verified = verify_shader_bundle(expected, scratch, shaders, assets, &problem);
    directory_remove_all(scratch, nullptr);
    if (!verified)
        return refuse(error, format("{}: {}", package, problem));
    return true;
}
