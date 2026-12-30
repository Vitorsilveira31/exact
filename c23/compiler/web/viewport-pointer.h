#ifndef COMPILER_WEB_VIEWPORT_POINTER_H
#define COMPILER_WEB_VIEWPORT_POINTER_H
#include "projection.h"

void web_pointer_prepare(struct web_projection *context);
void web_pointer_record(const struct web_projection *context, struct plan *copy);
bool web_pointer_only(const struct web_projection *context);
bool web_pointer_unused(const struct web_projection *context, uint32_t resource);
bool web_pointer_region(const struct web_projection *context, uint32_t id);
bool web_pointer_style(const struct web_projection *context, uint32_t site, uint16_t id, bool initial);
void web_pointer_mark(struct web_projection *context, uint32_t site);
struct slice web_pointer_sizes(const struct web_projection *context);
void web_pointer_reveal(const struct web_projection *context, struct builder *script);
#endif
