// android/tool/src/hybrid_verify.rs and native_views/{resources,library}.rs
#include "apk-resources.h"
#include "apk-symbols.h"
#include "../base/file.h"
#include "apk-resources-json.h"
#include "../modules/modules.h"

#define MODULES TEXT("assets/ExactModules.json")
#define INVENTORY TEXT("assets/ExactResources.json")
#define KEEP TEXT("assets/ExactKeep.json")
#define NOTICES TEXT("assets/ExactNotices.txt")
#define SERVICES TEXT("META-INF/services/")
#define NATIVE_DIR "lib/arm64-v8a/"
#define MODULE_PREFIX NATIVE_DIR "libexact_module_"

static const struct slice platform[] = {
    TEXT("libEGL.so"), TEXT("libGLESv1_CM.so"), TEXT("libGLESv2.so"), TEXT("libGLESv3.so"),
    TEXT("libOpenMAXAL.so"), TEXT("libOpenSLES.so"), TEXT("libaaudio.so"), TEXT("libamidi.so"),
    TEXT("libandroid.so"), TEXT("libbinder_ndk.so"), TEXT("libc.so"), TEXT("libcamera2ndk.so"),
    TEXT("libdl.so"), TEXT("libjnigraphics.so"), TEXT("liblog.so"), TEXT("libm.so"),
    TEXT("libmediandk.so"), TEXT("libnativewindow.so"), TEXT("libneuralnetworks.so"),
    TEXT("libstdc++.so"), TEXT("libsync.so"), TEXT("libvulkan.so"), TEXT("libz.so"),
};
const struct slice_list APK_PLATFORM = LIST_AT(struct slice_list, platform);

static bool fail(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static struct slice digest(struct slice bytes) {
    struct u8_x32 hash = sha256(bytes);
    return hex_text(hash.at, sizeof hash.at);
}

static bool stored(const struct apk_entry *item, struct slice command, struct slice *error) {
    if (item->method)
        return fail(error, format("{} must be stored uncompressed ({})", item->name, command));
    if (!item->size || !item->data.length)
        return fail(error, format("{} is empty", item->name));
    return true;
}

// Match Plan::package_extensions, including view and event-only providers.
struct slice_slice_map apk_package_extensions(const struct plan *plan) {
    struct slice_slice_map packages = {};
    EACH (row, plan->modules)
        slice_slice_map_put(&packages, plan_str(plan, row->extension), plan_str(plan, row->package));
    EACH (row, plan->views)
        slice_slice_map_put(&packages, plan_str(plan, row->extension), plan_str(plan, row->package));
    EACH (row, plan->module_events)
        slice_slice_map_put(&packages, plan_str(plan, row->extension), plan_str(plan, row->package));
    return packages;
}

struct slice_set apk_app_modules(const struct plan *plan) {
    struct slice_slice_map packages = apk_package_extensions(plan);
    struct slice_set ids = {};
    EACH (row, packages)
        if (slice_starts(local_provider_interface(row->value), TEXT("local/")))
            slice_set_add(&ids, row->value);
    return ids;
}

bool apk_module_slug(struct slice id, struct slice *slug, struct slice *error) {
    return local_slug(id, slug, error);
}

struct keep_receipt {
    struct slice_list required;
    struct slice_slice_map assets, libraries;
};

static bool receipt(const struct apk_entry *item, struct keep_receipt *keep, struct slice *error) {
    if (!item)
        return true;
    TRY(stored(item, TEXT("aapt2 -0 .json"), error));
    struct slice invalid = TEXT("Invalid ExactKeep.json. Rebuild with the approved Android libraries.");
    struct json data;
    if (!text_is_utf8(item->data) || !json_parse(item->data, &data, error) || data.kind != JSON_ARRAY
        || (data.array.count != 3 && data.array.count != 4) || data.array.at[0].kind != JSON_STRING)
        return fail(error, invalid);
    for (uint32_t i = 1; i <= 2; i++) {
        const struct json *list = &data.array.at[i];
        if (list->kind != JSON_ARRAY)
            return fail(error, invalid);
        EACH (name, list->array) {
            if (name->kind != JSON_STRING)
                return fail(error, invalid);
            if (i == 1)
                PUSH(&keep->required, name->string);
        }
    }
    if (data.array.count == 4) {
        const struct json *files = &data.array.at[3];
        if (files->kind != JSON_OBJECT)
            return fail(error, invalid);
        EACH (row, files->object) {
            if (row->value.kind != JSON_STRING)
                return fail(error, invalid);
            struct slice_slice_map *group = slice_starts(row->key, TEXT("assets/")) ? &keep->assets : &keep->libraries;
            slice_slice_map_put(group, row->key, row->value.string);
        }
    }
    return true;
}

bool apk_packaged(const struct apk_archive *apk, bool assets, struct slice_slice_map *out, struct slice *error) {
    struct keep_receipt keep = {};
    TRY(receipt(apk_find(apk, KEEP), &keep, error));
    *out = assets ? keep.assets : keep.libraries;
    return true;
}

static bool resource_path(struct slice name) {
    struct slice directory, file;
    if (!slice_starts(name, TEXT("res/")) || !slice_split_once(slice_from(name, 4), TEXT("/"), &directory, &file)
        || !directory.length || !file.length)
        return false;
    // aapt2 writes a drawable nested in outer.xml as $outer__0.xml.
    if (file.at[0] == '$' && slice_ends(file, TEXT(".xml")))
        file = slice_from(file, 1);
    if (file.at[0] == '.')
        return false;
    for (uint32_t i = 0; i < directory.length; i++) {
        char c = directory.at[i];
        if (!is_ascii_alphanumeric(c) && c != '_' && c != '-' && c != '+')
            return false;
    }
    for (uint32_t i = 0; i < file.length; i++) {
        char c = file.at[i];
        if (!is_ascii_alphanumeric(c) && c != '.' && c != '_')
            return false;
    }
    bool raw = slice_is(directory, "raw") || (slice_starts(directory, TEXT("raw-")) && directory.length > 4);
    struct slice stem, ext;
    if (!slice_rsplit_once(file, TEXT("."), &stem, &ext))
        return raw;
    if (slice_is(ext, "binarypb"))
        return raw && !slice_contains(stem, TEXT("."));
    return slice_in(ext, "png", "jpg", "jpeg", "webp", "gif", "xml", "ttf", "otf", "json", "txt",
                    "ogg", "wav", "mp3");
}

bool apk_resource_record(struct json *files, const struct apk_entry *item, struct slice *error) {
    if (!slice_is(item->name, "resources.arsc") && !resource_path(item->name))
        return fail(error, format("unsupported Android APK resource {}", item->name));
    // The inventory commits to the compressed representation as well as the decoded size.
    if (files)
        json_set(files, item->name, json_text(format("{}:{}:{}", item->method, item->size, digest(item->data))));
    return true;
}

static bool inventory(const struct apk_archive *apk, const struct apk_entry *modules,
                      const struct apk_entry *manifest, struct slice *error) {
    if (manifest && manifest->method)
        return fail(error, TEXT("ExactResources.json must be uncompressed"));
    struct json files = json_object();
    bool own = true;
    EACH (item, *apk) {
        if (slice_is(item->name, "resources.arsc")) {
            if (item->method)
                return fail(error, TEXT("resources.arsc must be stored uncompressed"));
        } else if (slice_starts(item->name, TEXT("res/"))) {
            own &= slice_is(item->name, "res/xml/exact_network.xml")
                   || slice_contains(item->name, TEXT("/exact_app_icon."))
                   || slice_starts(item->name, TEXT("res/raw/exact_sound_"));
        } else {
            continue;
        }
        TRY(apk_resource_record(manifest ? &files : nullptr, item, error));
    }
    if (!manifest)
        return own || fail(error, TEXT("Android library resources require ExactResources.json"));
    if (!modules)
        return fail(error, TEXT("resource inventory without Android providers"));
    struct json declared;
    if (!apk_read_inventory(manifest->data, &declared, error))
        return fail(error, format("ExactResources.json: {}", *error));
    struct json actual = OBJECT({TEXT("modules"), json_text(digest(modules->data))}, {TEXT("files"), files});
    return json_equal(actual, declared) || fail(error, TEXT("compiled Android resources disagree with ExactResources.json"));
}

static bool descriptor(struct json *services, struct slice service, const struct apk_entry *item,
                       struct slice *error) {
    TRY(stored(item, TEXT("zip -0"), error));
    struct slice text = item->data;
    if (!text_is_utf8(text) || !slice_ends(text, TEXT("\n")) || slice_contains(text, TEXT("\0"))
        || slice_contains(service, TEXT("/")) || slice_contains(service, TEXT("\0")))
        return fail(error, format("Invalid service descriptor {}. Rebuild the app.", service));
    struct slice_list names = slice_split(slice_to(text, text.length - 1), TEXT("\n"));
    json_set(services, service, json_texts(names));
    return true;
}

static bool check_service_class(struct slice_set dex, struct slice name, struct slice *error) {
    if (slice_set_has(dex, name))
        return true;
    return fail(error, format("Missing service class {} in Android DEX. Rebuild the app with its providers.", name));
}

bool apk_component_bytes(struct slice hex, struct u8_x32 *out, struct slice *error) {
    struct u8_x32 digest;
    const struct slice invalid = TEXT("Invalid Android component digest");
    if (hex.length != sizeof digest.at * 2)
        return fail(error, invalid);
    for (size_t i = 0; i < sizeof digest.at; i++) {
        int hi = hex_digit(hex.at[i * 2]), lo = hex_digit(hex.at[i * 2 + 1]);
        if (hi < 0 || lo < 0)
            return fail(error, invalid);
        digest.at[i] = (uint8_t)(hi * 16 + lo);
    }
    *out = digest;
    return true;
}

// The DEX marker commits to the raw release and inventory, then to the optional inputs in order.
// Service names sort by UTF-8 bytes, while each descriptor keeps its order of providers.
struct slice apk_release_class(struct slice release, struct slice resources, struct slice_option notices,
                               const struct u8_x32 *components, struct json services, struct slice_option keep) {
    struct sha256 hash = sha256_start();
    sha256_add(&hash, release);
    sha256_add(&hash, TEXT("\0"));
    if (resources.length)
        sha256_add(&hash, resources);
    if (notices.some) {
        struct u8_x32 notices_hash = sha256(notices.value);
        sha256_add(&hash, TEXT("\0"));
        sha256_add(&hash, (struct slice){(const char *)notices_hash.at, sizeof notices_hash.at});
    }
    if (components) {
        sha256_add(&hash, TEXT("\0components\0"));
        sha256_add(&hash, (struct slice){(const char *)components->at, sizeof components->at});
    }
    if (services.object.count) {
        sha256_add(&hash, TEXT("\0services\0"));
        sha256_add(&hash, json_print(services));
    }
    if (keep.some) {
        sha256_add(&hash, TEXT("\0consumer\0"));
        sha256_add(&hash, keep.value);
    }
    struct u8_x32 hash_bytes = sha256_finish(&hash);
    return format("{}{}", keep.some ? TEXT("ExactConsumerRelease_") : TEXT("ExactModuleRelease_"),
                  hex_text(hash_bytes.at, sizeof hash_bytes.at));
}

static bool release_class(const struct apk_expected *expected, const struct apk_entry *release,
                          const struct apk_entry *resources, const struct apk_entry *notices,
                          const struct apk_entry *keep, struct json services, struct slice *error) {
    struct slice wanted = {};
    if (release) {
        struct slice_option text = {.some = notices != nullptr};
        if (notices)
            TRY(apk_extract(notices, &text.value, error));
        struct u8_x32 digest;
        if (expected->components.some)
            TRY(apk_component_bytes(expected->components.value, &digest, error));
        struct slice_option consumer = {keep != nullptr, keep ? keep->data : TEXT("")};
        struct slice marker = apk_release_class(release->data, resources ? resources->data : TEXT(""), text,
                                               expected->components.some ? &digest : nullptr, services, consumer);
        wanted = format("exact.android.app.{}", marker);
    }
    struct slice invalid = TEXT("Android provider DEX disagrees with the module release, manifest components, "
                                "services, resources or ExactNotices.txt. Rebuild the app.");
    EACH (name, expected->dex) {
        if (!slice_starts(*name, TEXT("exact.android.app.ExactModuleRelease_"))
            && !slice_starts(*name, TEXT("exact.android.app.ExactConsumerRelease_")))
            continue;
        if (!slice_equal(*name, wanted))
            return fail(error, invalid);
        wanted = (struct slice){};
    }
    return !wanted.length || fail(error, invalid);
}

static bool require_exports(struct slice name, struct slice_set *exports, struct slice package,
                            struct slice class_name, struct slice_list calls, struct slice *error) {
    EACH (call, calls) {
        struct slice symbol = format("Java_exact_local_{}_{}_{}", package, class_name, *call);
        if (!slice_set_remove(exports, symbol))
            return fail(error, format("{} does not export {}. Rebuild the app.", name, symbol));
    }
    return true;
}

static bool module_libraries(const struct apk_expected *expected, struct slice_set entries, struct slice *error) {
    EACH (id, apk_app_modules(expected->plan)) {
        struct slice slug;
        TRY(apk_module_slug(*id, &slug, error));
        struct slice package = slice_replace(slug, TEXT("-"), TEXT("_"));
        struct slice entry = format(MODULE_PREFIX "{}.so", package);
        bool called = slice_set_has(expected->dex, format("exact.local.{}.RustProvider", package));
        if (called != slice_set_remove(&entries, entry))
            return fail(error, format("{} disagrees with the provider in the DEX. Rebuild the app.", entry));
        if (!called)
            continue;
        const struct slice *dynamic = slice_slice_map_get(expected->needed, entry);
        const struct slice *symbols = slice_slice_map_get(expected->exports, entry);
        if (!dynamic || !symbols)
            return fail(error, format("Missing dynamic section or export list for {}", entry));
        TRY(apk_check_needed(entry, *dynamic, APK_PLATFORM, error));
        struct slice_set exports = {};
        EACH (name, apk_export_names(*symbols))
            slice_set_add(&exports, *name);
        struct slice jni = slice_replace(slug, TEXT("-"), TEXT("_1"));
        TRY(require_exports(entry, &exports, jni, TEXT("RustProvider"),
                            TEXTS(TEXT("open"), TEXT("invoke"), TEXT("cancel"), TEXT("free")), error));
        if (slice_set_has(expected->dex, format("exact.local.{}.RustStream", package)))
            TRY(require_exports(entry, &exports, jni, TEXT("RustStream"),
                                TEXTS(TEXT("open"), TEXT("next"), TEXT("close"), TEXT("free")), error));
        EACH (name, exports) {
            if (slice_starts(*name, TEXT("Java_")) || slice_starts(*name, TEXT("JNI_On")))
                return fail(error, format("{} exports {}, which Android can call without the app's module. "
                                          "Drop the crate or feature that defines it, or add a Kotlin provider "
                                          "in android/", entry, *name));
        }
    }
    if (entries.count)
        return fail(error, format("{} belongs to no module of the app. Rebuild the app.", entries.at[0]));
    return true;
}

static bool native_libraries(const struct apk_expected *expected, struct slice_slice_map approved,
                             struct slice *error) {
    struct slice_set modules = {};
    struct slice_u32_map archives = {};
    for (uint32_t i = 0; i < expected->apk->count; i++) {
        const struct apk_entry *item = &expected->apk->at[i];
        struct slice leaf;
        if (!slice_strip_prefix(item->name, TEXT(NATIVE_DIR), &leaf)
            || slice_in(leaf, "libexact_android.so", "libexact_surface.so"))
            continue;
        if (slice_in(leaf, "libexact_sound.so", "libexact_delivery.so"))
            continue;
        TRY(stored(item, TEXT("zip -0"), error));
        if (slice_starts(item->name, TEXT(MODULE_PREFIX)) && slice_ends(item->name, TEXT(".so")))
            slice_set_add(&modules, item->name);
        else
            slice_u32_map_put(&archives, leaf, i);
    }
    TRY(module_libraries(expected, modules, error));
    EACH (library, archives) {
        const struct apk_entry *item = &expected->apk->at[library->value];
        struct slice hash;
        if (!slice_slice_map_remove(&approved, library->key, &hash) || !slice_equal(hash, digest(item->data)))
            return fail(error, format("{} is not a native library that the app approved. Rebuild the app.", item->name));
        const struct slice *dynamic = slice_slice_map_get(expected->needed, item->name);
        if (!dynamic)
            return fail(error, format("Missing dynamic section for {}", item->name));
        EACH (name, apk_needed(*dynamic)) {
            if (!slice_list_has(APK_PLATFORM, *name) && !slice_u32_map_has(archives, *name))
                return fail(error, format("{} needs {}, which Android does not provide. Select a library that "
                                          "contains it and approve it in app.json android.contributions.",
                                          item->name, *name));
        }
    }
    if (approved.count)
        return fail(error, format(NATIVE_DIR "{} is missing. Rebuild the app with its approved native libraries.",
                                  approved.at[0].key));
    return true;
}

bool apk_resources(const struct apk_expected *expected, struct slice *error) {
    const struct apk_archive *apk = expected->apk;
    const struct apk_entry *release = apk_find(apk, MODULES);
    const struct apk_entry *resources = apk_find(apk, INVENTORY);
    const struct apk_entry *keep = apk_find(apk, KEEP);
    const struct apk_entry *notices = apk_find(apk, NOTICES);
    if (release && (release->method || !release->data.length))
        return fail(error, TEXT("assets/ExactModules.json must be nonempty and stored uncompressed"));
    TRY(inventory(apk, release, resources, error));
    if (notices) {
        if (!release)
            return fail(error, TEXT("assets/ExactNotices.txt without Android providers. Rebuild the app."));
    }
    struct json services = json_object();
    EACH (item, *apk) {
        struct slice service;
        if (slice_strip_prefix(item->name, SERVICES, &service)) {
            TRY(descriptor(&services, service, item, error));
        }
    }
    if (expected->components.some && !release)
        return fail(error, TEXT("Unexpected Android component, protocol filter or exported activity. "
                                "Rebuild with approved libraries."));
    if (services.object.count && !release)
        return fail(error, TEXT("Unexpected service descriptor without Android providers. Remove the service."));
    EACH (row, services.object) {
        TRY(check_service_class(expected->dex, row->key, error));
        EACH (name, row->value.array)
            TRY(check_service_class(expected->dex, name->string, error));
    }
    struct keep_receipt rules = {};
    if (keep) {
        TRY(receipt(keep, &rules, error));
        EACH (name, rules.required)
            if (!slice_set_has(expected->dex, *name))
                return fail(error, format("Consumer rule requires {} in Android DEX. Rebuild with the library's rules.",
                                          *name));
        if (!release)
            return fail(error, TEXT("Unexpected ExactKeep.json without Android providers. Rebuild the app."));
    }
    TRY(native_libraries(expected, rules.libraries, error));
    return release_class(expected, release, resources, notices, keep, services, error);
}
