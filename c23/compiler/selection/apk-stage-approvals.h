#ifndef COMPILER_SELECTION_APK_STAGE_APPROVALS_H
#define COMPILER_SELECTION_APK_STAGE_APPROVALS_H
#include "android.h"
#include "../modules/modules.h"

struct apk_stage_approvals {
    struct bundle_contribution_list selected;
    bool pending_sdk;
    struct approval_state *state;
};

bool apk_stage_module_service(const struct android_component *component);
bool apk_stage_approvals_init(struct apk_stage_approvals *a, struct slice app, struct slice_slice_map routes,
                              struct slice_list *refusals, struct slice *error);
bool apk_stage_approvals_inspect(struct apk_stage_approvals *a, struct slice app,
                                 struct module_schema *schema, struct json manifests, uint32_t min_sdk,
                                 struct slice_list *approved, struct slice_list *refusals,
                                 struct slice *error);
bool apk_stage_approvals_package(struct apk_stage_approvals *a, struct slice id, struct slice reviewed,
                                 struct json manifests, uint32_t min_sdk, struct slice_list *refusals,
                                 struct slice *error);
void apk_stage_approvals_check(struct apk_stage_approvals *a, struct slice package,
                               struct slice_list *refusals);
bool apk_stage_approvals_publish(struct apk_stage_approvals *a, struct slice_set permissions, bool playback,
                                 struct slice_option *package, struct slice_list *refusals,
                                 struct slice *error);
#endif
