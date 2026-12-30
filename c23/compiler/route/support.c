// Copies, equality and order of the types of route.h.
#include "route.h"

struct route_params route_params_clone(const struct route_params *x) {
    struct route_params copy = *x;
    copy.value = slice_slice_pair_list_clone(copy.value);
    return copy;
}
bool route_params_equal(const struct route_params *a, const struct route_params *b) {
    return slice_slice_pair_list_equal(a->value, b->value);
}
int route_params_compare(const struct route_params *a, const struct route_params *b) {
    return slice_slice_pair_list_compare(a->value, b->value);
}
struct route_route route_route_clone(const struct route_route *x) {
    struct route_route copy = *x;
    copy.allowed_values = slice_list_option_clone(copy.allowed_values);
    return copy;
}
bool route_route_equal(const struct route_route *a, const struct route_route *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->pattern, b->pattern) && size_option_equal(a->parent, b->parent) && a->tab == b->tab && a->notfound == b->notfound && slice_list_option_equal(a->allowed_values, b->allowed_values);
}
int route_route_compare(const struct route_route *a, const struct route_route *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->pattern, b->pattern);
    if (!order) order = size_option_compare(a->parent, b->parent);
    if (!order) order = (a->tab > b->tab) - (a->tab < b->tab);
    if (!order) order = (a->notfound > b->notfound) - (a->notfound < b->notfound);
    return order ? order : slice_list_option_compare(a->allowed_values, b->allowed_values);
}
struct route_route_list route_route_list_clone(struct route_route_list x) {
    struct route_route_list copy = COPY(x);
    EACH (item, copy) *item = route_route_clone(item);
    return copy;
}
bool route_route_list_equal(struct route_route_list a, struct route_route_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_route_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_route_list_compare(struct route_route_list a, struct route_route_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_route_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_table route_table_clone(const struct route_table *x) {
    struct route_table copy = *x;
    copy.routes = route_route_list_clone(copy.routes);
    return copy;
}
bool route_table_equal(const struct route_table *a, const struct route_table *b) {
    return route_route_list_equal(a->routes, b->routes);
}
int route_table_compare(const struct route_table *a, const struct route_table *b) {
    return route_route_list_compare(a->routes, b->routes);
}
struct match match_clone(const struct match *x) {
    struct match copy = *x;
    copy.params = route_params_clone(&copy.params);
    return copy;
}
bool match_equal(const struct match *a, const struct match *b) {
    return slice_equal(a->name, b->name) && route_params_equal(&a->params, &b->params);
}
int match_compare(const struct match *a, const struct match *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : route_params_compare(&a->params, &b->params);
}
struct route_destination route_destination_clone(const struct route_destination *x) {
    struct route_destination copy = *x;
    copy.params = route_params_clone(&copy.params);
    return copy;
}
bool route_destination_equal(const struct route_destination *a, const struct route_destination *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->url, b->url) && slice_equal(a->tab, b->tab) && route_params_equal(&a->params, &b->params);
}
int route_destination_compare(const struct route_destination *a, const struct route_destination *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_compare(a->tab, b->tab);
    return order ? order : route_params_compare(&a->params, &b->params);
}
struct route_entry route_entry_clone(const struct route_entry *x) {
    struct route_entry copy = *x;
    copy.params = route_params_clone(&copy.params);
    return copy;
}
bool route_entry_equal(const struct route_entry *a, const struct route_entry *b) {
    return a->id == b->id && slice_equal(a->name, b->name) && slice_equal(a->url, b->url) && slice_equal(a->tab, b->tab) && route_params_equal(&a->params, &b->params) && slice_equal(a->fragment, b->fragment);
}
int route_entry_compare(const struct route_entry *a, const struct route_entry *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_compare(a->tab, b->tab);
    if (!order) order = route_params_compare(&a->params, &b->params);
    return order ? order : slice_compare(a->fragment, b->fragment);
}
struct route_entry_list route_entry_list_clone(struct route_entry_list x) {
    struct route_entry_list copy = COPY(x);
    EACH (item, copy) *item = route_entry_clone(item);
    return copy;
}
bool route_entry_list_equal(struct route_entry_list a, struct route_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_entry_list_compare(struct route_entry_list a, struct route_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tab tab_clone(const struct tab *x) {
    struct tab copy = *x;
    copy.stack = route_entry_list_clone(copy.stack);
    return copy;
}
bool tab_equal(const struct tab *a, const struct tab *b) {
    return slice_equal(a->name, b->name) && route_entry_list_equal(a->stack, b->stack);
}
int tab_compare(const struct tab *a, const struct tab *b) {
    int order = slice_compare(a->name, b->name);
    return order ? order : route_entry_list_compare(a->stack, b->stack);
}
struct tab_list tab_list_clone(struct tab_list x) {
    struct tab_list copy = COPY(x);
    EACH (item, copy) *item = tab_clone(item);
    return copy;
}
bool tab_list_equal(struct tab_list a, struct tab_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tab_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tab_list_compare(struct tab_list a, struct tab_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tab_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct router router_clone(const struct router *x) {
    struct router copy = *x;
    copy.tabs = tab_list_clone(copy.tabs);
    return copy;
}
bool router_equal(const struct router *a, const struct router *b) {
    return slice_equal(a->tab, b->tab) && tab_list_equal(a->tabs, b->tabs) && a->next == b->next;
}
int router_compare(const struct router *a, const struct router *b) {
    int order = slice_compare(a->tab, b->tab);
    if (!order) order = tab_list_compare(a->tabs, b->tabs);
    return order ? order : (a->next > b->next) - (a->next < b->next);
}
struct check_error check_error_clone(const struct check_error *x) {
    return *x;
}
bool check_error_equal(const struct check_error *a, const struct check_error *b) {
    return slice_equal(a->code, b->code) && a->route == b->route && slice_equal(a->message, b->message);
}
int check_error_compare(const struct check_error *a, const struct check_error *b) {
    int order = slice_compare(a->code, b->code);
    if (!order) order = (a->route > b->route) - (a->route < b->route);
    return order ? order : slice_compare(a->message, b->message);
}
struct path_error path_error_clone(const struct path_error *x) {
    return *x;
}
bool path_error_equal(const struct path_error *a, const struct path_error *b) {
    return slice_equal(a->code, b->code) && slice_equal(a->message, b->message);
}
int path_error_compare(const struct path_error *a, const struct path_error *b) {
    int order = slice_compare(a->code, b->code);
    return order ? order : slice_compare(a->message, b->message);
}
struct route_refusal route_refusal_clone(const struct route_refusal *x) {
    return *x;
}
bool route_refusal_equal(const struct route_refusal *a, const struct route_refusal *b) {
    return slice_equal(a->message, b->message);
}
int route_refusal_compare(const struct route_refusal *a, const struct route_refusal *b) {
    return slice_compare(a->message, b->message);
}
struct hinge_rect hinge_rect_clone(struct hinge_rect x) {
    return x;
}
bool hinge_rect_equal(struct hinge_rect a, struct hinge_rect b) {
    return a.x_px == b.x_px && a.width_px == b.width_px;
}
int hinge_rect_compare(struct hinge_rect a, struct hinge_rect b) {
    int order = (a.x_px > b.x_px) - (a.x_px < b.x_px);
    return order ? order : (a.width_px > b.width_px) - (a.width_px < b.width_px);
}
struct column_rect column_rect_clone(struct column_rect x) {
    return x;
}
bool column_rect_equal(struct column_rect a, struct column_rect b) {
    return a.column == b.column && a.x_px == b.x_px && a.width_px == b.width_px && a.visible == b.visible;
}
int column_rect_compare(struct column_rect a, struct column_rect b) {
    int order = (a.column > b.column) - (a.column < b.column);
    if (!order) order = (a.x_px > b.x_px) - (a.x_px < b.x_px);
    if (!order) order = (a.width_px > b.width_px) - (a.width_px < b.width_px);
    return order ? order : (a.visible > b.visible) - (a.visible < b.visible);
}
struct hinge_rect_option hinge_rect_option_clone(struct hinge_rect_option x) {
    return x;
}
bool hinge_rect_option_equal(struct hinge_rect_option a, struct hinge_rect_option b) {
    return a.some == b.some && (!a.some || hinge_rect_equal(a.value, b.value));
}
int hinge_rect_option_compare(struct hinge_rect_option a, struct hinge_rect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hinge_rect_compare(a.value, b.value);
}
struct viewport_geometry viewport_geometry_clone(struct viewport_geometry x) {
    return x;
}
bool viewport_geometry_equal(struct viewport_geometry a, struct viewport_geometry b) {
    return a.width_px == b.width_px
        && a.dual_screen == b.dual_screen
        && a.compact_split == b.compact_split
        && hinge_rect_option_equal(a.hinge, b.hinge)
#if EXACT_PANE_CHOICE || !EXACT_CORE_PRODUCT
        && a.hidden_panes == b.hidden_panes
#endif
        ;
}
int viewport_geometry_compare(struct viewport_geometry a, struct viewport_geometry b) {
    int order = 0;
    if (!order) order = (a.width_px > b.width_px) - (a.width_px < b.width_px);
    if (!order) order = (a.dual_screen > b.dual_screen) - (a.dual_screen < b.dual_screen);
    if (!order) order = (a.compact_split > b.compact_split) - (a.compact_split < b.compact_split);
    if (!order) order = hinge_rect_option_compare(a.hinge, b.hinge);
#if EXACT_PANE_CHOICE || !EXACT_CORE_PRODUCT
    if (!order) order = (a.hidden_panes > b.hidden_panes) - (a.hidden_panes < b.hidden_panes);
#endif
    return order;
}
struct column_rect_list column_rect_list_clone(struct column_rect_list x) {
    struct column_rect_list copy = COPY(x);
    return copy;
}
bool column_rect_list_equal(struct column_rect_list a, struct column_rect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(column_rect_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int column_rect_list_compare(struct column_rect_list a, struct column_rect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = column_rect_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct active_split_layout active_split_layout_clone(const struct active_split_layout *x) {
    struct active_split_layout copy = *x;
    copy.columns = column_rect_list_clone(copy.columns);
    return copy;
}
bool active_split_layout_equal(const struct active_split_layout *a, const struct active_split_layout *b) {
    return column_rect_list_equal(a->columns, b->columns) && u32_x2_equal(&a->pane_room, &b->pane_room) && u32_u8_pair_option_equal(a->placeholder, b->placeholder) && a->active_start == b->active_start && a->active_end == b->active_end;
}
int active_split_layout_compare(const struct active_split_layout *a, const struct active_split_layout *b) {
    int order = column_rect_list_compare(a->columns, b->columns);
    if (!order) order = u32_x2_compare(&a->pane_room, &b->pane_room);
    if (!order) order = u32_u8_pair_option_compare(a->placeholder, b->placeholder);
    if (!order) order = (a->active_start > b->active_start) - (a->active_start < b->active_start);
    return order ? order : (a->active_end > b->active_end) - (a->active_end < b->active_end);
}
struct split_spec split_spec_clone(struct split_spec x) {
    return x;
}
bool split_spec_equal(struct split_spec a, struct split_spec b) {
    return a.route == b.route && a.width == b.width && a.min_width == b.min_width && a.min_pane == b.min_pane && a.max_pane == b.max_pane;
}
int split_spec_compare(struct split_spec a, struct split_spec b) {
    int order = (a.route > b.route) - (a.route < b.route);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = (a.min_width > b.min_width) - (a.min_width < b.min_width);
    if (!order) order = (a.min_pane > b.min_pane) - (a.min_pane < b.min_pane);
    return order ? order : (a.max_pane > b.max_pane) - (a.max_pane < b.max_pane);
}
struct stack_presentation_option stack_presentation_option_clone(struct stack_presentation_option x) {
    return x;
}
bool stack_presentation_option_equal(struct stack_presentation_option a, struct stack_presentation_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int stack_presentation_option_compare(struct stack_presentation_option a, struct stack_presentation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct pane_request pane_request_clone(struct pane_request x) {
    return x;
}
bool pane_request_equal(struct pane_request a, struct pane_request b) {
    return stack_presentation_option_equal(a.presentation, b.presentation) && u32_option_equal(a.width, b.width);
}
int pane_request_compare(struct pane_request a, struct pane_request b) {
    int order = stack_presentation_option_compare(a.presentation, b.presentation);
    return order ? order : u32_option_compare(a.width, b.width);
}
struct split_spec_list split_spec_list_clone(struct split_spec_list x) {
    struct split_spec_list copy = COPY(x);
    return copy;
}
bool split_spec_list_equal(struct split_spec_list a, struct split_spec_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(split_spec_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int split_spec_list_compare(struct split_spec_list a, struct split_spec_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = split_spec_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_pane_request_map u64_pane_request_map_clone(struct u64_pane_request_map x) {
    struct u64_pane_request_map copy = COPY(x);
    return copy;
}
bool u64_pane_request_map_equal(struct u64_pane_request_map a, struct u64_pane_request_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && pane_request_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_pane_request_map_compare(struct u64_pane_request_map a, struct u64_pane_request_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = pane_request_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_pane_request_map_option u64_pane_request_map_option_clone(struct u64_pane_request_map_option x) {
    struct u64_pane_request_map_option copy = x;
    if (copy.some) copy.value = u64_pane_request_map_clone(copy.value);
    return copy;
}
bool u64_pane_request_map_option_equal(struct u64_pane_request_map_option a, struct u64_pane_request_map_option b) {
    return a.some == b.some && (!a.some || u64_pane_request_map_equal(a.value, b.value));
}
int u64_pane_request_map_option_compare(struct u64_pane_request_map_option a, struct u64_pane_request_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u64_pane_request_map_compare(a.value, b.value);
}
struct split_panes split_panes_clone(const struct split_panes *x) {
    struct split_panes copy = *x;
    copy.specs = split_spec_list_clone(copy.specs);
    copy.requests = u64_pane_request_map_option_clone(copy.requests);
    return copy;
}
bool split_panes_equal(const struct split_panes *a, const struct split_panes *b) {
    return split_spec_list_equal(a->specs, b->specs) && u64_pane_request_map_option_equal(a->requests, b->requests);
}
int split_panes_compare(const struct split_panes *a, const struct split_panes *b) {
    int order = split_spec_list_compare(a->specs, b->specs);
    return order ? order : u64_pane_request_map_option_compare(a->requests, b->requests);
}
struct projected_visit projected_visit_clone(const struct projected_visit *x) {
    return *x;
}
bool projected_visit_equal(const struct projected_visit *a, const struct projected_visit *b) {
    return a->visit_id == b->visit_id && a->route == b->route && a->presented_stack == b->presented_stack && a->order == b->order && a->column == b->column && u64_option_equal(a->modal_group, b->modal_group) && a->presentation == b->presentation && a->is_top == b->is_top && a->inert == b->inert;
}
int projected_visit_compare(const struct projected_visit *a, const struct projected_visit *b) {
    int order = (a->visit_id > b->visit_id) - (a->visit_id < b->visit_id);
    if (!order) order = (a->route > b->route) - (a->route < b->route);
    if (!order) order = (a->presented_stack > b->presented_stack) - (a->presented_stack < b->presented_stack);
    if (!order) order = (a->order > b->order) - (a->order < b->order);
    if (!order) order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = u64_option_compare(a->modal_group, b->modal_group);
    if (!order) order = (a->presentation > b->presentation) - (a->presentation < b->presentation);
    if (!order) order = (a->is_top > b->is_top) - (a->is_top < b->is_top);
    return order ? order : (a->inert > b->inert) - (a->inert < b->inert);
}
struct table_work table_work_clone(const struct table_work *x) {
    return *x;
}
bool table_work_equal(const struct table_work *a, const struct table_work *b) {
    (void)a;
    (void)b;
    return true;
}
int table_work_compare(const struct table_work *a, const struct table_work *b) {
    (void)a;
    (void)b;
    return 0;
}
struct table_pattern_node_list table_pattern_node_list_clone(struct table_pattern_node_list x) {
    struct table_pattern_node_list copy = COPY(x);
    EACH (item, copy) *item = table_pattern_node_clone(item);
    return copy;
}
bool table_pattern_node_list_equal(struct table_pattern_node_list a, struct table_pattern_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(table_pattern_node_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int table_pattern_node_list_compare(struct table_pattern_node_list a, struct table_pattern_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = table_pattern_node_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct patterns patterns_clone(const struct patterns *x) {
    struct patterns copy = *x;
    copy.nodes = table_pattern_node_list_clone(copy.nodes);
    return copy;
}
bool patterns_equal(const struct patterns *a, const struct patterns *b) {
    return table_pattern_node_list_equal(a->nodes, b->nodes) && a->has_constrained == b->has_constrained;
}
int patterns_compare(const struct patterns *a, const struct patterns *b) {
    int order = table_pattern_node_list_compare(a->nodes, b->nodes);
    return order ? order : (a->has_constrained > b->has_constrained) - (a->has_constrained < b->has_constrained);
}
struct pattern_index pattern_index_clone(const struct pattern_index *x) {
    struct pattern_index copy = *x;
    copy.patterns = patterns_clone(&copy.patterns);
    return copy;
}
bool pattern_index_equal(const struct pattern_index *a, const struct pattern_index *b) {
    return patterns_equal(&a->patterns, &b->patterns) && size_option_equal(a->fallback, b->fallback);
}
int pattern_index_compare(const struct pattern_index *a, const struct pattern_index *b) {
    int order = patterns_compare(&a->patterns, &b->patterns);
    return order ? order : size_option_compare(a->fallback, b->fallback);
}
struct launch_index launch_index_clone(const struct launch_index *x) {
    struct launch_index copy = *x;
    copy.patterns = pattern_index_clone(&copy.patterns);
    copy.names = slice_u32_pair_list_clone(copy.names);
    copy.roots = size_list_clone(copy.roots);
    copy.root_urls = slice_list_clone(copy.root_urls);
    copy.params = route_params_clone(&copy.params);
    copy.binding_offsets = u32_list_clone(copy.binding_offsets);
    copy.bindings = u32_u32_pair_list_clone(copy.bindings);
    return copy;
}
bool launch_index_equal(const struct launch_index *a, const struct launch_index *b) {
    return pattern_index_equal(&a->patterns, &b->patterns) && slice_u32_pair_list_equal(a->names, b->names) && size_list_equal(a->roots, b->roots) && slice_list_equal(a->root_urls, b->root_urls) && route_params_equal(&a->params, &b->params) && u32_list_equal(a->binding_offsets, b->binding_offsets) && u32_u32_pair_list_equal(a->bindings, b->bindings);
}
int launch_index_compare(const struct launch_index *a, const struct launch_index *b) {
    int order = pattern_index_compare(&a->patterns, &b->patterns);
    if (!order) order = slice_u32_pair_list_compare(a->names, b->names);
    if (!order) order = size_list_compare(a->roots, b->roots);
    if (!order) order = slice_list_compare(a->root_urls, b->root_urls);
    if (!order) order = route_params_compare(&a->params, &b->params);
    if (!order) order = u32_list_compare(a->binding_offsets, b->binding_offsets);
    return order ? order : u32_u32_pair_list_compare(a->bindings, b->bindings);
}
struct launch_index_option launch_index_option_clone(struct launch_index_option x) {
    struct launch_index_option copy = x;
    if (copy.some) copy.value = launch_index_clone(&copy.value);
    return copy;
}
bool launch_index_option_equal(struct launch_index_option a, struct launch_index_option b) {
    return a.some == b.some && (!a.some || launch_index_equal(&a.value, &b.value));
}
int launch_index_option_compare(struct launch_index_option a, struct launch_index_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return launch_index_compare(&a.value, &b.value);
}
struct checked_table checked_table_clone(const struct checked_table *x) {
    struct checked_table copy = *x;
    copy.table = route_table_clone(&copy.table);
    copy.index = launch_index_option_clone(copy.index);
    return copy;
}
bool checked_table_equal(const struct checked_table *a, const struct checked_table *b) {
    return route_table_equal(&a->table, &b->table) && launch_index_option_equal(a->index, b->index);
}
int checked_table_compare(const struct checked_table *a, const struct checked_table *b) {
    int order = route_table_compare(&a->table, &b->table);
    return order ? order : launch_index_option_compare(a->index, b->index);
}
struct table_seen_slice table_seen_slice_clone(const struct table_seen_slice *x) {
    struct table_seen_slice copy = *x;
    copy.rest = slice_list_clone(copy.rest);
    return copy;
}
bool table_seen_slice_equal(const struct table_seen_slice *a, const struct table_seen_slice *b) {
    return slice_x16_equal(&a->inline_, &b->inline_) && a->len == b->len && slice_list_equal(a->rest, b->rest);
}
int table_seen_slice_compare(const struct table_seen_slice *a, const struct table_seen_slice *b) {
    int order = slice_x16_compare(&a->inline_, &b->inline_);
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : slice_list_compare(a->rest, b->rest);
}
struct table_seen_size table_seen_size_clone(const struct table_seen_size *x) {
    struct table_seen_size copy = *x;
    copy.rest = size_list_clone(copy.rest);
    return copy;
}
bool table_seen_size_equal(const struct table_seen_size *a, const struct table_seen_size *b) {
    return size_x16_equal(&a->inline_, &b->inline_) && a->len == b->len && size_list_equal(a->rest, b->rest);
}
int table_seen_size_compare(const struct table_seen_size *a, const struct table_seen_size *b) {
    int order = size_x16_compare(&a->inline_, &b->inline_);
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : size_list_compare(a->rest, b->rest);
}
struct table_pattern_node table_pattern_node_clone(const struct table_pattern_node *x) {
    struct table_pattern_node copy = *x;
    copy.literals = slice_u32_pair_list_clone(copy.literals);
    copy.constrained = copy.constrained ? BOX(u32_slice_list_pair_list_clone(*copy.constrained)) : nullptr;
    return copy;
}
bool table_pattern_node_equal(const struct table_pattern_node *a, const struct table_pattern_node *b) {
    return slice_u32_pair_list_equal(a->literals, b->literals) && u32_option_equal(a->parameter, b->parameter) && u32_option_equal(a->row, b->row) && (a->constrained == b->constrained || (a->constrained && b->constrained && u32_slice_list_pair_list_equal((*a->constrained), (*b->constrained))));
}
int table_pattern_node_compare(const struct table_pattern_node *a, const struct table_pattern_node *b) {
    int order = slice_u32_pair_list_compare(a->literals, b->literals);
    if (!order) order = u32_option_compare(a->parameter, b->parameter);
    if (!order) order = u32_option_compare(a->row, b->row);
    return order ? order : (!a->constrained || !b->constrained ? !!a->constrained - !!b->constrained : u32_slice_list_pair_list_compare((*a->constrained), (*b->constrained)));
}
struct captured captured_clone(const struct captured *x) {
    struct captured copy = *x;
    copy.extra = size_list_option_clone(copy.extra);
    return copy;
}
bool captured_equal(const struct captured *a, const struct captured *b) {
    return a->mask == b->mask && size_list_option_equal(a->extra, b->extra);
}
int captured_compare(const struct captured *a, const struct captured *b) {
    int order = (a->mask > b->mask) - (a->mask < b->mask);
    return order ? order : size_list_option_compare(a->extra, b->extra);
}
struct stack_presentation_list stack_presentation_list_clone(struct stack_presentation_list x) {
    struct stack_presentation_list copy = COPY(x);
    return copy;
}
bool stack_presentation_list_equal(struct stack_presentation_list a, struct stack_presentation_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int stack_presentation_list_compare(struct stack_presentation_list a, struct stack_presentation_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct split_spec_list_option split_spec_list_option_clone(struct split_spec_list_option x) {
    struct split_spec_list_option copy = x;
    if (copy.some) copy.value = split_spec_list_clone(copy.value);
    return copy;
}
bool split_spec_list_option_equal(struct split_spec_list_option a, struct split_spec_list_option b) {
    return a.some == b.some && (!a.some || split_spec_list_equal(a.value, b.value));
}
int split_spec_list_option_compare(struct split_spec_list_option a, struct split_spec_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return split_spec_list_compare(a.value, b.value);
}
struct viewport_geometry_option viewport_geometry_option_clone(struct viewport_geometry_option x) {
    return x;
}
bool viewport_geometry_option_equal(struct viewport_geometry_option a, struct viewport_geometry_option b) {
    return a.some == b.some && (!a.some || viewport_geometry_equal(a.value, b.value));
}
int viewport_geometry_option_compare(struct viewport_geometry_option a, struct viewport_geometry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return viewport_geometry_compare(a.value, b.value);
}
struct projected_visit_list projected_visit_list_clone(struct projected_visit_list x) {
    struct projected_visit_list copy = COPY(x);
    return copy;
}
bool projected_visit_list_equal(struct projected_visit_list a, struct projected_visit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(projected_visit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int projected_visit_list_compare(struct projected_visit_list a, struct projected_visit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = projected_visit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_refusal_option route_refusal_option_clone(struct route_refusal_option x) {
    return x;
}
bool route_refusal_option_equal(struct route_refusal_option a, struct route_refusal_option b) {
    return a.some == b.some && (!a.some || route_refusal_equal(&a.value, &b.value));
}
int route_refusal_option_compare(struct route_refusal_option a, struct route_refusal_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_refusal_compare(&a.value, &b.value);
}
struct router_route_refusal_option_pair router_route_refusal_option_pair_clone(const struct router_route_refusal_option_pair *x) {
    struct router_route_refusal_option_pair copy = *x;
    copy.first = router_clone(&copy.first);
    return copy;
}
bool router_route_refusal_option_pair_equal(const struct router_route_refusal_option_pair *a, const struct router_route_refusal_option_pair *b) {
    return router_equal(&a->first, &b->first) && route_refusal_option_equal(a->second, b->second);
}
int router_route_refusal_option_pair_compare(const struct router_route_refusal_option_pair *a, const struct router_route_refusal_option_pair *b) {
    int order = router_compare(&a->first, &b->first);
    return order ? order : route_refusal_option_compare(a->second, b->second);
}
struct route_destination_list route_destination_list_clone(struct route_destination_list x) {
    struct route_destination_list copy = COPY(x);
    EACH (item, copy) *item = route_destination_clone(item);
    return copy;
}
bool route_destination_list_equal(struct route_destination_list a, struct route_destination_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(route_destination_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int route_destination_list_compare(struct route_destination_list a, struct route_destination_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = route_destination_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tab_option tab_option_clone(struct tab_option x) {
    struct tab_option copy = x;
    if (copy.some) copy.value = tab_clone(&copy.value);
    return copy;
}
bool tab_option_equal(struct tab_option a, struct tab_option b) {
    return a.some == b.some && (!a.some || tab_equal(&a.value, &b.value));
}
int tab_option_compare(struct tab_option a, struct tab_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tab_compare(&a.value, &b.value);
}
struct size_tab_option_pair size_tab_option_pair_clone(const struct size_tab_option_pair *x) {
    struct size_tab_option_pair copy = *x;
    copy.second = tab_option_clone(copy.second);
    return copy;
}
bool size_tab_option_pair_equal(const struct size_tab_option_pair *a, const struct size_tab_option_pair *b) {
    return a->first == b->first && tab_option_equal(a->second, b->second);
}
int size_tab_option_pair_compare(const struct size_tab_option_pair *a, const struct size_tab_option_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : tab_option_compare(a->second, b->second);
}
struct router_route_refusal_result router_route_refusal_result_clone(const struct router_route_refusal_result *x) {
    struct router_route_refusal_result copy = *x;
    if (copy.ok) copy.value = router_clone(&copy.value);
    return copy;
}
bool router_route_refusal_result_equal(const struct router_route_refusal_result *a, const struct router_route_refusal_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? router_equal(&a->value, &b->value) : route_refusal_equal(&a->error, &b->error);
}
int router_route_refusal_result_compare(const struct router_route_refusal_result *a, const struct router_route_refusal_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? router_compare(&a->value, &b->value) : route_refusal_compare(&a->error, &b->error);
}
struct size_route_params_pair size_route_params_pair_clone(const struct size_route_params_pair *x) {
    struct size_route_params_pair copy = *x;
    copy.second = route_params_clone(&copy.second);
    return copy;
}
bool size_route_params_pair_equal(const struct size_route_params_pair *a, const struct size_route_params_pair *b) {
    return a->first == b->first && route_params_equal(&a->second, &b->second);
}
int size_route_params_pair_compare(const struct size_route_params_pair *a, const struct size_route_params_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : route_params_compare(&a->second, &b->second);
}
struct size_route_params_pair_option size_route_params_pair_option_clone(struct size_route_params_pair_option x) {
    struct size_route_params_pair_option copy = x;
    if (copy.some) copy.value = size_route_params_pair_clone(&copy.value);
    return copy;
}
bool size_route_params_pair_option_equal(struct size_route_params_pair_option a, struct size_route_params_pair_option b) {
    return a.some == b.some && (!a.some || size_route_params_pair_equal(&a.value, &b.value));
}
int size_route_params_pair_option_compare(struct size_route_params_pair_option a, struct size_route_params_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_route_params_pair_compare(&a.value, &b.value);
}
struct split_spec_option split_spec_option_clone(struct split_spec_option x) {
    return x;
}
bool split_spec_option_equal(struct split_spec_option a, struct split_spec_option b) {
    return a.some == b.some && (!a.some || split_spec_equal(a.value, b.value));
}
int split_spec_option_compare(struct split_spec_option a, struct split_spec_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return split_spec_compare(a.value, b.value);
}
struct match_option match_option_clone(struct match_option x) {
    struct match_option copy = x;
    if (copy.some) copy.value = match_clone(&copy.value);
    return copy;
}
bool match_option_equal(struct match_option a, struct match_option b) {
    return a.some == b.some && (!a.some || match_equal(&a.value, &b.value));
}
int match_option_compare(struct match_option a, struct match_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return match_compare(&a.value, &b.value);
}
struct route_table_option route_table_option_clone(struct route_table_option x) {
    struct route_table_option copy = x;
    if (copy.some) copy.value = route_table_clone(&copy.value);
    return copy;
}
bool route_table_option_equal(struct route_table_option a, struct route_table_option b) {
    return a.some == b.some && (!a.some || route_table_equal(&a.value, &b.value));
}
int route_table_option_compare(struct route_table_option a, struct route_table_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_table_compare(&a.value, &b.value);
}
struct route_entry_option route_entry_option_clone(struct route_entry_option x) {
    struct route_entry_option copy = x;
    if (copy.some) copy.value = route_entry_clone(&copy.value);
    return copy;
}
bool route_entry_option_equal(struct route_entry_option a, struct route_entry_option b) {
    return a.some == b.some && (!a.some || route_entry_equal(&a.value, &b.value));
}
int route_entry_option_compare(struct route_entry_option a, struct route_entry_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_entry_compare(&a.value, &b.value);
}
struct router_option router_option_clone(struct router_option x) {
    struct router_option copy = x;
    if (copy.some) copy.value = router_clone(&copy.value);
    return copy;
}
bool router_option_equal(struct router_option a, struct router_option b) {
    return a.some == b.some && (!a.some || router_equal(&a.value, &b.value));
}
int router_option_compare(struct router_option a, struct router_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return router_compare(&a.value, &b.value);
}
struct route_entry_ref_list route_entry_ref_list_clone(struct route_entry_ref_list x) {
    struct route_entry_ref_list copy = COPY(x);
    return copy;
}
bool route_entry_ref_list_equal(struct route_entry_ref_list a, struct route_entry_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && route_entry_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int route_entry_ref_list_compare(struct route_entry_ref_list a, struct route_entry_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : route_entry_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct column_rect_option column_rect_option_clone(struct column_rect_option x) {
    return x;
}
bool column_rect_option_equal(struct column_rect_option a, struct column_rect_option b) {
    return a.some == b.some && (!a.some || column_rect_equal(a.value, b.value));
}
int column_rect_option_compare(struct column_rect_option a, struct column_rect_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return column_rect_compare(a.value, b.value);
}
struct route_entry_option_slice_list_size_option_triple route_entry_option_slice_list_size_option_triple_clone(const struct route_entry_option_slice_list_size_option_triple *x) {
    struct route_entry_option_slice_list_size_option_triple copy = *x;
    copy.first = route_entry_option_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    return copy;
}
bool route_entry_option_slice_list_size_option_triple_equal(const struct route_entry_option_slice_list_size_option_triple *a, const struct route_entry_option_slice_list_size_option_triple *b) {
    return route_entry_option_equal(a->first, b->first) && slice_list_equal(a->second, b->second) && size_option_equal(a->third, b->third);
}
int route_entry_option_slice_list_size_option_triple_compare(const struct route_entry_option_slice_list_size_option_triple *a, const struct route_entry_option_slice_list_size_option_triple *b) {
    int order = route_entry_option_compare(a->first, b->first);
    if (!order) order = slice_list_compare(a->second, b->second);
    return order ? order : size_option_compare(a->third, b->third);
}
struct route_entry_option_slice_list_size_option_triple_option route_entry_option_slice_list_size_option_triple_option_clone(struct route_entry_option_slice_list_size_option_triple_option x) {
    struct route_entry_option_slice_list_size_option_triple_option copy = x;
    if (copy.some) copy.value = route_entry_option_slice_list_size_option_triple_clone(&copy.value);
    return copy;
}
bool route_entry_option_slice_list_size_option_triple_option_equal(struct route_entry_option_slice_list_size_option_triple_option a, struct route_entry_option_slice_list_size_option_triple_option b) {
    return a.some == b.some && (!a.some || route_entry_option_slice_list_size_option_triple_equal(&a.value, &b.value));
}
int route_entry_option_slice_list_size_option_triple_option_compare(struct route_entry_option_slice_list_size_option_triple_option a, struct route_entry_option_slice_list_size_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return route_entry_option_slice_list_size_option_triple_compare(&a.value, &b.value);
}
struct active_split_layout_projected_visit_list_pair active_split_layout_projected_visit_list_pair_clone(const struct active_split_layout_projected_visit_list_pair *x) {
    struct active_split_layout_projected_visit_list_pair copy = *x;
    copy.first = active_split_layout_clone(&copy.first);
    copy.second = projected_visit_list_clone(copy.second);
    return copy;
}
bool active_split_layout_projected_visit_list_pair_equal(const struct active_split_layout_projected_visit_list_pair *a, const struct active_split_layout_projected_visit_list_pair *b) {
    return active_split_layout_equal(&a->first, &b->first) && projected_visit_list_equal(a->second, b->second);
}
int active_split_layout_projected_visit_list_pair_compare(const struct active_split_layout_projected_visit_list_pair *a, const struct active_split_layout_projected_visit_list_pair *b) {
    int order = active_split_layout_compare(&a->first, &b->first);
    return order ? order : projected_visit_list_compare(a->second, b->second);
}
struct active_split_layout_projected_visit_list_pair_option active_split_layout_projected_visit_list_pair_option_clone(struct active_split_layout_projected_visit_list_pair_option x) {
    struct active_split_layout_projected_visit_list_pair_option copy = x;
    if (copy.some) copy.value = active_split_layout_projected_visit_list_pair_clone(&copy.value);
    return copy;
}
bool active_split_layout_projected_visit_list_pair_option_equal(struct active_split_layout_projected_visit_list_pair_option a, struct active_split_layout_projected_visit_list_pair_option b) {
    return a.some == b.some && (!a.some || active_split_layout_projected_visit_list_pair_equal(&a.value, &b.value));
}
int active_split_layout_projected_visit_list_pair_option_compare(struct active_split_layout_projected_visit_list_pair_option a, struct active_split_layout_projected_visit_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return active_split_layout_projected_visit_list_pair_compare(&a.value, &b.value);
}
