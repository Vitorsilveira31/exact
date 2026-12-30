#ifndef COMPILER_SELECTION_APK_LAUNCH_H
#define COMPILER_SELECTION_APK_LAUNCH_H
#include "apk-verify.h"

bool apk_check_launch(const struct apk_expected *expected, struct slice *error);
#endif
