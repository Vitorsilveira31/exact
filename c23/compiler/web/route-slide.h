#ifndef COMPILER_WEB_ROUTE_SLIDE_H
#define COMPILER_WEB_ROUTE_SLIDE_H
#include "projection.h"

bool web_slide_enabled(const struct web_projection *context);
bool web_slide_admit(const struct web_projection *context, struct slice *error);
bool web_slide_press(const struct web_projection *context, uint32_t site, const struct handlers_row *handler);
void web_slide_css(struct builder *out);
void web_slide_runtime(const struct web_projection *context, struct builder *out);
#endif
