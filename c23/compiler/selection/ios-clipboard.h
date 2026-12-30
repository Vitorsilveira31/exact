#ifndef COMPILER_SELECTION_IOS_CLIPBOARD_H
#define COMPILER_SELECTION_IOS_CLIPBOARD_H
#include "../plan/plan.h"

bool ios_clipboard(const struct plan *plan, struct slice app, struct slice_slice_map *files, struct slice *error);
#endif
