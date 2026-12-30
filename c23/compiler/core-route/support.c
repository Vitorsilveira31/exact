// Copies, equality and order of the types of core-route.h.
#include "core-route.h"

struct stored_redirect stored_redirect_clone(const struct stored_redirect *x) {
    struct stored_redirect copy = *x;
    copy.param_map = slice_slice_pair_list_clone(copy.param_map);
    return copy;
}
bool stored_redirect_equal(const struct stored_redirect *a, const struct stored_redirect *b) {
    return slice_equal(a->from_pattern, b->from_pattern) && slice_equal(a->to_route, b->to_route) && slice_slice_pair_list_equal(a->param_map, b->param_map) && a->status == b->status;
}
int stored_redirect_compare(const struct stored_redirect *a, const struct stored_redirect *b) {
    int order = slice_compare(a->from_pattern, b->from_pattern);
    if (!order) order = slice_compare(a->to_route, b->to_route);
    if (!order) order = slice_slice_pair_list_compare(a->param_map, b->param_map);
    return order ? order : (a->status > b->status) - (a->status < b->status);
}
struct stored_typed_param stored_typed_param_clone(const struct stored_typed_param *x) {
    struct stored_typed_param copy = *x;
    copy.enum_values = slice_list_clone(copy.enum_values);
    return copy;
}
bool stored_typed_param_equal(const struct stored_typed_param *a, const struct stored_typed_param *b) {
    return a->route_index == b->route_index && slice_equal(a->name, b->name) && a->kind == b->kind && slice_list_equal(a->enum_values, b->enum_values) && a->required == b->required && a->identity == b->identity && slice_option_equal(a->default_value, b->default_value);
}
int stored_typed_param_compare(const struct stored_typed_param *a, const struct stored_typed_param *b) {
    int order = (a->route_index > b->route_index) - (a->route_index < b->route_index);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = slice_list_compare(a->enum_values, b->enum_values);
    if (!order) order = (a->required > b->required) - (a->required < b->required);
    if (!order) order = (a->identity > b->identity) - (a->identity < b->identity);
    return order ? order : slice_option_compare(a->default_value, b->default_value);
}
struct stored_typed_param_list stored_typed_param_list_clone(struct stored_typed_param_list x) {
    struct stored_typed_param_list copy = COPY(x);
    EACH (item, copy) *item = stored_typed_param_clone(item);
    return copy;
}
bool stored_typed_param_list_equal(struct stored_typed_param_list a, struct stored_typed_param_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stored_typed_param_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stored_typed_param_list_compare(struct stored_typed_param_list a, struct stored_typed_param_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stored_typed_param_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stored_redirect_list stored_redirect_list_clone(struct stored_redirect_list x) {
    struct stored_redirect_list copy = COPY(x);
    EACH (item, copy) *item = stored_redirect_clone(item);
    return copy;
}
bool stored_redirect_list_equal(struct stored_redirect_list a, struct stored_redirect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stored_redirect_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stored_redirect_list_compare(struct stored_redirect_list a, struct stored_redirect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stored_redirect_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_tables route_tables_clone(const struct route_tables *x) {
    struct route_tables copy = *x;
    copy.table = checked_table_clone(&copy.table);
    copy.names = slice_list_clone(copy.names);
    copy.param_order = size_list_clone(copy.param_order);
    copy.queries = slice_list_clone(copy.queries);
    copy.typed_params = stored_typed_param_list_clone(copy.typed_params);
    copy.presentations = stack_presentation_list_clone(copy.presentations);
    copy.splits = split_spec_list_clone(copy.splits);
    copy.window_policies = window_policy_list_clone(copy.window_policies);
    copy.detents = slice_list_clone(copy.detents);
    copy.identity_queries = slice_list_clone(copy.identity_queries);
    copy.redirects = stored_redirect_list_clone(copy.redirects);
    copy.plain_routes = bool_list_clone(copy.plain_routes);
    return copy;
}
bool route_tables_equal(const struct route_tables *a, const struct route_tables *b) {
    return checked_table_equal(&a->table, &b->table) && slice_list_equal(a->names, b->names) && size_list_equal(a->param_order, b->param_order) && slice_list_equal(a->queries, b->queries) && stored_typed_param_list_equal(a->typed_params, b->typed_params) && stack_presentation_list_equal(a->presentations, b->presentations) && split_spec_list_equal(a->splits, b->splits) && window_policy_list_equal(a->window_policies, b->window_policies) && slice_list_equal(a->detents, b->detents) && slice_list_equal(a->identity_queries, b->identity_queries) && stored_redirect_list_equal(a->redirects, b->redirects) && bool_list_equal(a->plain_routes, b->plain_routes);
}
int route_tables_compare(const struct route_tables *a, const struct route_tables *b) {
    int order = checked_table_compare(&a->table, &b->table);
    if (!order) order = slice_list_compare(a->names, b->names);
    if (!order) order = size_list_compare(a->param_order, b->param_order);
    if (!order) order = slice_list_compare(a->queries, b->queries);
    if (!order) order = stored_typed_param_list_compare(a->typed_params, b->typed_params);
    if (!order) order = stack_presentation_list_compare(a->presentations, b->presentations);
    if (!order) order = split_spec_list_compare(a->splits, b->splits);
    if (!order) order = window_policy_list_compare(a->window_policies, b->window_policies);
    if (!order) order = slice_list_compare(a->detents, b->detents);
    if (!order) order = slice_list_compare(a->identity_queries, b->identity_queries);
    if (!order) order = stored_redirect_list_compare(a->redirects, b->redirects);
    return order ? order : bool_list_compare(a->plain_routes, b->plain_routes);
}
struct core_route_read core_route_read_clone(const struct core_route_read *x) {
    struct core_route_read copy = *x;
    copy.value = plan_value_clone(&copy.value);
    copy.router = SHARE(copy.router);
    return copy;
}
bool core_route_read_equal(const struct core_route_read *a, const struct core_route_read *b) {
    return plan_value_equal(&a->value, &b->value) && (a->router == b->router || (a->router && b->router && router_equal(a->router, b->router))) && slice_option_option_equal(a->spelling, b->spelling);
}
int core_route_read_compare(const struct core_route_read *a, const struct core_route_read *b) {
    int order = plan_value_compare(&a->value, &b->value);
    if (!order) order = (!a->router || !b->router ? !!a->router - !!b->router : router_compare(a->router, b->router));
    return order ? order : slice_option_option_compare(a->spelling, b->spelling);
}
struct core_route_read_option core_route_read_option_clone(struct core_route_read_option x) {
    struct core_route_read_option copy = x;
    if (copy.some) copy.value = core_route_read_clone(&copy.value);
    return copy;
}
bool core_route_read_option_equal(struct core_route_read_option a, struct core_route_read_option b) {
    return a.some == b.some && (!a.some || core_route_read_equal(&a.value, &b.value));
}
int core_route_read_option_compare(struct core_route_read_option a, struct core_route_read_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_route_read_compare(&a.value, &b.value);
}
struct core_route_routes core_route_routes_clone(const struct core_route_routes *x) {
    struct core_route_routes copy = *x;
    copy.tables = SHARE(copy.tables);
    copy.chosen = split_spec_list_option_clone(copy.chosen);
    copy.last = core_route_read_option_clone(copy.last);
    return copy;
}
bool core_route_routes_equal(const struct core_route_routes *a, const struct core_route_routes *b) {
    return (a->tables == b->tables || (a->tables && b->tables && route_tables_equal(a->tables, b->tables))) && split_spec_list_option_equal(a->chosen, b->chosen) && slice_option_equal(a->refused, b->refused) && a->rooted == b->rooted && a->location_valid == b->location_valid && core_route_read_option_equal(a->last, b->last);
}
int core_route_routes_compare(const struct core_route_routes *a, const struct core_route_routes *b) {
    int order = (!a->tables || !b->tables ? !!a->tables - !!b->tables : route_tables_compare(a->tables, b->tables));
    if (!order) order = split_spec_list_option_compare(a->chosen, b->chosen);
    if (!order) order = slice_option_compare(a->refused, b->refused);
    if (!order) order = (a->rooted > b->rooted) - (a->rooted < b->rooted);
    if (!order) order = (a->location_valid > b->location_valid) - (a->location_valid < b->location_valid);
    return order ? order : core_route_read_option_compare(a->last, b->last);
}
struct core_route_selected core_route_selected_clone(const struct core_route_selected *x) {
    struct core_route_selected copy = *x;
    copy.stack = plan_value_list_clone(copy.stack);
    return copy;
}
bool core_route_selected_equal(const struct core_route_selected *a, const struct core_route_selected *b) {
    return a->before == b->before && plan_value_list_equal(a->stack, b->stack);
}
int core_route_selected_compare(const struct core_route_selected *a, const struct core_route_selected *b) {
    int order = (a->before > b->before) - (a->before < b->before);
    return order ? order : plan_value_list_compare(a->stack, b->stack);
}
struct core_route_routes_plan_value_pair core_route_routes_plan_value_pair_clone(const struct core_route_routes_plan_value_pair *x) {
    struct core_route_routes_plan_value_pair copy = *x;
    copy.first = core_route_routes_clone(&copy.first);
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool core_route_routes_plan_value_pair_equal(const struct core_route_routes_plan_value_pair *a, const struct core_route_routes_plan_value_pair *b) {
    return core_route_routes_equal(&a->first, &b->first) && plan_value_equal(&a->second, &b->second);
}
int core_route_routes_plan_value_pair_compare(const struct core_route_routes_plan_value_pair *a, const struct core_route_routes_plan_value_pair *b) {
    int order = core_route_routes_compare(&a->first, &b->first);
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct core_route_routes_mut_plan_value_pair core_route_routes_mut_plan_value_pair_clone(const struct core_route_routes_mut_plan_value_pair *x) {
    struct core_route_routes_mut_plan_value_pair copy = *x;
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool core_route_routes_mut_plan_value_pair_equal(const struct core_route_routes_mut_plan_value_pair *a, const struct core_route_routes_mut_plan_value_pair *b) {
    return (a->first == b->first || (a->first && b->first && core_route_routes_equal(a->first, b->first))) && plan_value_equal(&a->second, &b->second);
}
int core_route_routes_mut_plan_value_pair_compare(const struct core_route_routes_mut_plan_value_pair *a, const struct core_route_routes_mut_plan_value_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : core_route_routes_compare(a->first, b->first));
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct core_route_selected_option core_route_selected_option_clone(struct core_route_selected_option x) {
    struct core_route_selected_option copy = x;
    if (copy.some) copy.value = core_route_selected_clone(&copy.value);
    return copy;
}
bool core_route_selected_option_equal(struct core_route_selected_option a, struct core_route_selected_option b) {
    return a.some == b.some && (!a.some || core_route_selected_equal(&a.value, &b.value));
}
int core_route_selected_option_compare(struct core_route_selected_option a, struct core_route_selected_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_route_selected_compare(&a.value, &b.value);
}
struct core_route_routes_ref_plan_value_ref_pair core_route_routes_ref_plan_value_ref_pair_clone(struct core_route_routes_ref_plan_value_ref_pair x) {
    return x;
}
bool core_route_routes_ref_plan_value_ref_pair_equal(struct core_route_routes_ref_plan_value_ref_pair a, struct core_route_routes_ref_plan_value_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && core_route_routes_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && plan_value_equal(a.second, b.second)));
}
int core_route_routes_ref_plan_value_ref_pair_compare(struct core_route_routes_ref_plan_value_ref_pair a, struct core_route_routes_ref_plan_value_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : core_route_routes_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : plan_value_compare(a.second, b.second));
}
struct core_route_routes_ref_plan_value_ref_pair_option core_route_routes_ref_plan_value_ref_pair_option_clone(struct core_route_routes_ref_plan_value_ref_pair_option x) {
    return x;
}
bool core_route_routes_ref_plan_value_ref_pair_option_equal(struct core_route_routes_ref_plan_value_ref_pair_option a, struct core_route_routes_ref_plan_value_ref_pair_option b) {
    return a.some == b.some && (!a.some || core_route_routes_ref_plan_value_ref_pair_equal(a.value, b.value));
}
int core_route_routes_ref_plan_value_ref_pair_option_compare(struct core_route_routes_ref_plan_value_ref_pair_option a, struct core_route_routes_ref_plan_value_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_route_routes_ref_plan_value_ref_pair_compare(a.value, b.value);
}
