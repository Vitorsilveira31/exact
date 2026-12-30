#ifndef COMPILER_WEB_PAGE_ADMISSION_H
#define COMPILER_WEB_PAGE_ADMISSION_H
#include "projection.h"

double web_scroll_clip_margin(const struct plan *plan, uint32_t site);
bool web_page_admit(const struct web_projection *context, struct slice *styles, struct slice *error);
#endif
