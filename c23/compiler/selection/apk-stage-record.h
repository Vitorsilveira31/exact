#ifndef COMPILER_SELECTION_APK_STAGE_RECORD_H
#define COMPILER_SELECTION_APK_STAGE_RECORD_H
#include "apk-stage.h"

bool apk_stage_record(struct slice app, const struct plan *plan, struct slice dir, struct apk_stage_libraries *libs,
                      bool components, struct slice *error);
bool apk_stage_channels(struct slice dir, struct slice *error);
bool apk_stage_notifications(struct slice app, struct slice dir, struct slice_option strings, struct slice *arg,
                             struct slice *error);
bool apk_push_settings(struct slice app, struct slice package, struct slice *xml, struct slice *error);
bool apk_push_sources(struct slice dir, struct slice channels, struct slice *error);
#endif
