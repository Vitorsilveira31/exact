#ifndef COMPILER_WEB_SDUI_H
#define COMPILER_WEB_SDUI_H
#include "projection.h"

bool web_sdui_used(const struct plan *plan);
bool web_custom_properties(const struct plan *plan);
void web_escape_style(struct builder *out, struct slice css);
bool web_sdui_attach(struct web_projection *context, struct slice_slice_pair_list pages, struct slice *error);
#endif
