#ifndef COMPILER_WEB_CSS_SHEET_H
#define COMPILER_WEB_CSS_SHEET_H
#include "projection.h"

void web_css_begin(struct web_projection *context);
void web_css_page(struct web_css_sheet *sheet, struct slice file);
bool web_css_share(const struct web_projection *context, const struct nodes_row *node);
void web_css_attribute(struct web_projection *context, struct slice css, struct slice live, bool share);
void web_css_insert(struct web_css_sheet *sheet, uint32_t offset, uint32_t length);
void web_css_offsets(struct web_css_sheet *sheet, uint32_t rules, uint32_t markup);
void web_css_finish(struct web_projection *context);
#endif
