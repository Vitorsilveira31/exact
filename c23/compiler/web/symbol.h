#ifndef COMPILER_WEB_SYMBOL_H
#define COMPILER_WEB_SYMBOL_H
#include "projection.h"

struct artwork {
    struct slice view_box, mask, content;
};

bool web_symbol_art(struct web_projection *context, uint32_t site, struct slice source,
                    struct artwork *art, struct slice *error);
bool web_symbol_changes(struct web_projection *context, uint32_t site);
bool web_symbol_binding(struct web_projection *context, uint32_t site, const struct bindings_row *binding,
                        uint32_t node, uint32_t value, struct slice *error);
void web_image_label(const struct plan *plan, const struct nodes_row *row, uint32_t node, uint32_t value,
                     struct builder *updates);
void web_symbol_runtime(struct web_projection *context, struct builder *script);
#endif
