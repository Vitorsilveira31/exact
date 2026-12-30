#ifndef COMPILER_DRIVER_IOS_PRESENTER_H
#define COMPILER_DRIVER_IOS_PRESENTER_H
#include "driver.h"

bool ios_inactive_site(const struct plan *plan, uint32_t id);
struct slice_list ios_scroll_refusals(const struct plan *plan, const struct source_map *map, bool linked);
#endif
