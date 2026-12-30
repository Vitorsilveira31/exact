// Standalone Canvas 2D projection (LLP 1172.011 E10).
#ifndef COMPILER_WEB_DRAWING_H
#define COMPILER_WEB_DRAWING_H
#include "projection.h"

struct json web_node_range(const struct web_projection *context, uint32_t site);
void web_drawing_notes(const struct web_projection *context, struct json_list *findings);
bool web_drawings_prepare(struct web_projection *context, struct slice *error);
bool web_drawing_surface(const struct web_projection *context, uint32_t surface);
bool web_drawing_values(struct web_projection *context, uint32_t surface, uint32_t node, struct slice guard,
                        struct builder *values, struct builder *updates,
                        bool (*depends)(struct web_projection *, struct plan_code, bool),
                        struct slice *error);
void web_drawing_runtime(const struct web_projection *context, struct builder *out);
#endif
