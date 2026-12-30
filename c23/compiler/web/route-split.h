#ifndef COMPILER_WEB_ROUTE_SPLIT_H
#define COMPILER_WEB_ROUTE_SPLIT_H
#include "projection.h"

bool web_stack_region(const struct plan *plan, const struct web_scope *row);
const struct web_scope *web_outlet_visit(const struct web_projection *context, const struct web_scope *row);
const struct web_scope *web_split_row(const struct web_projection *context, uint32_t site);
bool web_split_selected(const struct plan *plan);
void web_split_prepare(struct web_projection *context);
bool web_split_check(const struct web_projection *context, struct slice *error);
void web_split_host(struct web_projection *context, uint32_t site, bool inert);
void web_route_host_visit(struct web_projection *context, bool top);
void web_split_host_end(struct web_projection *context, uint32_t site);
void web_split_refresh_hosts(const struct web_projection *context, struct builder *out);
void web_split_head(struct web_projection *context, struct web_field *field, struct web_field candidate);
bool web_split_pane(const struct plan *plan, uint32_t site);
bool web_split_bound(const struct plan *plan);
bool web_split_asks(const struct plan *plan, uint32_t site);
double web_split_width(const struct plan *plan, uint32_t site);
uint32_t web_split_threshold(const struct route_splits_row *split);
const struct web_scope *web_visit_row(const struct plan *plan, const struct web_scope *scope, struct plan_code key);
bool web_split_property(struct web_projection *context, uint32_t site, enum generated_prop_id id,
                        struct slice value, struct builder *out);
void web_split_attributes(struct web_projection *context, uint32_t site, struct slice visit,
                          bool top, bool inert, struct slice request, bool modal, struct builder *out);
bool web_split_finish(struct web_projection *context, struct slice *error);
bool web_split_binding(struct web_projection *context, uint32_t site, uint32_t value,
                       struct builder *values, struct builder *updates, struct slice guard, struct slice *error);
#endif
