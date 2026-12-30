#ifndef COMPILER_WEB_TAB_KEYS_H
#define COMPILER_WEB_TAB_KEYS_H
#include "projection.h"

void web_tab_prepare(struct web_projection *context);
void web_press_install(struct builder *out, bool embed);
void web_tab_marker(const struct web_projection *context, uint32_t site, struct builder *out);
bool web_tab_scripted(const struct web_projection *context);
bool web_tab_install(const struct web_projection *context, struct builder *out, struct slice *error);
#endif
