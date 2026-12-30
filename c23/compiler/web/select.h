#ifndef COMPILER_WEB_SELECT_H
#define COMPILER_WEB_SELECT_H
#include "projection.h"

void web_select_open(struct web_projection *context, struct slice_option value, bool several);
void web_select_option(struct web_projection *context, struct slice_option value, struct slice text,
                       bool disabled);
bool web_option_lines(const struct web_projection *context, uint32_t site);
void web_option_markup(struct web_projection *context, uint32_t site, struct slice text);
bool web_select_bind(struct web_projection *context, uint32_t site, uint32_t node, struct slice *error);
void web_select_close(struct web_projection *context, uint32_t site, uint32_t start);
void web_select_runtime(const struct web_page *page, struct builder *script);
#endif
