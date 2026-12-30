#ifndef COMPILER_SELECTION_IOS_SDK_HOST_H
#define COMPILER_SELECTION_IOS_SDK_HOST_H
#include "../modules/modules.h"

bool ios_sdk_host(struct slice app, const struct plan *plan, struct builder *sdk, struct slice *error);
bool ios_app_host(struct slice app, const struct plan *plan, struct builder *sdk, struct slice *error);
#endif
