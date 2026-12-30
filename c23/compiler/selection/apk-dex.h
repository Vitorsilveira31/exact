#ifndef COMPILER_SELECTION_APK_DEX_H
#define COMPILER_SELECTION_APK_DEX_H
#include "apk.h"

uint32_t apk_dex_index(struct slice name);
bool apk_dex_classes(const struct apk_archive *apk, struct slice_set *dex, struct slice *error);
#endif
