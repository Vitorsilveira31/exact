// apple/tool/src/build/native_views/local.rs
#ifndef COMPILER_SELECTION_IOS_MODULES_H
#define COMPILER_SELECTION_IOS_MODULES_H
#include "../plan/plan.h"

bool ios_modules(const struct plan *plan, struct slice app, struct slice dest, struct slice *error);
#endif
