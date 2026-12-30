#ifndef COMPILER_SELECTION_APK_STAGE_PERSONAL_H
#define COMPILER_SELECTION_APK_STAGE_PERSONAL_H
#include "../modules/modules.h"

bool apk_stage_personal_schema(const struct plan *plan, struct slice id, struct module_schema *schema,
                               struct slice *error);
#endif
