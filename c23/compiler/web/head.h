#ifndef COMPILER_WEB_HEAD_H
#define COMPILER_WEB_HEAD_H
#include "projection.h"

bool web_viewport_meta(struct web_projection *context, struct slice *out, struct slice *error);
bool web_head_node(struct web_projection *context, uint32_t site, struct slice *error);
bool web_image_binding(struct web_projection *context, const struct bindings_row *binding, uint32_t node,
                       uint32_t value, struct builder *values, struct builder *updates, struct slice guard,
                       struct slice *error);
bool web_head_binding(struct web_projection *context, const struct bindings_row *binding, uint32_t node,
                      uint32_t value, struct builder *values, struct builder *updates, struct slice guard,
                      struct slice *error);
bool web_script_branch(struct slice *source, struct slice begin, struct slice end, bool choose,
                       struct slice *error);
bool web_head_helper(struct web_projection *context, struct builder *script, struct slice *error);
void web_head_refresh(struct web_projection *context, struct builder *script);
void web_head_status(struct web_projection *context, struct slice document);
bool web_apply_statuses(struct web_projection *context, struct slice *error);
#endif
