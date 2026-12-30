#ifndef COMPILER_WEB_DECORATIONS_H
#define COMPILER_WEB_DECORATIONS_H
#include "projection.h"

bool check_field_decorations(struct plan *plan, struct slice target, struct slice *error);
bool web_decoration_rules(struct web_projection *context, const struct nodes_row *row,
                          struct slice_set *rules, struct slice *error);
bool web_decoration_binding(struct web_projection *context, const struct nodes_row *row, uint32_t node,
                            const struct bindings_row *binding, struct slice *error);
void web_decoration_runtime(const struct web_page *page, struct builder *out);
#endif
