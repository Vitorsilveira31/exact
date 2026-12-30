#ifndef COMPILER_SELECTION_APK_STAGE_PERMISSION_H
#define COMPILER_SELECTION_APK_STAGE_PERMISSION_H
#include "apk-stage.h"

bool apk_stage_granted(const struct apk_stage_context *s, struct slice id, struct module_schema *schema,
                       struct slice_list *permissions, struct slice *error);
bool apk_stage_permitted(const struct apk_stage_context *s, struct slice id, struct module_schema *schema,
                         struct slice *permission, struct slice *error);
#endif
