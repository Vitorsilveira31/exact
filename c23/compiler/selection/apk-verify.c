// android/tool/src/hybrid_verify.rs
#include "apk-assets.h"
#include "apk-delivery.h"
#include "apk-dex.h"
#include "apk-jni.h"
#include "apk-launch.h"
#include "apk-manifest.h"
#include "apk-modules.h"
#include "apk-resources.h"
#include "apk-symbols.h"
#include "apk-tools.h"
#include "apk-world.h"
#include "../base/file.h"
#include "../driver/manifest/minimum.h"

#define PLAN_FILE TEXT("assets/app.plan")
#define SOUND_LIB TEXT("lib/arm64-v8a/libexact_sound.so")

struct apk_sizes {
    uint64_t apk, android_library, surface_library, archive_libraries;
    uint64_t dex, resources, plan, shaders, signature, zip_overhead;
};

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static bool parse_options(int argc, char **argv, struct apk_options *options, struct slice *error) {
    if (!argc)
        return refuse(error, TEXT("missing APK path for verify-hybrid"));
    options->apk = slice_of(argv[0]);
    for (int i = 1; i < argc; i++) {
        struct slice flag = slice_of(argv[i]);
        if (slice_in(flag, "--app-dir", "--unstripped-android", "--unstripped-surface", "--package",
                     "--expect-world")) {
            if (++i == argc)
                return refuse(error, format("missing value after {}", flag));
            struct slice value = slice_of(argv[i]);
            if (slice_is(flag, "--package"))
                options->package_override = (struct slice_option){true, value};
            else if (slice_is(flag, "--expect-world")) {
                if (!value.length)
                    return refuse(error, format("declare world {:?} in app.json and pass --app-dir", value));
                options->world_override = (struct slice_option){true, value};
            } else if (!value.length)
                return refuse(error, format("missing path after {}", flag));
            else if (slice_is(flag, "--app-dir"))
                options->app_dir = value;
            else if (slice_is(flag, "--unstripped-android"))
                options->unstripped_android = value;
            else
                options->unstripped_surface = value;
        } else if (slice_is(flag, "--no-world"))
            options->world_override = (struct slice_option){true, TEXT("")};
        else if (slice_in(flag, "--expect-native-views", "--no-native-views")) {
            bool views = slice_is(flag, "--expect-native-views");
            if (options->expect_native_views.some && options->expect_native_views.value != views)
                return refuse(
                    error,
                    TEXT("conflicting verify-hybrid flags: --expect-native-views and --no-native-views"));
            options->expect_native_views = (struct bool_option){true, views};
        } else if (slice_is(flag, "--host-dev"))
            options->host_dev = true;
        else if (slice_is(flag, "--all-features"))
            options->all_features = true;
        else if (slice_is(flag, "--allow-cleartext"))
            options->allow_cleartext = true;
        else if (slice_is(flag, "--expect-dynamic-colours"))
            options->expect_dynamic_colours = true;
        else if (slice_is(flag, "--expect-delivery"))
            options->expect_delivery = true;
        else
            return refuse(error, format("unknown verify-hybrid flag {:?}", flag));
    }
    return true;
}

static bool resolve(const struct apk_options *options, struct manifest *manifest,
                    struct apk_expected *expected, struct slice *error) {
    expected->allow_cleartext = options->allow_cleartext;
    expected->package = TEXT("org.exact.app");
    if (options->app_dir.length) {
        TRY(android_manifest(options->app_dir, manifest, error));
        expected->manifest = manifest;
        struct slice code, version;
        TRY(android_identity(manifest, false, &expected->package, &code, &version, error));
        expected->build_number = (struct slice_option){code.length != 0, code};
        expected->version = (struct slice_option){version.length != 0, version};
    }
    if (options->package_override.some)
        TRY(android_package(options->package_override.value, &expected->package, error));
    TRY(apk_resolve_world(options, expected, error));
    return manifest_android_minimum(&manifest->json, expected->world.length != 0,
                                    android_ndk_limit(&manifest->json), &expected->min_sdk, error);
}

static bool stored(const struct apk_entry *item, struct slice *error) {
    if (item->method)
        return refuse(error, format("{} must be stored uncompressed", item->name));
    if (!item->data.length || !item->size)
        return refuse(error, format("{} is empty", item->name));
    return true;
}

static bool entries(const struct apk_options *options, const struct apk_expected *expected,
                    struct apk_sizes *sizes, struct slice *error) {
    const struct apk_archive *apk = expected->apk;
    struct slice_set listed = {};
    TRY(apk_listed_assets(options, expected->manifest, &listed, error));
    uint64_t media[3] = {};
    uint32_t core = 0;
    for (uint32_t i = 0; i < apk->count; i++) {
        const struct apk_entry *item = &apk->at[i];
        struct slice name = item->name, relative;
        uint64_t len = item->data.length;
        if (slice_is(name, "AndroidManifest.xml"))
            sizes->resources += len;
        else if (slice_in(name, "resources.arsc", "assets/ExactResources.json")) {
            if (item->method)
                return refuse(error, format("{} must be stored uncompressed", name));
            sizes->resources += len;
        } else if (slice_starts(name, TEXT("res/")) || slice_starts(name, TEXT("META-INF/services/"))
                   || slice_in(name, "assets/ExactKeep.json", "assets/ExactNotices.txt")) {
            sizes->resources += len;
            continue;
        } else if (slice_in(name, "assets/app.plan", "assets/ExactModules.json", "assets/launch.exls")) {
            TRY(stored(item, error));
            sizes->plan += len;
        } else if (slice_is(name, "assets/app.plan.admission.json"))
            sizes->plan += len;
        else if (slice_is(name, "assets/app.ibc"))
            return refuse(error, TEXT("This C host needs a plan without app bytecode."));
        else if (slice_in(name, "assets/vectors.bin", "assets/font-stacks.json")) {
            TRY(stored(item, error));
            if (slice_is(name, "assets/font-stacks.json")) {
                struct json stacks;
                if (!text_is_utf8(item->data) || !json_parse(item->data, &stacks, error)
                    || stacks.kind != JSON_OBJECT)
                    return refuse(error, TEXT("assets/font-stacks.json must be a JSON object"));
            }
            sizes->resources += len;
        } else if (slice_is(name, "assets/exact-origin.txt")) {
            if (!expected->allow_cleartext)
                return refuse(error, TEXT("release hybrid APK carries the local-dev origin rewrite"));
            sizes->plan += len;
        } else if (apk_dex_index(name))
            sizes->dex += len;
        else if (!expected->world.length
                 && (slice_equal(name, APK_SURFACE_LIB) || slice_is(name, "assets/world.name")))
            return refuse(error, format("non-world APK leaked {} (violates P9 zero-world isolation)", name));
        else if (!options->expect_delivery
                 && (slice_equal(name, APK_DELIVERY_LIB) || slice_equal(name, APK_DELIVERY_BOOTSTRAP)
                     || slice_equal(name, APK_DELIVERY_EMBEDDED)))
            return refuse(error, format("APK without delivery.json has {} (violates P9)", name));
        else if (slice_equal(name, APK_DELIVERY_BOOTSTRAP) || slice_equal(name, APK_DELIVERY_EMBEDDED)) {
            TRY(stored(item, error));
            sizes->plan += len;
            continue;
        } else if (slice_starts(name, TEXT("lib/arm64-v8a/"))) {
            TRY(apk_elf(item, error));
            if (slice_equal(name, APK_SURFACE_LIB))
                sizes->surface_library += len;
            else if (slice_equal(name, APK_HYBRID_LIB))
                sizes->android_library += len;
            else {
                if (slice_equal(name, SOUND_LIB) || slice_equal(name, APK_DELIVERY_LIB)
                    || (slice_starts(name, TEXT("lib/arm64-v8a/libexact_module_"))
                        && slice_ends(name, TEXT(".so"))))
                    sizes->android_library += len;
                else
                    sizes->archive_libraries += len;
                continue;
            }
        } else if (slice_is(name, "assets/world.name")) {
            TRY(stored(item, error));
            sizes->plan += len;
        } else if (slice_strip_prefix(name, TEXT("assets/app_"), &relative)
                   && slice_set_remove(&listed, relative)) {
            sizes->resources += len;
            continue;
        } else if (slice_starts(name, TEXT("assets/"))
                   && (slice_ends(name, TEXT(".shaders")) || slice_ends(name, TEXT(".assets")))) {
            struct slice ext = slice_ends(name, TEXT(".assets")) ? TEXT("assets") : TEXT("shaders");
            if (!expected->world.length || !slice_equal(name, format("assets/{}.{}", expected->world, ext)))
                return refuse(error, format("unexpected world bundle entry {}", name));
            TRY(stored(item, error));
            sizes->shaders += len;
        } else {
            if (!slice_starts(name, TEXT("assets/")) || apk_host_asset(name))
                TRY(apk_check_media(item, media, error));
            sizes->resources += len;
            continue;
        }
        if (++core > 16)
            return refuse(error, TEXT("hybrid APK has more than 16 non-image entries; rebuild the APK"));
    }
    if (listed.count)
        return refuse(error, format("hybrid APK lacks {} listed by app.json", listed.at[0]));
    if (!apk_find(apk, TEXT("AndroidManifest.xml")) || !apk_find(apk, TEXT("resources.arsc"))
        || !apk_find(apk, PLAN_FILE) || !apk_find(apk, APK_HYBRID_LIB) || !apk_find(apk, TEXT("classes.dex")))
        return refuse(error, TEXT("required hybrid APK entries are missing"));
    if (expected->world.length && !apk_find(apk, APK_SURFACE_LIB))
        return refuse(error, format("world app {:?} is missing {}", expected->world, APK_SURFACE_LIB));
    uint64_t accounted = sizes->android_library + sizes->surface_library + sizes->archive_libraries
                         + sizes->dex + sizes->resources + sizes->plan + sizes->shaders + sizes->signature;
    if (accounted > sizes->apk)
        return refuse(error, TEXT("hybrid APK ZIP directory is malformed"));
    sizes->zip_overhead = sizes->apk - accounted;
    return true;
}

static bool libraries(const struct apk_expected *expected, struct slice *error) {
    EACH (item, *expected->apk) {
        struct slice name = item->name;
        if (!slice_equal(name, APK_HYBRID_LIB) && !slice_equal(name, APK_SURFACE_LIB)
            && !slice_equal(name, SOUND_LIB) && !slice_equal(name, APK_DELIVERY_LIB))
            continue;
        const struct slice *dynamic = slice_slice_map_get(expected->needed, name);
        if (!dynamic)
            return refuse(error, format("missing dynamic section for {}", name));
        TRY(apk_check_library(name, item->data, *dynamic, error));
        if (slice_equal(name, SOUND_LIB) && apk_sounds_required(expected->plan)) {
            const struct slice *exports = slice_slice_map_get(expected->exports, name);
            if (!exports)
                return refuse(error, format("missing exports for {}", name));
            struct slice_list methods = TEXTS(TEXT("busy"), TEXT("close"), TEXT("dropped"), TEXT("failed"),
                                              TEXT("open"), TEXT("send"), TEXT("start"), TEXT("stop"));
            TRY(apk_check_host_exports(name, TEXT("SoundOutput"), methods, *exports, error));
        }
    }
    return true;
}

bool apk_verify(int argc, char **argv, struct slice *error) {
    struct apk_options options = {};
    TRY(parse_options(argc, argv, &options, error));
    struct manifest manifest = {.json = json_null()};
    struct apk_archive apk = {};
    struct plan plan = {};
    struct apk_expected expected = {.apk = &apk, .plan = &plan};
    TRY(resolve(&options, &manifest, &expected, error));
    struct file_error io;
    struct u8_list bytes;
    if (!file_read(options.apk, &bytes, &io))
        return refuse(error, format("read staged APK {}: {}", options.apk, io.text));
    TRY(apk_read(text_of_bytes(bytes), &apk, error));
    struct apk_sizes sizes = {.apk = bytes.count, .signature = apk.signature};
    TRY(entries(&options, &expected, &sizes, error));
    TRY(apk_dex_classes(&apk, &expected.dex, error));
    struct plan_error decode = {};
    if (!plan_decode(bytes_of_text(apk_find(&apk, PLAN_FILE)->data), &plan, &decode))
        return refuse(error, format("assets/app.plan decode failed: {}", plan_error_text(&decode)));
    if (queries_has_app_sources(&plan))
        return refuse(error, TEXT("plan declares app sources but assets/app.ibc is missing"));
    TRY(apk_modules(&options, &expected, error));
    TRY(apk_check_assets(&options, &apk, &plan, error));
    TRY(apk_check_launch(&expected, error));
    struct slice badging, tree, symbols;
    TRY(apk_tools(&options, &expected, &badging, &tree, &symbols, error));
    TRY(libraries(&expected, error));
    TRY(apk_check_exports(&options, symbols, error));
    TRY(apk_check_jni(&options, &expected, &plan, expected.dex, symbols, error));
    TRY(apk_manifest(&options, &expected, &plan, badging, tree, error));
    TRY(apk_check_delivery(&options, &expected, tree, error));
    TRY(apk_resources(&expected, error));
    TRY(apk_check_world(&options, &expected, error));
    print(
        format("{} HybridSizes {{ apk: {}, android_library: {}, surface_library: {}, archive_libraries: {}, "
               "dex: {}, resources: {}, plan: {}, shaders: {}, signature: {}, zip_overhead: {} }}\n",
               options.apk, sizes.apk, sizes.android_library, sizes.surface_library, sizes.archive_libraries,
               sizes.dex, sizes.resources, sizes.plan, sizes.shaders, sizes.signature, sizes.zip_overhead));
    return true;
}
