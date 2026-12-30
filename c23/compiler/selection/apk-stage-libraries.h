// android/tool/src/native_views/libraries.rs
#ifndef COMPILER_SELECTION_APK_STAGE_LIBRARIES_H
#define COMPILER_SELECTION_APK_STAGE_LIBRARIES_H
#include "../modules/modules.h"

struct apk_stage_libraries {
    struct apk_stage_approvals *approvals;
    struct bundle_contribution_list selected;
    struct json resources, services;
    struct builder notices;
    struct slice_list refusals;
    uint32_t min_sdk;
    bool camera, folds;

    struct json artifacts, classes, rules, origins, files;
    struct json pins, assets, natives, approved;
    struct slice_set seen_notices;
};

bool apk_stage_libraries_init(struct apk_stage_libraries *libs, struct slice app, struct slice_slice_map routes,
                              struct slice *error);
bool apk_stage_inspect(struct slice app, struct slice module, struct slice dir, struct module_schema *schema,
                       uint32_t min_sdk, struct slice_list *approved, struct apk_stage_libraries *libs,
                       struct slice *error);
bool apk_stage_libraries_check(struct apk_stage_libraries *libs, struct slice package, struct slice *error);
bool apk_stage_publish(struct apk_stage_libraries *libs, struct slice dir, struct slice_set permissions,
                       bool playback, struct slice *manifest, struct slice_option *package, struct slice *error);
bool apk_stage_receipt(struct apk_stage_libraries *libs, struct slice dir, struct slice_option *receipt,
                       struct slice *error);
struct slice apk_stage_runtime(struct apk_stage_libraries *libs, struct slice dir);
bool apk_stage_link_package(struct apk_stage_libraries *libs, struct slice id, struct slice_slice_pair_list files,
                            struct slice reviewed, const struct slice_slice_pair *native, struct slice dir,
                            uint32_t min_sdk, struct slice *error);
#endif
