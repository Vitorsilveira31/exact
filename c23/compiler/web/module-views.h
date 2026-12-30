#ifndef COMPILER_WEB_MODULE_VIEWS_H
#define COMPILER_WEB_MODULE_VIEWS_H
#include "projection.h"

struct slice_option web_native_view_tag(const struct plan *plan, const struct nodes_row *node);
struct slice_option web_view_tag(const struct web_projection *context, const struct nodes_row *node);
struct slice web_module_view_helpers(void);
bool web_module_view_node(struct web_projection *context, uint32_t site, uint32_t node,
                          struct builder *listeners, struct builder *values, struct builder *updates,
                          struct slice guard, bool *needed, struct slice *error);
bool web_module_view_listener(struct web_projection *context, uint32_t node,
                              const struct handlers_row *handler, struct slice action, struct builder *out,
                              struct slice *error);
bool web_module_view_props(struct slice_list pairs, struct slice *out, struct slice *error);

#endif
