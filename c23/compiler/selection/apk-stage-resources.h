#ifndef COMPILER_SELECTION_APK_STAGE_RESOURCES_H
#define COMPILER_SELECTION_APK_STAGE_RESOURCES_H
#include "apk-stage.h"

bool apk_stage_resources(struct slice dir, struct json archives, struct slice release, bool components,
                         struct slice *inventory, struct u8_x32 *digest, struct slice *error);
bool apk_stage_styleables(struct slice values, struct slice *error);
#endif
