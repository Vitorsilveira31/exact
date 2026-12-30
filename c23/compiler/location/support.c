// Copies, equality and order of the types of location.h.
#include "location.h"

struct wire wire_clone(const struct wire *x) {
    struct wire copy = *x;
    copy.query = slice_slice_map_clone(copy.query);
    copy.outlets = slice_slice_map_clone(copy.outlets);
    return copy;
}
bool wire_equal(const struct wire *a, const struct wire *b) {
    return slice_equal(a->path, b->path) && slice_slice_map_equal(a->query, b->query) && slice_option_equal(a->context, b->context) && slice_slice_map_equal(a->outlets, b->outlets);
}
int wire_compare(const struct wire *a, const struct wire *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = slice_slice_map_compare(a->query, b->query);
    if (!order) order = slice_option_compare(a->context, b->context);
    return order ? order : slice_slice_map_compare(a->outlets, b->outlets);
}
struct query query_clone(const struct query *x) {
    return *x;
}
bool query_equal(const struct query *a, const struct query *b) {
    (void)a;
    (void)b;
    return true;
}
int query_compare(const struct query *a, const struct query *b) {
    (void)a;
    (void)b;
    return 0;
}
struct static_pages static_pages_clone(const struct static_pages *x) {
    struct static_pages copy = *x;
    copy.value = slice_list_clone(copy.value);
    return copy;
}
bool static_pages_equal(const struct static_pages *a, const struct static_pages *b) {
    return slice_list_equal(a->value, b->value);
}
int static_pages_compare(const struct static_pages *a, const struct static_pages *b) {
    return slice_list_compare(a->value, b->value);
}
struct static_pages_option static_pages_option_clone(struct static_pages_option x) {
    struct static_pages_option copy = x;
    if (copy.some) copy.value = static_pages_clone(&copy.value);
    return copy;
}
bool static_pages_option_equal(struct static_pages_option a, struct static_pages_option b) {
    return a.some == b.some && (!a.some || static_pages_equal(&a.value, &b.value));
}
int static_pages_option_compare(struct static_pages_option a, struct static_pages_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return static_pages_compare(&a.value, &b.value);
}
struct declared_declared declared_declared_clone(const struct declared_declared *x) {
    struct declared_declared copy = *x;
    copy.pages = static_pages_option_clone(copy.pages);
    return copy;
}
bool declared_declared_equal(const struct declared_declared *a, const struct declared_declared *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->pattern, b->pattern) && size_option_equal(a->parent, b->parent) && a->tab == b->tab && a->notfound == b->notfound && static_pages_option_equal(a->pages, b->pages);
}
int declared_declared_compare(const struct declared_declared *a, const struct declared_declared *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->pattern, b->pattern);
    if (!order) order = size_option_compare(a->parent, b->parent);
    if (!order) order = (a->tab > b->tab) - (a->tab < b->tab);
    if (!order) order = (a->notfound > b->notfound) - (a->notfound < b->notfound);
    return order ? order : static_pages_option_compare(a->pages, b->pages);
}
struct model_kind model_kind_clone(struct model_kind x) {
    struct model_kind copy = x;
    switch (copy.kind) {
    case MODEL_KIND_ENUM:
        copy.enum_ = slice_list_clone(copy.enum_);
        break;
    default:
        break;
    }
    return copy;
}
bool model_kind_equal(struct model_kind a, struct model_kind b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case MODEL_KIND_ENUM:
        return slice_list_equal(a.enum_, b.enum_);
    default:
        return true;
    }
}
int model_kind_compare(struct model_kind a, struct model_kind b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case MODEL_KIND_ENUM: {
        return slice_list_compare(a.enum_, b.enum_);
    }
    default:
        return 0;
    }
}
struct declared_param declared_param_clone(const struct declared_param *x) {
    struct declared_param copy = *x;
    copy.kind = model_kind_clone(copy.kind);
    return copy;
}
bool declared_param_equal(const struct declared_param *a, const struct declared_param *b) {
    return a->route_index == b->route_index && slice_equal(a->name, b->name) && model_kind_equal(a->kind, b->kind) && a->required == b->required && a->identity == b->identity && slice_option_equal(a->default_value, b->default_value);
}
int declared_param_compare(const struct declared_param *a, const struct declared_param *b) {
    int order = (a->route_index > b->route_index) - (a->route_index < b->route_index);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = model_kind_compare(a->kind, b->kind);
    if (!order) order = (a->required > b->required) - (a->required < b->required);
    if (!order) order = (a->identity > b->identity) - (a->identity < b->identity);
    return order ? order : slice_option_compare(a->default_value, b->default_value);
}
struct model_refusal model_refusal_clone(const struct model_refusal *x) {
    return *x;
}
bool model_refusal_equal(const struct model_refusal *a, const struct model_refusal *b) {
    return a->reason == b->reason && slice_equal(a->detail, b->detail) && slice_equal(a->fix, b->fix);
}
int model_refusal_compare(const struct model_refusal *a, const struct model_refusal *b) {
    int order = (a->reason > b->reason) - (a->reason < b->reason);
    if (!order) order = slice_compare(a->detail, b->detail);
    return order ? order : slice_compare(a->fix, b->fix);
}
struct model_parameter model_parameter_clone(const struct model_parameter *x) {
    return *x;
}
bool model_parameter_equal(const struct model_parameter *a, const struct model_parameter *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MODEL_PARAMETER_TEXT:
        return slice_equal(a->text, b->text);
    case MODEL_PARAMETER_UINT:
        return a->uint == b->uint;
    case MODEL_PARAMETER_SAFE_UINT:
        return a->safe_uint == b->safe_uint;
    case MODEL_PARAMETER_SAFE_INT:
        return a->safe_int == b->safe_int;
    case MODEL_PARAMETER_BOOL:
        return a->bool_ == b->bool_;
    case MODEL_PARAMETER_ENUM:
        return slice_equal(a->enum_, b->enum_);
    default:
        return true;
    }
}
int model_parameter_compare(const struct model_parameter *a, const struct model_parameter *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MODEL_PARAMETER_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case MODEL_PARAMETER_UINT: {
        return (a->uint > b->uint) - (a->uint < b->uint);
    }
    case MODEL_PARAMETER_SAFE_UINT: {
        return (a->safe_uint > b->safe_uint) - (a->safe_uint < b->safe_uint);
    }
    case MODEL_PARAMETER_SAFE_INT: {
        return (a->safe_int > b->safe_int) - (a->safe_int < b->safe_int);
    }
    case MODEL_PARAMETER_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case MODEL_PARAMETER_ENUM: {
        return slice_compare(a->enum_, b->enum_);
    }
    default:
        return 0;
    }
}
struct location_model_param location_model_param_clone(const struct location_model_param *x) {
    struct location_model_param copy = *x;
    copy.kind = model_kind_clone(copy.kind);
    return copy;
}
bool location_model_param_equal(const struct location_model_param *a, const struct location_model_param *b) {
    return slice_equal(a->name, b->name) && model_kind_equal(a->kind, b->kind) && a->required == b->required;
}
int location_model_param_compare(const struct location_model_param *a, const struct location_model_param *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = model_kind_compare(a->kind, b->kind);
    return order ? order : (a->required > b->required) - (a->required < b->required);
}
struct model_place model_place_clone(struct model_place x) {
    return x;
}
bool model_place_equal(struct model_place a, struct model_place b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case MODEL_PLACE_OUTLET:
        return slice_equal(a.outlet, b.outlet);
    default:
        return true;
    }
}
int model_place_compare(struct model_place a, struct model_place b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case MODEL_PLACE_OUTLET: {
        return slice_compare(a.outlet, b.outlet);
    }
    default:
        return 0;
    }
}
struct location_model_param_list location_model_param_list_clone(struct location_model_param_list x) {
    struct location_model_param_list copy = COPY(x);
    EACH (item, copy) *item = location_model_param_clone(item);
    return copy;
}
bool location_model_param_list_equal(struct location_model_param_list a, struct location_model_param_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(location_model_param_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int location_model_param_list_compare(struct location_model_param_list a, struct location_model_param_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = location_model_param_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_place_list model_place_list_clone(struct model_place_list x) {
    struct model_place_list copy = COPY(x);
    return copy;
}
bool model_place_list_equal(struct model_place_list a, struct model_place_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(model_place_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int model_place_list_compare(struct model_place_list a, struct model_place_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = model_place_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_route model_route_clone(const struct model_route *x) {
    struct model_route copy = *x;
    copy.params = location_model_param_list_clone(copy.params);
    copy.places = model_place_list_clone(copy.places);
    copy.contexts = slice_list_clone(copy.contexts);
    copy.outlets = slice_list_clone(copy.outlets);
    return copy;
}
bool model_route_equal(const struct model_route *a, const struct model_route *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->pattern, b->pattern) && location_model_param_list_equal(a->params, b->params) && model_place_list_equal(a->places, b->places) && slice_list_equal(a->contexts, b->contexts) && slice_option_equal(a->default_context, b->default_context) && slice_list_equal(a->outlets, b->outlets) && slice_option_equal(a->parent, b->parent) && a->presentation == b->presentation;
}
int model_route_compare(const struct model_route *a, const struct model_route *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->pattern, b->pattern);
    if (!order) order = location_model_param_list_compare(a->params, b->params);
    if (!order) order = model_place_list_compare(a->places, b->places);
    if (!order) order = slice_list_compare(a->contexts, b->contexts);
    if (!order) order = slice_option_compare(a->default_context, b->default_context);
    if (!order) order = slice_list_compare(a->outlets, b->outlets);
    if (!order) order = slice_option_compare(a->parent, b->parent);
    return order ? order : (a->presentation > b->presentation) - (a->presentation < b->presentation);
}
struct slice_model_parameter_map slice_model_parameter_map_clone(struct slice_model_parameter_map x) {
    struct slice_model_parameter_map copy = COPY(x);
    return copy;
}
bool slice_model_parameter_map_equal(struct slice_model_parameter_map a, struct slice_model_parameter_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && model_parameter_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_model_parameter_map_compare(struct slice_model_parameter_map a, struct slice_model_parameter_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = model_parameter_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_destination model_destination_clone(const struct model_destination *x) {
    struct model_destination copy = *x;
    copy.params = slice_model_parameter_map_clone(copy.params);
    return copy;
}
bool model_destination_equal(const struct model_destination *a, const struct model_destination *b) {
    return slice_equal(a->route, b->route) && slice_model_parameter_map_equal(a->params, b->params);
}
int model_destination_compare(const struct model_destination *a, const struct model_destination *b) {
    int order = slice_compare(a->route, b->route);
    return order ? order : slice_model_parameter_map_compare(a->params, b->params);
}
struct model_destination_option model_destination_option_clone(struct model_destination_option x) {
    struct model_destination_option copy = x;
    if (copy.some) copy.value = model_destination_clone(&copy.value);
    return copy;
}
bool model_destination_option_equal(struct model_destination_option a, struct model_destination_option b) {
    return a.some == b.some && (!a.some || model_destination_equal(&a.value, &b.value));
}
int model_destination_option_compare(struct model_destination_option a, struct model_destination_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return model_destination_compare(&a.value, &b.value);
}
struct slice_model_location_map slice_model_location_map_clone(struct slice_model_location_map x) {
    struct slice_model_location_map copy = COPY(x);
    EACH (item, copy) {
        item->value = model_location_clone(&item->value);
    }
    return copy;
}
bool slice_model_location_map_equal(struct slice_model_location_map a, struct slice_model_location_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && model_location_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_model_location_map_compare(struct slice_model_location_map a, struct slice_model_location_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = model_location_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_location model_location_clone(const struct model_location *x) {
    struct model_location copy = *x;
    copy.destination = model_destination_clone(&copy.destination);
    copy.context = model_destination_option_clone(copy.context);
    copy.outlets = slice_model_location_map_clone(copy.outlets);
    return copy;
}
bool model_location_equal(const struct model_location *a, const struct model_location *b) {
    return model_destination_equal(&a->destination, &b->destination) && model_destination_option_equal(a->context, b->context) && slice_model_location_map_equal(a->outlets, b->outlets) && slice_option_equal(a->fragment, b->fragment);
}
int model_location_compare(const struct model_location *a, const struct model_location *b) {
    int order = model_destination_compare(&a->destination, &b->destination);
    if (!order) order = model_destination_option_compare(a->context, b->context);
    if (!order) order = slice_model_location_map_compare(a->outlets, b->outlets);
    return order ? order : slice_option_compare(a->fragment, b->fragment);
}
struct model_route_list model_route_list_clone(struct model_route_list x) {
    struct model_route_list copy = COPY(x);
    EACH (item, copy) *item = model_route_clone(item);
    return copy;
}
bool model_route_list_equal(struct model_route_list a, struct model_route_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(model_route_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int model_route_list_compare(struct model_route_list a, struct model_route_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = model_route_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_routes model_routes_clone(const struct model_routes *x) {
    struct model_routes copy = *x;
    copy.rows = model_route_list_clone(copy.rows);
    copy.index = SHARE(copy.index);
    return copy;
}
bool model_routes_equal(const struct model_routes *a, const struct model_routes *b) {
    return model_route_list_equal(a->rows, b->rows) && (a->index == b->index || (a->index && b->index && route_index_equal(a->index, b->index)));
}
int model_routes_compare(const struct model_routes *a, const struct model_routes *b) {
    int order = model_route_list_compare(a->rows, b->rows);
    return order ? order : (!a->index || !b->index ? !!a->index - !!b->index : route_index_compare(a->index, b->index));
}
struct slice_static_pages_map slice_static_pages_map_clone(struct slice_static_pages_map x) {
    struct slice_static_pages_map copy = COPY(x);
    EACH (item, copy) {
        item->value = static_pages_clone(&item->value);
    }
    return copy;
}
bool slice_static_pages_map_equal(struct slice_static_pages_map a, struct slice_static_pages_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && static_pages_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_static_pages_map_compare(struct slice_static_pages_map a, struct slice_static_pages_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = static_pages_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_pattern_node_list model_pattern_node_list_clone(struct model_pattern_node_list x) {
    struct model_pattern_node_list copy = COPY(x);
    EACH (item, copy) *item = model_pattern_node_clone(item);
    return copy;
}
bool model_pattern_node_list_equal(struct model_pattern_node_list a, struct model_pattern_node_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(model_pattern_node_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int model_pattern_node_list_compare(struct model_pattern_node_list a, struct model_pattern_node_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = model_pattern_node_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct route_index route_index_clone(const struct route_index *x) {
    struct route_index copy = *x;
    copy.names = slice_size_map_clone(copy.names);
    copy.pages = slice_static_pages_map_clone(copy.pages);
    copy.patterns = model_pattern_node_list_clone(copy.patterns);
    return copy;
}
bool route_index_equal(const struct route_index *a, const struct route_index *b) {
    return a->shares_urls == b->shares_urls && slice_size_map_equal(a->names, b->names) && slice_static_pages_map_equal(a->pages, b->pages) && model_pattern_node_list_equal(a->patterns, b->patterns);
}
int route_index_compare(const struct route_index *a, const struct route_index *b) {
    int order = (a->shares_urls > b->shares_urls) - (a->shares_urls < b->shares_urls);
    if (!order) order = slice_size_map_compare(a->names, b->names);
    if (!order) order = slice_static_pages_map_compare(a->pages, b->pages);
    return order ? order : model_pattern_node_list_compare(a->patterns, b->patterns);
}
struct model_shape model_shape_clone(const struct model_shape *x) {
    struct model_shape copy = *x;
    switch (copy.kind) {
    case MODEL_SHAPE_HEAP:
        copy.heap = bool_list_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool model_shape_equal(const struct model_shape *a, const struct model_shape *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MODEL_SHAPE_INLINE:
        return a->inline_ == b->inline_;
    case MODEL_SHAPE_HEAP:
        return bool_list_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int model_shape_compare(const struct model_shape *a, const struct model_shape *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MODEL_SHAPE_INLINE: {
        return (a->inline_ > b->inline_) - (a->inline_ < b->inline_);
    }
    case MODEL_SHAPE_HEAP: {
        return bool_list_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct model_shape_slice_list_set_map model_shape_slice_list_set_map_clone(struct model_shape_slice_list_set_map x) {
    struct model_shape_slice_list_set_map copy = COPY(x);
    EACH (item, copy) {
        item->key = model_shape_clone(&item->key);
        item->value = slice_list_set_clone(item->value);
    }
    return copy;
}
bool model_shape_slice_list_set_map_equal(struct model_shape_slice_list_set_map a, struct model_shape_slice_list_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(model_shape_equal(&a.at[i].key, &b.at[i].key) && slice_list_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int model_shape_slice_list_set_map_compare(struct model_shape_slice_list_set_map a, struct model_shape_slice_list_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = model_shape_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = slice_list_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shape_group shape_group_clone(const struct shape_group *x) {
    struct shape_group copy = *x;
    copy.rows = slice_list_list_clone(copy.rows);
    copy.projections = model_shape_slice_list_set_map_clone(copy.projections);
    return copy;
}
bool shape_group_equal(const struct shape_group *a, const struct shape_group *b) {
    return slice_list_list_equal(a->rows, b->rows) && model_shape_slice_list_set_map_equal(a->projections, b->projections);
}
int shape_group_compare(const struct shape_group *a, const struct shape_group *b) {
    int order = slice_list_list_compare(a->rows, b->rows);
    return order ? order : model_shape_slice_list_set_map_compare(a->projections, b->projections);
}
struct size_model_shape_pair_shape_group_map size_model_shape_pair_shape_group_map_clone(struct size_model_shape_pair_shape_group_map x) {
    struct size_model_shape_pair_shape_group_map copy = COPY(x);
    EACH (item, copy) {
        item->key = size_model_shape_pair_clone(&item->key);
        item->value = shape_group_clone(&item->value);
    }
    return copy;
}
bool size_model_shape_pair_shape_group_map_equal(struct size_model_shape_pair_shape_group_map a, struct size_model_shape_pair_shape_group_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_model_shape_pair_equal(&a.at[i].key, &b.at[i].key) && shape_group_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_model_shape_pair_shape_group_map_compare(struct size_model_shape_pair_shape_group_map a, struct size_model_shape_pair_shape_group_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_model_shape_pair_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = shape_group_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_pair_model_shape_list_map size_size_pair_model_shape_list_map_clone(struct size_size_pair_model_shape_list_map x) {
    struct size_size_pair_model_shape_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = model_shape_list_clone(item->value);
    }
    return copy;
}
bool size_size_pair_model_shape_list_map_equal(struct size_size_pair_model_shape_list_map a, struct size_size_pair_model_shape_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_pair_equal(a.at[i].key, b.at[i].key) && model_shape_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_size_pair_model_shape_list_map_compare(struct size_size_pair_model_shape_list_map a, struct size_size_pair_model_shape_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = model_shape_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_size_slice_triple_model_shape_set_map size_size_slice_triple_model_shape_set_map_clone(struct size_size_slice_triple_model_shape_set_map x) {
    struct size_size_slice_triple_model_shape_set_map copy = COPY(x);
    EACH (item, copy) {
        item->value = model_shape_set_clone(item->value);
    }
    return copy;
}
bool size_size_slice_triple_model_shape_set_map_equal(struct size_size_slice_triple_model_shape_set_map a, struct size_size_slice_triple_model_shape_set_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_slice_triple_equal(a.at[i].key, b.at[i].key) && model_shape_set_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int size_size_slice_triple_model_shape_set_map_compare(struct size_size_slice_triple_model_shape_set_map a, struct size_size_slice_triple_model_shape_set_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_slice_triple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = model_shape_set_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_shapes model_shapes_clone(const struct model_shapes *x) {
    struct model_shapes copy = *x;
    copy.groups = size_model_shape_pair_shape_group_map_clone(copy.groups);
    copy.captures = size_size_pair_model_shape_list_map_clone(copy.captures);
    copy.literals = size_size_slice_triple_model_shape_set_map_clone(copy.literals);
    return copy;
}
bool model_shapes_equal(const struct model_shapes *a, const struct model_shapes *b) {
    return size_model_shape_pair_shape_group_map_equal(a->groups, b->groups) && size_size_pair_model_shape_list_map_equal(a->captures, b->captures) && size_size_slice_triple_model_shape_set_map_equal(a->literals, b->literals);
}
int model_shapes_compare(const struct model_shapes *a, const struct model_shapes *b) {
    int order = size_model_shape_pair_shape_group_map_compare(a->groups, b->groups);
    if (!order) order = size_size_pair_model_shape_list_map_compare(a->captures, b->captures);
    return order ? order : size_size_slice_triple_model_shape_set_map_compare(a->literals, b->literals);
}
struct model_pattern_node model_pattern_node_clone(const struct model_pattern_node *x) {
    struct model_pattern_node copy = *x;
    copy.literals = slice_size_map_clone(copy.literals);
    copy.rows = size_list_clone(copy.rows);
    return copy;
}
bool model_pattern_node_equal(const struct model_pattern_node *a, const struct model_pattern_node *b) {
    return size_option_equal(a->capture, b->capture) && slice_size_map_equal(a->literals, b->literals) && size_list_equal(a->rows, b->rows);
}
int model_pattern_node_compare(const struct model_pattern_node *a, const struct model_pattern_node *b) {
    int order = size_option_compare(a->capture, b->capture);
    if (!order) order = slice_size_map_compare(a->literals, b->literals);
    return order ? order : size_list_compare(a->rows, b->rows);
}
struct path_pattern path_pattern_clone(const struct path_pattern *x) {
    struct path_pattern copy = *x;
    copy.params = location_model_param_list_clone(copy.params);
    return copy;
}
bool path_pattern_equal(const struct path_pattern *a, const struct path_pattern *b) {
    return slice_equal(a->name, b->name) && slice_equal(a->pattern, b->pattern) && location_model_param_list_equal(a->params, b->params);
}
int path_pattern_compare(const struct path_pattern *a, const struct path_pattern *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = slice_compare(a->pattern, b->pattern);
    return order ? order : location_model_param_list_compare(a->params, b->params);
}
struct redirect_redirect redirect_redirect_clone(const struct redirect_redirect *x) {
    struct redirect_redirect copy = *x;
    copy.param_map = slice_slice_pair_list_clone(copy.param_map);
    return copy;
}
bool redirect_redirect_equal(const struct redirect_redirect *a, const struct redirect_redirect *b) {
    return slice_equal(a->from_pattern, b->from_pattern) && slice_equal(a->to_route, b->to_route) && slice_slice_pair_list_equal(a->param_map, b->param_map) && a->status == b->status;
}
int redirect_redirect_compare(const struct redirect_redirect *a, const struct redirect_redirect *b) {
    int order = slice_compare(a->from_pattern, b->from_pattern);
    if (!order) order = slice_compare(a->to_route, b->to_route);
    if (!order) order = slice_slice_pair_list_compare(a->param_map, b->param_map);
    return order ? order : (a->status > b->status) - (a->status < b->status);
}
struct resolved_redirect resolved_redirect_clone(const struct resolved_redirect *x) {
    struct resolved_redirect copy = *x;
    copy.location = model_location_clone(&copy.location);
    return copy;
}
bool resolved_redirect_equal(const struct resolved_redirect *a, const struct resolved_redirect *b) {
    return slice_equal(a->url, b->url) && model_location_equal(&a->location, &b->location) && a->redirected == b->redirected && u16_option_equal(a->status, b->status);
}
int resolved_redirect_compare(const struct resolved_redirect *a, const struct resolved_redirect *b) {
    int order = slice_compare(a->url, b->url);
    if (!order) order = model_location_compare(&a->location, &b->location);
    if (!order) order = (a->redirected > b->redirected) - (a->redirected < b->redirected);
    return order ? order : u16_option_compare(a->status, b->status);
}
struct redirect_redirect_list redirect_redirect_list_clone(struct redirect_redirect_list x) {
    struct redirect_redirect_list copy = COPY(x);
    EACH (item, copy) *item = redirect_redirect_clone(item);
    return copy;
}
bool redirect_redirect_list_equal(struct redirect_redirect_list a, struct redirect_redirect_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(redirect_redirect_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int redirect_redirect_list_compare(struct redirect_redirect_list a, struct redirect_redirect_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = redirect_redirect_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct redirect_table redirect_table_clone(const struct redirect_table *x) {
    struct redirect_table copy = *x;
    copy.rules = redirect_redirect_list_clone(copy.rules);
    return copy;
}
bool redirect_table_equal(const struct redirect_table *a, const struct redirect_table *b) {
    return (a->routes == b->routes || (a->routes && b->routes && model_routes_equal(a->routes, b->routes))) && redirect_redirect_list_equal(a->rules, b->rules);
}
int redirect_table_compare(const struct redirect_table *a, const struct redirect_table *b) {
    int order = (!a->routes || !b->routes ? !!a->routes - !!b->routes : model_routes_compare(a->routes, b->routes));
    return order ? order : redirect_redirect_list_compare(a->rules, b->rules);
}
struct window_policy_list window_policy_list_clone(struct window_policy_list x) {
    struct window_policy_list copy = COPY(x);
    return copy;
}
bool window_policy_list_equal(struct window_policy_list a, struct window_policy_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i] == b.at[i])) return false;
    return true;
}
int window_policy_list_compare(struct window_policy_list a, struct window_policy_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i] > b.at[i]) - (a.at[i] < b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_parameter_option model_parameter_option_clone(struct model_parameter_option x) {
    return x;
}
bool model_parameter_option_equal(struct model_parameter_option a, struct model_parameter_option b) {
    return a.some == b.some && (!a.some || model_parameter_equal(&a.value, &b.value));
}
int model_parameter_option_compare(struct model_parameter_option a, struct model_parameter_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return model_parameter_compare(&a.value, &b.value);
}
struct declared_declared_list declared_declared_list_clone(struct declared_declared_list x) {
    struct declared_declared_list copy = COPY(x);
    EACH (item, copy) *item = declared_declared_clone(item);
    return copy;
}
bool declared_declared_list_equal(struct declared_declared_list a, struct declared_declared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(declared_declared_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int declared_declared_list_compare(struct declared_declared_list a, struct declared_declared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = declared_declared_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct declared_param_list declared_param_list_clone(struct declared_param_list x) {
    struct declared_param_list copy = COPY(x);
    EACH (item, copy) *item = declared_param_clone(item);
    return copy;
}
bool declared_param_list_equal(struct declared_param_list a, struct declared_param_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(declared_param_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int declared_param_list_compare(struct declared_param_list a, struct declared_param_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = declared_param_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct location_model_param_list_list location_model_param_list_list_clone(struct location_model_param_list_list x) {
    struct location_model_param_list_list copy = COPY(x);
    EACH (item, copy) *item = location_model_param_list_clone((*item));
    return copy;
}
bool location_model_param_list_list_equal(struct location_model_param_list_list a, struct location_model_param_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(location_model_param_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int location_model_param_list_list_compare(struct location_model_param_list_list a, struct location_model_param_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = location_model_param_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct window_policy_slice_option_pair window_policy_slice_option_pair_clone(struct window_policy_slice_option_pair x) {
    return x;
}
bool window_policy_slice_option_pair_equal(struct window_policy_slice_option_pair a, struct window_policy_slice_option_pair b) {
    return a.first == b.first && slice_option_equal(a.second, b.second);
}
int window_policy_slice_option_pair_compare(struct window_policy_slice_option_pair a, struct window_policy_slice_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_option_compare(a.second, b.second);
}
struct window_policy_option window_policy_option_clone(struct window_policy_option x) {
    return x;
}
bool window_policy_option_equal(struct window_policy_option a, struct window_policy_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int window_policy_option_compare(struct window_policy_option a, struct window_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct size_model_shape_pair size_model_shape_pair_clone(const struct size_model_shape_pair *x) {
    struct size_model_shape_pair copy = *x;
    copy.second = model_shape_clone(&copy.second);
    return copy;
}
bool size_model_shape_pair_equal(const struct size_model_shape_pair *a, const struct size_model_shape_pair *b) {
    return a->first == b->first && model_shape_equal(&a->second, &b->second);
}
int size_model_shape_pair_compare(const struct size_model_shape_pair *a, const struct size_model_shape_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : model_shape_compare(&a->second, &b->second);
}
struct model_shape_list model_shape_list_clone(struct model_shape_list x) {
    struct model_shape_list copy = COPY(x);
    EACH (item, copy) *item = model_shape_clone(item);
    return copy;
}
bool model_shape_list_equal(struct model_shape_list a, struct model_shape_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(model_shape_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int model_shape_list_compare(struct model_shape_list a, struct model_shape_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = model_shape_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_shape_set model_shape_set_clone(struct model_shape_set x) {
    struct model_shape_set copy = COPY(x);
    EACH (item, copy) *item = model_shape_clone(item);
    return copy;
}
bool model_shape_set_equal(struct model_shape_set a, struct model_shape_set b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(model_shape_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int model_shape_set_compare(struct model_shape_set a, struct model_shape_set b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = model_shape_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_shape_ref_list model_shape_ref_list_clone(struct model_shape_ref_list x) {
    struct model_shape_ref_list copy = COPY(x);
    return copy;
}
bool model_shape_ref_list_equal(struct model_shape_ref_list a, struct model_shape_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && model_shape_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int model_shape_ref_list_compare(struct model_shape_ref_list a, struct model_shape_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : model_shape_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct path_pattern_list path_pattern_list_clone(struct path_pattern_list x) {
    struct path_pattern_list copy = COPY(x);
    EACH (item, copy) *item = path_pattern_clone(item);
    return copy;
}
bool path_pattern_list_equal(struct path_pattern_list a, struct path_pattern_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(path_pattern_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int path_pattern_list_compare(struct path_pattern_list a, struct path_pattern_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = path_pattern_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_route_ref_slice_pair_list model_route_ref_slice_pair_list_clone(struct model_route_ref_slice_pair_list x) {
    struct model_route_ref_slice_pair_list copy = COPY(x);
    return copy;
}
bool model_route_ref_slice_pair_list_equal(struct model_route_ref_slice_pair_list a, struct model_route_ref_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(model_route_ref_slice_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int model_route_ref_slice_pair_list_compare(struct model_route_ref_slice_pair_list a, struct model_route_ref_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = model_route_ref_slice_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct model_route_ref_slice_pair model_route_ref_slice_pair_clone(struct model_route_ref_slice_pair x) {
    return x;
}
bool model_route_ref_slice_pair_equal(struct model_route_ref_slice_pair a, struct model_route_ref_slice_pair b) {
    return (a.first == b.first || (a.first && b.first && model_route_equal(a.first, b.first))) && slice_equal(a.second, b.second);
}
int model_route_ref_slice_pair_compare(struct model_route_ref_slice_pair a, struct model_route_ref_slice_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : model_route_compare(a.first, b.first));
    return order ? order : slice_compare(a.second, b.second);
}
struct path_pattern_slice_pair_list path_pattern_slice_pair_list_clone(struct path_pattern_slice_pair_list x) {
    struct path_pattern_slice_pair_list copy = COPY(x);
    EACH (item, copy) *item = path_pattern_slice_pair_clone(item);
    return copy;
}
bool path_pattern_slice_pair_list_equal(struct path_pattern_slice_pair_list a, struct path_pattern_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(path_pattern_slice_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int path_pattern_slice_pair_list_compare(struct path_pattern_slice_pair_list a, struct path_pattern_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = path_pattern_slice_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct path_pattern_slice_pair path_pattern_slice_pair_clone(const struct path_pattern_slice_pair *x) {
    struct path_pattern_slice_pair copy = *x;
    copy.first = path_pattern_clone(&copy.first);
    return copy;
}
bool path_pattern_slice_pair_equal(const struct path_pattern_slice_pair *a, const struct path_pattern_slice_pair *b) {
    return path_pattern_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int path_pattern_slice_pair_compare(const struct path_pattern_slice_pair *a, const struct path_pattern_slice_pair *b) {
    int order = path_pattern_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct slice_static_pages_pair_list slice_static_pages_pair_list_clone(struct slice_static_pages_pair_list x) {
    struct slice_static_pages_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_static_pages_pair_clone(item);
    return copy;
}
bool slice_static_pages_pair_list_equal(struct slice_static_pages_pair_list a, struct slice_static_pages_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_static_pages_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_static_pages_pair_list_compare(struct slice_static_pages_pair_list a, struct slice_static_pages_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_static_pages_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_static_pages_pair slice_static_pages_pair_clone(const struct slice_static_pages_pair *x) {
    struct slice_static_pages_pair copy = *x;
    copy.second = static_pages_clone(&copy.second);
    return copy;
}
bool slice_static_pages_pair_equal(const struct slice_static_pages_pair *a, const struct slice_static_pages_pair *b) {
    return slice_equal(a->first, b->first) && static_pages_equal(&a->second, &b->second);
}
int slice_static_pages_pair_compare(const struct slice_static_pages_pair *a, const struct slice_static_pages_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : static_pages_compare(&a->second, &b->second);
}
struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple_clone(const struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple *x) {
    struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple copy = *x;
    copy.first = declared_declared_list_clone(copy.first);
    copy.second = slice_list_clone(copy.second);
    copy.third = slice_list_clone(copy.third);
    copy.fourth = declared_param_list_clone(copy.fourth);
    copy.fifth = redirect_redirect_list_clone(copy.fifth);
    copy.sixth = window_policy_list_clone(copy.sixth);
    return copy;
}
bool declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple_equal(const struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple *a, const struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple *b) {
    return declared_declared_list_equal(a->first, b->first) && slice_list_equal(a->second, b->second) && slice_list_equal(a->third, b->third) && declared_param_list_equal(a->fourth, b->fourth) && redirect_redirect_list_equal(a->fifth, b->fifth) && window_policy_list_equal(a->sixth, b->sixth);
}
int declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple_compare(const struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple *a, const struct declared_declared_list_slice_list_slice_list_declared_param_list_redirect_redirect_list_window_policy_list_tuple *b) {
    int order = declared_declared_list_compare(a->first, b->first);
    if (!order) order = slice_list_compare(a->second, b->second);
    if (!order) order = slice_list_compare(a->third, b->third);
    if (!order) order = declared_param_list_compare(a->fourth, b->fourth);
    if (!order) order = redirect_redirect_list_compare(a->fifth, b->fifth);
    return order ? order : window_policy_list_compare(a->sixth, b->sixth);
}
struct model_refusal_option model_refusal_option_clone(struct model_refusal_option x) {
    return x;
}
bool model_refusal_option_equal(struct model_refusal_option a, struct model_refusal_option b) {
    return a.some == b.some && (!a.some || model_refusal_equal(&a.value, &b.value));
}
int model_refusal_option_compare(struct model_refusal_option a, struct model_refusal_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return model_refusal_compare(&a.value, &b.value);
}
int size_model_shape_pair_order(const void *a, const void *b) {
    return size_model_shape_pair_compare(&(*(const struct size_model_shape_pair *)a), &(*(const struct size_model_shape_pair *)b));
}
int model_shape_order(const void *a, const void *b) {
    return model_shape_compare(&(*(const struct model_shape *)a), &(*(const struct model_shape *)b));
}
