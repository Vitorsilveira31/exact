#ifndef COMPILER_SELECTION_APK_STAGE_MEDIA_H
#define COMPILER_SELECTION_APK_STAGE_MEDIA_H
#include "apk-stage.h"

bool apk_stage_media_schema(const struct plan *plan, struct slice id, struct module_schema *schema,
                            struct slice *error);
bool apk_stage_media(struct apk_stage_context *s, struct slice id, const struct module_schema *schema,
                     struct slice_list asked, struct slice *error);
#endif
