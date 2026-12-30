#ifndef COMPILER_WEB_ROUTES_H
#define COMPILER_WEB_ROUTES_H
#include "projection.h"

bool web_route_writes(const struct plan *plan);
bool web_route_result_note(struct web_projection *context, uint32_t action, struct slice *error);
void web_route_results_runtime(const struct web_projection *context, struct builder *out);
bool web_location_input(const struct web_projection *context, struct plan_code code);
bool web_view_reads_address(const struct web_projection *context);
void web_route_initializers(const struct plan *plan, struct u32_set *hydration);
void web_route_codec(struct web_projection *context, struct builder *out);
void web_route_source(struct builder *out, struct slice_set enabled, struct slice rest);
bool web_route_guards(struct web_projection *context, struct builder *out, struct slice *error);
struct slice web_route_app_key(const struct web_projection *context);
bool web_route_windows(const struct plan *plan);
void web_route_window_runtime(const struct web_projection *context, struct builder *out);
void web_route_history(const struct web_projection *context, struct builder *out);
void web_external_paths(const struct web_projection *context, struct builder *out);
bool web_embedded_routes(const struct web_projection *context);
bool web_local_history(const struct web_projection *context);
bool web_route_focus(const struct web_projection *context, struct builder *out, struct slice *error);
bool web_router_row(const struct plan *plan, const struct regions_row *row);
bool web_kept_slots(const struct plan *plan, struct u32_list *order, struct slice *scope, struct slice *error);
bool web_visits_allowed(const struct plan *plan);
bool web_revisit(const struct web_projection *context);
void web_visit_history(const struct web_projection *context, struct u32_list order, struct slice scope,
                       struct builder *out);
bool web_route_dynamic(const struct web_projection *context);
struct slice_option web_cold_outlet(struct web_projection *context);
bool web_query_independent_heads(const struct web_projection *context);
struct slice web_route_guard(const struct web_projection *context, const struct regions_row *region);
bool web_route_entry(const struct web_projection *context, struct slice name);
bool web_dynamic_router(struct web_projection *context, struct builder *out, struct slice *error);
bool web_route_store(struct web_projection *context, struct plan_code code, uint32_t start,
                     uint32_t end, uint32_t locals, struct builder *out, struct slice *error);
bool web_route_helpers(struct web_projection *context, struct builder *out, struct slice *error);
bool web_href_binding(struct web_projection *context, const struct bindings_row *binding,
                      struct builder *out, struct slice *error);
void web_route_key(struct web_projection *context, uint32_t site, struct plan_code code, struct slice key,
                   bool inert, struct slice request, bool modal, struct builder *out);
bool web_static_covered(struct web_projection *context, const struct nodes_row *node);
bool web_route_key_binding(struct web_projection *context, uint32_t site, const struct bindings_row *binding,
                           uint32_t node, uint32_t value, struct builder *values, struct builder *updates,
                           struct slice guard, struct slice *error);
#endif
