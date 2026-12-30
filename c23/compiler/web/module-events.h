#ifndef COMPILER_WEB_MODULE_EVENTS_H
#define COMPILER_WEB_MODULE_EVENTS_H
#include "projection.h"

bool web_module_wakes(const struct plan *plan);
void web_module_dispatch(const struct web_projection *page, struct slice events, struct builder *out);
#endif
