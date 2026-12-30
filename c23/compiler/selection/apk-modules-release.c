// modules/schema/src/local/release.rs and android/tool/src/native_views/push.rs
#include "apk-modules.h"
#include "apk-implementation.h"
#include "apk-providers.h"
#include "apk-resources.h"
#include "apk-surface.h"
#include "../base/file.h"

bool apk_module_manifest(struct slice app, struct json *out, struct slice *error) {
    struct slice path = path_join(app, TEXT("app.json"));
    struct file_information info;
    struct file_error failure;
    if (!file_link_status(path, &info, &failure)) {
        if (failure.kind == FILE_NOT_FOUND) {
            *out = json_null();
            return true;
        }
        *error = failure.text;
        return false;
    }
    TRY(local_child(app, TEXT("app.json"), &path, error));
    struct u8_list bytes;
    if (!file_read(path, &bytes, &failure)) {
        *error = failure.text;
        return false;
    }
    return json_parse(text_of_bytes(bytes), out, error);
}

static struct json sorted_texts(struct slice_slice_map map) {
    struct json out = json_object();
    EACH (pair, map)
        apk_field(&out, pair->key, json_text(pair->value));
    return out;
}

bool apk_release_record(struct slice app, const struct plan *plan, struct slice_option *record,
                        struct slice *error) {
    struct module_schema_list schemas = {};
    struct slice_slice_map digests = {};
    TRY(apk_linked_providers(app, plan, &schemas, &digests, error));
    struct slice_set locals = apk_app_modules(plan);
    if (!locals.count && !schemas.count) {
        *record = (struct slice_option){};
        return true;
    }
    struct json manifest;
    TRY(apk_module_manifest(app, &manifest, error));
    struct json identity = json_member(&manifest, TEXT("app"));
    struct json id = json_member(&identity, TEXT("id"));
    if (id.kind != JSON_STRING)
        id = json_member(&manifest, TEXT("id"));
    if (id.kind != JSON_STRING) {
        *error = TEXT("set app.id in app.json; a release record needs it");
        return false;
    }
    struct file_error failure;
    struct slice root;
    if (!path_canonical(app, &root, &failure)) {
        *error = failure.text;
        return false;
    }
    struct slice_slice_map routes;
    TRY(apk_protocol_routes(&manifest, &routes, error));
    EACH (package, locals) {
        struct module_schema schema;
        struct slice digest;
        TRY(apk_implementation(root, *package, plan, &schema, &digest, error));
        slice_slice_map_put(&digests, *package, digest);
        PUSH(&schemas, schema);
    }
    struct json release;
    TRY(mobile_record(MODULES_TARGET_ANDROID, id.string, &manifest, schemas, locals, digests,
                      (struct slice_slice_map){}, routes, &release, error));
    *record = (struct slice_option){true, json_print_pretty(release)};
    return true;
}

bool mobile_record(enum modules_target target, struct slice app_id, const struct json *manifest,
                   struct module_schema_list schemas, struct slice_set locals, struct slice_slice_map digests,
                   struct slice_slice_map pins, struct slice_slice_map routes, struct json *release,
                   struct slice *error) {
    struct json surface, grants;
    bool process_run = false;
    TRY(mobile_closure(target, app_id, manifest, schemas, locals, &surface, &grants, &process_run, error));
    *release = json_object();
    apk_field(release, TEXT("target"), json_text(modules_target_as_str(target)));
    apk_field(release, TEXT("surface"), surface);
    apk_field(release, TEXT("grants"), grants);
    apk_field(release, TEXT("implementations"), sorted_texts(digests));
    if (process_run) {
        struct slice_set programs = {};
        EACH (name, local_programs(manifest))
            slice_set_add(&programs, *name);
        if (programs.count)
            apk_field(release, TEXT("programs"),
                      json_texts((struct slice_list){programs.at, programs.count, programs.room}));
    }
    if (pins.count)
        apk_field(release, TEXT("swift_pins"), sorted_texts(pins));
    if (routes.count)
        apk_field(release, TEXT("protocol_routes"), sorted_texts(routes));
    return true;
}
