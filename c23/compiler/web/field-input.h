// web/src/control.rs and events.rs
#ifndef COMPILER_WEB_FIELD_INPUT_H
#define COMPILER_WEB_FIELD_INPUT_H
#include "projection.h"

bool web_field_listener(struct web_projection *context, uint32_t site, uint32_t node, enum event_kind kind,
                        struct builder *out);
bool web_field_binding(struct web_projection *context, const struct nodes_row *row, uint32_t node, uint32_t value,
                       struct builder *out);
void web_field_early(const struct web_page *page, struct builder *out);
void web_field_mounted(struct web_projection *context, const struct nodes_row *row, bool enabled);
bool web_field_readonly(const struct plan *plan, const struct nodes_row *row);
bool web_field_rows(const struct web_projection *context);
bool web_field_runtime(struct web_projection *context, struct builder *out, struct slice *error);
bool web_field_offers(const struct web_page *page);
bool web_field_readers(const struct web_page *page);
void web_field_activate(const struct web_page *page, struct builder *out);
#endif
