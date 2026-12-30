#ifndef COMPILER_WEB_TOOLTIP_H
#define COMPILER_WEB_TOOLTIP_H
#include "projection.h"

struct web_tooltips {
    bool dismiss_key, below, shortcuts, follow, ignore_drags, dismiss_background;
    uint16_t inset, focus, hover, center;
};

bool web_tooltip_options(const struct json *manifest, struct web_tooltips *settings, struct slice *error);
void web_tooltip_node(struct web_projection *context, uint32_t site, struct slice tag, struct slice role,
                      struct slice popover);
struct slice web_tooltip_reference(struct web_projection *context, uint32_t site, enum generated_prop_id prop,
                                   struct slice value);
void web_tooltip_runtime(const struct web_page *page, struct builder *out);
bool web_tooltip_publish(struct web_projection *context, const struct web_tooltips *settings,
                         struct slice *error);
#endif
