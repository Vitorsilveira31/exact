// android/tool/src/hybrid_verify.rs and modules/schema/src/local/release.rs
#include "apk-modules.h"
#include "apk-providers.h"
#include "apk.h"
#include "../modules/schema-wire.h"

#define MODULES "assets/ExactModules.json"

struct surface_symbol {
    struct slice package_id, provider, slice, symbol_kind;
    struct slice_list view_commands;
    struct slice symbol_name, target_schema_digest;
};

struct release_surface {
    uint8_t artifact_kind;
    struct slice artifact_id;
    ARRAY(struct surface_symbol) entries;
    struct slice surface_digest;
};

struct module_release {
    enum modules_target target;
    struct release_surface surface;
    struct grant_spec_list grants;
    struct slice_slice_map implementations;
    struct slice_list programs;
    struct slice_slice_map swift_pins, protocol_routes;
    bool background_audio;
    struct slice_json_map info_keys;
};

#define APK_FIELD(row, key, wire) {.name = #key, .at = offsetof(struct row, key), .type = &wire}
#define APK_DEFAULT(row, key, wire) {.name = #key, .at = offsetof(struct row, key), .type = &wire, .zero = true}
#define APK_FIELDS(list) .fields = list, .count = sizeof list / sizeof *list
#define APK_CASE(key, value) {.name = key, .shape = SERDE_EMPTY, .kind = value}
#define APK_CASES(list) .variants = list, .count = sizeof list / sizeof *list

static const struct serde_variant targets[] = {
    APK_CASE("ios", MODULES_TARGET_IOS),         APK_CASE("macos", MODULES_TARGET_MACOS),
    APK_CASE("tvos", MODULES_TARGET_TVOS),       APK_CASE("android", MODULES_TARGET_ANDROID),
    APK_CASE("web", MODULES_TARGET_WEB),         APK_CASE("linux", MODULES_TARGET_LINUX),
    APK_CASE("windows", MODULES_TARGET_WINDOWS),
};
static const struct serde_type target = {
    .kind = SERDE_ENUM, .kind_size = sizeof(enum modules_target), .name = "Target", APK_CASES(targets)};
static const struct serde_variant artifact_kinds[] = {
    APK_CASE("embed-framework", 0), APK_CASE("extension", 1), APK_CASE("main-executable", 2)};
static const struct serde_type artifact = {
    .kind = SERDE_ENUM, .kind_size = sizeof(uint8_t), .name = "ArtifactKind", APK_CASES(artifact_kinds)};
static const struct serde_type names = {
    .kind = SERDE_LIST, .size = sizeof(struct slice_list), .step = sizeof(struct slice), .of = &serde_text};
static const struct serde_type strings = {
    .kind = SERDE_MAP, .size = sizeof(struct slice_slice_map), .step = sizeof(struct slice_slice_map_entry),
    .at = offsetof(struct slice_slice_map_entry, value), .key = &serde_text, .of = &serde_text, .by = slice_order};
static const struct serde_type values = {
    .kind = SERDE_MAP, .size = sizeof(struct slice_json_map), .step = sizeof(struct slice_json_map_entry),
    .at = offsetof(struct slice_json_map_entry, value), .key = &serde_text, .of = &serde_json, .by = slice_order};

static const struct serde_field symbol_fields[] = {
    APK_FIELD(surface_symbol, package_id, serde_text),
    APK_FIELD(surface_symbol, provider, serde_text),
    APK_FIELD(surface_symbol, slice, serde_text),
    APK_FIELD(surface_symbol, symbol_kind, serde_text),
    APK_DEFAULT(surface_symbol, view_commands, names),
    APK_FIELD(surface_symbol, symbol_name, serde_text),
    APK_FIELD(surface_symbol, target_schema_digest, serde_text),
};
static const struct serde_type symbol = {
    .kind = SERDE_STRUCT, .name = "SurfaceEntry", .size = sizeof(struct surface_symbol), APK_FIELDS(symbol_fields)};
static const struct serde_type entries = {
    .kind = SERDE_LIST, .step = sizeof(struct surface_symbol), .of = &symbol};
static const struct serde_field surface_fields[] = {
    APK_FIELD(release_surface, artifact_kind, artifact),
    APK_FIELD(release_surface, artifact_id, serde_text),
    APK_FIELD(release_surface, entries, entries),
    APK_FIELD(release_surface, surface_digest, serde_text),
};
static const struct serde_type surface = {
    .kind = SERDE_STRUCT, .name = "ArtifactSurfaceSet", .size = sizeof(struct release_surface), APK_FIELDS(surface_fields)};
static const struct serde_field release_fields[] = {
    APK_FIELD(module_release, target, target),
    APK_FIELD(module_release, surface, surface),
    APK_FIELD(module_release, grants, module_wire_grants),
    APK_FIELD(module_release, implementations, strings),
    APK_DEFAULT(module_release, programs, names),
    APK_DEFAULT(module_release, swift_pins, strings),
    APK_DEFAULT(module_release, protocol_routes, strings),
    APK_DEFAULT(module_release, background_audio, serde_bool),
    APK_DEFAULT(module_release, info_keys, values),
};
static const struct serde_type release_wire = {
    .kind = SERDE_STRUCT, .name = "Release", .size = sizeof(struct module_release),
    .deny_unknown = true, APK_FIELDS(release_fields)};

static bool same_packages(struct slice_slice_map implementations, struct slice_set recorded) {
    if (!recorded.count || implementations.count != recorded.count)
        return false;
    for (uint32_t i = 0; i < recorded.count; ++i)
        if (!slice_equal(implementations.at[i].key, recorded.at[i]))
            return false;
    return true;
}

bool apk_modules(const struct apk_options *options, struct apk_expected *expected, struct slice *error) {
    const struct apk_entry *entry = apk_find(expected->apk, TEXT(MODULES));
    const struct plan *plan = expected->plan;
    struct slice_set recorded = apk_recorded(plan);
    struct slice_slice_map routes = {};
    bool calls = false, views = false;
    if (entry) {
        if (entry->method || !entry->data.length) {
            *error = TEXT(MODULES " must be nonempty and stored uncompressed");
            return false;
        }
        struct module_release release;
        struct slice why;
        if (!serde_read_bytes(&release_wire, entry->data, &release, &why)) {
            *error = format(MODULES ": {}", why);
            return false;
        }
        EACH (item, release.surface.entries) {
            if (slice_in(item->symbol_kind, "operation", "published-value", "stream")) {
                calls = true;
            } else if (slice_is(item->symbol_kind, "view")) {
                views = true;
                calls |= item->view_commands.count != 0;
            } else {
                *error = TEXT("unsupported symbol in " MODULES);
                return false;
            }
        }
        if (!same_packages(release.implementations, recorded) || release.target != MODULES_TARGET_ANDROID) {
            *error = TEXT(MODULES " disagrees with the linked Android providers");
            return false;
        }
        if (options->app_dir.length) {
            struct slice_option current;
            TRY(apk_release_record(options->app_dir, plan, &current, error));
            if (!current.some || !slice_equal(current.value, entry->data)) {
                *error = TEXT(MODULES " disagrees with current Android provider inputs");
                return false;
            }
        }
        routes = release.protocol_routes;
    } else if (recorded.count) {
        *error = TEXT("missing " MODULES " for app-owned providers");
        return false;
    } else if (options->app_dir.length) {
        struct json manifest;
        TRY(apk_module_manifest(options->app_dir, &manifest, error));
        TRY(apk_protocol_routes(&manifest, &routes, error));
    }
    TRY(apk_validate_protocol(plan, routes, &expected->document, error));
    expected->local_calls = calls;
    expected->local_views = views;
    expected->pushes = apk_push_used(plan);
    expected->protocol_routes = routes;
    expected->routes = routes.count != 0;
    return true;
}
