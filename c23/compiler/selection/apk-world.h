#ifndef COMPILER_SELECTION_APK_WORLD_H
#define COMPILER_SELECTION_APK_WORLD_H
#include "apk-verify.h"

struct slice_list apk_builtin_worlds(void);
bool apk_resolve_world(const struct apk_options *options, struct apk_expected *expected, struct slice *error);
bool apk_check_world(const struct apk_options *options, const struct apk_expected *expected,
                     struct slice *error);

#endif
