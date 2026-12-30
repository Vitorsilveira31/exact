#ifndef COMPILER_WEB_EDITOR_H
#define COMPILER_WEB_EDITOR_H
#include "projection.h"

bool web_editor_option(const struct web_projection *context, bool *styled, struct slice *error);
bool web_editor_enabled(const struct plan *plan);
bool web_editor_site(const struct plan *plan, const struct nodes_row *row);
bool web_editor_gutter(const struct plan *plan, const struct nodes_row *row, enum generated_style_id id);
struct slice web_editor_padding(const struct web_projection *context, const struct nodes_row *row,
                                enum generated_style_id id, struct slice value);
bool web_editor_listener(const struct plan *plan, uint32_t site, uint32_t node, enum event_kind event,
                         struct builder *out);
bool web_editor_binding(struct web_projection *context, uint32_t site, uint32_t node, struct slice guard,
                        struct builder *values, struct builder *updates,
                        bool (*depends)(struct web_projection *, struct plan_code, bool),
                        struct slice *error);
bool web_editor_runtime(struct web_projection *context, struct builder *script, struct slice *error);
#endif
