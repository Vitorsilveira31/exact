// android/tool/src/native_views/{push,webkit,scanner,maps}.rs
#include "apk-provider-schema.h"
#include "apk-modules.h"
#include "apk-resources.h"
#include "apk-stage.h"
#include "apk-stage-libraries.h"
#include "../base/file.h"

#define WEBKIT_PACKAGE TEXT("@exact/webview")

static const char webkit_build[] = {
#embed "../../../android/hybrid/webkit/build.gradle"
};
static const char webkit_settings[] = {
#embed "../../../android/hybrid/webkit/settings.gradle"
};
static const char webkit_lock[] = {
#embed "../../../android/hybrid/webkit/gradle.lockfile"
};
static const char webkit_metadata[] = {
#embed "../../../android/hybrid/webkit/gradle/verification-metadata.xml"
};
static const char push_source[] = {
#embed "../../../modules/packages/notifications/android/PushProvider.kt"
};
static const char push_manifest[] = {
#embed "../../../modules/packages/notifications/android/push/AndroidManifest.xml"
};
static const char push_build[] = {
#embed "../../../modules/packages/notifications/android/push/build.gradle"
};
static const char push_settings[] = {
#embed "../../../modules/packages/notifications/android/push/settings.gradle"
};
static const char push_lock[] = {
#embed "../../../modules/packages/notifications/android/push/gradle.lockfile"
};
static const char push_metadata[] = {
#embed "../../../modules/packages/notifications/android/push/gradle/verification-metadata.xml"
};
static const char scanner_formats[] = {
#embed "../../../modules/packages/barcode-scanner/android/Formats.kt"
};
static const char scanner_source[] = {
#embed "../../../modules/packages/barcode-scanner/android/BarcodeScanner.kt"
};
static const char scanner_camera[] = {
#embed "../../../modules/packages/barcode-scanner/android/Camera.kt"
};
static const char scanner_codes[] = {
#embed "../../../modules/packages/barcode-scanner/android/Codes.kt"
};
static const char scanner_sightings[] = {
#embed "../../../modules/packages/barcode-scanner/android/Sightings.kt"
};
static const char scanner_build[] = {
#embed "../../../modules/packages/barcode-scanner/android/zxing/build.gradle"
};
static const char scanner_settings[] = {
#embed "../../../modules/packages/barcode-scanner/android/zxing/settings.gradle"
};
static const char scanner_lock[] = {
#embed "../../../modules/packages/barcode-scanner/android/zxing/gradle.lockfile"
};
static const char scanner_metadata[] = {
#embed "../../../modules/packages/barcode-scanner/android/zxing/gradle/verification-metadata.xml"
};
static const char scanner_manifest[] = {
#embed "../../../modules/packages/barcode-scanner/android/zxing/AndroidManifest.xml"
};
static const char maps_provider[] = {
#embed "../../../modules/packages/maps/android/MapProvider.kt"
};
static const char maps_layers[] = {
#embed "../../../modules/packages/maps/android/MapLayers.kt"
};
static const char maps_points[] = {
#embed "../../../modules/packages/maps/android/MapPoints.kt"
};
static const char maps_build[] = {
#embed "../../../modules/packages/maps/android/maplibre/build.gradle"
};
static const char maps_settings[] = {
#embed "../../../modules/packages/maps/android/maplibre/settings.gradle"
};
static const char maps_lock[] = {
#embed "../../../modules/packages/maps/android/maplibre/gradle.lockfile"
};
static const char maps_metadata[] = {
#embed "../../../modules/packages/maps/android/maplibre/gradle/verification-metadata.xml"
};
static const char maps_manifest[] = {
#embed "../../../modules/packages/maps/android/maplibre/AndroidManifest.xml"
};

struct slice apk_push_source(void) {
    return APK_SOURCE(push_source);
}

struct slice_list apk_scanner_sources(bool views) {
    if (!views)
        return TEXTS(APK_SOURCE(scanner_formats));
    return TEXTS(APK_SOURCE(scanner_formats), APK_SOURCE(scanner_source), APK_SOURCE(scanner_camera),
                 APK_SOURCE(scanner_codes), APK_SOURCE(scanner_sightings));
}

struct slice_list apk_maps_sources(enum level level) {
    struct slice_list files = TEXTS(APK_SOURCE(maps_provider), APK_SOURCE(maps_layers), APK_SOURCE(maps_points));
    files.count = apk_map_source_count(level);
    return files;
}

static struct slice_option push_provider(const struct plan *plan) {
    EACH (row, plan->modules) {
        if (!slice_starts(plan_str(plan, row->request), TEXT("schema:push:")))
            continue;
        struct slice package = plan_str(plan, row->package);
        if (slice_equal(local_provider_interface(package), NOTIFICATIONS))
            return (struct slice_option){true, package};
    }
    return (struct slice_option){};
}

bool apk_push_used(const struct plan *plan) {
    return push_provider(plan).some;
}

static bool places(const struct plan *plan, struct slice package) {
    EACH (row, plan->views)
        if (slice_equal(plan_str(plan, row->package), package))
            return true;
    return false;
}

// The linked archives and the provider digest must use the same project inputs.
static struct slice_slice_pair_list project(struct slice build, struct slice settings,
                                           struct slice lock, struct slice metadata) {
    struct slice_slice_pair_list files = {};
    PUSH(&files, {TEXT("build.gradle"), build});
    PUSH(&files, {TEXT("settings.gradle"), settings});
    PUSH(&files, {TEXT("gradle.lockfile"), lock});
    PUSH(&files, {TEXT("gradle/verification-metadata.xml"), metadata});
    return files;
}

bool apk_stage_link_providers(struct apk_stage_context *s, struct slice *error) {
    if (s->pushes) {
        struct slice_slice_pair native = {TEXT("androidx.datastore:datastore-core-android:1.1.7"),
                                          TEXT("jni/arm64-v8a/libdatastore_shared_counter.so")};
        struct slice_slice_pair_list files = project(APK_SOURCE(push_build), APK_SOURCE(push_settings),
                                                     APK_SOURCE(push_lock), APK_SOURCE(push_metadata));
        TRY(apk_stage_link_package(s->libs, NOTIFICATIONS, files, APK_SOURCE(push_manifest),
                                   &native, s->dir, s->min_sdk, error));
    }
    if (s->tabs) {
        struct slice_slice_pair_list files = project(APK_SOURCE(webkit_build), APK_SOURCE(webkit_settings),
                                                     APK_SOURCE(webkit_lock), APK_SOURCE(webkit_metadata));
        TRY(apk_stage_link_package(s->libs, WEBKIT_PACKAGE, files, TEXT("<manifest/>"),
                                   nullptr, s->dir, s->min_sdk, error));
    }
    if (places(s->plan, SCANNER_PROVIDER)) {
        struct slice_slice_pair_list files = project(APK_SOURCE(scanner_build), APK_SOURCE(scanner_settings),
                                                     APK_SOURCE(scanner_lock), APK_SOURCE(scanner_metadata));
        TRY(apk_stage_link_package(s->libs, SCANNER_PACKAGE_ID, files, APK_SOURCE(scanner_manifest),
                                   nullptr, s->dir, s->min_sdk, error));
    }
    if (places(s->plan, MAPS_PROVIDER)) {
        struct slice_slice_pair native = {TEXT("org.maplibre.gl:android-sdk-opengl:13.6.1"),
                                          TEXT("jni/arm64-v8a/libmaplibre.so")};
        struct slice_slice_pair_list files = project(APK_SOURCE(maps_build), APK_SOURCE(maps_settings),
                                                     APK_SOURCE(maps_lock), APK_SOURCE(maps_metadata));
        TRY(apk_stage_link_package(s->libs, MAPS_PACKAGE_ID, files, APK_SOURCE(maps_manifest),
                                   &native, s->dir, s->min_sdk, error));
    }
    return true;
}

struct slice_set apk_recorded(const struct plan *plan) {
    struct slice_set ids = apk_app_modules(plan);
    if (apk_push_used(plan))
        slice_set_add(&ids, NOTIFICATIONS);
    if (select_frame_tabs(plan))
        slice_set_add(&ids, WEBKIT_PACKAGE);
    if (places(plan, SCANNER_PROVIDER))
        slice_set_add(&ids, SCANNER_PACKAGE_ID);
    if (places(plan, MAPS_PROVIDER))
        slice_set_add(&ids, MAPS_PACKAGE_ID);
    return ids;
}

bool apk_map_style(struct slice app, struct slice *out, struct slice *error) {
    struct json manifest;
    TRY(apk_module_manifest(app, &manifest, error));
    struct json config = json_member(&manifest, TEXT("config"));
    struct json maps = json_member(&config, MAPS_PACKAGE_ID);
    struct json style = json_member(&maps, TEXT("styleUrl"));
    struct slice url = {};
    json_is_text(&style, &url);
    if (slice_starts(url, TEXT("https://")) && url.length > TEXT("https://").length) {
        *out = url;
        return true;
    }
    bool plain = slice_starts(url, TEXT("assets/"));
    EACH (part, slice_split(url, TEXT("/")))
        if (slice_in(*part, "", ".", ".."))
            plain = false;
    if (!plain || !path_is_file(path_join(app, url))) {
        *error = format("`styleUrl` of {} is {:?}. On Android, write the whole https:// address of the style, "
                        "or a file under assets/ without `..` in its path.", MAPS_PACKAGE_ID, url);
        return false;
    }
    TRY(apk_map_packed(&manifest, url, error));
    *out = format("asset://app_{}", url);
    return true;
}

bool apk_map_packed(const struct json *manifest, struct slice file, struct slice *error) {
    struct json assets = json_member(manifest, TEXT("assets"));
    struct json_list *names = json_is_array(&assets);
    if (names) {
        EACH (name, *names) {
            struct slice path;
            if (!json_is_text(name, &path))
                continue;
            while (path.length && path.at[path.length - 1] == '/')
                path.length--;
            if (path_starts_with(file, path))
                return true;
        }
    }
    *error = format("Add {:?} to `assets` in app.json. The app takes the files of its map with it only then.", file);
    return false;
}

// Each input contributes its 32-byte digest, in package order.
static void record_provider(struct module_schema_list *schemas, struct slice_slice_map *digests,
                            struct module_schema schema, struct slice_list inputs) {
    struct sha256 hash = sha256_start();
    EACH (bytes, inputs) {
        struct u8_x32 digest = sha256(*bytes);
        sha256_add(&hash, (struct slice){(const char *)digest.at, sizeof digest.at});
    }
    struct u8_x32 digest = sha256_finish(&hash);
    slice_slice_map_put(digests, schema.package_id, hex_text(digest.at, sizeof digest.at));
    PUSH(schemas, schema);
}

bool apk_linked_providers(struct slice app, const struct plan *plan, struct module_schema_list *schemas,
                          struct slice_slice_map *digests, struct slice *error) {
    struct slice_option push = push_provider(plan);
    if (push.some) {
        struct module_schema schema;
        TRY(apk_reminders(plan, push.value, &schema, error));
        struct slice settings;
        struct file_error failure;
        if (!file_read_text(path_join(app, TEXT("google-services.json")), &settings, &failure)) {
            *error = format("google-services.json: {}", failure.text);
            return false;
        }
        record_provider(schemas, digests, schema,
                        TEXTS(apk_push_source(), APK_SOURCE(push_manifest), settings,
                              APK_SOURCE(push_build), APK_SOURCE(push_settings), APK_SOURCE(push_lock),
                              APK_SOURCE(push_metadata)));
    }
    if (select_frame_tabs(plan)) {
        struct module_schema schema = {.package_id = WEBKIT_PACKAGE, .kind = MODULES_MODULE_KIND_FIRST_PARTY};
        record_provider(schemas, digests, schema,
                        TEXTS(APK_SOURCE(webkit_build), APK_SOURCE(webkit_settings),
                              APK_SOURCE(webkit_lock), APK_SOURCE(webkit_metadata)));
    }
    if (places(plan, SCANNER_PROVIDER)) {
        struct module_schema schema;
        TRY(apk_scanner(plan, &schema, error));
        struct slice_list files = apk_scanner_sources(true);
        EXTEND(&files, TEXTS(APK_SOURCE(scanner_build), APK_SOURCE(scanner_settings), APK_SOURCE(scanner_lock),
                             APK_SOURCE(scanner_metadata), APK_SOURCE(scanner_manifest)));
        record_provider(schemas, digests, schema, files);
    }
    if (places(plan, MAPS_PROVIDER)) {
        struct slice style;
        TRY(apk_map_style(app, &style, error));
        enum level level = level_of(plan);
        struct module_schema schema;
        TRY(apk_map_schema(level, &schema, error));
        struct slice_list files = apk_maps_sources(level);
        EXTEND(&files, TEXTS(APK_SOURCE(maps_build), APK_SOURCE(maps_settings), APK_SOURCE(maps_lock),
                             APK_SOURCE(maps_metadata), APK_SOURCE(maps_manifest), style));
        record_provider(schemas, digests, schema, files);
    }
    return true;
}
