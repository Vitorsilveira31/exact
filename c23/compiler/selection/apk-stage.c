// android/tool/src/native_views.rs (LLP 1172.008.003 D2–D3)
#include "apk-stage.h"
#include "apk-providers.h"
#include "apk-resources.h"
#include "apk-stage-activity.h"
#include "apk-stage-libraries.h"
#include "apk-stage-packages.h"
#include "apk-stage-record.h"
#include "apk-stage-source.h"
#include "../base/command.h"
#include "../driver/manifest/minimum.h"

static bool refuse(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static struct slice tabs_query(struct slice manifest) {
    struct slice query =
        TEXT("<queries>\n"
             "        <intent><action android:name=\"android.support.customtabs.action.CustomTabsService\" /></intent>\n"
             "        <intent>\n"
             "            <action android:name=\"android.intent.action.VIEW\" />\n"
             "            <data android:scheme=\"https\" />\n"
             "        </intent>\n"
             "        <intent>\n"
             "            <action android:name=\"android.intent.action.VIEW\" />\n"
             "            <data android:scheme=\"http\" />\n"
             "        </intent>\n"
             "    </queries>\n    <application");
    manifest = slice_replace_first(manifest, TEXT("<application"), query);
    return slice_replace_first(manifest, TEXT("</queries><queries>"), TEXT(""));
}

static bool providers(struct apk_stage_context *s, bool views, bool local, bool owned,
                      struct slice *error) {
    struct apk_stage_libraries libraries = {};
    s->libs = &libraries;
    if (plan_account_call(s->plan).some) {
        s->sources++;
        TRY(apk_stage_account(s, error));
    }
    if (owned)
        TRY(apk_stage_libraries_init(s->libs, s->app, s->routes, error));
    s->libs->min_sdk = s->min_sdk;
    EACH (row, s->packages) {
        struct slice id = row->value;
        if (!slice_starts(id, TEXT("local/")))
            continue;
        uint32_t idx = (uint32_t)(row - s->packages.at);
        if (slice_starts(local_provider_interface(id), TEXT("local/")))
            TRY(apk_stage_local(s, idx, row->key, id, error));
        else
            TRY(apk_stage_package(s, id, idx, error));
    }
    TRY(apk_stage_link_providers(s, error));
    struct slice playback;
    if (select_manifest(s->plan, TEXT("--has-background-playback"), path_join(s->app, TEXT("app.json")),
                        &playback, error) != QUERY_OK)
        return false;
    struct slice manifest;
    struct slice_option package = {};
    s->libs->camera = s->camera;
    s->libs->folds = s->folds;
    TRY(apk_stage_publish(s->libs, s->dir, s->permissions, slice_is(playback, "1"),
                          &manifest, &package, error));
    TRY(apk_stage_entries(s, views, local, error));
    if (package.some)
        manifest = slice_replace(manifest, TEXT("${applicationId}"), package.value);
    if (s->custom_tabs)
        manifest = tabs_query(manifest);
    TRY(apk_stage_activity_finish(s, &manifest, error));
    TRY(apk_stage_channels(s->dir, error));
    TRY(apk_stage_write(s->dir, TEXT("AndroidManifest.xml"), manifest, error));
    return apk_stage_record(s->app, s->plan, s->dir, s->libs, package.some, error);
}

// Only publish the complete directory. The stage must not become one of the app's own inputs.
static bool stage(struct apk_stage_context *s, struct slice destination, struct slice *error) {
    bool local = false, owned = false, views = false;
    s->packages = apk_package_extensions(s->plan);
    EACH (row, s->packages) {
        if (slice_equal(row->value, BROWSER_PACKAGE_ID))
            return refuse(error, format("Use openBrowser from {} in a standalone app without collections.",
                                        BROWSER_PACKAGE_ID));
        local |= slice_starts(row->value, TEXT("local/"));
        owned |= slice_starts(local_provider_interface(row->value), TEXT("local/"));
    }
    EACH (node, s->plan->nodes)
        views |= node->node_type == GENERATED_NODE_TYPE_NATIVE_VIEW;
    s->folds = android_window_extensions(s->plan);
    s->picture = select_video_picture(s->plan);
    s->tabs = select_frame_tabs(s->plan);
    s->pushes = apk_push_used(s->plan);
    TRY(apk_stage_activity_prepare(s, error));
    if (!plan_account_call(s->plan).some && !views && !local && !s->routes.count
        && !s->needs_activity && !s->tabs)
        return true;
    struct slice_option directory = path_parent(destination);
    if (!directory.some)
        return refuse(error, TEXT("missing staging parent"));
    struct slice parent;
    struct file_error io;
    if (!path_canonical(directory.value, &parent, &io))
        return refuse(error, io.text);
    struct file_information status;
    if (path_starts_with(parent, s->app) || file_link_status(destination, &status, nullptr))
        return refuse(error, TEXT("Android staging requires a fresh directory outside the app"));
    if (!temporary_directory_new((struct temporary_options){.directory = parent}, &s->dir, &io))
        return refuse(error, io.text);
    bool ok = providers(s, views, local, owned, error);
    s->libs = nullptr;
    if (ok && file_rename(s->dir, destination, &io))
        return true;
    directory_remove_all(s->dir, nullptr);
    if (ok)
        *error = format("cannot publish Android sources: {}", io.text);
    return false;
}

bool apk_stage(int argc, char **argv, struct slice *error) {
    if (argc != 3 && argc != 4)
        return refuse(error, TEXT("stage-native-views <plan> <app-dir> <out-dir> [module]"));
    struct plan plan;
    struct u8_list bytes;
    TRY(selection_read(slice_of(argv[0]), &plan, &bytes, error));
    struct file_error io;
    if (argc == 4) {
        struct slice file = slice_of(argv[3]);
        struct u8_list module;
        if (!file_read(file, &module, &io))
            return refuse(error, format("read {}: {}", file, io.text));
        if (queries_has_app_sources(&plan))
            return refuse(error, TEXT("The Android network policy requires app bytecode grant inspection"));
    }
    struct apk_stage_context s = {.plan = &plan};
    if (!path_canonical(slice_of(argv[1]), &s.app, &io))
        return refuse(error, io.text);
    struct manifest manifest;
    TRY(android_manifest(s.app, &manifest, error));
    s.config = manifest.json;
    struct json worlds = json_member(&s.config, TEXT("worlds"));
    bool world = worlds.kind == JSON_OBJECT && worlds.object.count;
    TRY(manifest_android_minimum(&s.config, world, android_ndk_limit(&s.config), &s.min_sdk, error));
    TRY(stage(&s, slice_of(argv[2]), error));
    struct builder output = {};
    put_format(&output, "staged_native_views={}\nmin_sdk={}\n", s.sources, s.min_sdk);
    android_stage_flags(&plan, &output);
    print(built(&output));
    return true;
}
