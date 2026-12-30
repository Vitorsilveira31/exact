#ifndef COMPILER_WEB_SHORTCUTS_H
#define COMPILER_WEB_SHORTCUTS_H
#include "projection.h"

#define WEB_SHORTCUT_APPLE "/^(Mac|iPhone|iPad|iPod)/i.test(navigator.userAgentData?.platform??navigator.platform)"

void web_shortcut_attribute(struct web_page *page, struct slice tag, struct slice text);
bool web_shortcut_setup(struct web_projection *context, bool press_keys, struct slice *error);
void web_shortcut_runtime(const struct web_page *page, struct builder *out);
#endif
