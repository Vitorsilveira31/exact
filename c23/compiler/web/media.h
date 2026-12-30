#ifndef COMPILER_WEB_MEDIA_H
#define COMPILER_WEB_MEDIA_H
#include "projection.h"

void web_media_prepare(struct web_projection *context);
bool web_media_active(const struct web_projection *context);
bool web_media_controlled(enum generated_prop_id id);
bool web_media_binding(const struct bindings_row *binding);
bool web_media_node(struct web_projection *context, uint32_t site, uint32_t node, struct slice guard,
                    struct builder *values, struct builder *updates,
                    bool (*depends)(struct web_projection *, struct plan_code, bool), struct slice *error);
bool web_media_event(enum event_kind kind);
bool web_media_carried(const struct plan *plan, const struct handlers_row *handler,
                       struct builder *out, struct slice *error);
bool web_media_command(struct slice name);
bool web_media_target(const struct web_projection *context);
bool web_emit_media_command(struct web_projection *context, struct slice name, uint32_t count,
                            struct slice args, struct builder *out, struct slice *error);
bool web_media_runtime(struct web_projection *context, struct builder *out, struct slice *error);
void web_media_recorder(const struct web_page *page, struct builder *out);
void web_media_started(struct web_projection *context, struct builder *out);

#endif
