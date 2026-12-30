#ifndef COMPILER_WEB_STYLES_GROUND_H
#define COMPILER_WEB_STYLES_GROUND_H
#include "projection.h"

void web_track_page(struct web_projection *context, uint32_t site);
bool web_joined_routes(const struct web_projection *context, bool visit_rows);
void web_out_of_flow(struct web_projection *context, struct slice selector);
void web_ground_hold(const struct web_projection *context, struct builder *out);
void web_ground_release(const struct web_projection *context, struct builder *out);
void web_ground_routes(struct web_projection *context);
bool web_read_style_binding(const struct plan *plan, struct style_props *style, struct bindings_row binding,
                            const struct plan_value *value);
void web_ground(struct web_projection *context, const struct nodes_row *node, struct slice tag,
                const struct style_props *style, struct slice paint, struct slice scheme, struct slice accent);
#endif
