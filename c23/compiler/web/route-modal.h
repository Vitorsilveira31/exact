#ifndef COMPILER_WEB_ROUTE_MODAL_H
#define COMPILER_WEB_ROUTE_MODAL_H
#include "projection.h"

bool web_has_route_modal(const struct plan *plan);
bool web_declared_sheets(const struct web_projection *context);
struct slice web_sheet_selector(const struct web_projection *context);
void web_route_modal_style(struct web_projection *context);
void web_route_modal_notes(const struct web_projection *context, struct json_list *findings);
bool web_route_modal_runtime(struct web_projection *context, struct builder *out, struct slice *error);
void web_route_modal_commit(struct web_projection *context, struct builder *out);
bool web_route_modal_attributes(struct web_projection *context, uint32_t site, struct builder *out,
                                struct slice *error);
bool web_route_modal_binding(struct web_projection *context, uint32_t site,
                             const struct bindings_row *binding, uint32_t node, uint32_t value,
                             struct builder *values, struct builder *updates, struct slice guard,
                             struct slice *error);
#endif
