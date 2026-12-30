#ifndef COMPILER_SELECTION_APK_STAGE_PACKAGES_H
#define COMPILER_SELECTION_APK_STAGE_PACKAGES_H
#include "apk-stage.h"

bool apk_stage_package(struct apk_stage_context *s, struct slice id, uint32_t idx, struct slice *error);
bool apk_stage_kotlin(const struct module_schema *schema, struct slice_list slices, struct slice dir,
                      uint32_t *sources, struct slice *error);
bool apk_stage_device_slice(const struct module_schema *schema, struct slice dir, struct slice *error);
#endif
