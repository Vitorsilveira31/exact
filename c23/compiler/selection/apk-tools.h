#ifndef COMPILER_SELECTION_APK_TOOLS_H
#define COMPILER_SELECTION_APK_TOOLS_H
#include "apk-verify.h"

bool apk_tools(const struct apk_options *options, struct apk_expected *expected, struct slice *badging,
               struct slice *tree, struct slice *nm, struct slice *error);

#endif
