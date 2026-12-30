#ifndef COMPILER_SELECTION_APK_RESOURCES_JSON_H
#define COMPILER_SELECTION_APK_RESOURCES_JSON_H
#include "../base/library.h"

bool apk_read_inventory(struct slice text, struct json *out, struct slice *error);
#endif
