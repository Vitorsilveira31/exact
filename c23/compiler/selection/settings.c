// android/tool/src/hybrid_verify.rs and hybrid_verify/version.rs
#include "assets.h"
#include "../base/file.h"
#include "../base/outside.h"

bool android_manifest(struct slice app, struct manifest *out, struct slice *error) {
    if (!path_is_directory(app)) {
        *error = format("--app-dir {} does not exist or is not a directory", app);
        return false;
    }
    struct slice path = path_join(app, TEXT("app.json"));
    struct file_information info;
    struct file_error failure;
    // A dangling link is a broken manifest. Only an absent entry permits the defaults.
    if ((file_link_status(path, &info, &failure) || failure.kind != FILE_NOT_FOUND) && !path_is_file(path)) {
        *error = format("read {}: expected a regular file", path);
        return false;
    }
    return manifest_read(app, out, error);
}

static bool hybrid_package(const struct json *root, const struct json *app, const struct json *android,
                           struct slice *out, struct slice *error) {
    struct json id = json_member(android, TEXT("applicationId"));
    if (id.kind == JSON_STRING) {
        *out = id.string;
        return true;
    }
    id = json_member(app, TEXT("id"));
    if (id.kind != JSON_STRING)
        id = json_member(root, TEXT("id"));
    if (id.kind != JSON_STRING) {
        *out = TEXT("org.exact.app");
        return true;
    }
    return android_package(id.string, out, error);
}

bool android_package(struct slice raw, struct slice *out, struct slice *error) {
    struct slice folded = slice_replace(slice_trim(raw), TEXT("-"), TEXT("_"));
    bool valid = slice_contains(folded, TEXT("."));
    for (uint32_t i = 0; i < folded.length && valid; i++) {
        unsigned char ch = folded.at[i];
        valid = is_ascii_alphanumeric(ch) || ch == '.' || ch == '_';
    }
    if (!valid) {
        *error = format("invalid Android package identifier {:?}", raw);
        return false;
    }
    *out = folded;
    return true;
}

static bool override(struct slice key, struct slice_option *out, struct slice *error) {
    *out = environment(key);
    if (out->some && !text_is_utf8(out->value)) {
        *error = format("Set {} to a UTF-8 string.", key);
        return false;
    }
    return true;
}

static bool matches_pattern(struct slice pointer, struct slice value) {
    const struct json *rule = schema_resolve(pointer);
    struct regex *pattern;
    struct slice error;
    if (!rule || rule->kind != JSON_STRING)
        panic(format("Missing app schema pattern {}", pointer));
    if (!regex_new(rule->string, &pattern, &error))
        panic(error);
    return regex_is_match(pattern, value);
}

static struct slice_option field(const struct json *object, struct slice key) {
    struct json value = json_member(object, key);
    if (value.kind == JSON_STRING)
        return (struct slice_option){true, value.string};
    return (struct slice_option){};
}

static bool apk_version(const struct json *app, const struct json *android, struct slice *code,
                        struct slice *name, struct slice *error) {
    struct slice_option version, build;
    TRY(override(TEXT("EXACT_VERSION"), &version, error));
    TRY(override(TEXT("EXACT_BUILD_NUMBER"), &build, error));
    if (version.some && !matches_pattern(TEXT("/properties/app/properties/version/pattern"), version.value)) {
        *error = TEXT("Set EXACT_VERSION to a numeric version with one to three parts.");
        return false;
    }
    if (!version.some)
        version = field(app, TEXT("version"));
    if (!build.some)
        build = field(android, TEXT("buildNumber"));
    if (!build.some)
        build = field(app, TEXT("buildNumber"));
    if (!build.some && version.some)
        build = (struct slice_option){true, TEXT("1")};
    if (build.some
        && !matches_pattern(TEXT("/properties/host/properties/android/properties/buildNumber/pattern"),
                            build.value)) {
        *error =
            TEXT("Set EXACT_BUILD_NUMBER, host.android.buildNumber or app.buildNumber to a decimal string "
                 "from 1 to 2100000000 without leading zeros.");
        return false;
    }
    *code = build.some ? build.value : TEXT("");
    *name = version.some ? version.value : TEXT("");
    return true;
}

bool android_identity(const struct manifest *manifest, bool play, struct slice *package,
                      struct slice *code, struct slice *version, struct slice *error) {
    struct json identity = json_member(&manifest->json, TEXT("app"));
    struct json host = json_member(&manifest->json, TEXT("host"));
    struct json android = json_member(&host, TEXT("android"));
    TRY(hybrid_package(&manifest->json, &identity, &android, package, error));
    return play || apk_version(&identity, &android, code, version, error);
}

bool android_settings(struct slice app, bool play, struct slice *out, struct slice *error) {
    struct manifest manifest;
    TRY(android_manifest(app, &manifest, error));
    struct slice package, code = TEXT(""), version = TEXT("");
    TRY(android_identity(&manifest, play, &package, &code, &version, error));
    // Only the final field may contain colons or line breaks.
    struct slice label = manifest.declared ? manifest.name : TEXT("Exact");
    *out = format("{}:{}:{}:{}", package, code, version, label);
    return true;
}
