#ifndef COMPILER_WEB_ROUTE_VIEWS_H
#define COMPILER_WEB_ROUTE_VIEWS_H
#include "projection.h"

const struct web_scope *web_data_tab(const struct web_projection *context, const struct web_scope *row);
bool web_inactive_tab(const struct web_projection *context, const struct web_scope *row);
struct slice web_view_route(const struct web_projection *context, const struct regions_row *row);
bool web_data_has_views(const struct web_projection *context, struct slice name);
bool web_shell_views(const struct web_projection *context);
void web_data_exports(const struct web_projection *context, struct slice name, struct builder *module);
bool web_deferred_view(struct web_projection *context, uint32_t id, uint32_t arm, struct slice name, bool visible,
                       bool (*emit)(void *, uint32_t, struct slice *), void *data, struct slice *error);
void web_view_runtime(const struct web_projection *context, struct builder *script);
#endif
