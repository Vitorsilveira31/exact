#ifndef COMPILER_WEB_PAGE_SCROLL_H
#define COMPILER_WEB_PAGE_SCROLL_H
#include "projection.h"

#define WEB_DOCUMENT_PAGE "[data-exact-scroll-document]:not([data-route-pane=\"\"][inert] *,[data-route-modal] *)"

bool web_page_selected(const struct plan *plan);
bool web_page_scroller(const struct plan *plan, uint32_t site);
struct u32_option web_page_header(const struct plan *plan, uint32_t site);
bool web_page_exclusive(const struct plan *plan, struct u32_option a, struct u32_option b);
void web_page_styles(const struct web_projection *context, struct builder *out);
void web_page_script(const struct web_projection *context, struct builder *out);
void web_page_events(const struct plan *plan, struct builder *out);
#endif
