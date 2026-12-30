// Copies, equality and order of the types of types.h.
#include "types.h"

struct lets lets_clone(const struct lets *x) {
    struct lets copy = *x;
    copy.bound = slice_syntax_span_pair_list_clone(copy.bound);
    copy.later = slice_syntax_span_pair_list_clone(copy.later);
    copy.patterns = slice_syntax_span_pair_list_clone(copy.patterns);
    return copy;
}
bool lets_equal(const struct lets *a, const struct lets *b) {
    return slice_syntax_span_pair_list_equal(a->bound, b->bound) && slice_syntax_span_pair_list_equal(a->later, b->later) && slice_syntax_span_pair_list_equal(a->patterns, b->patterns);
}
int lets_compare(const struct lets *a, const struct lets *b) {
    int order = slice_syntax_span_pair_list_compare(a->bound, b->bound);
    if (!order) order = slice_syntax_span_pair_list_compare(a->later, b->later);
    return order ? order : slice_syntax_span_pair_list_compare(a->patterns, b->patterns);
}
struct actions_names actions_names_clone(const struct actions_names *x) {
    struct actions_names copy = *x;
    copy.states = slice_size_map_clone(copy.states);
    copy.mutations = slice_size_map_clone(copy.mutations);
    copy.actions = slice_size_map_clone(copy.actions);
    return copy;
}
bool actions_names_equal(const struct actions_names *a, const struct actions_names *b) {
    return (a->c == b->c || (a->c && b->c && ast_component_equal(a->c, b->c))) && slice_size_map_equal(a->states, b->states) && slice_size_map_equal(a->mutations, b->mutations) && slice_size_map_equal(a->actions, b->actions);
}
int actions_names_compare(const struct actions_names *a, const struct actions_names *b) {
    int order = (!a->c || !b->c ? !!a->c - !!b->c : ast_component_compare(a->c, b->c));
    if (!order) order = slice_size_map_compare(a->states, b->states);
    if (!order) order = slice_size_map_compare(a->mutations, b->mutations);
    return order ? order : slice_size_map_compare(a->actions, b->actions);
}
struct actions_cx actions_cx_clone(const struct actions_cx *x) {
    struct actions_cx copy = *x;
    copy.written = size_list_clone(copy.written);
    return copy;
}
bool actions_cx_equal(const struct actions_cx *a, const struct actions_cx *b) {
    return (a->c == b->c || (a->c && b->c && ast_component_equal(a->c, b->c))) && (a->names == b->names || (a->names && b->names && actions_names_equal(a->names, b->names))) && (a->ct == b->ct || (a->ct && b->ct && component_types_equal(a->ct, b->ct))) && (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes))) && (a->sink == b->sink || (a->sink && b->sink && sink_sink_equal(a->sink, b->sink))) && a->lifted == b->lifted && (a->bindings == b->bindings || (a->bindings && b->bindings && calls_bindings_equal(a->bindings, b->bindings))) && size_list_equal(a->written, b->written);
}
int actions_cx_compare(const struct actions_cx *a, const struct actions_cx *b) {
    int order = (!a->c || !b->c ? !!a->c - !!b->c : ast_component_compare(a->c, b->c));
    if (!order) order = (!a->names || !b->names ? !!a->names - !!b->names : actions_names_compare(a->names, b->names));
    if (!order) order = (!a->ct || !b->ct ? !!a->ct - !!b->ct : component_types_compare(a->ct, b->ct));
    if (!order) order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
    if (!order) order = (!a->sink || !b->sink ? !!a->sink - !!b->sink : sink_sink_compare(a->sink, b->sink));
    if (!order) order = (a->lifted > b->lifted) - (a->lifted < b->lifted);
    if (!order) order = (!a->bindings || !b->bindings ? !!a->bindings - !!b->bindings : calls_bindings_compare(a->bindings, b->bindings));
    return order ? order : size_list_compare(a->written, b->written);
}
struct bounds_wrapper bounds_wrapper_clone(const struct bounds_wrapper *x) {
    return *x;
}
bool bounds_wrapper_equal(const struct bounds_wrapper *a, const struct bounds_wrapper *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BOUNDS_WRAPPER_BOUNDED:
        return a->bounded == b->bounded;
    default:
        return true;
    }
}
int bounds_wrapper_compare(const struct bounds_wrapper *a, const struct bounds_wrapper *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BOUNDS_WRAPPER_BOUNDED: {
        return (a->bounded > b->bounded) - (a->bounded < b->bounded);
    }
    default:
        return 0;
    }
}
struct slice_expr_ref_types_scope_ref_pair_map slice_expr_ref_types_scope_ref_pair_map_clone(struct slice_expr_ref_types_scope_ref_pair_map x) {
    struct slice_expr_ref_types_scope_ref_pair_map copy = COPY(x);
    return copy;
}
bool slice_expr_ref_types_scope_ref_pair_map_equal(struct slice_expr_ref_types_scope_ref_pair_map a, struct slice_expr_ref_types_scope_ref_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && expr_ref_types_scope_ref_pair_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_expr_ref_types_scope_ref_pair_map_compare(struct slice_expr_ref_types_scope_ref_pair_map a, struct slice_expr_ref_types_scope_ref_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = expr_ref_types_scope_ref_pair_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_ty_list_option_list types_ty_list_option_list_clone(struct types_ty_list_option_list x) {
    struct types_ty_list_option_list copy = COPY(x);
    EACH (item, copy) *item = types_ty_list_option_clone((*item));
    return copy;
}
bool types_ty_list_option_list_equal(struct types_ty_list_option_list a, struct types_ty_list_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(types_ty_list_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int types_ty_list_option_list_compare(struct types_ty_list_option_list a, struct types_ty_list_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = types_ty_list_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct calls_bindings calls_bindings_clone(const struct calls_bindings *x) {
    struct calls_bindings copy = *x;
    copy.curried = slice_expr_ref_types_scope_ref_pair_map_clone(copy.curried);
    copy.component_params = types_ty_list_option_list_clone(copy.component_params);
    return copy;
}
bool calls_bindings_equal(const struct calls_bindings *a, const struct calls_bindings *b) {
    return slice_expr_ref_types_scope_ref_pair_map_equal(a->curried, b->curried) && types_ty_list_option_list_equal(a->component_params, b->component_params);
}
int calls_bindings_compare(const struct calls_bindings *a, const struct calls_bindings *b) {
    int order = slice_expr_ref_types_scope_ref_pair_map_compare(a->curried, b->curried);
    return order ? order : types_ty_list_option_list_compare(a->component_params, b->component_params);
}
struct handlers handlers_clone(const struct handlers *x) {
    struct handlers copy = *x;
    copy.actions = slice_size_map_clone(copy.actions);
    copy.instances = u32_list_clone(copy.instances);
    copy.siblings = u32_size_size_expr_ref_triple_list_map_clone(copy.siblings);
    return copy;
}
bool handlers_equal(const struct handlers *a, const struct handlers *b) {
    return slice_size_map_equal(a->actions, b->actions) && u32_list_equal(a->instances, b->instances) && u32_size_size_expr_ref_triple_list_map_equal(a->siblings, b->siblings) && a->late_select == b->late_select;
}
int handlers_compare(const struct handlers *a, const struct handlers *b) {
    int order = slice_size_map_compare(a->actions, b->actions);
    if (!order) order = u32_list_compare(a->instances, b->instances);
    if (!order) order = u32_size_size_expr_ref_triple_list_map_compare(a->siblings, b->siblings);
    return order ? order : (a->late_select > b->late_select) - (a->late_select < b->late_select);
}
struct collections collections_clone(const struct collections *x) {
    struct collections copy = *x;
    copy.declarations = collection_decl_list_clone(copy.declarations);
    copy.writes = syntax_span_collection_write_map_clone(copy.writes);
    copy.owners = u32_u32_pair_syntax_span_map_clone(copy.owners);
    copy.results = syntax_span_slice_syntax_span_map_map_clone(copy.results);
    copy.reads = syntax_span_set_clone(copy.reads);
    copy.names = syntax_span_syntax_span_map_clone(copy.names);
    copy.component_spans = slice_syntax_span_map_clone(copy.component_spans);
    return copy;
}
bool collections_equal(const struct collections *a, const struct collections *b) {
    return collection_decl_list_equal(a->declarations, b->declarations) && syntax_span_collection_write_map_equal(a->writes, b->writes) && u32_u32_pair_syntax_span_map_equal(a->owners, b->owners) && syntax_span_slice_syntax_span_map_map_equal(a->results, b->results) && syntax_span_set_equal(a->reads, b->reads) && syntax_span_syntax_span_map_equal(a->names, b->names) && slice_syntax_span_map_equal(a->component_spans, b->component_spans);
}
int collections_compare(const struct collections *a, const struct collections *b) {
    int order = collection_decl_list_compare(a->declarations, b->declarations);
    if (!order) order = syntax_span_collection_write_map_compare(a->writes, b->writes);
    if (!order) order = u32_u32_pair_syntax_span_map_compare(a->owners, b->owners);
    if (!order) order = syntax_span_slice_syntax_span_map_map_compare(a->results, b->results);
    if (!order) order = syntax_span_set_compare(a->reads, b->reads);
    if (!order) order = syntax_span_syntax_span_map_compare(a->names, b->names);
    return order ? order : slice_syntax_span_map_compare(a->component_spans, b->component_spans);
}
struct component_expansion component_expansion_clone(const struct component_expansion *x) {
    struct component_expansion copy = *x;
    copy.owners = inline_owner_list_option_clone(copy.owners);
    copy.component_params = types_ty_list_option_list_clone(copy.component_params);
    return copy;
}
bool component_expansion_equal(const struct component_expansion *a, const struct component_expansion *b) {
    return inline_owner_list_option_equal(a->owners, b->owners) && (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && (a->expanded == b->expanded || (a->expanded && b->expanded && expanded_equal(a->expanded, b->expanded))) && types_ty_list_option_list_equal(a->component_params, b->component_params);
}
int component_expansion_compare(const struct component_expansion *a, const struct component_expansion *b) {
    int order = inline_owner_list_option_compare(a->owners, b->owners);
    if (!order) order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = (!a->expanded || !b->expanded ? !!a->expanded - !!b->expanded : expanded_compare(a->expanded, b->expanded));
    return order ? order : types_ty_list_option_list_compare(a->component_params, b->component_params);
}
struct dependencies dependencies_clone(const struct dependencies *x) {
    struct dependencies copy = *x;
    copy.reads = size_list_list_clone(copy.reads);
    copy.order = size_list_clone(copy.order);
    copy.cyclic = bool_list_clone(copy.cyclic);
    return copy;
}
bool dependencies_equal(const struct dependencies *a, const struct dependencies *b) {
    return size_list_list_equal(a->reads, b->reads) && size_list_equal(a->order, b->order) && bool_list_equal(a->cyclic, b->cyclic);
}
int dependencies_compare(const struct dependencies *a, const struct dependencies *b) {
    int order = size_list_list_compare(a->reads, b->reads);
    if (!order) order = size_list_compare(a->order, b->order);
    return order ? order : bool_list_compare(a->cyclic, b->cyclic);
}
struct status_ref status_ref_clone(const struct status_ref *x) {
    return *x;
}
bool status_ref_equal(const struct status_ref *a, const struct status_ref *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STATUS_REF_RESOURCE:
        return a->resource == b->resource;
    case STATUS_REF_MUTATION:
        return a->mutation == b->mutation;
    case STATUS_REF_COLLECTION:
        return syntax_span_equal(a->collection, b->collection);
    case STATUS_REF_WRITE:
        return syntax_span_equal(a->write, b->write);
    default:
        return true;
    }
}
int status_ref_compare(const struct status_ref *a, const struct status_ref *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STATUS_REF_RESOURCE: {
        return (a->resource > b->resource) - (a->resource < b->resource);
    }
    case STATUS_REF_MUTATION: {
        return (a->mutation > b->mutation) - (a->mutation < b->mutation);
    }
    case STATUS_REF_COLLECTION: {
        return syntax_span_compare(a->collection, b->collection);
    }
    case STATUS_REF_WRITE: {
        return syntax_span_compare(a->write, b->write);
    }
    default:
        return 0;
    }
}
struct name_index name_index_clone(const struct name_index *x) {
    struct name_index copy = *x;
    copy.slots = u32_list_clone(copy.slots);
    return copy;
}
bool name_index_equal(const struct name_index *a, const struct name_index *b) {
    return u32_list_equal(a->slots, b->slots);
}
int name_index_compare(const struct name_index *a, const struct name_index *b) {
    return u32_list_compare(a->slots, b->slots);
}
struct slice_ref_types_ty_triple_list slice_ref_types_ty_triple_list_clone(struct slice_ref_types_ty_triple_list x) {
    struct slice_ref_types_ty_triple_list copy = COPY(x);
    EACH (item, copy) *item = slice_ref_types_ty_triple_clone(item);
    return copy;
}
bool slice_ref_types_ty_triple_list_equal(struct slice_ref_types_ty_triple_list a, struct slice_ref_types_ty_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_ref_types_ty_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_ref_types_ty_triple_list_compare(struct slice_ref_types_ty_triple_list a, struct slice_ref_types_ty_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_ref_types_ty_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct name_index_option name_index_option_clone(struct name_index_option x) {
    struct name_index_option copy = x;
    if (copy.some) copy.value = name_index_clone(&copy.value);
    return copy;
}
bool name_index_option_equal(struct name_index_option a, struct name_index_option b) {
    return a.some == b.some && (!a.some || name_index_equal(&a.value, &b.value));
}
int name_index_option_compare(struct name_index_option a, struct name_index_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return name_index_compare(&a.value, &b.value);
}
struct frame_frame frame_frame_clone(const struct frame_frame *x) {
    struct frame_frame copy = *x;
    copy.names = slice_ref_types_ty_triple_list_clone(copy.names);
    copy.index = name_index_option_clone(copy.index);
    return copy;
}
bool frame_frame_equal(const struct frame_frame *a, const struct frame_frame *b) {
    return slice_ref_types_ty_triple_list_equal(a->names, b->names) && a->region == b->region && name_index_option_equal(a->index, b->index);
}
int frame_frame_compare(const struct frame_frame *a, const struct frame_frame *b) {
    int order = slice_ref_types_ty_triple_list_compare(a->names, b->names);
    if (!order) order = (a->region > b->region) - (a->region < b->region);
    return order ? order : name_index_option_compare(a->index, b->index);
}
struct hole_info hole_info_clone(const struct hole_info *x) {
    struct hole_info copy = *x;
    copy.in_scope = slice_slice_pair_list_clone(copy.in_scope);
    copy.candidates = slice_list_clone(copy.candidates);
    return copy;
}
bool hole_info_equal(const struct hole_info *a, const struct hole_info *b) {
    return slice_equal(a->context, b->context) && slice_equal(a->expected, b->expected) && slice_slice_pair_list_equal(a->in_scope, b->in_scope) && slice_list_equal(a->candidates, b->candidates);
}
int hole_info_compare(const struct hole_info *a, const struct hole_info *b) {
    int order = slice_compare(a->context, b->context);
    if (!order) order = slice_compare(a->expected, b->expected);
    if (!order) order = slice_slice_pair_list_compare(a->in_scope, b->in_scope);
    return order ? order : slice_list_compare(a->candidates, b->candidates);
}
struct types_ty_list types_ty_list_clone(struct types_ty_list x) {
    struct types_ty_list copy = COPY(x);
    EACH (item, copy) *item = types_ty_clone(item);
    return copy;
}
bool types_ty_list_equal(struct types_ty_list a, struct types_ty_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(types_ty_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int types_ty_list_compare(struct types_ty_list a, struct types_ty_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = types_ty_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_ty_list_option types_ty_list_option_clone(struct types_ty_list_option x) {
    struct types_ty_list_option copy = x;
    if (copy.some) copy.value = types_ty_list_clone(copy.value);
    return copy;
}
bool types_ty_list_option_equal(struct types_ty_list_option a, struct types_ty_list_option b) {
    return a.some == b.some && (!a.some || types_ty_list_equal(a.value, b.value));
}
int types_ty_list_option_compare(struct types_ty_list_option a, struct types_ty_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_ty_list_compare(a.value, b.value);
}
struct types_ty types_ty_clone(const struct types_ty *x) {
    struct types_ty copy = *x;
    switch (copy.kind) {
    case TYPES_TY_ENUM:
        copy.enum_ = slice_list_clone(copy.enum_);
        break;
    case TYPES_TY_OPTION:
        copy.option = copy.option ? BOX(types_ty_clone(copy.option)) : nullptr;
        break;
    case TYPES_TY_LIST:
        copy.list = copy.list ? BOX(types_ty_clone(copy.list)) : nullptr;
        break;
    case TYPES_TY_BOUNDED_LIST:
        copy.bounded_list.item = copy.bounded_list.item ? BOX(types_ty_clone(copy.bounded_list.item)) : nullptr;
        break;
    case TYPES_TY_ACTION:
        copy.action = types_ty_list_option_clone(copy.action);
        break;
    default:
        break;
    }
    return copy;
}
bool types_ty_equal(const struct types_ty *a, const struct types_ty *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TYPES_TY_ENUM:
        return slice_list_equal(a->enum_, b->enum_);
    case TYPES_TY_ID:
        return slice_equal(a->id.entity, b->id.entity) && a->id.carrier == b->id.carrier;
    case TYPES_TY_TAGGED_ENUM:
        return slice_equal(a->tagged_enum, b->tagged_enum);
    case TYPES_TY_OPTION:
        return (a->option == b->option || (a->option && b->option && types_ty_equal(a->option, b->option)));
    case TYPES_TY_LIST:
        return (a->list == b->list || (a->list && b->list && types_ty_equal(a->list, b->list)));
    case TYPES_TY_BOUNDED_LIST:
        return (a->bounded_list.item == b->bounded_list.item || (a->bounded_list.item && b->bounded_list.item && types_ty_equal(a->bounded_list.item, b->bounded_list.item))) && a->bounded_list.maximum == b->bounded_list.maximum;
    case TYPES_TY_RECORD:
        return slice_equal(a->record, b->record);
    case TYPES_TY_ACTION:
        return types_ty_list_option_equal(a->action, b->action);
    default:
        return true;
    }
}
int types_ty_compare(const struct types_ty *a, const struct types_ty *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TYPES_TY_ENUM: {
        return slice_list_compare(a->enum_, b->enum_);
    }
    case TYPES_TY_ID: {
        int order = slice_compare(a->id.entity, b->id.entity);
        return order ? order : (a->id.carrier > b->id.carrier) - (a->id.carrier < b->id.carrier);
    }
    case TYPES_TY_TAGGED_ENUM: {
        return slice_compare(a->tagged_enum, b->tagged_enum);
    }
    case TYPES_TY_OPTION: {
        return (!a->option || !b->option ? !!a->option - !!b->option : types_ty_compare(a->option, b->option));
    }
    case TYPES_TY_LIST: {
        return (!a->list || !b->list ? !!a->list - !!b->list : types_ty_compare(a->list, b->list));
    }
    case TYPES_TY_BOUNDED_LIST: {
        int order = (!a->bounded_list.item || !b->bounded_list.item ? !!a->bounded_list.item - !!b->bounded_list.item : types_ty_compare(a->bounded_list.item, b->bounded_list.item));
        return order ? order : (a->bounded_list.maximum > b->bounded_list.maximum) - (a->bounded_list.maximum < b->bounded_list.maximum);
    }
    case TYPES_TY_RECORD: {
        return slice_compare(a->record, b->record);
    }
    case TYPES_TY_ACTION: {
        return types_ty_list_option_compare(a->action, b->action);
    }
    default:
        return 0;
    }
}
struct expected expected_clone(const struct expected *x) {
    struct expected copy = *x;
    switch (copy.kind) {
    case EXPECTED_TY:
        copy.ty = types_ty_clone(&copy.ty);
        break;
    case EXPECTED_VIEW_EVENT:
        copy.view_event = slice_list_clone(copy.view_event);
        break;
    default:
        break;
    }
    return copy;
}
bool expected_equal(const struct expected *a, const struct expected *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EXPECTED_TY:
        return types_ty_equal(&a->ty, &b->ty);
    case EXPECTED_VIEW_EVENT:
        return slice_list_equal(a->view_event, b->view_event);
    case EXPECTED_ACTION_FOR:
        return slice_equal(a->action_for.event, b->action_for.event) && slice_option_equal(a->action_for.control, b->action_for.control);
    default:
        return true;
    }
}
int expected_compare(const struct expected *a, const struct expected *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EXPECTED_TY: {
        return types_ty_compare(&a->ty, &b->ty);
    }
    case EXPECTED_VIEW_EVENT: {
        return slice_list_compare(a->view_event, b->view_event);
    }
    case EXPECTED_ACTION_FOR: {
        int order = slice_compare(a->action_for.event, b->action_for.event);
        return order ? order : slice_option_compare(a->action_for.control, b->action_for.control);
    }
    default:
        return 0;
    }
}
struct hole_walker hole_walker_clone(const struct hole_walker *x) {
    return *x;
}
bool hole_walker_equal(const struct hole_walker *a, const struct hole_walker *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && (a->types == b->types || (a->types && b->types && types_equal(a->types, b->types))) && (a->holes == b->holes || (a->holes && b->holes && syntax_span_hole_info_map_equal((*a->holes), (*b->holes))));
}
int hole_walker_compare(const struct hole_walker *a, const struct hole_walker *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = (!a->types || !b->types ? !!a->types - !!b->types : types_compare(a->types, b->types));
    return order ? order : (!a->holes || !b->holes ? !!a->holes - !!b->holes : syntax_span_hole_info_map_compare((*a->holes), (*b->holes)));
}
struct size_types_scope_map size_types_scope_map_clone(struct size_types_scope_map x) {
    struct size_types_scope_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_scope_clone(&item->value);
    }
    return copy;
}
bool size_types_scope_map_equal(struct size_types_scope_map a, struct size_types_scope_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && types_scope_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_types_scope_map_compare(struct size_types_scope_map a, struct size_types_scope_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = types_scope_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct inject_cache inject_cache_clone(const struct inject_cache *x) {
    struct inject_cache copy = *x;
    copy.component_index = slice_size_map_clone(copy.component_index);
    copy.scopes = size_types_scope_map_clone(copy.scopes);
    copy.checked = size_u64_pair_u32_size_pair_map_clone(copy.checked);
    copy.unexpanded = slice_set_clone(copy.unexpanded);
    copy.drawing = slice_set_clone(copy.drawing);
    return copy;
}
bool inject_cache_equal(const struct inject_cache *a, const struct inject_cache *b) {
    return slice_size_map_equal(a->component_index, b->component_index) && size_types_scope_map_equal(a->scopes, b->scopes) && size_u64_pair_u32_size_pair_map_equal(a->checked, b->checked) && slice_set_equal(a->unexpanded, b->unexpanded) && slice_set_equal(a->drawing, b->drawing);
}
int inject_cache_compare(const struct inject_cache *a, const struct inject_cache *b) {
    int order = slice_size_map_compare(a->component_index, b->component_index);
    if (!order) order = size_types_scope_map_compare(a->scopes, b->scopes);
    if (!order) order = size_u64_pair_u32_size_pair_map_compare(a->checked, b->checked);
    if (!order) order = slice_set_compare(a->unexpanded, b->unexpanded);
    return order ? order : slice_set_compare(a->drawing, b->drawing);
}
struct injects_provider_list injects_provider_list_clone(struct injects_provider_list x) {
    struct injects_provider_list copy = COPY(x);
    EACH (item, copy) *item = injects_provider_clone(item);
    return copy;
}
bool injects_provider_list_equal(struct injects_provider_list a, struct injects_provider_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(injects_provider_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int injects_provider_list_compare(struct injects_provider_list a, struct injects_provider_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = injects_provider_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct provide_env provide_env_clone(const struct provide_env *x) {
    struct provide_env copy = *x;
    copy.stack = injects_provider_list_clone(copy.stack);
    copy.by_name = slice_size_list_map_clone(copy.by_name);
    copy.sig_stack = u64_list_clone(copy.sig_stack);
    return copy;
}
bool provide_env_equal(const struct provide_env *a, const struct provide_env *b) {
    return injects_provider_list_equal(a->stack, b->stack) && slice_size_list_map_equal(a->by_name, b->by_name) && a->sig == b->sig && u64_list_equal(a->sig_stack, b->sig_stack);
}
int provide_env_compare(const struct provide_env *a, const struct provide_env *b) {
    int order = injects_provider_list_compare(a->stack, b->stack);
    if (!order) order = slice_size_list_map_compare(a->by_name, b->by_name);
    if (!order) order = (a->sig > b->sig) - (a->sig < b->sig);
    return order ? order : u64_list_compare(a->sig_stack, b->sig_stack);
}
struct injects_provider injects_provider_clone(const struct injects_provider *x) {
    struct injects_provider copy = *x;
    copy.ty = types_ty_clone(&copy.ty);
    return copy;
}
bool injects_provider_equal(const struct injects_provider *a, const struct injects_provider *b) {
    return (a->binding == b->binding || (a->binding && b->binding && ast_binding_equal(a->binding, b->binding))) && types_ty_equal(&a->ty, &b->ty) && a->ty_hash == b->ty_hash && a->computed_action == b->computed_action;
}
int injects_provider_compare(const struct injects_provider *a, const struct injects_provider *b) {
    int order = (!a->binding || !b->binding ? !!a->binding - !!b->binding : ast_binding_compare(a->binding, b->binding));
    if (!order) order = types_ty_compare(&a->ty, &b->ty);
    if (!order) order = (a->ty_hash > b->ty_hash) - (a->ty_hash < b->ty_hash);
    return order ? order : (a->computed_action > b->computed_action) - (a->computed_action < b->computed_action);
}
struct frame_frame_shared_list frame_frame_shared_list_clone(struct frame_frame_shared_list x) {
    struct frame_frame_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool frame_frame_shared_list_equal(struct frame_frame_shared_list a, struct frame_frame_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && frame_frame_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int frame_frame_shared_list_compare(struct frame_frame_shared_list a, struct frame_frame_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : frame_frame_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_scope types_scope_clone(const struct types_scope *x) {
    struct types_scope copy = *x;
    copy.frames = frame_frame_shared_list_clone(copy.frames);
    copy.write_ids = syntax_span_u32_pair_list_clone(copy.write_ids);
    copy.action_captures = size_list_option_clone(copy.action_captures);
    copy.paginated = u32_list_clone(copy.paginated);
    copy.send_keys = SHARE(copy.send_keys);
    return copy;
}
bool types_scope_equal(const struct types_scope *a, const struct types_scope *b) {
    return frame_frame_shared_list_equal(a->frames, b->frames) && a->probing == b->probing && a->action == b->action && slice_equal(a->component, b->component) && syntax_span_u32_pair_list_equal(a->write_ids, b->write_ids) && size_list_option_equal(a->action_captures, b->action_captures) && u32_list_equal(a->paginated, b->paginated) && (a->send_keys == b->send_keys || (a->send_keys && b->send_keys && size_types_ty_map_equal((*a->send_keys), (*b->send_keys))));
}
int types_scope_compare(const struct types_scope *a, const struct types_scope *b) {
    int order = frame_frame_shared_list_compare(a->frames, b->frames);
    if (!order) order = (a->probing > b->probing) - (a->probing < b->probing);
    if (!order) order = (a->action > b->action) - (a->action < b->action);
    if (!order) order = slice_compare(a->component, b->component);
    if (!order) order = syntax_span_u32_pair_list_compare(a->write_ids, b->write_ids);
    if (!order) order = size_list_option_compare(a->action_captures, b->action_captures);
    if (!order) order = u32_list_compare(a->paginated, b->paginated);
    return order ? order : (!a->send_keys || !b->send_keys ? !!a->send_keys - !!b->send_keys : size_types_ty_map_compare((*a->send_keys), (*b->send_keys)));
}
struct types_scope types_scope_default(void) {
    return (struct types_scope){.send_keys = BOX((struct size_types_ty_map){})};
}
struct injects_fill injects_fill_clone(const struct injects_fill *x) {
    struct injects_fill copy = *x;
    copy.nodes = ast_node_list_clone(copy.nodes);
    copy.scope = types_scope_clone(&copy.scope);
    copy.provides = injects_provider_list_clone(copy.provides);
    copy.exposes = injects_provider_list_clone(copy.exposes);
    copy.outer = copy.outer ? BOX(injects_fill_clone(copy.outer)) : nullptr;
    return copy;
}
bool injects_fill_equal(const struct injects_fill *a, const struct injects_fill *b) {
    return ast_node_list_equal(a->nodes, b->nodes) && types_scope_equal(&a->scope, &b->scope) && injects_provider_list_equal(a->provides, b->provides) && injects_provider_list_equal(a->exposes, b->exposes) && (a->outer == b->outer || (a->outer && b->outer && injects_fill_equal(a->outer, b->outer)));
}
int injects_fill_compare(const struct injects_fill *a, const struct injects_fill *b) {
    int order = ast_node_list_compare(a->nodes, b->nodes);
    if (!order) order = types_scope_compare(&a->scope, &b->scope);
    if (!order) order = injects_provider_list_compare(a->provides, b->provides);
    if (!order) order = injects_provider_list_compare(a->exposes, b->exposes);
    return order ? order : (!a->outer || !b->outer ? !!a->outer - !!b->outer : injects_fill_compare(a->outer, b->outer));
}
struct syntax_span_types_ty_map syntax_span_types_ty_map_clone(struct syntax_span_types_ty_map x) {
    struct syntax_span_types_ty_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_ty_clone(&item->value);
    }
    return copy;
}
bool syntax_span_types_ty_map_equal(struct syntax_span_types_ty_map a, struct syntax_span_types_ty_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && types_ty_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int syntax_span_types_ty_map_compare(struct syntax_span_types_ty_map a, struct syntax_span_types_ty_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = types_ty_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_types_ty_pair_list_map slice_slice_types_ty_pair_list_map_clone(struct slice_slice_types_ty_pair_list_map x) {
    struct slice_slice_types_ty_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_types_ty_pair_list_clone(item->value);
    }
    return copy;
}
bool slice_slice_types_ty_pair_list_map_equal(struct slice_slice_types_ty_pair_list_map a, struct slice_slice_types_ty_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_types_ty_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_types_ty_pair_list_map_compare(struct slice_slice_types_ty_pair_list_map a, struct slice_slice_types_ty_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_types_ty_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_slice_types_ty_pair_list_pair_list_map slice_slice_slice_types_ty_pair_list_pair_list_map_clone(struct slice_slice_slice_types_ty_pair_list_pair_list_map x) {
    struct slice_slice_slice_types_ty_pair_list_pair_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_slice_types_ty_pair_list_pair_list_clone(item->value);
    }
    return copy;
}
bool slice_slice_slice_types_ty_pair_list_pair_list_map_equal(struct slice_slice_slice_types_ty_pair_list_pair_list_map a, struct slice_slice_slice_types_ty_pair_list_pair_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_slice_types_ty_pair_list_pair_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_slice_types_ty_pair_list_pair_list_map_compare(struct slice_slice_slice_types_ty_pair_list_pair_list_map a, struct slice_slice_slice_types_ty_pair_list_pair_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_slice_types_ty_pair_list_pair_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_types_ty_list_types_ty_pair_map slice_types_ty_list_types_ty_pair_map_clone(struct slice_types_ty_list_types_ty_pair_map x) {
    struct slice_types_ty_list_types_ty_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_ty_list_types_ty_pair_clone(&item->value);
    }
    return copy;
}
bool slice_types_ty_list_types_ty_pair_map_equal(struct slice_types_ty_list_types_ty_pair_map a, struct slice_types_ty_list_types_ty_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && types_ty_list_types_ty_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_types_ty_list_types_ty_pair_map_compare(struct slice_types_ty_list_types_ty_pair_map a, struct slice_types_ty_list_types_ty_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = types_ty_list_types_ty_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_types_ty_option_list_map slice_types_ty_option_list_map_clone(struct slice_types_ty_option_list_map x) {
    struct slice_types_ty_option_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_ty_option_list_clone(item->value);
    }
    return copy;
}
bool slice_types_ty_option_list_map_equal(struct slice_types_ty_option_list_map a, struct slice_types_ty_option_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && types_ty_option_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_types_ty_option_list_map_compare(struct slice_types_ty_option_list_map a, struct slice_types_ty_option_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = types_ty_option_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_types_ty_u8_list_pair_map slice_types_ty_u8_list_pair_map_clone(struct slice_types_ty_u8_list_pair_map x) {
    struct slice_types_ty_u8_list_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_ty_u8_list_pair_clone(&item->value);
    }
    return copy;
}
bool slice_types_ty_u8_list_pair_map_equal(struct slice_types_ty_u8_list_pair_map a, struct slice_types_ty_u8_list_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && types_ty_u8_list_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_types_ty_u8_list_pair_map_compare(struct slice_types_ty_u8_list_pair_map a, struct slice_types_ty_u8_list_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = types_ty_u8_list_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct type_error_list type_error_list_clone(struct type_error_list x) {
    struct type_error_list copy = COPY(x);
    return copy;
}
bool type_error_list_equal(struct type_error_list a, struct type_error_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(type_error_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int type_error_list_compare(struct type_error_list a, struct type_error_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = type_error_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_shapes types_shapes_clone(const struct types_shapes *x) {
    struct types_shapes copy = *x;
    copy.routes = route_table_option_clone(copy.routes);
    copy.route_returns = syntax_span_types_ty_map_clone(copy.route_returns);
    copy.route_splits = slice_size_map_clone(copy.route_splits);
    copy.route_components = slice_set_clone(copy.route_components);
    copy.route_empties = slice_set_clone(copy.route_empties);
    copy.route_mounts = slice_size_list_map_clone(copy.route_mounts);
    copy.route_param_kinds = slice_slice_pair_route_param_kind_ast_map_clone(copy.route_param_kinds);
    copy.route_query_kinds = slice_slice_pair_route_param_kind_ast_map_clone(copy.route_query_kinds);
    copy.route_tabs = slice_set_clone(copy.route_tabs);
    copy.media_viewport = copy.media_viewport ? BOX(*copy.media_viewport) : nullptr;
    copy.taken = slice_set_clone(copy.taken);
    copy.call_scopes = u32_slice_slice_pair_list_map_clone(copy.call_scopes);
    copy.map = slice_slice_types_ty_pair_list_map_clone(copy.map);
    copy.field_indexes = SHARE(copy.field_indexes);
    copy.tagged_enums = slice_slice_slice_types_ty_pair_list_pair_list_map_clone(copy.tagged_enums);
    copy.declared = slice_set_clone(copy.declared);
    copy.fns = slice_types_ty_list_types_ty_pair_map_clone(copy.fns);
    copy.declared_sources = slice_types_ty_option_list_map_clone(copy.declared_sources);
    copy.static_data = slice_types_ty_u8_list_pair_map_clone(copy.static_data);
    copy.unbound_calls = syntax_span_set_clone(copy.unbound_calls);
    copy.defaulted_inputs = syntax_span_types_ty_map_clone(copy.defaulted_inputs);
    copy.strings = SHARE(copy.strings);
    copy.actions = slice_slice_map_clone(copy.actions);
    copy.shadows = slice_slice_pair_slice_syntax_span_pair_map_clone(copy.shadows);
    copy.depths = slice_u32_map_clone(copy.depths);
    copy.ambiguous = syntax_span_set_clone(copy.ambiguous);
    copy.sounds = slice_set_clone(copy.sounds);
    copy.effects = slice_set_clone(copy.effects);
    copy.view_events = slice_slice_slice_list_map_shared_map_clone(copy.view_events);
    copy.lengths = SHARE(copy.lengths);
    copy.record_updates = SHARE(copy.record_updates);
    copy.optional_reads = SHARE(copy.optional_reads);
    copy.expanded_comparison = SHARE(copy.expanded_comparison);
    copy.id_prints = SHARE(copy.id_prints);
    copy.reads_pointer = SHARE(copy.reads_pointer);
    copy.reads_clock = SHARE(copy.reads_clock);
    copy.collections = copy.collections ? BOX(collections_clone(copy.collections)) : nullptr;
    copy.refused = type_error_list_clone(copy.refused);
    return copy;
}
bool types_shapes_equal(const struct types_shapes *a, const struct types_shapes *b) {
    return route_table_option_equal(a->routes, b->routes) && slice_option_equal(a->route_slot, b->route_slot) && syntax_span_types_ty_map_equal(a->route_returns, b->route_returns) && slice_size_map_equal(a->route_splits, b->route_splits) && slice_set_equal(a->route_components, b->route_components) && slice_set_equal(a->route_empties, b->route_empties) && slice_size_list_map_equal(a->route_mounts, b->route_mounts) && slice_slice_pair_route_param_kind_ast_map_equal(a->route_param_kinds, b->route_param_kinds) && slice_slice_pair_route_param_kind_ast_map_equal(a->route_query_kinds, b->route_query_kinds) && slice_set_equal(a->route_tabs, b->route_tabs) && (a->media_viewport == b->media_viewport || (a->media_viewport && b->media_viewport && u32_slice_pair_equal((*a->media_viewport), (*b->media_viewport)))) && slice_set_equal(a->taken, b->taken) && u32_slice_slice_pair_list_map_equal(a->call_scopes, b->call_scopes) && slice_slice_types_ty_pair_list_map_equal(a->map, b->map) && (a->field_indexes == b->field_indexes || (a->field_indexes && b->field_indexes && shape_field_indexes_equal(a->field_indexes, b->field_indexes))) && slice_slice_slice_types_ty_pair_list_pair_list_map_equal(a->tagged_enums, b->tagged_enums) && slice_set_equal(a->declared, b->declared) && slice_types_ty_list_types_ty_pair_map_equal(a->fns, b->fns) && slice_types_ty_option_list_map_equal(a->declared_sources, b->declared_sources) && slice_types_ty_u8_list_pair_map_equal(a->static_data, b->static_data) && syntax_span_set_equal(a->unbound_calls, b->unbound_calls) && syntax_span_types_ty_map_equal(a->defaulted_inputs, b->defaulted_inputs) && a->style_attr == b->style_attr && (a->strings == b->strings || (a->strings && b->strings && strings_strings_equal(a->strings, b->strings))) && slice_slice_map_equal(a->actions, b->actions) && slice_slice_pair_slice_syntax_span_pair_map_equal(a->shadows, b->shadows) && slice_u32_map_equal(a->depths, b->depths) && syntax_span_set_equal(a->ambiguous, b->ambiguous) && slice_set_equal(a->sounds, b->sounds) && slice_set_equal(a->effects, b->effects) && slice_slice_slice_list_map_shared_map_equal(a->view_events, b->view_events) && (a->lengths == b->lengths || (a->lengths && b->lengths && length_reads_equal(a->lengths, b->lengths))) && (a->record_updates == b->record_updates || (a->record_updates && b->record_updates && record_update_shapes_equal(a->record_updates, b->record_updates))) && (a->optional_reads == b->optional_reads || (a->optional_reads && b->optional_reads && syntax_span_bool_map_equal((*a->optional_reads), (*b->optional_reads)))) && (a->expanded_comparison == b->expanded_comparison || (a->expanded_comparison && b->expanded_comparison && (*a->expanded_comparison) == (*b->expanded_comparison))) && (a->id_prints == b->id_prints || (a->id_prints && b->id_prints && syntax_span_set_equal((*a->id_prints), (*b->id_prints)))) && (a->reads_pointer == b->reads_pointer || (a->reads_pointer && b->reads_pointer && bool_x2_equal(a->reads_pointer, b->reads_pointer))) && (a->reads_clock == b->reads_clock || (a->reads_clock && b->reads_clock && bool_x2_equal(a->reads_clock, b->reads_clock))) && a->track_list_maxima == b->track_list_maxima && a->shadows_array == b->shadows_array && (a->collections == b->collections || (a->collections && b->collections && collections_equal(a->collections, b->collections))) && type_error_list_equal(a->refused, b->refused);
}
int types_shapes_compare(const struct types_shapes *a, const struct types_shapes *b) {
    int order = route_table_option_compare(a->routes, b->routes);
    if (!order) order = slice_option_compare(a->route_slot, b->route_slot);
    if (!order) order = syntax_span_types_ty_map_compare(a->route_returns, b->route_returns);
    if (!order) order = slice_size_map_compare(a->route_splits, b->route_splits);
    if (!order) order = slice_set_compare(a->route_components, b->route_components);
    if (!order) order = slice_set_compare(a->route_empties, b->route_empties);
    if (!order) order = slice_size_list_map_compare(a->route_mounts, b->route_mounts);
    if (!order) order = slice_slice_pair_route_param_kind_ast_map_compare(a->route_param_kinds, b->route_param_kinds);
    if (!order) order = slice_slice_pair_route_param_kind_ast_map_compare(a->route_query_kinds, b->route_query_kinds);
    if (!order) order = slice_set_compare(a->route_tabs, b->route_tabs);
    if (!order) order = (!a->media_viewport || !b->media_viewport ? !!a->media_viewport - !!b->media_viewport : u32_slice_pair_compare((*a->media_viewport), (*b->media_viewport)));
    if (!order) order = slice_set_compare(a->taken, b->taken);
    if (!order) order = u32_slice_slice_pair_list_map_compare(a->call_scopes, b->call_scopes);
    if (!order) order = slice_slice_types_ty_pair_list_map_compare(a->map, b->map);
    if (!order) order = (!a->field_indexes || !b->field_indexes ? !!a->field_indexes - !!b->field_indexes : shape_field_indexes_compare(a->field_indexes, b->field_indexes));
    if (!order) order = slice_slice_slice_types_ty_pair_list_pair_list_map_compare(a->tagged_enums, b->tagged_enums);
    if (!order) order = slice_set_compare(a->declared, b->declared);
    if (!order) order = slice_types_ty_list_types_ty_pair_map_compare(a->fns, b->fns);
    if (!order) order = slice_types_ty_option_list_map_compare(a->declared_sources, b->declared_sources);
    if (!order) order = slice_types_ty_u8_list_pair_map_compare(a->static_data, b->static_data);
    if (!order) order = syntax_span_set_compare(a->unbound_calls, b->unbound_calls);
    if (!order) order = syntax_span_types_ty_map_compare(a->defaulted_inputs, b->defaulted_inputs);
    if (!order) order = 0;
    if (!order) order = (!a->strings || !b->strings ? !!a->strings - !!b->strings : strings_strings_compare(a->strings, b->strings));
    if (!order) order = slice_slice_map_compare(a->actions, b->actions);
    if (!order) order = slice_slice_pair_slice_syntax_span_pair_map_compare(a->shadows, b->shadows);
    if (!order) order = slice_u32_map_compare(a->depths, b->depths);
    if (!order) order = syntax_span_set_compare(a->ambiguous, b->ambiguous);
    if (!order) order = slice_set_compare(a->sounds, b->sounds);
    if (!order) order = slice_set_compare(a->effects, b->effects);
    if (!order) order = slice_slice_slice_list_map_shared_map_compare(a->view_events, b->view_events);
    if (!order) order = (!a->lengths || !b->lengths ? !!a->lengths - !!b->lengths : length_reads_compare(a->lengths, b->lengths));
    if (!order) order = (!a->record_updates || !b->record_updates ? !!a->record_updates - !!b->record_updates : record_update_shapes_compare(a->record_updates, b->record_updates));
    if (!order) order = (!a->optional_reads || !b->optional_reads ? !!a->optional_reads - !!b->optional_reads : syntax_span_bool_map_compare((*a->optional_reads), (*b->optional_reads)));
    if (!order) order = (!a->expanded_comparison || !b->expanded_comparison ? !!a->expanded_comparison - !!b->expanded_comparison : ((*a->expanded_comparison) > (*b->expanded_comparison)) - ((*a->expanded_comparison) < (*b->expanded_comparison)));
    if (!order) order = (!a->id_prints || !b->id_prints ? !!a->id_prints - !!b->id_prints : syntax_span_set_compare((*a->id_prints), (*b->id_prints)));
    if (!order) order = (!a->reads_pointer || !b->reads_pointer ? !!a->reads_pointer - !!b->reads_pointer : bool_x2_compare(a->reads_pointer, b->reads_pointer));
    if (!order) order = (!a->reads_clock || !b->reads_clock ? !!a->reads_clock - !!b->reads_clock : bool_x2_compare(a->reads_clock, b->reads_clock));
    if (!order) order = (a->track_list_maxima > b->track_list_maxima) - (a->track_list_maxima < b->track_list_maxima);
    if (!order) order = (a->shadows_array > b->shadows_array) - (a->shadows_array < b->shadows_array);
    if (!order) order = (!a->collections || !b->collections ? !!a->collections - !!b->collections : collections_compare(a->collections, b->collections));
    return order ? order : type_error_list_compare(a->refused, b->refused);
}
struct types_shapes types_shapes_default(void) {
    return (struct types_shapes){.field_indexes = BOX((struct shape_field_indexes){}), .lengths = BOX((struct length_reads){}), .record_updates = BOX((struct record_update_shapes){}), .optional_reads = BOX((struct syntax_span_bool_map){}), .id_prints = BOX((struct syntax_span_set){}), .reads_pointer = BOX((struct bool_x2){})};
}
struct ref ref_clone(struct ref x) {
    return x;
}
bool ref_equal(struct ref a, struct ref b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case REF_SLOT:
        return a.slot == b.slot;
    case REF_DERIVE:
        return a.derive == b.derive;
    case REF_RESOURCE:
        return a.resource == b.resource;
    case REF_MUTATION:
        return a.mutation == b.mutation;
    case REF_ACTION:
        return a.action == b.action;
    case REF_PROP:
        return a.prop == b.prop;
    case REF_PARAM:
        return a.param == b.param;
    case REF_ITEM:
        return a.item == b.item;
    case REF_INDEX:
        return a.index == b.index;
    case REF_BOUND:
        return a.bound == b.bound;
    case REF_LOCAL:
        return a.local == b.local;
    default:
        return true;
    }
}
int ref_compare(struct ref a, struct ref b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case REF_SLOT: {
        return (a.slot > b.slot) - (a.slot < b.slot);
    }
    case REF_DERIVE: {
        return (a.derive > b.derive) - (a.derive < b.derive);
    }
    case REF_RESOURCE: {
        return (a.resource > b.resource) - (a.resource < b.resource);
    }
    case REF_MUTATION: {
        return (a.mutation > b.mutation) - (a.mutation < b.mutation);
    }
    case REF_ACTION: {
        return (a.action > b.action) - (a.action < b.action);
    }
    case REF_PROP: {
        return (a.prop > b.prop) - (a.prop < b.prop);
    }
    case REF_PARAM: {
        return (a.param > b.param) - (a.param < b.param);
    }
    case REF_ITEM: {
        return (a.item > b.item) - (a.item < b.item);
    }
    case REF_INDEX: {
        return (a.index > b.index) - (a.index < b.index);
    }
    case REF_BOUND: {
        return (a.bound > b.bound) - (a.bound < b.bound);
    }
    case REF_LOCAL: {
        return (a.local > b.local) - (a.local < b.local);
    }
    default:
        return 0;
    }
}
struct types_ty_list_list types_ty_list_list_clone(struct types_ty_list_list x) {
    struct types_ty_list_list copy = COPY(x);
    EACH (item, copy) *item = types_ty_list_clone((*item));
    return copy;
}
bool types_ty_list_list_equal(struct types_ty_list_list a, struct types_ty_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(types_ty_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int types_ty_list_list_compare(struct types_ty_list_list a, struct types_ty_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = types_ty_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_syntax_span_pair_types_ty_list_option_map u32_syntax_span_pair_types_ty_list_option_map_clone(struct u32_syntax_span_pair_types_ty_list_option_map x) {
    struct u32_syntax_span_pair_types_ty_list_option_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_ty_list_option_clone(item->value);
    }
    return copy;
}
bool u32_syntax_span_pair_types_ty_list_option_map_equal(struct u32_syntax_span_pair_types_ty_list_option_map a, struct u32_syntax_span_pair_types_ty_list_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_syntax_span_pair_equal(a.at[i].key, b.at[i].key) && types_ty_list_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u32_syntax_span_pair_types_ty_list_option_map_compare(struct u32_syntax_span_pair_types_ty_list_option_map a, struct u32_syntax_span_pair_types_ty_list_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_syntax_span_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = types_ty_list_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct component_types component_types_clone(const struct component_types *x) {
    struct component_types copy = *x;
    copy.props = types_ty_list_clone(copy.props);
    copy.slots = types_ty_list_clone(copy.slots);
    copy.derives = types_ty_list_clone(copy.derives);
    copy.resources = types_ty_list_clone(copy.resources);
    copy.mutations = types_ty_list_clone(copy.mutations);
    copy.send_keys = SHARE(copy.send_keys);
    copy.actions = types_ty_list_list_clone(copy.actions);
    copy.sources = slice_types_ty_list_types_ty_pair_map_clone(copy.sources);
    copy.surfaces = u32_syntax_span_pair_types_ty_list_option_map_clone(copy.surfaces);
    return copy;
}
bool component_types_equal(const struct component_types *a, const struct component_types *b) {
    return slice_equal(a->name, b->name) && types_ty_list_equal(a->props, b->props) && types_ty_list_equal(a->slots, b->slots) && types_ty_list_equal(a->derives, b->derives) && types_ty_list_equal(a->resources, b->resources) && types_ty_list_equal(a->mutations, b->mutations) && (a->send_keys == b->send_keys || (a->send_keys && b->send_keys && size_types_ty_map_equal((*a->send_keys), (*b->send_keys)))) && types_ty_list_list_equal(a->actions, b->actions) && slice_types_ty_list_types_ty_pair_map_equal(a->sources, b->sources) && u32_syntax_span_pair_types_ty_list_option_map_equal(a->surfaces, b->surfaces);
}
int component_types_compare(const struct component_types *a, const struct component_types *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = types_ty_list_compare(a->props, b->props);
    if (!order) order = types_ty_list_compare(a->slots, b->slots);
    if (!order) order = types_ty_list_compare(a->derives, b->derives);
    if (!order) order = types_ty_list_compare(a->resources, b->resources);
    if (!order) order = types_ty_list_compare(a->mutations, b->mutations);
    if (!order) order = (!a->send_keys || !b->send_keys ? !!a->send_keys - !!b->send_keys : size_types_ty_map_compare((*a->send_keys), (*b->send_keys)));
    if (!order) order = types_ty_list_list_compare(a->actions, b->actions);
    if (!order) order = slice_types_ty_list_types_ty_pair_map_compare(a->sources, b->sources);
    return order ? order : u32_syntax_span_pair_types_ty_list_option_map_compare(a->surfaces, b->surfaces);
}
struct component_types component_types_default(void) {
    return (struct component_types){.send_keys = BOX((struct size_types_ty_map){})};
}
struct component_types_list component_types_list_clone(struct component_types_list x) {
    struct component_types_list copy = COPY(x);
    EACH (item, copy) *item = component_types_clone(item);
    return copy;
}
bool component_types_list_equal(struct component_types_list a, struct component_types_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_types_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int component_types_list_compare(struct component_types_list a, struct component_types_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_types_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types types_clone(const struct types *x) {
    struct types copy = *x;
    copy.shapes = types_shapes_clone(&copy.shapes);
    copy.components = component_types_list_clone(copy.components);
    return copy;
}
bool types_equal(const struct types *a, const struct types *b) {
    return types_shapes_equal(&a->shapes, &b->shapes) && component_types_list_equal(a->components, b->components);
}
int types_compare(const struct types *a, const struct types *b) {
    int order = types_shapes_compare(&a->shapes, &b->shapes);
    return order ? order : component_types_list_compare(a->components, b->components);
}
struct types types_default(void) {
    return (struct types){.shapes = types_shapes_default()};
}
struct types_checked types_checked_clone(const struct types_checked *x) {
    struct types_checked copy = *x;
    copy.types = types_clone(&copy.types);
    copy.expanded = expanded_clone(&copy.expanded);
    return copy;
}
bool types_checked_equal(const struct types_checked *a, const struct types_checked *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && types_equal(&a->types, &b->types) && expanded_equal(&a->expanded, &b->expanded);
}
int types_checked_compare(const struct types_checked *a, const struct types_checked *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = types_compare(&a->types, &b->types);
    return order ? order : expanded_compare(&a->expanded, &b->expanded);
}
struct list_maximum_length list_maximum_length_clone(struct list_maximum_length x) {
    return x;
}
bool list_maximum_length_equal(struct list_maximum_length a, struct list_maximum_length b) {
    return a.min == b.min && u32_option_equal(a.max, b.max);
}
int list_maximum_length_compare(struct list_maximum_length a, struct list_maximum_length b) {
    int order = (a.min > b.min) - (a.min < b.min);
    return order ? order : u32_option_compare(a.max, b.max);
}
struct length_reads length_reads_clone(const struct length_reads *x) {
    struct length_reads copy = *x;
    copy.fields = syntax_span_set_clone(copy.fields);
    copy.counts = syntax_span_set_clone(copy.counts);
    return copy;
}
bool length_reads_equal(const struct length_reads *a, const struct length_reads *b) {
    return syntax_span_set_equal(a->fields, b->fields) && syntax_span_set_equal(a->counts, b->counts);
}
int length_reads_compare(const struct length_reads *a, const struct length_reads *b) {
    int order = syntax_span_set_compare(a->fields, b->fields);
    return order ? order : syntax_span_set_compare(a->counts, b->counts);
}
struct match_kind match_kind_clone(const struct match_kind *x) {
    struct match_kind copy = *x;
    switch (copy.kind) {
    case MATCH_KIND_OUTCOME:
        copy.outcome.ok_ty = types_ty_clone(&copy.outcome.ok_ty);
        break;
    case MATCH_KIND_STRING_ENUM:
        copy.string_enum = slice_list_clone(copy.string_enum);
        break;
    default:
        break;
    }
    return copy;
}
bool match_kind_equal(const struct match_kind *a, const struct match_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MATCH_KIND_OUTCOME:
        return slice_equal(a->outcome.name, b->outcome.name) && a->outcome.is_mutation == b->outcome.is_mutation && a->outcome.has_gate == b->outcome.has_gate && types_ty_equal(&a->outcome.ok_ty, &b->outcome.ok_ty);
    case MATCH_KIND_TAGGED_ENUM:
        return slice_equal(a->tagged_enum, b->tagged_enum);
    case MATCH_KIND_STRING_ENUM:
        return slice_list_equal(a->string_enum, b->string_enum);
    default:
        return true;
    }
}
int match_kind_compare(const struct match_kind *a, const struct match_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MATCH_KIND_OUTCOME: {
        int order = slice_compare(a->outcome.name, b->outcome.name);
        if (!order) order = (a->outcome.is_mutation > b->outcome.is_mutation) - (a->outcome.is_mutation < b->outcome.is_mutation);
        if (!order) order = (a->outcome.has_gate > b->outcome.has_gate) - (a->outcome.has_gate < b->outcome.has_gate);
        return order ? order : types_ty_compare(&a->outcome.ok_ty, &b->outcome.ok_ty);
    }
    case MATCH_KIND_TAGGED_ENUM: {
        return slice_compare(a->tagged_enum, b->tagged_enum);
    }
    case MATCH_KIND_STRING_ENUM: {
        return slice_list_compare(a->string_enum, b->string_enum);
    }
    default:
        return 0;
    }
}
struct mismatch mismatch_clone(const struct mismatch *x) {
    return *x;
}
bool mismatch_equal(const struct mismatch *a, const struct mismatch *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case MISMATCH_ARGUMENT:
        return (a->argument.type == b->argument.type || (a->argument.type && b->argument.type && types_ty_equal(a->argument.type, b->argument.type))) && slice_equal(a->argument.name, b->argument.name);
    default:
        return true;
    }
}
int mismatch_compare(const struct mismatch *a, const struct mismatch *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case MISMATCH_ARGUMENT: {
        int order = (!a->argument.type || !b->argument.type ? !!a->argument.type - !!b->argument.type : types_ty_compare(a->argument.type, b->argument.type));
        return order ? order : slice_compare(a->argument.name, b->argument.name);
    }
    default:
        return 0;
    }
}
struct posts_targets posts_targets_clone(const struct posts_targets *x) {
    struct posts_targets copy = *x;
    copy.canvases = slice_set_clone(copy.canvases);
    copy.frames = slice_set_clone(copy.frames);
    return copy;
}
bool posts_targets_equal(const struct posts_targets *a, const struct posts_targets *b) {
    return slice_set_equal(a->canvases, b->canvases) && slice_set_equal(a->frames, b->frames) && a->dynamic_frames == b->dynamic_frames && a->has_frames == b->has_frames;
}
int posts_targets_compare(const struct posts_targets *a, const struct posts_targets *b) {
    int order = slice_set_compare(a->canvases, b->canvases);
    if (!order) order = slice_set_compare(a->frames, b->frames);
    if (!order) order = (a->dynamic_frames > b->dynamic_frames) - (a->dynamic_frames < b->dynamic_frames);
    return order ? order : (a->has_frames > b->has_frames) - (a->has_frames < b->has_frames);
}
struct shape_field_indexes shape_field_indexes_clone(const struct shape_field_indexes *x) {
    struct shape_field_indexes copy = *x;
    copy.by_shape = slice_size_slice_size_map_shared_pair_map_clone(copy.by_shape);
    return copy;
}
bool shape_field_indexes_equal(const struct shape_field_indexes *a, const struct shape_field_indexes *b) {
    return slice_size_slice_size_map_shared_pair_map_equal(a->by_shape, b->by_shape);
}
int shape_field_indexes_compare(const struct shape_field_indexes *a, const struct shape_field_indexes *b) {
    return slice_size_slice_size_map_shared_pair_map_compare(a->by_shape, b->by_shape);
}
struct record_update_shapes record_update_shapes_clone(const struct record_update_shapes *x) {
    struct record_update_shapes copy = *x;
    copy.by_span = syntax_span_slice_map_clone(copy.by_span);
    return copy;
}
bool record_update_shapes_equal(const struct record_update_shapes *a, const struct record_update_shapes *b) {
    return syntax_span_slice_map_equal(a->by_span, b->by_span);
}
int record_update_shapes_compare(const struct record_update_shapes *a, const struct record_update_shapes *b) {
    return syntax_span_slice_map_compare(a->by_span, b->by_span);
}
struct fields fields_clone(struct fields x) {
    return x;
}
bool fields_equal(struct fields a, struct fields b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case FIELDS_ADD:
        return slice_equal(a.add, b.add);
    case FIELDS_SET:
        return slice_equal(a.set, b.set);
    default:
        return true;
    }
}
int fields_compare(struct fields a, struct fields b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case FIELDS_ADD: {
        return slice_compare(a.add, b.add);
    }
    case FIELDS_SET: {
        return slice_compare(a.set, b.set);
    }
    default:
        return 0;
    }
}
struct interval interval_clone(struct interval x) {
    return x;
}
int interval_compare(struct interval a, struct interval b) {
    int order = (a.lo > b.lo) - (a.lo < b.lo);
    if (!order) order = (a.hi > b.hi) - (a.hi < b.hi);
    return order ? order : (a.not_nan > b.not_nan) - (a.not_nan < b.not_nan);
}
struct var_fact var_fact_clone(struct var_fact x) {
    return x;
}
bool var_fact_equal(struct var_fact a, struct var_fact b) {
    return interval_equal(a.num, b.num) && a.seq == b.seq;
}
int var_fact_compare(struct var_fact a, struct var_fact b) {
    int order = interval_compare(a.num, b.num);
    return order ? order : (a.seq > b.seq) - (a.seq < b.seq);
}
struct slice_var_fact_map slice_var_fact_map_clone(struct slice_var_fact_map x) {
    struct slice_var_fact_map copy = COPY(x);
    return copy;
}
bool slice_var_fact_map_equal(struct slice_var_fact_map a, struct slice_var_fact_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && var_fact_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_var_fact_map_compare(struct slice_var_fact_map a, struct slice_var_fact_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = var_fact_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct refinements_checker refinements_checker_clone(const struct refinements_checker *x) {
    struct refinements_checker copy = *x;
    copy.by_target = refinement_target_scalar_refinement_ref_map_clone(copy.by_target);
    copy.fn_summaries = slice_var_fact_map_clone(copy.fn_summaries);
    copy.states = slice_var_fact_map_clone(copy.states);
    return copy;
}
bool refinements_checker_equal(const struct refinements_checker *a, const struct refinements_checker *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && (a->types == b->types || (a->types && b->types && types_equal(a->types, b->types))) && refinement_target_scalar_refinement_ref_map_equal(a->by_target, b->by_target) && slice_var_fact_map_equal(a->fn_summaries, b->fn_summaries) && slice_var_fact_map_equal(a->states, b->states) && (a->sink == b->sink || (a->sink && b->sink && sink_sink_equal(a->sink, b->sink)));
}
int refinements_checker_compare(const struct refinements_checker *a, const struct refinements_checker *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = (!a->types || !b->types ? !!a->types - !!b->types : types_compare(a->types, b->types));
    if (!order) order = refinement_target_scalar_refinement_ref_map_compare(a->by_target, b->by_target);
    if (!order) order = slice_var_fact_map_compare(a->fn_summaries, b->fn_summaries);
    if (!order) order = slice_var_fact_map_compare(a->states, b->states);
    return order ? order : (!a->sink || !b->sink ? !!a->sink - !!b->sink : sink_sink_compare(a->sink, b->sink));
}
struct path_part path_part_clone(const struct path_part *x) {
    return *x;
}
bool path_part_equal(const struct path_part *a, const struct path_part *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PATH_PART_TEXT:
        return slice_equal(a->text, b->text);
    case PATH_PART_SEGMENT:
        return (a->segment == b->segment || (a->segment && b->segment && expr_equal(a->segment, b->segment)));
    case PATH_PART_QUERY:
        return (a->query == b->query || (a->query && b->query && expr_equal(a->query, b->query)));
    default:
        return true;
    }
}
int path_part_compare(const struct path_part *a, const struct path_part *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PATH_PART_TEXT: {
        return slice_compare(a->text, b->text);
    }
    case PATH_PART_SEGMENT: {
        return (!a->segment || !b->segment ? !!a->segment - !!b->segment : expr_compare(a->segment, b->segment));
    }
    case PATH_PART_QUERY: {
        return (!a->query || !b->query ? !!a->query - !!b->query : expr_compare(a->query, b->query));
    }
    default:
        return 0;
    }
}
struct reserved_pattern reserved_pattern_clone(const struct reserved_pattern *x) {
    struct reserved_pattern copy = *x;
    copy.types = route_path_param_decl_list_clone(copy.types);
    copy.pages = slice_list_option_clone(copy.pages);
    return copy;
}
bool reserved_pattern_equal(const struct reserved_pattern *a, const struct reserved_pattern *b) {
    return slice_equal(a->path, b->path) && route_path_param_decl_list_equal(a->types, b->types) && slice_list_option_equal(a->pages, b->pages);
}
int reserved_pattern_compare(const struct reserved_pattern *a, const struct reserved_pattern *b) {
    int order = slice_compare(a->path, b->path);
    if (!order) order = route_path_param_decl_list_compare(a->types, b->types);
    return order ? order : slice_list_option_compare(a->pages, b->pages);
}
struct reserved_constant reserved_constant_clone(const struct reserved_constant *x) {
    return *x;
}
bool reserved_constant_equal(const struct reserved_constant *a, const struct reserved_constant *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case RESERVED_CONSTANT_NUMBER:
        return a->number == b->number;
    case RESERVED_CONSTANT_TEXT:
        return slice_equal(a->text, b->text);
    default:
        return true;
    }
}
int reserved_constant_compare(const struct reserved_constant *a, const struct reserved_constant *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case RESERVED_CONSTANT_NUMBER: {
        return (a->number > b->number) - (a->number < b->number);
    }
    case RESERVED_CONSTANT_TEXT: {
        return slice_compare(a->text, b->text);
    }
    default:
        return 0;
    }
}
struct type_error type_error_clone(const struct type_error *x) {
    return *x;
}
bool type_error_equal(const struct type_error *a, const struct type_error *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->message, b->message) && syntax_span_equal(a->span, b->span) && a->dependent == b->dependent;
}
int type_error_compare(const struct type_error *a, const struct type_error *b) {
    int order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->message, b->message);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : (a->dependent > b->dependent) - (a->dependent < b->dependent);
}
struct syntax_span_hole_info_map syntax_span_hole_info_map_clone(struct syntax_span_hole_info_map x) {
    struct syntax_span_hole_info_map copy = COPY(x);
    EACH (item, copy) {
        item->value = hole_info_clone(&item->value);
    }
    return copy;
}
bool syntax_span_hole_info_map_equal(struct syntax_span_hole_info_map a, struct syntax_span_hole_info_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_equal(a.at[i].key, b.at[i].key) && hole_info_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int syntax_span_hole_info_map_compare(struct syntax_span_hole_info_map a, struct syntax_span_hole_info_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_compare(a.at[i].key, b.at[i].key);
        if (!order) order = hole_info_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_syntax_span_pair_types_ty_list_option_map_option u32_syntax_span_pair_types_ty_list_option_map_option_clone(struct u32_syntax_span_pair_types_ty_list_option_map_option x) {
    struct u32_syntax_span_pair_types_ty_list_option_map_option copy = x;
    if (copy.some) copy.value = u32_syntax_span_pair_types_ty_list_option_map_clone(copy.value);
    return copy;
}
bool u32_syntax_span_pair_types_ty_list_option_map_option_equal(struct u32_syntax_span_pair_types_ty_list_option_map_option a, struct u32_syntax_span_pair_types_ty_list_option_map_option b) {
    return a.some == b.some && (!a.some || u32_syntax_span_pair_types_ty_list_option_map_equal(a.value, b.value));
}
int u32_syntax_span_pair_types_ty_list_option_map_option_compare(struct u32_syntax_span_pair_types_ty_list_option_map_option a, struct u32_syntax_span_pair_types_ty_list_option_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_syntax_span_pair_types_ty_list_option_map_compare(a.value, b.value);
}
struct sink_sink sink_sink_clone(const struct sink_sink *x) {
    struct sink_sink copy = *x;
    copy.errors = type_error_list_clone(copy.errors);
    copy.holes = syntax_span_hole_info_map_clone(copy.holes);
    copy.surfaces = u32_syntax_span_pair_types_ty_list_option_map_option_clone(copy.surfaces);
    return copy;
}
bool sink_sink_equal(const struct sink_sink *a, const struct sink_sink *b) {
    return type_error_list_equal(a->errors, b->errors) && syntax_span_hole_info_map_equal(a->holes, b->holes) && u32_syntax_span_pair_types_ty_list_option_map_option_equal(a->surfaces, b->surfaces);
}
int sink_sink_compare(const struct sink_sink *a, const struct sink_sink *b) {
    int order = type_error_list_compare(a->errors, b->errors);
    if (!order) order = syntax_span_hole_info_map_compare(a->holes, b->holes);
    return order ? order : u32_syntax_span_pair_types_ty_list_option_map_option_compare(a->surfaces, b->surfaces);
}
struct json_val_list json_val_list_clone(struct json_val_list x) {
    struct json_val_list copy = COPY(x);
    EACH (item, copy) *item = json_val_clone(item);
    return copy;
}
bool json_val_list_equal(struct json_val_list a, struct json_val_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(json_val_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int json_val_list_compare(struct json_val_list a, struct json_val_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = json_val_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_json_val_pair_list slice_json_val_pair_list_clone(struct slice_json_val_pair_list x) {
    struct slice_json_val_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_json_val_pair_clone(item);
    return copy;
}
bool slice_json_val_pair_list_equal(struct slice_json_val_pair_list a, struct slice_json_val_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_json_val_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_json_val_pair_list_compare(struct slice_json_val_pair_list a, struct slice_json_val_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_json_val_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct json_val json_val_clone(const struct json_val *x) {
    struct json_val copy = *x;
    switch (copy.kind) {
    case JSON_VAL_ARR:
        copy.arr = json_val_list_clone(copy.arr);
        break;
    case JSON_VAL_OBJ:
        copy.obj = slice_json_val_pair_list_clone(copy.obj);
        break;
    default:
        break;
    }
    return copy;
}
bool json_val_equal(const struct json_val *a, const struct json_val *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case JSON_VAL_BOOL:
        return a->bool_ == b->bool_;
    case JSON_VAL_NUM:
        return a->num == b->num;
    case JSON_VAL_STR:
        return slice_equal(a->str, b->str);
    case JSON_VAL_ARR:
        return json_val_list_equal(a->arr, b->arr);
    case JSON_VAL_OBJ:
        return slice_json_val_pair_list_equal(a->obj, b->obj);
    default:
        return true;
    }
}
int json_val_compare(const struct json_val *a, const struct json_val *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case JSON_VAL_BOOL: {
        return (a->bool_ > b->bool_) - (a->bool_ < b->bool_);
    }
    case JSON_VAL_NUM: {
        return (a->num > b->num) - (a->num < b->num);
    }
    case JSON_VAL_STR: {
        return slice_compare(a->str, b->str);
    }
    case JSON_VAL_ARR: {
        return json_val_list_compare(a->arr, b->arr);
    }
    case JSON_VAL_OBJ: {
        return slice_json_val_pair_list_compare(a->obj, b->obj);
    }
    default:
        return 0;
    }
}
struct slice_slice_pair_json_val_map slice_slice_pair_json_val_map_clone(struct slice_slice_pair_json_val_map x) {
    struct slice_slice_pair_json_val_map copy = COPY(x);
    EACH (item, copy) {
        item->value = json_val_clone(&item->value);
    }
    return copy;
}
bool slice_slice_pair_json_val_map_equal(struct slice_slice_pair_json_val_map a, struct slice_slice_pair_json_val_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_pair_equal(a.at[i].key, b.at[i].key) && json_val_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_slice_pair_json_val_map_compare(struct slice_slice_pair_json_val_map a, struct slice_slice_pair_json_val_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = json_val_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct static_data_validator static_data_validator_clone(const struct static_data_validator *x) {
    struct static_data_validator copy = *x;
    copy.defaults = slice_slice_pair_json_val_map_clone(copy.defaults);
    copy.field_refinements = slice_slice_pair_scalar_refinement_ref_map_clone(copy.field_refinements);
    return copy;
}
bool static_data_validator_equal(const struct static_data_validator *a, const struct static_data_validator *b) {
    return slice_slice_pair_json_val_map_equal(a->defaults, b->defaults) && (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes))) && slice_slice_pair_scalar_refinement_ref_map_equal(a->field_refinements, b->field_refinements) && slice_equal(a->display, b->display) && syntax_span_equal(a->span, b->span) && a->nodes == b->nodes;
}
int static_data_validator_compare(const struct static_data_validator *a, const struct static_data_validator *b) {
    int order = slice_slice_pair_json_val_map_compare(a->defaults, b->defaults);
    if (!order) order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
    if (!order) order = slice_slice_pair_scalar_refinement_ref_map_compare(a->field_refinements, b->field_refinements);
    if (!order) order = slice_compare(a->display, b->display);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : (a->nodes > b->nodes) - (a->nodes < b->nodes);
}
struct json_parser json_parser_clone(const struct json_parser *x) {
    struct json_parser copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    return copy;
}
bool json_parser_equal(const struct json_parser *a, const struct json_parser *b) {
    return slice_equal(a->src, b->src) && u8_list_equal(a->bytes, b->bytes) && a->pos == b->pos && slice_equal(a->display, b->display) && syntax_span_equal(a->span, b->span);
}
int json_parser_compare(const struct json_parser *a, const struct json_parser *b) {
    int order = slice_compare(a->src, b->src);
    if (!order) order = u8_list_compare(a->bytes, b->bytes);
    if (!order) order = (a->pos > b->pos) - (a->pos < b->pos);
    if (!order) order = slice_compare(a->display, b->display);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct inline_eval inline_eval_clone(const struct inline_eval *x) {
    struct inline_eval copy = *x;
    copy.field_refinements = slice_slice_pair_scalar_refinement_ref_map_clone(copy.field_refinements);
    return copy;
}
bool inline_eval_equal(const struct inline_eval *a, const struct inline_eval *b) {
    return (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes))) && slice_slice_pair_scalar_refinement_ref_map_equal(a->field_refinements, b->field_refinements) && slice_equal(a->display, b->display) && a->nodes == b->nodes;
}
int inline_eval_compare(const struct inline_eval *a, const struct inline_eval *b) {
    int order = (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
    if (!order) order = slice_slice_pair_scalar_refinement_ref_map_compare(a->field_refinements, b->field_refinements);
    if (!order) order = slice_compare(a->display, b->display);
    return order ? order : (a->nodes > b->nodes) - (a->nodes < b->nodes);
}
struct strings_strings strings_strings_clone(const struct strings_strings *x) {
    struct strings_strings copy = *x;
    copy.tables = slice_slice_slice_map_map_clone(copy.tables);
    return copy;
}
bool strings_strings_equal(const struct strings_strings *a, const struct strings_strings *b) {
    return slice_equal(a->base, b->base) && slice_slice_slice_map_map_equal(a->tables, b->tables);
}
int strings_strings_compare(const struct strings_strings *a, const struct strings_strings *b) {
    int order = slice_compare(a->base, b->base);
    return order ? order : slice_slice_slice_map_map_compare(a->tables, b->tables);
}
struct url_refusal url_refusal_clone(const struct url_refusal *x) {
    return *x;
}
bool url_refusal_equal(const struct url_refusal *a, const struct url_refusal *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case URL_REFUSAL_FORBIDDEN_SCHEME:
        return slice_equal(a->forbidden_scheme, b->forbidden_scheme);
    case URL_REFUSAL_UNDECLARED_SCHEME:
        return slice_equal(a->undeclared_scheme, b->undeclared_scheme);
    default:
        return true;
    }
}
int url_refusal_compare(const struct url_refusal *a, const struct url_refusal *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case URL_REFUSAL_FORBIDDEN_SCHEME: {
        return slice_compare(a->forbidden_scheme, b->forbidden_scheme);
    }
    case URL_REFUSAL_UNDECLARED_SCHEME: {
        return slice_compare(a->undeclared_scheme, b->undeclared_scheme);
    }
    default:
        return 0;
    }
}
struct slice_ref_types_ty_triple slice_ref_types_ty_triple_clone(const struct slice_ref_types_ty_triple *x) {
    struct slice_ref_types_ty_triple copy = *x;
    copy.third = types_ty_clone(&copy.third);
    return copy;
}
bool slice_ref_types_ty_triple_equal(const struct slice_ref_types_ty_triple *a, const struct slice_ref_types_ty_triple *b) {
    return slice_equal(a->first, b->first) && ref_equal(a->second, b->second) && types_ty_equal(&a->third, &b->third);
}
int slice_ref_types_ty_triple_compare(const struct slice_ref_types_ty_triple *a, const struct slice_ref_types_ty_triple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = ref_compare(a->second, b->second);
    return order ? order : types_ty_compare(&a->third, &b->third);
}
struct size_types_ty_map size_types_ty_map_clone(struct size_types_ty_map x) {
    struct size_types_ty_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_ty_clone(&item->value);
    }
    return copy;
}
bool size_types_ty_map_equal(struct size_types_ty_map a, struct size_types_ty_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && types_ty_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int size_types_ty_map_compare(struct size_types_ty_map a, struct size_types_ty_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = types_ty_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_types_ty_pair_list slice_types_ty_pair_list_clone(struct slice_types_ty_pair_list x) {
    struct slice_types_ty_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_types_ty_pair_clone(item);
    return copy;
}
bool slice_types_ty_pair_list_equal(struct slice_types_ty_pair_list a, struct slice_types_ty_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_types_ty_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_types_ty_pair_list_compare(struct slice_types_ty_pair_list a, struct slice_types_ty_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_types_ty_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_types_ty_pair slice_types_ty_pair_clone(const struct slice_types_ty_pair *x) {
    struct slice_types_ty_pair copy = *x;
    copy.second = types_ty_clone(&copy.second);
    return copy;
}
bool slice_types_ty_pair_equal(const struct slice_types_ty_pair *a, const struct slice_types_ty_pair *b) {
    return slice_equal(a->first, b->first) && types_ty_equal(&a->second, &b->second);
}
int slice_types_ty_pair_compare(const struct slice_types_ty_pair *a, const struct slice_types_ty_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : types_ty_compare(&a->second, &b->second);
}
struct slice_slice_types_ty_pair_list_pair_list slice_slice_types_ty_pair_list_pair_list_clone(struct slice_slice_types_ty_pair_list_pair_list x) {
    struct slice_slice_types_ty_pair_list_pair_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_types_ty_pair_list_pair_clone(item);
    return copy;
}
bool slice_slice_types_ty_pair_list_pair_list_equal(struct slice_slice_types_ty_pair_list_pair_list a, struct slice_slice_types_ty_pair_list_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_types_ty_pair_list_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_types_ty_pair_list_pair_list_compare(struct slice_slice_types_ty_pair_list_pair_list a, struct slice_slice_types_ty_pair_list_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_types_ty_pair_list_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_slice_types_ty_pair_list_pair slice_slice_types_ty_pair_list_pair_clone(const struct slice_slice_types_ty_pair_list_pair *x) {
    struct slice_slice_types_ty_pair_list_pair copy = *x;
    copy.second = slice_types_ty_pair_list_clone(copy.second);
    return copy;
}
bool slice_slice_types_ty_pair_list_pair_equal(const struct slice_slice_types_ty_pair_list_pair *a, const struct slice_slice_types_ty_pair_list_pair *b) {
    return slice_equal(a->first, b->first) && slice_types_ty_pair_list_equal(a->second, b->second);
}
int slice_slice_types_ty_pair_list_pair_compare(const struct slice_slice_types_ty_pair_list_pair *a, const struct slice_slice_types_ty_pair_list_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : slice_types_ty_pair_list_compare(a->second, b->second);
}
struct types_ty_list_types_ty_pair types_ty_list_types_ty_pair_clone(const struct types_ty_list_types_ty_pair *x) {
    struct types_ty_list_types_ty_pair copy = *x;
    copy.first = types_ty_list_clone(copy.first);
    copy.second = types_ty_clone(&copy.second);
    return copy;
}
bool types_ty_list_types_ty_pair_equal(const struct types_ty_list_types_ty_pair *a, const struct types_ty_list_types_ty_pair *b) {
    return types_ty_list_equal(a->first, b->first) && types_ty_equal(&a->second, &b->second);
}
int types_ty_list_types_ty_pair_compare(const struct types_ty_list_types_ty_pair *a, const struct types_ty_list_types_ty_pair *b) {
    int order = types_ty_list_compare(a->first, b->first);
    return order ? order : types_ty_compare(&a->second, &b->second);
}
struct types_ty_option_list types_ty_option_list_clone(struct types_ty_option_list x) {
    struct types_ty_option_list copy = COPY(x);
    EACH (item, copy) *item = types_ty_option_clone((*item));
    return copy;
}
bool types_ty_option_list_equal(struct types_ty_option_list a, struct types_ty_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(types_ty_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int types_ty_option_list_compare(struct types_ty_option_list a, struct types_ty_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = types_ty_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_ty_option types_ty_option_clone(struct types_ty_option x) {
    struct types_ty_option copy = x;
    if (copy.some) copy.value = types_ty_clone(&copy.value);
    return copy;
}
bool types_ty_option_equal(struct types_ty_option a, struct types_ty_option b) {
    return a.some == b.some && (!a.some || types_ty_equal(&a.value, &b.value));
}
int types_ty_option_compare(struct types_ty_option a, struct types_ty_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_ty_compare(&a.value, &b.value);
}
struct types_ty_u8_list_pair types_ty_u8_list_pair_clone(const struct types_ty_u8_list_pair *x) {
    struct types_ty_u8_list_pair copy = *x;
    copy.first = types_ty_clone(&copy.first);
    copy.second = u8_list_clone(copy.second);
    return copy;
}
bool types_ty_u8_list_pair_equal(const struct types_ty_u8_list_pair *a, const struct types_ty_u8_list_pair *b) {
    return types_ty_equal(&a->first, &b->first) && u8_list_equal(a->second, b->second);
}
int types_ty_u8_list_pair_compare(const struct types_ty_u8_list_pair *a, const struct types_ty_u8_list_pair *b) {
    int order = types_ty_compare(&a->first, &b->first);
    return order ? order : u8_list_compare(a->second, b->second);
}
struct expr_ref_types_scope_ref_pair expr_ref_types_scope_ref_pair_clone(struct expr_ref_types_scope_ref_pair x) {
    return x;
}
bool expr_ref_types_scope_ref_pair_equal(struct expr_ref_types_scope_ref_pair a, struct expr_ref_types_scope_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && expr_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && types_scope_equal(a.second, b.second)));
}
int expr_ref_types_scope_ref_pair_compare(struct expr_ref_types_scope_ref_pair a, struct expr_ref_types_scope_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : expr_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : types_scope_compare(a.second, b.second));
}
struct type_error_option type_error_option_clone(struct type_error_option x) {
    return x;
}
bool type_error_option_equal(struct type_error_option a, struct type_error_option b) {
    return a.some == b.some && (!a.some || type_error_equal(&a.value, &b.value));
}
int type_error_option_compare(struct type_error_option a, struct type_error_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return type_error_compare(&a.value, &b.value);
}
struct ref_types_ty_list_option_pair ref_types_ty_list_option_pair_clone(const struct ref_types_ty_list_option_pair *x) {
    struct ref_types_ty_list_option_pair copy = *x;
    copy.second = types_ty_list_option_clone(copy.second);
    return copy;
}
bool ref_types_ty_list_option_pair_equal(const struct ref_types_ty_list_option_pair *a, const struct ref_types_ty_list_option_pair *b) {
    return ref_equal(a->first, b->first) && types_ty_list_option_equal(a->second, b->second);
}
int ref_types_ty_list_option_pair_compare(const struct ref_types_ty_list_option_pair *a, const struct ref_types_ty_list_option_pair *b) {
    int order = ref_compare(a->first, b->first);
    return order ? order : types_ty_list_option_compare(a->second, b->second);
}
struct ref_types_ty_list_option_pair_option ref_types_ty_list_option_pair_option_clone(struct ref_types_ty_list_option_pair_option x) {
    struct ref_types_ty_list_option_pair_option copy = x;
    if (copy.some) copy.value = ref_types_ty_list_option_pair_clone(&copy.value);
    return copy;
}
bool ref_types_ty_list_option_pair_option_equal(struct ref_types_ty_list_option_pair_option a, struct ref_types_ty_list_option_pair_option b) {
    return a.some == b.some && (!a.some || ref_types_ty_list_option_pair_equal(&a.value, &b.value));
}
int ref_types_ty_list_option_pair_option_compare(struct ref_types_ty_list_option_pair_option a, struct ref_types_ty_list_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ref_types_ty_list_option_pair_compare(&a.value, &b.value);
}
struct stmt_ref_types_scope_pair_list stmt_ref_types_scope_pair_list_clone(struct stmt_ref_types_scope_pair_list x) {
    struct stmt_ref_types_scope_pair_list copy = COPY(x);
    EACH (item, copy) *item = stmt_ref_types_scope_pair_clone(item);
    return copy;
}
bool stmt_ref_types_scope_pair_list_equal(struct stmt_ref_types_scope_pair_list a, struct stmt_ref_types_scope_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stmt_ref_types_scope_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stmt_ref_types_scope_pair_list_compare(struct stmt_ref_types_scope_pair_list a, struct stmt_ref_types_scope_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stmt_ref_types_scope_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stmt_ref_types_scope_pair stmt_ref_types_scope_pair_clone(const struct stmt_ref_types_scope_pair *x) {
    struct stmt_ref_types_scope_pair copy = *x;
    copy.second = types_scope_clone(&copy.second);
    return copy;
}
bool stmt_ref_types_scope_pair_equal(const struct stmt_ref_types_scope_pair *a, const struct stmt_ref_types_scope_pair *b) {
    return (a->first == b->first || (a->first && b->first && stmt_equal(a->first, b->first))) && types_scope_equal(&a->second, &b->second);
}
int stmt_ref_types_scope_pair_compare(const struct stmt_ref_types_scope_pair *a, const struct stmt_ref_types_scope_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : stmt_compare(a->first, b->first));
    return order ? order : types_scope_compare(&a->second, &b->second);
}
struct u32_u8_pair_types_scope_map u32_u8_pair_types_scope_map_clone(struct u32_u8_pair_types_scope_map x) {
    struct u32_u8_pair_types_scope_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_scope_clone(&item->value);
    }
    return copy;
}
bool u32_u8_pair_types_scope_map_equal(struct u32_u8_pair_types_scope_map a, struct u32_u8_pair_types_scope_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u8_pair_equal(a.at[i].key, b.at[i].key) && types_scope_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_u8_pair_types_scope_map_compare(struct u32_u8_pair_types_scope_map a, struct u32_u8_pair_types_scope_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u8_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = types_scope_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_u8_pair_types_scope_map_bool_pair u32_u8_pair_types_scope_map_bool_pair_clone(const struct u32_u8_pair_types_scope_map_bool_pair *x) {
    struct u32_u8_pair_types_scope_map_bool_pair copy = *x;
    copy.first = u32_u8_pair_types_scope_map_clone(copy.first);
    return copy;
}
bool u32_u8_pair_types_scope_map_bool_pair_equal(const struct u32_u8_pair_types_scope_map_bool_pair *a, const struct u32_u8_pair_types_scope_map_bool_pair *b) {
    return u32_u8_pair_types_scope_map_equal(a->first, b->first) && a->second == b->second;
}
int u32_u8_pair_types_scope_map_bool_pair_compare(const struct u32_u8_pair_types_scope_map_bool_pair *a, const struct u32_u8_pair_types_scope_map_bool_pair *b) {
    int order = u32_u8_pair_types_scope_map_compare(a->first, b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct unit_type_error_result unit_type_error_result_clone(const struct unit_type_error_result *x) {
    return *x;
}
bool unit_type_error_result_equal(const struct unit_type_error_result *a, const struct unit_type_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : type_error_equal(&a->error, &b->error);
}
int unit_type_error_result_compare(const struct unit_type_error_result *a, const struct unit_type_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : type_error_compare(&a->error, &b->error);
}
struct unit_type_error_result_option unit_type_error_result_option_clone(struct unit_type_error_result_option x) {
    return x;
}
bool unit_type_error_result_option_equal(struct unit_type_error_result_option a, struct unit_type_error_result_option b) {
    return a.some == b.some && (!a.some || unit_type_error_result_equal(&a.value, &b.value));
}
int unit_type_error_result_option_compare(struct unit_type_error_result_option a, struct unit_type_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return unit_type_error_result_compare(&a.value, &b.value);
}
struct type_error_syntax_span_pair type_error_syntax_span_pair_clone(const struct type_error_syntax_span_pair *x) {
    return *x;
}
bool type_error_syntax_span_pair_equal(const struct type_error_syntax_span_pair *a, const struct type_error_syntax_span_pair *b) {
    return type_error_equal(&a->first, &b->first) && syntax_span_equal(a->second, b->second);
}
int type_error_syntax_span_pair_compare(const struct type_error_syntax_span_pair *a, const struct type_error_syntax_span_pair *b) {
    int order = type_error_compare(&a->first, &b->first);
    return order ? order : syntax_span_compare(a->second, b->second);
}
struct type_error_syntax_span_pair_option type_error_syntax_span_pair_option_clone(struct type_error_syntax_span_pair_option x) {
    return x;
}
bool type_error_syntax_span_pair_option_equal(struct type_error_syntax_span_pair_option a, struct type_error_syntax_span_pair_option b) {
    return a.some == b.some && (!a.some || type_error_syntax_span_pair_equal(&a.value, &b.value));
}
int type_error_syntax_span_pair_option_compare(struct type_error_syntax_span_pair_option a, struct type_error_syntax_span_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return type_error_syntax_span_pair_compare(&a.value, &b.value);
}
struct size_type_error_pair_list size_type_error_pair_list_clone(struct size_type_error_pair_list x) {
    struct size_type_error_pair_list copy = COPY(x);
    return copy;
}
bool size_type_error_pair_list_equal(struct size_type_error_pair_list a, struct size_type_error_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_type_error_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_type_error_pair_list_compare(struct size_type_error_pair_list a, struct size_type_error_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_type_error_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_type_error_pair size_type_error_pair_clone(const struct size_type_error_pair *x) {
    return *x;
}
bool size_type_error_pair_equal(const struct size_type_error_pair *a, const struct size_type_error_pair *b) {
    return a->first == b->first && type_error_equal(&a->second, &b->second);
}
int size_type_error_pair_compare(const struct size_type_error_pair *a, const struct size_type_error_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : type_error_compare(&a->second, &b->second);
}
struct types_scope_option types_scope_option_clone(struct types_scope_option x) {
    struct types_scope_option copy = x;
    if (copy.some) copy.value = types_scope_clone(&copy.value);
    return copy;
}
bool types_scope_option_equal(struct types_scope_option a, struct types_scope_option b) {
    return a.some == b.some && (!a.some || types_scope_equal(&a.value, &b.value));
}
int types_scope_option_compare(struct types_scope_option a, struct types_scope_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_scope_compare(&a.value, &b.value);
}
struct types_scope_option_type_error_list_pair types_scope_option_type_error_list_pair_clone(const struct types_scope_option_type_error_list_pair *x) {
    struct types_scope_option_type_error_list_pair copy = *x;
    copy.first = types_scope_option_clone(copy.first);
    copy.second = type_error_list_clone(copy.second);
    return copy;
}
bool types_scope_option_type_error_list_pair_equal(const struct types_scope_option_type_error_list_pair *a, const struct types_scope_option_type_error_list_pair *b) {
    return types_scope_option_equal(a->first, b->first) && type_error_list_equal(a->second, b->second);
}
int types_scope_option_type_error_list_pair_compare(const struct types_scope_option_type_error_list_pair *a, const struct types_scope_option_type_error_list_pair *b) {
    int order = types_scope_option_compare(a->first, b->first);
    return order ? order : type_error_list_compare(a->second, b->second);
}
struct types_ty_type_error_result types_ty_type_error_result_clone(const struct types_ty_type_error_result *x) {
    struct types_ty_type_error_result copy = *x;
    if (copy.ok) copy.value = types_ty_clone(&copy.value);
    return copy;
}
bool types_ty_type_error_result_equal(const struct types_ty_type_error_result *a, const struct types_ty_type_error_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? types_ty_equal(&a->value, &b->value) : type_error_equal(&a->error, &b->error);
}
int types_ty_type_error_result_compare(const struct types_ty_type_error_result *a, const struct types_ty_type_error_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? types_ty_compare(&a->value, &b->value) : type_error_compare(&a->error, &b->error);
}
struct types_ty_type_error_result_option types_ty_type_error_result_option_clone(struct types_ty_type_error_result_option x) {
    struct types_ty_type_error_result_option copy = x;
    if (copy.some) copy.value = types_ty_type_error_result_clone(&copy.value);
    return copy;
}
bool types_ty_type_error_result_option_equal(struct types_ty_type_error_result_option a, struct types_ty_type_error_result_option b) {
    return a.some == b.some && (!a.some || types_ty_type_error_result_equal(&a.value, &b.value));
}
int types_ty_type_error_result_option_compare(struct types_ty_type_error_result_option a, struct types_ty_type_error_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_ty_type_error_result_compare(&a.value, &b.value);
}
struct expr_ref_types_ty_option_map expr_ref_types_ty_option_map_clone(struct expr_ref_types_ty_option_map x) {
    struct expr_ref_types_ty_option_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_ty_option_clone(item->value);
    }
    return copy;
}
bool expr_ref_types_ty_option_map_equal(struct expr_ref_types_ty_option_map a, struct expr_ref_types_ty_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i].key == b.at[i].key || (a.at[i].key && b.at[i].key && expr_equal(a.at[i].key, b.at[i].key))) && types_ty_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int expr_ref_types_ty_option_map_compare(struct expr_ref_types_ty_option_map a, struct expr_ref_types_ty_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i].key || !b.at[i].key ? !!a.at[i].key - !!b.at[i].key : expr_compare(a.at[i].key, b.at[i].key));
        if (!order) order = types_ty_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_ty_types_ty_pair types_ty_types_ty_pair_clone(const struct types_ty_types_ty_pair *x) {
    struct types_ty_types_ty_pair copy = *x;
    copy.first = types_ty_clone(&copy.first);
    copy.second = types_ty_clone(&copy.second);
    return copy;
}
bool types_ty_types_ty_pair_equal(const struct types_ty_types_ty_pair *a, const struct types_ty_types_ty_pair *b) {
    return types_ty_equal(&a->first, &b->first) && types_ty_equal(&a->second, &b->second);
}
int types_ty_types_ty_pair_compare(const struct types_ty_types_ty_pair *a, const struct types_ty_types_ty_pair *b) {
    int order = types_ty_compare(&a->first, &b->first);
    return order ? order : types_ty_compare(&a->second, &b->second);
}
struct expr_ref_types_scope_pair expr_ref_types_scope_pair_clone(const struct expr_ref_types_scope_pair *x) {
    struct expr_ref_types_scope_pair copy = *x;
    copy.second = types_scope_clone(&copy.second);
    return copy;
}
bool expr_ref_types_scope_pair_equal(const struct expr_ref_types_scope_pair *a, const struct expr_ref_types_scope_pair *b) {
    return (a->first == b->first || (a->first && b->first && expr_equal(a->first, b->first))) && types_scope_equal(&a->second, &b->second);
}
int expr_ref_types_scope_pair_compare(const struct expr_ref_types_scope_pair *a, const struct expr_ref_types_scope_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : expr_compare(a->first, b->first));
    return order ? order : types_scope_compare(&a->second, &b->second);
}
struct types_scope_types_scope_pair types_scope_types_scope_pair_clone(const struct types_scope_types_scope_pair *x) {
    struct types_scope_types_scope_pair copy = *x;
    copy.first = types_scope_clone(&copy.first);
    copy.second = types_scope_clone(&copy.second);
    return copy;
}
bool types_scope_types_scope_pair_equal(const struct types_scope_types_scope_pair *a, const struct types_scope_types_scope_pair *b) {
    return types_scope_equal(&a->first, &b->first) && types_scope_equal(&a->second, &b->second);
}
int types_scope_types_scope_pair_compare(const struct types_scope_types_scope_pair *a, const struct types_scope_types_scope_pair *b) {
    int order = types_scope_compare(&a->first, &b->first);
    return order ? order : types_scope_compare(&a->second, &b->second);
}
struct types_scope_types_scope_pair_option types_scope_types_scope_pair_option_clone(struct types_scope_types_scope_pair_option x) {
    struct types_scope_types_scope_pair_option copy = x;
    if (copy.some) copy.value = types_scope_types_scope_pair_clone(&copy.value);
    return copy;
}
bool types_scope_types_scope_pair_option_equal(struct types_scope_types_scope_pair_option a, struct types_scope_types_scope_pair_option b) {
    return a.some == b.some && (!a.some || types_scope_types_scope_pair_equal(&a.value, &b.value));
}
int types_scope_types_scope_pair_option_compare(struct types_scope_types_scope_pair_option a, struct types_scope_types_scope_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_scope_types_scope_pair_compare(&a.value, &b.value);
}
struct types_scope_option_types_scope_pair types_scope_option_types_scope_pair_clone(const struct types_scope_option_types_scope_pair *x) {
    struct types_scope_option_types_scope_pair copy = *x;
    copy.first = types_scope_option_clone(copy.first);
    copy.second = types_scope_clone(&copy.second);
    return copy;
}
bool types_scope_option_types_scope_pair_equal(const struct types_scope_option_types_scope_pair *a, const struct types_scope_option_types_scope_pair *b) {
    return types_scope_option_equal(a->first, b->first) && types_scope_equal(&a->second, &b->second);
}
int types_scope_option_types_scope_pair_compare(const struct types_scope_option_types_scope_pair *a, const struct types_scope_option_types_scope_pair *b) {
    int order = types_scope_option_compare(a->first, b->first);
    return order ? order : types_scope_compare(&a->second, &b->second);
}
struct types_ty_ref_types_ty_ref_pair types_ty_ref_types_ty_ref_pair_clone(struct types_ty_ref_types_ty_ref_pair x) {
    return x;
}
bool types_ty_ref_types_ty_ref_pair_equal(struct types_ty_ref_types_ty_ref_pair a, struct types_ty_ref_types_ty_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && types_ty_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && types_ty_equal(a.second, b.second)));
}
int types_ty_ref_types_ty_ref_pair_compare(struct types_ty_ref_types_ty_ref_pair a, struct types_ty_ref_types_ty_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : types_ty_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : types_ty_compare(a.second, b.second));
}
struct types_ty_ref_slice_option_pair types_ty_ref_slice_option_pair_clone(struct types_ty_ref_slice_option_pair x) {
    return x;
}
bool types_ty_ref_slice_option_pair_equal(struct types_ty_ref_slice_option_pair a, struct types_ty_ref_slice_option_pair b) {
    return (a.first == b.first || (a.first && b.first && types_ty_equal(a.first, b.first))) && slice_option_equal(a.second, b.second);
}
int types_ty_ref_slice_option_pair_compare(struct types_ty_ref_slice_option_pair a, struct types_ty_ref_slice_option_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : types_ty_compare(a.first, b.first));
    return order ? order : slice_option_compare(a.second, b.second);
}
struct types_ty_ref_slice_option_pair_option types_ty_ref_slice_option_pair_option_clone(struct types_ty_ref_slice_option_pair_option x) {
    return x;
}
bool types_ty_ref_slice_option_pair_option_equal(struct types_ty_ref_slice_option_pair_option a, struct types_ty_ref_slice_option_pair_option b) {
    return a.some == b.some && (!a.some || types_ty_ref_slice_option_pair_equal(a.value, b.value));
}
int types_ty_ref_slice_option_pair_option_compare(struct types_ty_ref_slice_option_pair_option a, struct types_ty_ref_slice_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_ty_ref_slice_option_pair_compare(a.value, b.value);
}
struct size_types_ty_ref_pair size_types_ty_ref_pair_clone(struct size_types_ty_ref_pair x) {
    return x;
}
bool size_types_ty_ref_pair_equal(struct size_types_ty_ref_pair a, struct size_types_ty_ref_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && types_ty_equal(a.second, b.second)));
}
int size_types_ty_ref_pair_compare(struct size_types_ty_ref_pair a, struct size_types_ty_ref_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : types_ty_compare(a.second, b.second));
}
struct size_types_ty_ref_pair_option size_types_ty_ref_pair_option_clone(struct size_types_ty_ref_pair_option x) {
    return x;
}
bool size_types_ty_ref_pair_option_equal(struct size_types_ty_ref_pair_option a, struct size_types_ty_ref_pair_option b) {
    return a.some == b.some && (!a.some || size_types_ty_ref_pair_equal(a.value, b.value));
}
int size_types_ty_ref_pair_option_compare(struct size_types_ty_ref_pair_option a, struct size_types_ty_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_types_ty_ref_pair_compare(a.value, b.value);
}
struct reserved_constant_option reserved_constant_option_clone(struct reserved_constant_option x) {
    return x;
}
bool reserved_constant_option_equal(struct reserved_constant_option a, struct reserved_constant_option b) {
    return a.some == b.some && (!a.some || reserved_constant_equal(&a.value, &b.value));
}
int reserved_constant_option_compare(struct reserved_constant_option a, struct reserved_constant_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return reserved_constant_compare(&a.value, &b.value);
}
struct path_part_list path_part_list_clone(struct path_part_list x) {
    struct path_part_list copy = COPY(x);
    return copy;
}
bool path_part_list_equal(struct path_part_list a, struct path_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(path_part_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int path_part_list_compare(struct path_part_list a, struct path_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = path_part_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_types_ty_pair_x2 slice_types_ty_pair_x2_clone(const struct slice_types_ty_pair_x2 *x) {
    struct slice_types_ty_pair_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = slice_types_ty_pair_clone(&copy.at[i]);
    return copy;
}
bool slice_types_ty_pair_x2_equal(const struct slice_types_ty_pair_x2 *a, const struct slice_types_ty_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(slice_types_ty_pair_equal(&a->at[i], &b->at[i]))) return false;
    return true;
}
int slice_types_ty_pair_x2_compare(const struct slice_types_ty_pair_x2 *a, const struct slice_types_ty_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = slice_types_ty_pair_compare(&a->at[i], &b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct slice_json_val_pair slice_json_val_pair_clone(const struct slice_json_val_pair *x) {
    struct slice_json_val_pair copy = *x;
    copy.second = json_val_clone(&copy.second);
    return copy;
}
bool slice_json_val_pair_equal(const struct slice_json_val_pair *a, const struct slice_json_val_pair *b) {
    return slice_equal(a->first, b->first) && json_val_equal(&a->second, &b->second);
}
int slice_json_val_pair_compare(const struct slice_json_val_pair *a, const struct slice_json_val_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : json_val_compare(&a->second, &b->second);
}
struct slice_types_ty_list_map slice_types_ty_list_map_clone(struct slice_types_ty_list_map x) {
    struct slice_types_ty_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = types_ty_list_clone(item->value);
    }
    return copy;
}
bool slice_types_ty_list_map_equal(struct slice_types_ty_list_map a, struct slice_types_ty_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && types_ty_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_types_ty_list_map_compare(struct slice_types_ty_list_map a, struct slice_types_ty_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = types_ty_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_checked_type_error_list_result types_checked_type_error_list_result_clone(const struct types_checked_type_error_list_result *x) {
    struct types_checked_type_error_list_result copy = *x;
    if (copy.ok) copy.value = types_checked_clone(&copy.value);
    if (!copy.ok) copy.error = type_error_list_clone(copy.error);
    return copy;
}
bool types_checked_type_error_list_result_equal(const struct types_checked_type_error_list_result *a, const struct types_checked_type_error_list_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? types_checked_equal(&a->value, &b->value) : type_error_list_equal(a->error, b->error);
}
int types_checked_type_error_list_result_compare(const struct types_checked_type_error_list_result *a, const struct types_checked_type_error_list_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? types_checked_compare(&a->value, &b->value) : type_error_list_compare(a->error, b->error);
}
struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair types_checked_type_error_list_result_syntax_span_hole_info_map_pair_clone(const struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair *x) {
    struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair copy = *x;
    copy.first = types_checked_type_error_list_result_clone(&copy.first);
    copy.second = syntax_span_hole_info_map_clone(copy.second);
    return copy;
}
bool types_checked_type_error_list_result_syntax_span_hole_info_map_pair_equal(const struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair *a, const struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair *b) {
    return types_checked_type_error_list_result_equal(&a->first, &b->first) && syntax_span_hole_info_map_equal(a->second, b->second);
}
int types_checked_type_error_list_result_syntax_span_hole_info_map_pair_compare(const struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair *a, const struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair *b) {
    int order = types_checked_type_error_list_result_compare(&a->first, &b->first);
    return order ? order : syntax_span_hole_info_map_compare(a->second, b->second);
}
struct slice_ref_types_ty_triple_option slice_ref_types_ty_triple_option_clone(struct slice_ref_types_ty_triple_option x) {
    struct slice_ref_types_ty_triple_option copy = x;
    if (copy.some) copy.value = slice_ref_types_ty_triple_clone(&copy.value);
    return copy;
}
bool slice_ref_types_ty_triple_option_equal(struct slice_ref_types_ty_triple_option a, struct slice_ref_types_ty_triple_option b) {
    return a.some == b.some && (!a.some || slice_ref_types_ty_triple_equal(&a.value, &b.value));
}
int slice_ref_types_ty_triple_option_compare(struct slice_ref_types_ty_triple_option a, struct slice_ref_types_ty_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_ref_types_ty_triple_compare(&a.value, &b.value);
}
struct ref_types_ty_ref_pair ref_types_ty_ref_pair_clone(struct ref_types_ty_ref_pair x) {
    return x;
}
bool ref_types_ty_ref_pair_equal(struct ref_types_ty_ref_pair a, struct ref_types_ty_ref_pair b) {
    return ref_equal(a.first, b.first) && (a.second == b.second || (a.second && b.second && types_ty_equal(a.second, b.second)));
}
int ref_types_ty_ref_pair_compare(struct ref_types_ty_ref_pair a, struct ref_types_ty_ref_pair b) {
    int order = ref_compare(a.first, b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : types_ty_compare(a.second, b.second));
}
struct ref_types_ty_ref_pair_option ref_types_ty_ref_pair_option_clone(struct ref_types_ty_ref_pair_option x) {
    return x;
}
bool ref_types_ty_ref_pair_option_equal(struct ref_types_ty_ref_pair_option a, struct ref_types_ty_ref_pair_option b) {
    return a.some == b.some && (!a.some || ref_types_ty_ref_pair_equal(a.value, b.value));
}
int ref_types_ty_ref_pair_option_compare(struct ref_types_ty_ref_pair_option a, struct ref_types_ty_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ref_types_ty_ref_pair_compare(a.value, b.value);
}
struct slice_types_ty_pair_list_option slice_types_ty_pair_list_option_clone(struct slice_types_ty_pair_list_option x) {
    struct slice_types_ty_pair_list_option copy = x;
    if (copy.some) copy.value = slice_types_ty_pair_list_clone(copy.value);
    return copy;
}
bool slice_types_ty_pair_list_option_equal(struct slice_types_ty_pair_list_option a, struct slice_types_ty_pair_list_option b) {
    return a.some == b.some && (!a.some || slice_types_ty_pair_list_equal(a.value, b.value));
}
int slice_types_ty_pair_list_option_compare(struct slice_types_ty_pair_list_option a, struct slice_types_ty_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_types_ty_pair_list_compare(a.value, b.value);
}
struct hole_info_option hole_info_option_clone(struct hole_info_option x) {
    struct hole_info_option copy = x;
    if (copy.some) copy.value = hole_info_clone(&copy.value);
    return copy;
}
bool hole_info_option_equal(struct hole_info_option a, struct hole_info_option b) {
    return a.some == b.some && (!a.some || hole_info_equal(&a.value, &b.value));
}
int hole_info_option_compare(struct hole_info_option a, struct hole_info_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hole_info_compare(&a.value, &b.value);
}
struct slice_var_fact_map_types_scope_pair slice_var_fact_map_types_scope_pair_clone(const struct slice_var_fact_map_types_scope_pair *x) {
    struct slice_var_fact_map_types_scope_pair copy = *x;
    copy.first = slice_var_fact_map_clone(copy.first);
    copy.second = types_scope_clone(&copy.second);
    return copy;
}
bool slice_var_fact_map_types_scope_pair_equal(const struct slice_var_fact_map_types_scope_pair *a, const struct slice_var_fact_map_types_scope_pair *b) {
    return slice_var_fact_map_equal(a->first, b->first) && types_scope_equal(&a->second, &b->second);
}
int slice_var_fact_map_types_scope_pair_compare(const struct slice_var_fact_map_types_scope_pair *a, const struct slice_var_fact_map_types_scope_pair *b) {
    int order = slice_var_fact_map_compare(a->first, b->first);
    return order ? order : types_scope_compare(&a->second, &b->second);
}
struct var_fact_option var_fact_option_clone(struct var_fact_option x) {
    return x;
}
bool var_fact_option_equal(struct var_fact_option a, struct var_fact_option b) {
    return a.some == b.some && (!a.some || var_fact_equal(a.value, b.value));
}
int var_fact_option_compare(struct var_fact_option a, struct var_fact_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return var_fact_compare(a.value, b.value);
}
struct slice_var_fact_map_list slice_var_fact_map_list_clone(struct slice_var_fact_map_list x) {
    struct slice_var_fact_map_list copy = COPY(x);
    EACH (item, copy) *item = slice_var_fact_map_clone((*item));
    return copy;
}
bool slice_var_fact_map_list_equal(struct slice_var_fact_map_list a, struct slice_var_fact_map_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_var_fact_map_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int slice_var_fact_map_list_compare(struct slice_var_fact_map_list a, struct slice_var_fact_map_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_var_fact_map_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct status_ref_option status_ref_option_clone(struct status_ref_option x) {
    return x;
}
bool status_ref_option_equal(struct status_ref_option a, struct status_ref_option b) {
    return a.some == b.some && (!a.some || status_ref_equal(&a.value, &b.value));
}
int status_ref_option_compare(struct status_ref_option a, struct status_ref_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return status_ref_compare(&a.value, &b.value);
}
struct u32_types_ty_size_triple_option_list u32_types_ty_size_triple_option_list_clone(struct u32_types_ty_size_triple_option_list x) {
    struct u32_types_ty_size_triple_option_list copy = COPY(x);
    EACH (item, copy) *item = u32_types_ty_size_triple_option_clone((*item));
    return copy;
}
bool u32_types_ty_size_triple_option_list_equal(struct u32_types_ty_size_triple_option_list a, struct u32_types_ty_size_triple_option_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_types_ty_size_triple_option_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_types_ty_size_triple_option_list_compare(struct u32_types_ty_size_triple_option_list a, struct u32_types_ty_size_triple_option_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_types_ty_size_triple_option_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_types_ty_size_triple u32_types_ty_size_triple_clone(const struct u32_types_ty_size_triple *x) {
    struct u32_types_ty_size_triple copy = *x;
    copy.second = types_ty_clone(&copy.second);
    return copy;
}
bool u32_types_ty_size_triple_equal(const struct u32_types_ty_size_triple *a, const struct u32_types_ty_size_triple *b) {
    return a->first == b->first && types_ty_equal(&a->second, &b->second) && a->third == b->third;
}
int u32_types_ty_size_triple_compare(const struct u32_types_ty_size_triple *a, const struct u32_types_ty_size_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = types_ty_compare(&a->second, &b->second);
    return order ? order : (a->third > b->third) - (a->third < b->third);
}
struct u32_types_ty_size_triple_option u32_types_ty_size_triple_option_clone(struct u32_types_ty_size_triple_option x) {
    struct u32_types_ty_size_triple_option copy = x;
    if (copy.some) copy.value = u32_types_ty_size_triple_clone(&copy.value);
    return copy;
}
bool u32_types_ty_size_triple_option_equal(struct u32_types_ty_size_triple_option a, struct u32_types_ty_size_triple_option b) {
    return a.some == b.some && (!a.some || u32_types_ty_size_triple_equal(&a.value, &b.value));
}
int u32_types_ty_size_triple_option_compare(struct u32_types_ty_size_triple_option a, struct u32_types_ty_size_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_types_ty_size_triple_compare(&a.value, &b.value);
}
struct u32_u8_pair_u32_types_scope_pair_map u32_u8_pair_u32_types_scope_pair_map_clone(struct u32_u8_pair_u32_types_scope_pair_map x) {
    struct u32_u8_pair_u32_types_scope_pair_map copy = COPY(x);
    EACH (item, copy) {
        item->value = u32_types_scope_pair_clone(&item->value);
    }
    return copy;
}
bool u32_u8_pair_u32_types_scope_pair_map_equal(struct u32_u8_pair_u32_types_scope_pair_map a, struct u32_u8_pair_u32_types_scope_pair_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u8_pair_equal(a.at[i].key, b.at[i].key) && u32_types_scope_pair_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_u8_pair_u32_types_scope_pair_map_compare(struct u32_u8_pair_u32_types_scope_pair_map a, struct u32_u8_pair_u32_types_scope_pair_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u8_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = u32_types_scope_pair_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_types_scope_pair u32_types_scope_pair_clone(const struct u32_types_scope_pair *x) {
    struct u32_types_scope_pair copy = *x;
    copy.second = types_scope_clone(&copy.second);
    return copy;
}
bool u32_types_scope_pair_equal(const struct u32_types_scope_pair *a, const struct u32_types_scope_pair *b) {
    return a->first == b->first && types_scope_equal(&a->second, &b->second);
}
int u32_types_scope_pair_compare(const struct u32_types_scope_pair *a, const struct u32_types_scope_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : types_scope_compare(&a->second, &b->second);
}
struct slice_slice_types_ty_list_map_map slice_slice_types_ty_list_map_map_clone(struct slice_slice_types_ty_list_map_map x) {
    struct slice_slice_types_ty_list_map_map copy = COPY(x);
    EACH (item, copy) {
        item->value = slice_types_ty_list_map_clone(item->value);
    }
    return copy;
}
bool slice_slice_types_ty_list_map_map_equal(struct slice_slice_types_ty_list_map_map a, struct slice_slice_types_ty_list_map_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && slice_types_ty_list_map_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_slice_types_ty_list_map_map_compare(struct slice_slice_types_ty_list_map_map a, struct slice_slice_types_ty_list_map_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = slice_types_ty_list_map_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_option types_option_clone(struct types_option x) {
    struct types_option copy = x;
    if (copy.some) copy.value = types_clone(&copy.value);
    return copy;
}
bool types_option_equal(struct types_option a, struct types_option b) {
    return a.some == b.some && (!a.some || types_equal(&a.value, &b.value));
}
int types_option_compare(struct types_option a, struct types_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_compare(&a.value, &b.value);
}
struct bool_slice_types_ty_list_map_pair bool_slice_types_ty_list_map_pair_clone(const struct bool_slice_types_ty_list_map_pair *x) {
    struct bool_slice_types_ty_list_map_pair copy = *x;
    copy.second = slice_types_ty_list_map_clone(copy.second);
    return copy;
}
bool bool_slice_types_ty_list_map_pair_equal(const struct bool_slice_types_ty_list_map_pair *a, const struct bool_slice_types_ty_list_map_pair *b) {
    return a->first == b->first && slice_types_ty_list_map_equal(a->second, b->second);
}
int bool_slice_types_ty_list_map_pair_compare(const struct bool_slice_types_ty_list_map_pair *a, const struct bool_slice_types_ty_list_map_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : slice_types_ty_list_map_compare(a->second, b->second);
}
struct slice_types_ty_list_map_option slice_types_ty_list_map_option_clone(struct slice_types_ty_list_map_option x) {
    struct slice_types_ty_list_map_option copy = x;
    if (copy.some) copy.value = slice_types_ty_list_map_clone(copy.value);
    return copy;
}
bool slice_types_ty_list_map_option_equal(struct slice_types_ty_list_map_option a, struct slice_types_ty_list_map_option b) {
    return a.some == b.some && (!a.some || slice_types_ty_list_map_equal(a.value, b.value));
}
int slice_types_ty_list_map_option_compare(struct slice_types_ty_list_map_option a, struct slice_types_ty_list_map_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_types_ty_list_map_compare(a.value, b.value);
}
struct slice_types_ty_ref_map slice_types_ty_ref_map_clone(struct slice_types_ty_ref_map x) {
    struct slice_types_ty_ref_map copy = COPY(x);
    return copy;
}
bool slice_types_ty_ref_map_equal(struct slice_types_ty_ref_map a, struct slice_types_ty_ref_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && (a.at[i].value == b.at[i].value || (a.at[i].value && b.at[i].value && types_ty_equal(a.at[i].value, b.at[i].value))))) return false;
    return true;
}
int slice_types_ty_ref_map_compare(struct slice_types_ty_ref_map a, struct slice_types_ty_ref_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = (!a.at[i].value || !b.at[i].value ? !!a.at[i].value - !!b.at[i].value : types_ty_compare(a.at[i].value, b.at[i].value));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_checked_option types_checked_option_clone(struct types_checked_option x) {
    struct types_checked_option copy = x;
    if (copy.some) copy.value = types_checked_clone(&copy.value);
    return copy;
}
bool types_checked_option_equal(struct types_checked_option a, struct types_checked_option b) {
    return a.some == b.some && (!a.some || types_checked_equal(&a.value, &b.value));
}
int types_checked_option_compare(struct types_checked_option a, struct types_checked_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_checked_compare(&a.value, &b.value);
}
struct ast_node_list_types_scope_ref_pair_list ast_node_list_types_scope_ref_pair_list_clone(struct ast_node_list_types_scope_ref_pair_list x) {
    struct ast_node_list_types_scope_ref_pair_list copy = COPY(x);
    EACH (item, copy) *item = ast_node_list_types_scope_ref_pair_clone(item);
    return copy;
}
bool ast_node_list_types_scope_ref_pair_list_equal(struct ast_node_list_types_scope_ref_pair_list a, struct ast_node_list_types_scope_ref_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(ast_node_list_types_scope_ref_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int ast_node_list_types_scope_ref_pair_list_compare(struct ast_node_list_types_scope_ref_pair_list a, struct ast_node_list_types_scope_ref_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = ast_node_list_types_scope_ref_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct ast_node_list_types_scope_ref_pair ast_node_list_types_scope_ref_pair_clone(const struct ast_node_list_types_scope_ref_pair *x) {
    struct ast_node_list_types_scope_ref_pair copy = *x;
    copy.first = ast_node_list_clone(copy.first);
    return copy;
}
bool ast_node_list_types_scope_ref_pair_equal(const struct ast_node_list_types_scope_ref_pair *a, const struct ast_node_list_types_scope_ref_pair *b) {
    return ast_node_list_equal(a->first, b->first) && (a->second == b->second || (a->second && b->second && types_scope_equal(a->second, b->second)));
}
int ast_node_list_types_scope_ref_pair_compare(const struct ast_node_list_types_scope_ref_pair *a, const struct ast_node_list_types_scope_ref_pair *b) {
    int order = ast_node_list_compare(a->first, b->first);
    return order ? order : (!a->second || !b->second ? !!a->second - !!b->second : types_scope_compare(a->second, b->second));
}
struct types_checked_option_syntax_span_slice_pair_list_pair types_checked_option_syntax_span_slice_pair_list_pair_clone(const struct types_checked_option_syntax_span_slice_pair_list_pair *x) {
    struct types_checked_option_syntax_span_slice_pair_list_pair copy = *x;
    copy.first = types_checked_option_clone(copy.first);
    copy.second = syntax_span_slice_pair_list_clone(copy.second);
    return copy;
}
bool types_checked_option_syntax_span_slice_pair_list_pair_equal(const struct types_checked_option_syntax_span_slice_pair_list_pair *a, const struct types_checked_option_syntax_span_slice_pair_list_pair *b) {
    return types_checked_option_equal(a->first, b->first) && syntax_span_slice_pair_list_equal(a->second, b->second);
}
int types_checked_option_syntax_span_slice_pair_list_pair_compare(const struct types_checked_option_syntax_span_slice_pair_list_pair *a, const struct types_checked_option_syntax_span_slice_pair_list_pair *b) {
    int order = types_checked_option_compare(a->first, b->first);
    return order ? order : syntax_span_slice_pair_list_compare(a->second, b->second);
}
struct types_ty_u64_option_pair types_ty_u64_option_pair_clone(const struct types_ty_u64_option_pair *x) {
    struct types_ty_u64_option_pair copy = *x;
    copy.first = types_ty_clone(&copy.first);
    return copy;
}
bool types_ty_u64_option_pair_equal(const struct types_ty_u64_option_pair *a, const struct types_ty_u64_option_pair *b) {
    return types_ty_equal(&a->first, &b->first) && u64_option_equal(a->second, b->second);
}
int types_ty_u64_option_pair_compare(const struct types_ty_u64_option_pair *a, const struct types_ty_u64_option_pair *b) {
    int order = types_ty_compare(&a->first, &b->first);
    return order ? order : u64_option_compare(a->second, b->second);
}
struct types_ty_u64_option_pair_option types_ty_u64_option_pair_option_clone(struct types_ty_u64_option_pair_option x) {
    struct types_ty_u64_option_pair_option copy = x;
    if (copy.some) copy.value = types_ty_u64_option_pair_clone(&copy.value);
    return copy;
}
bool types_ty_u64_option_pair_option_equal(struct types_ty_u64_option_pair_option a, struct types_ty_u64_option_pair_option b) {
    return a.some == b.some && (!a.some || types_ty_u64_option_pair_equal(&a.value, &b.value));
}
int types_ty_u64_option_pair_option_compare(struct types_ty_u64_option_pair_option a, struct types_ty_u64_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_ty_u64_option_pair_compare(&a.value, &b.value);
}
struct ast_file_ref_types_ref_expanded_ref_triple ast_file_ref_types_ref_expanded_ref_triple_clone(struct ast_file_ref_types_ref_expanded_ref_triple x) {
    return x;
}
bool ast_file_ref_types_ref_expanded_ref_triple_equal(struct ast_file_ref_types_ref_expanded_ref_triple a, struct ast_file_ref_types_ref_expanded_ref_triple b) {
    return (a.first == b.first || (a.first && b.first && ast_file_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && types_equal(a.second, b.second))) && (a.third == b.third || (a.third && b.third && expanded_equal(a.third, b.third)));
}
int ast_file_ref_types_ref_expanded_ref_triple_compare(struct ast_file_ref_types_ref_expanded_ref_triple a, struct ast_file_ref_types_ref_expanded_ref_triple b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : ast_file_compare(a.first, b.first));
    if (!order) order = (!a.second || !b.second ? !!a.second - !!b.second : types_compare(a.second, b.second));
    return order ? order : (!a.third || !b.third ? !!a.third - !!b.third : expanded_compare(a.third, b.third));
}
struct plan_code_types_ty_pair plan_code_types_ty_pair_clone(const struct plan_code_types_ty_pair *x) {
    struct plan_code_types_ty_pair copy = *x;
    copy.second = types_ty_clone(&copy.second);
    return copy;
}
bool plan_code_types_ty_pair_equal(const struct plan_code_types_ty_pair *a, const struct plan_code_types_ty_pair *b) {
    return plan_code_equal(a->first, b->first) && types_ty_equal(&a->second, &b->second);
}
int plan_code_types_ty_pair_compare(const struct plan_code_types_ty_pair *a, const struct plan_code_types_ty_pair *b) {
    int order = plan_code_compare(a->first, b->first);
    return order ? order : types_ty_compare(&a->second, &b->second);
}
struct slice_expr_list_size_types_ty_list_tuple slice_expr_list_size_types_ty_list_tuple_clone(const struct slice_expr_list_size_types_ty_list_tuple *x) {
    struct slice_expr_list_size_types_ty_list_tuple copy = *x;
    copy.second = expr_list_clone(copy.second);
    copy.fourth = types_ty_list_clone(copy.fourth);
    return copy;
}
bool slice_expr_list_size_types_ty_list_tuple_equal(const struct slice_expr_list_size_types_ty_list_tuple *a, const struct slice_expr_list_size_types_ty_list_tuple *b) {
    return slice_equal(a->first, b->first) && expr_list_equal(a->second, b->second) && a->third == b->third && types_ty_list_equal(a->fourth, b->fourth);
}
int slice_expr_list_size_types_ty_list_tuple_compare(const struct slice_expr_list_size_types_ty_list_tuple *a, const struct slice_expr_list_size_types_ty_list_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = expr_list_compare(a->second, b->second);
    if (!order) order = (a->third > b->third) - (a->third < b->third);
    return order ? order : types_ty_list_compare(a->fourth, b->fourth);
}
struct expr_types_ty_pair expr_types_ty_pair_clone(const struct expr_types_ty_pair *x) {
    struct expr_types_ty_pair copy = *x;
    copy.first = expr_clone(&copy.first);
    copy.second = types_ty_clone(&copy.second);
    return copy;
}
bool expr_types_ty_pair_equal(const struct expr_types_ty_pair *a, const struct expr_types_ty_pair *b) {
    return expr_equal(&a->first, &b->first) && types_ty_equal(&a->second, &b->second);
}
int expr_types_ty_pair_compare(const struct expr_types_ty_pair *a, const struct expr_types_ty_pair *b) {
    int order = expr_compare(&a->first, &b->first);
    return order ? order : types_ty_compare(&a->second, &b->second);
}
struct expr_types_ty_pair_option expr_types_ty_pair_option_clone(struct expr_types_ty_pair_option x) {
    struct expr_types_ty_pair_option copy = x;
    if (copy.some) copy.value = expr_types_ty_pair_clone(&copy.value);
    return copy;
}
bool expr_types_ty_pair_option_equal(struct expr_types_ty_pair_option a, struct expr_types_ty_pair_option b) {
    return a.some == b.some && (!a.some || expr_types_ty_pair_equal(&a.value, &b.value));
}
int expr_types_ty_pair_option_compare(struct expr_types_ty_pair_option a, struct expr_types_ty_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_types_ty_pair_compare(&a.value, &b.value);
}
struct u32_u32_types_scope_slice_option_option_tuple u32_u32_types_scope_slice_option_option_tuple_clone(const struct u32_u32_types_scope_slice_option_option_tuple *x) {
    struct u32_u32_types_scope_slice_option_option_tuple copy = *x;
    copy.third = types_scope_clone(&copy.third);
    return copy;
}
bool u32_u32_types_scope_slice_option_option_tuple_equal(const struct u32_u32_types_scope_slice_option_option_tuple *a, const struct u32_u32_types_scope_slice_option_option_tuple *b) {
    return a->first == b->first && a->second == b->second && types_scope_equal(&a->third, &b->third) && slice_option_option_equal(a->fourth, b->fourth);
}
int u32_u32_types_scope_slice_option_option_tuple_compare(const struct u32_u32_types_scope_slice_option_option_tuple *a, const struct u32_u32_types_scope_slice_option_option_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = types_scope_compare(&a->third, &b->third);
    return order ? order : slice_option_option_compare(a->fourth, b->fourth);
}
struct u32_types_scope_slice_option_option_triple u32_types_scope_slice_option_option_triple_clone(const struct u32_types_scope_slice_option_option_triple *x) {
    struct u32_types_scope_slice_option_option_triple copy = *x;
    copy.second = types_scope_clone(&copy.second);
    return copy;
}
bool u32_types_scope_slice_option_option_triple_equal(const struct u32_types_scope_slice_option_option_triple *a, const struct u32_types_scope_slice_option_option_triple *b) {
    return a->first == b->first && types_scope_equal(&a->second, &b->second) && slice_option_option_equal(a->third, b->third);
}
int u32_types_scope_slice_option_option_triple_compare(const struct u32_types_scope_slice_option_option_triple *a, const struct u32_types_scope_slice_option_option_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = types_scope_compare(&a->second, &b->second);
    return order ? order : slice_option_option_compare(a->third, b->third);
}
struct u32_u32_types_scope_types_scope_tuple u32_u32_types_scope_types_scope_tuple_clone(const struct u32_u32_types_scope_types_scope_tuple *x) {
    struct u32_u32_types_scope_types_scope_tuple copy = *x;
    copy.third = types_scope_clone(&copy.third);
    copy.fourth = types_scope_clone(&copy.fourth);
    return copy;
}
bool u32_u32_types_scope_types_scope_tuple_equal(const struct u32_u32_types_scope_types_scope_tuple *a, const struct u32_u32_types_scope_types_scope_tuple *b) {
    return a->first == b->first && a->second == b->second && types_scope_equal(&a->third, &b->third) && types_scope_equal(&a->fourth, &b->fourth);
}
int u32_u32_types_scope_types_scope_tuple_compare(const struct u32_u32_types_scope_types_scope_tuple *a, const struct u32_u32_types_scope_types_scope_tuple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    if (!order) order = types_scope_compare(&a->third, &b->third);
    return order ? order : types_scope_compare(&a->fourth, &b->fourth);
}
struct u32_types_ty_pair u32_types_ty_pair_clone(const struct u32_types_ty_pair *x) {
    struct u32_types_ty_pair copy = *x;
    copy.second = types_ty_clone(&copy.second);
    return copy;
}
bool u32_types_ty_pair_equal(const struct u32_types_ty_pair *a, const struct u32_types_ty_pair *b) {
    return a->first == b->first && types_ty_equal(&a->second, &b->second);
}
int u32_types_ty_pair_compare(const struct u32_types_ty_pair *a, const struct u32_types_ty_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : types_ty_compare(&a->second, &b->second);
}
struct u32_types_ty_pair_option u32_types_ty_pair_option_clone(struct u32_types_ty_pair_option x) {
    struct u32_types_ty_pair_option copy = x;
    if (copy.some) copy.value = u32_types_ty_pair_clone(&copy.value);
    return copy;
}
bool u32_types_ty_pair_option_equal(struct u32_types_ty_pair_option a, struct u32_types_ty_pair_option b) {
    return a.some == b.some && (!a.some || u32_types_ty_pair_equal(&a.value, &b.value));
}
int u32_types_ty_pair_option_compare(struct u32_types_ty_pair_option a, struct u32_types_ty_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_types_ty_pair_compare(&a.value, &b.value);
}
struct expr_ref_types_scope_ref_pair_option expr_ref_types_scope_ref_pair_option_clone(struct expr_ref_types_scope_ref_pair_option x) {
    return x;
}
bool expr_ref_types_scope_ref_pair_option_equal(struct expr_ref_types_scope_ref_pair_option a, struct expr_ref_types_scope_ref_pair_option b) {
    return a.some == b.some && (!a.some || expr_ref_types_scope_ref_pair_equal(a.value, b.value));
}
int expr_ref_types_scope_ref_pair_option_compare(struct expr_ref_types_scope_ref_pair_option a, struct expr_ref_types_scope_ref_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return expr_ref_types_scope_ref_pair_compare(a.value, b.value);
}
struct u32_u32_u32_u32_tuple_hole_info_map u32_u32_u32_u32_tuple_hole_info_map_clone(struct u32_u32_u32_u32_tuple_hole_info_map x) {
    struct u32_u32_u32_u32_tuple_hole_info_map copy = COPY(x);
    EACH (item, copy) {
        item->value = hole_info_clone(&item->value);
    }
    return copy;
}
bool u32_u32_u32_u32_tuple_hole_info_map_equal(struct u32_u32_u32_u32_tuple_hole_info_map a, struct u32_u32_u32_u32_tuple_hole_info_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_u32_u32_tuple_equal(a.at[i].key, b.at[i].key) && hole_info_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_u32_u32_u32_tuple_hole_info_map_compare(struct u32_u32_u32_u32_tuple_hole_info_map a, struct u32_u32_u32_u32_tuple_hole_info_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_u32_u32_tuple_compare(a.at[i].key, b.at[i].key);
        if (!order) order = hole_info_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct types_expanded_pair types_expanded_pair_clone(const struct types_expanded_pair *x) {
    struct types_expanded_pair copy = *x;
    copy.first = types_clone(&copy.first);
    copy.second = expanded_clone(&copy.second);
    return copy;
}
bool types_expanded_pair_equal(const struct types_expanded_pair *a, const struct types_expanded_pair *b) {
    return types_equal(&a->first, &b->first) && expanded_equal(&a->second, &b->second);
}
int types_expanded_pair_compare(const struct types_expanded_pair *a, const struct types_expanded_pair *b) {
    int order = types_compare(&a->first, &b->first);
    return order ? order : expanded_compare(&a->second, &b->second);
}
struct types_expanded_pair_option types_expanded_pair_option_clone(struct types_expanded_pair_option x) {
    struct types_expanded_pair_option copy = x;
    if (copy.some) copy.value = types_expanded_pair_clone(&copy.value);
    return copy;
}
bool types_expanded_pair_option_equal(struct types_expanded_pair_option a, struct types_expanded_pair_option b) {
    return a.some == b.some && (!a.some || types_expanded_pair_equal(&a.value, &b.value));
}
int types_expanded_pair_option_compare(struct types_expanded_pair_option a, struct types_expanded_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return types_expanded_pair_compare(&a.value, &b.value);
}
struct types_ref_expanded_ref_pair types_ref_expanded_ref_pair_clone(struct types_ref_expanded_ref_pair x) {
    return x;
}
bool types_ref_expanded_ref_pair_equal(struct types_ref_expanded_ref_pair a, struct types_ref_expanded_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && types_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && expanded_equal(a.second, b.second)));
}
int types_ref_expanded_ref_pair_compare(struct types_ref_expanded_ref_pair a, struct types_ref_expanded_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : types_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : expanded_compare(a.second, b.second));
}
