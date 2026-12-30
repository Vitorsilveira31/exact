// Names that more than one file shares and that the generated header does not declare.
#ifndef CORE_LINK_SHARED_H
#define CORE_LINK_SHARED_H
#include "core-link.h"
#include "../core-fetch/shared.h"
#include "../core-plan/shared.h"
#include "../core/shared.h"

// grid.c: the members of the grid link.
bool grid_link_guard(const struct plan *plan, struct u32_option arm, uint32_t owner);
bool grid_link_configure(const struct plan *plan, struct layout_driver *driver, struct layout_driver **out,
                         struct slice *error);
struct size_option grid_link_tracks(const struct plan *plan, struct bindings_row b);
#endif
