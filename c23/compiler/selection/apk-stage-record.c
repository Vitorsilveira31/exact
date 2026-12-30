// android/tool/src/native_views.rs and native_views/libraries.rs
#include "apk-stage-record.h"
#include "apk-modules.h"
#include "apk-resources.h"
#include "apk-stage-approvals.h"
#include "apk-stage-libraries.h"
#include "apk-stage-resources.h"

static struct slice release_source(struct slice marker, struct bundle_contribution_list selected) {
    struct slice_list services = {};
    EACH (item, selected) {
        if (item->kind != BUNDLE_CONTRIBUTION_ANDROID_COMPONENT || !apk_stage_module_service(&item->android_component))
            continue;
        struct slice name = slice_replace(item->android_component.name, TEXT("$"), TEXT("."));
        PUSH(&services, format("`{}`()", slice_replace(name, TEXT("."), TEXT("`.`"))));
    }
    struct builder source = {};
    put_format(&source, "package exact.android.app\n\ninternal class {}", marker);
    if (services.count)
        put_format(&source, " {{\n    fun services() = listOf<android.app.Service>({})\n}}",
                   slice_join(services, TEXT(", ")));
    put(&source, TEXT("\n"));
    return built(&source);
}

bool apk_stage_record(struct slice app, const struct plan *plan, struct slice dir, struct apk_stage_libraries *libs,
                      bool components, struct slice *error) {
    struct slice_option release;
    TRY(apk_release_record(app, plan, &release, error));
    if (!release.some)
        return true;
    struct slice inventory = {};
    struct u8_x32 digest;
    TRY(apk_stage_resources(dir, libs->resources, release.value, components, &inventory, &digest, error));
    struct slice text = built(&libs->notices);
    if (text.length)
        TRY(apk_stage_write(dir, TEXT("ExactNotices.txt"), text, error));
    struct slice_option keep = {}, notices = {text.length != 0, text};
    TRY(apk_stage_receipt(libs, dir, &keep, error));
    struct slice marker = apk_release_class(release.value, inventory, notices, components ? &digest : nullptr,
                                            libs->services, keep);
    if (components) {
        struct slice raw = {(const char *)digest.at, sizeof digest.at};
        TRY(apk_stage_write(dir, TEXT("component-digest"), raw, error));
    }
    if (keep.some)
        TRY(apk_stage_write(dir, TEXT("consumer-marker"), marker, error));
    TRY(apk_stage_write(dir, TEXT("release.kt"), release_source(marker, libs->selected), error));
    return apk_stage_write(dir, TEXT("ExactModules.json"), release.value, error);
}
