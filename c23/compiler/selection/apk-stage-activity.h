#ifndef COMPILER_SELECTION_APK_STAGE_ACTIVITY_H
#define COMPILER_SELECTION_APK_STAGE_ACTIVITY_H
#include "apk-stage.h"

bool apk_orientation(const struct json *config, struct slice_option *name, uint32_t *value, struct slice *error);
bool apk_stage_activity_prepare(struct apk_stage_context *s, struct slice *error);
bool apk_stage_activity_finish(struct apk_stage_context *s, struct slice *manifest, struct slice *error);
bool apk_stage_account(struct apk_stage_context *s, struct slice *error);
bool apk_stage_literal(struct slice value, struct slice *out, struct slice *error);
#endif
