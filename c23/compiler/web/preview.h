#ifndef COMPILER_WEB_PREVIEW_H
#define COMPILER_WEB_PREVIEW_H
#include "projection.h"

struct web_previews {
    struct slice head;
    struct u32_set managed, grid;
    bool passive_fit, messages;
};

bool web_preview_admit(struct web_projection *context, bool standalone,
                       struct json_list *findings, struct slice *error);
bool web_preview_grid(const struct web_projection *context, const struct nodes_row *node);
void web_preview_listener(struct web_projection *context, enum event_kind kind, uint32_t node,
                          struct builder *out);
void web_preview_early(const struct web_page *page, struct builder *out);
void web_preview_replay(const struct web_page *page, struct builder *out);
#endif
