#ifndef COMPILER_SELECTION_APK_STAGE_MANIFEST_H
#define COMPILER_SELECTION_APK_STAGE_MANIFEST_H
#include "../modules/modules.h"

struct slice apk_stage_component_xml(const struct android_component *component);
bool apk_stage_assemble_manifest(struct slice base, struct bundle_contribution_list selected,
                                 struct slice *manifest, struct slice *error);
#endif
