// android/tool/src/native_views.rs
#ifndef COMPILER_SELECTION_APK_STAGE_H
#define COMPILER_SELECTION_APK_STAGE_H
#include "android.h"
#include "../modules/modules.h"

struct apk_stage_libraries;
struct apk_stage_context {
    const struct plan *plan;
    struct slice app, dir;
    struct json config;
    struct slice_slice_map packages, routes;
    struct slice_option orientation;
    struct slice_set open_url, permissions;
    bool has_open_url, opens_urls, document, folds, picture, needs_activity;
    bool custom_tabs, scanned, camera, pushes, tabs;
    uint32_t sources, min_sdk;
    struct builder providers, views, calls, presentations, destroy, account, held, prompts;
    struct slice_list closes;
    struct apk_stage_libraries *libs;
};

bool apk_stage_write(struct slice dir, struct slice name, struct slice data, struct slice *error);
bool apk_stage_provider(struct apk_stage_context *s, uint32_t idx, struct slice id,
                        const struct module_schema *schema, struct slice pkg,
                        struct slice_list approved, struct slice *error);
bool apk_stage(int argc, char **argv, struct slice *error);
#endif
