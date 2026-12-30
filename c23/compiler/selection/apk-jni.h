#ifndef COMPILER_SELECTION_APK_JNI_H
#define COMPILER_SELECTION_APK_JNI_H
#include "apk-verify.h"

// DEX names use dots between packages, and $ before nested class names.
// Symbols are the packaged host's default nm --dynamic --defined-only output.
bool apk_check_jni(const struct apk_options *options, const struct apk_expected *expected,
                   const struct plan *plan, struct slice_set dex, struct slice symbols, struct slice *error);
#endif
