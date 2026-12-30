#ifndef COMPILER_SELECTION_APK_STAGE_SOURCE_H
#define COMPILER_SELECTION_APK_STAGE_SOURCE_H
#include "apk-stage.h"

bool apk_stage_local(struct apk_stage_context *s, uint32_t idx, struct slice extension, struct slice id,
                     struct slice *error);
bool apk_stage_entries(struct apk_stage_context *s, bool native_views, bool local, struct slice *error);
#endif
