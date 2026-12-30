// web/src/height_drag.rs
#ifndef COMPILER_WEB_HEIGHT_DRAG_H
#define COMPILER_WEB_HEIGHT_DRAG_H
#include "projection.h"

void web_style_names(struct web_projection *context);
bool web_transitions_css(const struct web_projection *context, struct builder *out,
                         const struct transitions *transitions);
bool web_height_prepare(struct web_projection *context, struct slice *error);
void web_height_attributes(struct web_page *page, uint32_t site);
void web_height_script(struct web_page *page, struct builder *out);
bool web_height_varying(const struct web_page *page, uint32_t site);
bool web_height_choice(const struct web_page *page, uint32_t site, struct slice text, bool live,
                       struct builder *out, struct slice *error);
#endif
