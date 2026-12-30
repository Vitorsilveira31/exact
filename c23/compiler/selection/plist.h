#ifndef COMPILER_SELECTION_PLIST_H
#define COMPILER_SELECTION_PLIST_H
#include "../base/common.h"

struct plan;
struct slice_list apple_font_paths(const struct plan *plan, struct slice app);
bool ios_info_keys(struct json manifest, struct json *keys, struct slice *error);
bool apple_plist(const struct plan *plan, struct slice app, struct slice output, struct slice *error);
#endif
