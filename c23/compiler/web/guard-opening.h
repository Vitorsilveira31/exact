#ifndef COMPILER_WEB_GUARD_OPENING_H
#define COMPILER_WEB_GUARD_OPENING_H
#include "projection.h"

void web_guard_head(const struct web_projection *context, struct builder *out);
void web_initial_paint(const struct web_projection *context, struct builder *resources, struct builder *out);
bool web_guard_documents(const struct web_projection *context);
bool web_guard_parameter(const struct plan *plan, struct plan_code code);
bool web_markdown_documents(struct web_projection *context, struct slice *error);
bool web_markdown_static(const struct web_projection *context);
bool web_reload_document(const struct web_projection *context);
bool web_markdown_fixed(const struct web_projection *context, const struct regions_row *region);
void web_markdown_links(const struct web_projection *context, struct builder *out);
#endif
