#ifndef COMPILER_WEB_ROUTE_SCROLL_H
#define COMPILER_WEB_ROUTE_SCROLL_H
#include "projection.h"

bool web_route_scroller(const struct plan *plan, uint32_t site);
void web_route_scroll_node(struct web_projection *context, uint32_t site);
bool web_route_scroll_active(const struct web_projection *context);
void web_route_scroll_runtime(const struct web_projection *context, struct builder *out);
#endif
