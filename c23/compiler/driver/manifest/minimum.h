#ifndef COMPILER_MANIFEST_MINIMUM_H
#define COMPILER_MANIFEST_MINIMUM_H
#include "../driver.h"

bool manifest_android_minimum(const struct json *config, bool world, struct u32_option ndk_max,
                              uint32_t *out, struct slice *error);
#endif
