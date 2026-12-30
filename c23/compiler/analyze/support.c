// Copies, equality and order of the types of analyze.h.
#include "analyze.h"

struct arity_origin arity_origin_clone(const struct arity_origin *x) {
    return *x;
}
bool arity_origin_equal(const struct arity_origin *a, const struct arity_origin *b) {
    return syntax_span_equal(a->invocation, b->invocation) && syntax_span_equal(a->declaration, b->declaration);
}
int arity_origin_compare(const struct arity_origin *a, const struct arity_origin *b) {
    int order = syntax_span_compare(a->invocation, b->invocation);
    return order ? order : syntax_span_compare(a->declaration, b->declaration);
}
struct need need_clone(const struct need *x) {
    return *x;
}
bool need_equal(const struct need *a, const struct need *b) {
    return a->min == b->min && a->max == b->max && arity_origin_equal(&a->low, &b->low) && arity_origin_equal(&a->high, &b->high) && slice_option_equal(a->record, b->record) && a->list_action == b->list_action && a->range == b->range;
}
int need_compare(const struct need *a, const struct need *b) {
    int order = (a->min > b->min) - (a->min < b->min);
    if (!order) order = (a->max > b->max) - (a->max < b->max);
    if (!order) order = arity_origin_compare(&a->low, &b->low);
    if (!order) order = arity_origin_compare(&a->high, &b->high);
    if (!order) order = slice_option_compare(a->record, b->record);
    if (!order) order = (a->list_action > b->list_action) - (a->list_action < b->list_action);
    return order ? order : (a->range > b->range) - (a->range < b->range);
}
struct need_option need_option_clone(struct need_option x) {
    return x;
}
bool need_option_equal(struct need_option a, struct need_option b) {
    return a.some == b.some && (!a.some || need_equal(&a.value, &b.value));
}
int need_option_compare(struct need_option a, struct need_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return need_compare(&a.value, &b.value);
}
struct arity_interface arity_interface_clone(const struct arity_interface *x) {
    return *x;
}
bool arity_interface_equal(const struct arity_interface *a, const struct arity_interface *b) {
    return slice_equal(a->name, b->name) && syntax_span_option_equal(a->declaration, b->declaration) && need_option_equal(a->need, b->need);
}
int arity_interface_compare(const struct arity_interface *a, const struct arity_interface *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = syntax_span_option_compare(a->declaration, b->declaration);
    return order ? order : need_option_compare(a->need, b->need);
}
struct arity_target arity_target_clone(const struct arity_target *x) {
    struct arity_target copy = *x;
    switch (copy.kind) {
    case ARITY_TARGET_ACTION:
        copy.action.params = types_ty_list_clone(copy.action.params);
        break;
    default:
        break;
    }
    return copy;
}
bool arity_target_equal(const struct arity_target *a, const struct arity_target *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ARITY_TARGET_INTERFACE:
        return a->interface == b->interface;
    case ARITY_TARGET_ACTION:
        return slice_equal(a->action.name, b->action.name) && types_ty_list_equal(a->action.params, b->action.params);
    default:
        return true;
    }
}
int arity_target_compare(const struct arity_target *a, const struct arity_target *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ARITY_TARGET_INTERFACE: {
        return (a->interface > b->interface) - (a->interface < b->interface);
    }
    case ARITY_TARGET_ACTION: {
        int order = slice_compare(a->action.name, b->action.name);
        return order ? order : types_ty_list_compare(a->action.params, b->action.params);
    }
    default:
        return 0;
    }
}
struct arity_binding arity_binding_clone(const struct arity_binding *x) {
    struct arity_binding copy = *x;
    copy.target = arity_target_clone(&copy.target);
    return copy;
}
bool arity_binding_equal(const struct arity_binding *a, const struct arity_binding *b) {
    return arity_target_equal(&a->target, &b->target) && a->bound == b->bound && syntax_span_equal(a->span, b->span);
}
int arity_binding_compare(const struct arity_binding *a, const struct arity_binding *b) {
    int order = arity_target_compare(&a->target, &b->target);
    if (!order) order = (a->bound > b->bound) - (a->bound < b->bound);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct arity_edge arity_edge_clone(const struct arity_edge *x) {
    return *x;
}
bool arity_edge_equal(const struct arity_edge *a, const struct arity_edge *b) {
    return a->to == b->to && a->bound == b->bound && syntax_span_equal(a->span, b->span);
}
int arity_edge_compare(const struct arity_edge *a, const struct arity_edge *b) {
    int order = (a->to > b->to) - (a->to < b->to);
    if (!order) order = (a->bound > b->bound) - (a->bound < b->bound);
    return order ? order : syntax_span_compare(a->span, b->span);
}
struct arity_interface_list arity_interface_list_clone(struct arity_interface_list x) {
    struct arity_interface_list copy = COPY(x);
    return copy;
}
bool arity_interface_list_equal(struct arity_interface_list a, struct arity_interface_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(arity_interface_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int arity_interface_list_compare(struct arity_interface_list a, struct arity_interface_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = arity_interface_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct arity_edge_list_list arity_edge_list_list_clone(struct arity_edge_list_list x) {
    struct arity_edge_list_list copy = COPY(x);
    EACH (item, copy) *item = arity_edge_list_clone((*item));
    return copy;
}
bool arity_edge_list_list_equal(struct arity_edge_list_list a, struct arity_edge_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(arity_edge_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int arity_edge_list_list_compare(struct arity_edge_list_list a, struct arity_edge_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = arity_edge_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_arity_binding_pair_list size_arity_binding_pair_list_clone(struct size_arity_binding_pair_list x) {
    struct size_arity_binding_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_arity_binding_pair_clone(item);
    return copy;
}
bool size_arity_binding_pair_list_equal(struct size_arity_binding_pair_list a, struct size_arity_binding_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_arity_binding_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_arity_binding_pair_list_compare(struct size_arity_binding_pair_list a, struct size_arity_binding_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_arity_binding_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct arity_graph arity_graph_clone(const struct arity_graph *x) {
    struct arity_graph copy = *x;
    copy.component_ids = slice_size_map_clone(copy.component_ids);
    copy.params = size_option_list_list_clone(copy.params);
    copy.contexts = slice_size_map_list_clone(copy.contexts);
    copy.interfaces = arity_interface_list_clone(copy.interfaces);
    copy.edges = arity_edge_list_list_clone(copy.edges);
    copy.concrete = size_arity_binding_pair_list_clone(copy.concrete);
    copy.queue = size_list_clone(copy.queue);
    return copy;
}
bool arity_graph_equal(const struct arity_graph *a, const struct arity_graph *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && (a->types == b->types || (a->types && b->types && types_equal(a->types, b->types))) && slice_size_map_equal(a->component_ids, b->component_ids) && size_option_list_list_equal(a->params, b->params) && slice_size_map_list_equal(a->contexts, b->contexts) && arity_interface_list_equal(a->interfaces, b->interfaces) && arity_edge_list_list_equal(a->edges, b->edges) && size_arity_binding_pair_list_equal(a->concrete, b->concrete) && size_list_equal(a->queue, b->queue);
}
int arity_graph_compare(const struct arity_graph *a, const struct arity_graph *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = (!a->types || !b->types ? !!a->types - !!b->types : types_compare(a->types, b->types));
    if (!order) order = slice_size_map_compare(a->component_ids, b->component_ids);
    if (!order) order = size_option_list_list_compare(a->params, b->params);
    if (!order) order = slice_size_map_list_compare(a->contexts, b->contexts);
    if (!order) order = arity_interface_list_compare(a->interfaces, b->interfaces);
    if (!order) order = arity_edge_list_list_compare(a->edges, b->edges);
    if (!order) order = size_arity_binding_pair_list_compare(a->concrete, b->concrete);
    return order ? order : size_list_compare(a->queue, b->queue);
}
struct through through_clone(const struct through *x) {
    return *x;
}
bool through_equal(const struct through *a, const struct through *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case THROUGH_DERIVE:
        return slice_equal(a->derive, b->derive);
    case THROUGH_FN:
        return slice_equal(a->fn, b->fn);
    default:
        return true;
    }
}
int through_compare(const struct through *a, const struct through *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case THROUGH_DERIVE: {
        return slice_compare(a->derive, b->derive);
    }
    case THROUGH_FN: {
        return slice_compare(a->fn, b->fn);
    }
    default:
        return 0;
    }
}
struct analyze_related analyze_related_clone(const struct analyze_related *x) {
    return *x;
}
bool analyze_related_equal(const struct analyze_related *a, const struct analyze_related *b) {
    return syntax_span_equal(a->span, b->span) && slice_equal(a->note, b->note);
}
int analyze_related_compare(const struct analyze_related *a, const struct analyze_related *b) {
    int order = syntax_span_compare(a->span, b->span);
    return order ? order : slice_compare(a->note, b->note);
}
struct analyze_related_list analyze_related_list_clone(struct analyze_related_list x) {
    struct analyze_related_list copy = COPY(x);
    return copy;
}
bool analyze_related_list_equal(struct analyze_related_list a, struct analyze_related_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(analyze_related_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int analyze_related_list_compare(struct analyze_related_list a, struct analyze_related_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = analyze_related_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct analyze_error analyze_error_clone(const struct analyze_error *x) {
    struct analyze_error copy = *x;
    copy.related = analyze_related_list_clone(copy.related);
    return copy;
}
bool analyze_error_equal(const struct analyze_error *a, const struct analyze_error *b) {
    return slice_equal(a->id, b->id) && slice_equal(a->message, b->message) && syntax_span_equal(a->span, b->span) && analyze_related_list_equal(a->related, b->related);
}
int analyze_error_compare(const struct analyze_error *a, const struct analyze_error *b) {
    int order = slice_compare(a->id, b->id);
    if (!order) order = slice_compare(a->message, b->message);
    if (!order) order = syntax_span_compare(a->span, b->span);
    return order ? order : analyze_related_list_compare(a->related, b->related);
}
struct analysis analysis_clone(const struct analysis *x) {
    return *x;
}
bool analysis_equal(const struct analysis *a, const struct analysis *b) {
    (void)a;
    (void)b;
    return true;
}
int analysis_compare(const struct analysis *a, const struct analysis *b) {
    (void)a;
    (void)b;
    return 0;
}
struct view view_clone(const struct view *x) {
    return *x;
}
bool view_equal(const struct view *a, const struct view *b) {
    return (a->file == b->file || (a->file && b->file && ast_file_equal(a->file, b->file))) && (a->actions == b->actions || (a->actions && b->actions && ast_component_equal(a->actions, b->actions))) && (a->shapes == b->shapes || (a->shapes && b->shapes && types_shapes_equal(a->shapes, b->shapes)));
}
int view_compare(const struct view *a, const struct view *b) {
    int order = (!a->file || !b->file ? !!a->file - !!b->file : ast_file_compare(a->file, b->file));
    if (!order) order = (!a->actions || !b->actions ? !!a->actions - !!b->actions : ast_component_compare(a->actions, b->actions));
    return order ? order : (!a->shapes || !b->shapes ? !!a->shapes - !!b->shapes : types_shapes_compare(a->shapes, b->shapes));
}
struct tested_slice_set_pair_list tested_slice_set_pair_list_clone(struct tested_slice_set_pair_list x) {
    struct tested_slice_set_pair_list copy = COPY(x);
    EACH (item, copy) *item = tested_slice_set_pair_clone(item);
    return copy;
}
bool tested_slice_set_pair_list_equal(struct tested_slice_set_pair_list a, struct tested_slice_set_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tested_slice_set_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tested_slice_set_pair_list_compare(struct tested_slice_set_pair_list a, struct tested_slice_set_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tested_slice_set_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rereads_write rereads_write_clone(const struct rereads_write *x) {
    struct rereads_write copy = *x;
    copy.guard = tested_slice_set_pair_list_clone(copy.guard);
    copy.calls = slice_syntax_span_pair_list_clone(copy.calls);
    copy.fields = slice_set_option_clone(copy.fields);
    copy.block = stmt_list_clone(copy.block);
    return copy;
}
bool rereads_write_equal(const struct rereads_write *a, const struct rereads_write *b) {
    return syntax_span_equal(a->span, b->span) && tested_slice_set_pair_list_equal(a->guard, b->guard) && slice_syntax_span_pair_list_equal(a->calls, b->calls) && slice_set_option_equal(a->fields, b->fields) && stmt_list_equal(a->block, b->block);
}
int rereads_write_compare(const struct rereads_write *a, const struct rereads_write *b) {
    int order = syntax_span_compare(a->span, b->span);
    if (!order) order = tested_slice_set_pair_list_compare(a->guard, b->guard);
    if (!order) order = slice_syntax_span_pair_list_compare(a->calls, b->calls);
    if (!order) order = slice_set_option_compare(a->fields, b->fields);
    return order ? order : stmt_list_compare(a->block, b->block);
}
struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list_clone(struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list x) {
    struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list copy = COPY(x);
    EACH (item, copy) *item = slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_clone(item);
    return copy;
}
bool slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list_equal(struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list a, struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list_compare(struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list a, struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rereads_walk rereads_walk_clone(const struct rereads_walk *x) {
    struct rereads_walk copy = *x;
    copy.derives = slice_ast_binding_ref_map_clone(copy.derives);
    copy.dependencies = slice_slice_set_map_clone(copy.dependencies);
    copy.slots = slice_set_clone(copy.slots);
    copy.calls = slice_syntax_span_pair_list_clone(copy.calls);
    copy.blocks = stmt_list_list_clone(copy.blocks);
    copy.binders = slice_syntax_span_pair_list_clone(copy.binders);
    copy.origins = syntax_span_slice_map_clone(copy.origins);
    copy.uses = syntax_span_syntax_span_pair_syntax_span_map_clone(copy.uses);
    copy.derived = slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list_clone(copy.derived);
    return copy;
}
bool rereads_walk_equal(const struct rereads_walk *a, const struct rereads_walk *b) {
    return slice_ast_binding_ref_map_equal(a->derives, b->derives) && slice_slice_set_map_equal(a->dependencies, b->dependencies) && slice_set_equal(a->slots, b->slots) && slice_equal(a->action, b->action) && slice_syntax_span_pair_list_equal(a->calls, b->calls) && stmt_list_list_equal(a->blocks, b->blocks) && slice_syntax_span_pair_list_equal(a->binders, b->binders) && syntax_span_equal(a->statement, b->statement) && slice_option_equal(a->updating, b->updating) && syntax_span_slice_map_equal(a->origins, b->origins) && syntax_span_syntax_span_pair_syntax_span_map_equal(a->uses, b->uses) && (a->out == b->out || (a->out && b->out && analyze_error_list_equal((*a->out), (*b->out)))) && (a->paths == b->paths || (a->paths && b->paths && syntax_span_syntax_span_pair_syntax_span_list_set_map_equal((*a->paths), (*b->paths)))) && slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list_equal(a->derived, b->derived);
}
int rereads_walk_compare(const struct rereads_walk *a, const struct rereads_walk *b) {
    int order = slice_ast_binding_ref_map_compare(a->derives, b->derives);
    if (!order) order = slice_slice_set_map_compare(a->dependencies, b->dependencies);
    if (!order) order = slice_set_compare(a->slots, b->slots);
    if (!order) order = slice_compare(a->action, b->action);
    if (!order) order = slice_syntax_span_pair_list_compare(a->calls, b->calls);
    if (!order) order = stmt_list_list_compare(a->blocks, b->blocks);
    if (!order) order = slice_syntax_span_pair_list_compare(a->binders, b->binders);
    if (!order) order = syntax_span_compare(a->statement, b->statement);
    if (!order) order = slice_option_compare(a->updating, b->updating);
    if (!order) order = syntax_span_slice_map_compare(a->origins, b->origins);
    if (!order) order = syntax_span_syntax_span_pair_syntax_span_map_compare(a->uses, b->uses);
    if (!order) order = (!a->out || !b->out ? !!a->out - !!b->out : analyze_error_list_compare((*a->out), (*b->out)));
    if (!order) order = (!a->paths || !b->paths ? !!a->paths - !!b->paths : syntax_span_syntax_span_pair_syntax_span_list_set_map_compare((*a->paths), (*b->paths)));
    return order ? order : slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_list_compare(a->derived, b->derived);
}
struct tested tested_clone(const struct tested *x) {
    return *x;
}
bool tested_equal(const struct tested *a, const struct tested *b) {
    return slice_equal(a->path, b->path) && syntax_span_option_equal(a->binder, b->binder);
}
int tested_compare(const struct tested *a, const struct tested *b) {
    int order = slice_compare(a->path, b->path);
    return order ? order : syntax_span_option_compare(a->binder, b->binder);
}
struct analyze_error_list analyze_error_list_clone(struct analyze_error_list x) {
    struct analyze_error_list copy = COPY(x);
    EACH (item, copy) *item = analyze_error_clone(item);
    return copy;
}
bool analyze_error_list_equal(struct analyze_error_list a, struct analyze_error_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(analyze_error_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int analyze_error_list_compare(struct analyze_error_list a, struct analyze_error_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = analyze_error_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sends_walk sends_walk_clone(const struct sends_walk *x) {
    struct sends_walk copy = *x;
    copy.binders = slice_syntax_span_pair_list_clone(copy.binders);
    copy.assigns = slice_set_clone(copy.assigns);
    copy.errors = analyze_error_list_clone(copy.errors);
    return copy;
}
bool sends_walk_equal(const struct sends_walk *a, const struct sends_walk *b) {
    return (a->c == b->c || (a->c && b->c && ast_component_equal(a->c, b->c))) && slice_equal(a->action, b->action) && slice_syntax_span_pair_option_equal(a->frame, b->frame) && a->arms == b->arms && slice_syntax_span_pair_list_equal(a->binders, b->binders) && slice_set_equal(a->assigns, b->assigns) && analyze_error_list_equal(a->errors, b->errors);
}
int sends_walk_compare(const struct sends_walk *a, const struct sends_walk *b) {
    int order = (!a->c || !b->c ? !!a->c - !!b->c : ast_component_compare(a->c, b->c));
    if (!order) order = slice_compare(a->action, b->action);
    if (!order) order = slice_syntax_span_pair_option_compare(a->frame, b->frame);
    if (!order) order = (a->arms > b->arms) - (a->arms < b->arms);
    if (!order) order = slice_syntax_span_pair_list_compare(a->binders, b->binders);
    if (!order) order = slice_set_compare(a->assigns, b->assigns);
    return order ? order : analyze_error_list_compare(a->errors, b->errors);
}
struct both both_clone(const struct both *x) {
    struct both copy = *x;
    copy.binders = slice_syntax_span_pair_list_clone(copy.binders);
    copy.said = slice_set_clone(copy.said);
    copy.out = analyze_error_list_clone(copy.out);
    return copy;
}
bool both_equal(const struct both *a, const struct both *b) {
    return (a->c == b->c || (a->c && b->c && ast_component_equal(a->c, b->c))) && slice_equal(a->action, b->action) && slice_syntax_span_pair_option_equal(a->frame, b->frame) && slice_syntax_span_pair_list_equal(a->binders, b->binders) && slice_set_equal(a->said, b->said) && analyze_error_list_equal(a->out, b->out);
}
int both_compare(const struct both *a, const struct both *b) {
    int order = (!a->c || !b->c ? !!a->c - !!b->c : ast_component_compare(a->c, b->c));
    if (!order) order = slice_compare(a->action, b->action);
    if (!order) order = slice_syntax_span_pair_option_compare(a->frame, b->frame);
    if (!order) order = slice_syntax_span_pair_list_compare(a->binders, b->binders);
    if (!order) order = slice_set_compare(a->said, b->said);
    return order ? order : analyze_error_list_compare(a->out, b->out);
}
struct button_shortcut button_shortcut_clone(const struct button_shortcut *x) {
    struct button_shortcut copy = *x;
    copy.attrs = ast_attr_list_clone(copy.attrs);
    copy.values = slice_syntax_span_pair_list_clone(copy.values);
    return copy;
}
bool button_shortcut_equal(const struct button_shortcut *a, const struct button_shortcut *b) {
    return ast_attr_list_equal(a->attrs, b->attrs) && (a->shortcut == b->shortcut || (a->shortcut && b->shortcut && ast_attr_equal(a->shortcut, b->shortcut))) && slice_syntax_span_pair_list_equal(a->values, b->values);
}
int button_shortcut_compare(const struct button_shortcut *a, const struct button_shortcut *b) {
    int order = ast_attr_list_compare(a->attrs, b->attrs);
    if (!order) order = (!a->shortcut || !b->shortcut ? !!a->shortcut - !!b->shortcut : ast_attr_compare(a->shortcut, b->shortcut));
    return order ? order : slice_syntax_span_pair_list_compare(a->values, b->values);
}
struct analyze_values_value analyze_values_value_clone(const struct analyze_values_value *x) {
    struct analyze_values_value copy = *x;
    switch (copy.kind) {
    case ANALYZE_VALUES_VALUE_LITERALS:
        copy.literals = property_value_list_clone(copy.literals);
        break;
    case ANALYZE_VALUES_VALUE_LIST:
        copy.list = copy.list ? BOX(analyze_values_value_clone(copy.list)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool analyze_values_value_equal(const struct analyze_values_value *a, const struct analyze_values_value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ANALYZE_VALUES_VALUE_LITERALS:
        return property_value_list_equal(a->literals, b->literals);
    case ANALYZE_VALUES_VALUE_LIST:
        return (a->list == b->list || (a->list && b->list && analyze_values_value_equal(a->list, b->list)));
    default:
        return true;
    }
}
int analyze_values_value_compare(const struct analyze_values_value *a, const struct analyze_values_value *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ANALYZE_VALUES_VALUE_LITERALS: {
        return property_value_list_compare(a->literals, b->literals);
    }
    case ANALYZE_VALUES_VALUE_LIST: {
        return (!a->list || !b->list ? !!a->list - !!b->list : analyze_values_value_compare(a->list, b->list));
    }
    default:
        return 0;
    }
}
struct values_write values_write_clone(const struct values_write *x) {
    struct values_write copy = *x;
    copy.value = analyze_values_value_clone(&copy.value);
    return copy;
}
bool values_write_equal(const struct values_write *a, const struct values_write *b) {
    return slice_equal(a->target, b->target) && analyze_values_value_equal(&a->value, &b->value) && slice_equal(a->site, b->site) && a->unchanged == b->unchanged;
}
int values_write_compare(const struct values_write *a, const struct values_write *b) {
    int order = slice_compare(a->target, b->target);
    if (!order) order = analyze_values_value_compare(&a->value, &b->value);
    if (!order) order = slice_compare(a->site, b->site);
    return order ? order : (a->unchanged > b->unchanged) - (a->unchanged < b->unchanged);
}
struct through_option through_option_clone(struct through_option x) {
    return x;
}
bool through_option_equal(struct through_option a, struct through_option b) {
    return a.some == b.some && (!a.some || through_equal(&a.value, &b.value));
}
int through_option_compare(struct through_option a, struct through_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return through_compare(&a.value, &b.value);
}
struct slice_rereads_write_list_map slice_rereads_write_list_map_clone(struct slice_rereads_write_list_map x) {
    struct slice_rereads_write_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = rereads_write_list_clone(item->value);
    }
    return copy;
}
bool slice_rereads_write_list_map_equal(struct slice_rereads_write_list_map a, struct slice_rereads_write_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && rereads_write_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_rereads_write_list_map_compare(struct slice_rereads_write_list_map a, struct slice_rereads_write_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = rereads_write_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rereads_write_list rereads_write_list_clone(struct rereads_write_list x) {
    struct rereads_write_list copy = COPY(x);
    EACH (item, copy) *item = rereads_write_clone(item);
    return copy;
}
bool rereads_write_list_equal(struct rereads_write_list a, struct rereads_write_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(rereads_write_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int rereads_write_list_compare(struct rereads_write_list a, struct rereads_write_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = rereads_write_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tested_slice_set_pair tested_slice_set_pair_clone(const struct tested_slice_set_pair *x) {
    struct tested_slice_set_pair copy = *x;
    copy.second = slice_set_clone(copy.second);
    return copy;
}
bool tested_slice_set_pair_equal(const struct tested_slice_set_pair *a, const struct tested_slice_set_pair *b) {
    return tested_equal(&a->first, &b->first) && slice_set_equal(a->second, b->second);
}
int tested_slice_set_pair_compare(const struct tested_slice_set_pair *a, const struct tested_slice_set_pair *b) {
    int order = tested_compare(&a->first, &b->first);
    return order ? order : slice_set_compare(a->second, b->second);
}
struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair_clone(struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair x) {
    return x;
}
bool analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair_equal(struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair a, struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair b) {
    return (a.first == b.first || (a.first && b.first && analyze_error_list_equal((*a.first), (*b.first)))) && (a.second == b.second || (a.second && b.second && syntax_span_syntax_span_pair_syntax_span_list_set_map_equal((*a.second), (*b.second))));
}
int analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair_compare(struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair a, struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : analyze_error_list_compare((*a.first), (*b.first)));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : syntax_span_syntax_span_pair_syntax_span_list_set_map_compare((*a.second), (*b.second)));
}
struct tested_slice_set_pair_list_mut_list tested_slice_set_pair_list_mut_list_clone(struct tested_slice_set_pair_list_mut_list x) {
    struct tested_slice_set_pair_list_mut_list copy = COPY(x);
    return copy;
}
bool tested_slice_set_pair_list_mut_list_equal(struct tested_slice_set_pair_list_mut_list a, struct tested_slice_set_pair_list_mut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && tested_slice_set_pair_list_equal((*a.at[i]), (*b.at[i])))))) return false;
    return true;
}
int tested_slice_set_pair_list_mut_list_compare(struct tested_slice_set_pair_list_mut_list a, struct tested_slice_set_pair_list_mut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : tested_slice_set_pair_list_compare((*a.at[i]), (*b.at[i])));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_clone(struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map x) {
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_clone(item->value);
    }
    return copy;
}
bool slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_equal(struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map a, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_compare(struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map a, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_clone(struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list x) {
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list copy = COPY(x);
    EACH (item, copy) *item = syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_clone(item);
    return copy;
}
bool syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_equal(struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list a, struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_compare(struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list a, struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_clone(const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple *x) {
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple copy = *x;
    copy.second = tested_slice_set_pair_list_clone(copy.second);
    return copy;
}
bool syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_equal(const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple *a, const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple *b) {
    return syntax_span_equal(a->first, b->first) && tested_slice_set_pair_list_equal(a->second, b->second) && slice_syntax_span_pair_option_equal(a->third, b->third) && a->fourth == b->fourth;
}
int syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_compare(const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple *a, const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = tested_slice_set_pair_list_compare(a->second, b->second);
    if (!order) order = slice_syntax_span_pair_option_compare(a->third, b->third);
    return order ? order : (a->fourth > b->fourth) - (a->fourth < b->fourth);
}
struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map x) {
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map copy = COPY(x);
    EACH (item, copy) {
        item->value = syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_clone(item->value);
    }
    return copy;
}
bool slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_equal(struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map a, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_compare(struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map a, struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_clone(struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list x) {
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_clone(item);
    return copy;
}
bool syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_equal(struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list a, struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_compare(struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list a, struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_clone(const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple *x) {
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple copy = *x;
    copy.second = tested_slice_set_pair_list_clone(copy.second);
    return copy;
}
bool syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_equal(const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple *a, const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple *b) {
    return syntax_span_equal(a->first, b->first) && tested_slice_set_pair_list_equal(a->second, b->second) && slice_syntax_span_pair_option_equal(a->third, b->third);
}
int syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_compare(const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple *a, const struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple *b) {
    int order = syntax_span_compare(a->first, b->first);
    if (!order) order = tested_slice_set_pair_list_compare(a->second, b->second);
    return order ? order : slice_syntax_span_pair_option_compare(a->third, b->third);
}
struct button_shortcut_list button_shortcut_list_clone(struct button_shortcut_list x) {
    struct button_shortcut_list copy = COPY(x);
    EACH (item, copy) *item = button_shortcut_clone(item);
    return copy;
}
bool button_shortcut_list_equal(struct button_shortcut_list a, struct button_shortcut_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(button_shortcut_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int button_shortcut_list_compare(struct button_shortcut_list a, struct button_shortcut_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = button_shortcut_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct analyze_error_option analyze_error_option_clone(struct analyze_error_option x) {
    struct analyze_error_option copy = x;
    if (copy.some) copy.value = analyze_error_clone(&copy.value);
    return copy;
}
bool analyze_error_option_equal(struct analyze_error_option a, struct analyze_error_option b) {
    return a.some == b.some && (!a.some || analyze_error_equal(&a.value, &b.value));
}
int analyze_error_option_compare(struct analyze_error_option a, struct analyze_error_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return analyze_error_compare(&a.value, &b.value);
}
struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_clone(const struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple *x) {
    struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple copy = *x;
    copy.fourth = tested_slice_set_pair_list_clone(copy.fourth);
    return copy;
}
bool slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_equal(const struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple *a, const struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple *b) {
    return slice_equal(a->first, b->first) && slice_option_equal(a->second, b->second) && syntax_span_option_equal(a->third, b->third) && tested_slice_set_pair_list_equal(a->fourth, b->fourth);
}
int slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple_compare(const struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple *a, const struct slice_slice_option_syntax_span_option_tested_slice_set_pair_list_tuple *b) {
    int order = slice_compare(a->first, b->first);
    if (!order) order = slice_option_compare(a->second, b->second);
    if (!order) order = syntax_span_option_compare(a->third, b->third);
    return order ? order : tested_slice_set_pair_list_compare(a->fourth, b->fourth);
}
struct arity_edge_list arity_edge_list_clone(struct arity_edge_list x) {
    struct arity_edge_list copy = COPY(x);
    return copy;
}
bool arity_edge_list_equal(struct arity_edge_list a, struct arity_edge_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(arity_edge_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int arity_edge_list_compare(struct arity_edge_list a, struct arity_edge_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = arity_edge_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_arity_binding_pair size_arity_binding_pair_clone(const struct size_arity_binding_pair *x) {
    struct size_arity_binding_pair copy = *x;
    copy.second = arity_binding_clone(&copy.second);
    return copy;
}
bool size_arity_binding_pair_equal(const struct size_arity_binding_pair *a, const struct size_arity_binding_pair *b) {
    return a->first == b->first && arity_binding_equal(&a->second, &b->second);
}
int size_arity_binding_pair_compare(const struct size_arity_binding_pair *a, const struct size_arity_binding_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : arity_binding_compare(&a->second, &b->second);
}
struct arity_binding_option arity_binding_option_clone(struct arity_binding_option x) {
    struct arity_binding_option copy = x;
    if (copy.some) copy.value = arity_binding_clone(&copy.value);
    return copy;
}
bool arity_binding_option_equal(struct arity_binding_option a, struct arity_binding_option b) {
    return a.some == b.some && (!a.some || arity_binding_equal(&a.value, &b.value));
}
int arity_binding_option_compare(struct arity_binding_option a, struct arity_binding_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return arity_binding_compare(&a.value, &b.value);
}
struct slice_arity_binding_option_map slice_arity_binding_option_map_clone(struct slice_arity_binding_option_map x) {
    struct slice_arity_binding_option_map copy = COPY(x);
    EACH (item, copy) {
        item->value = arity_binding_option_clone(item->value);
    }
    return copy;
}
bool slice_arity_binding_option_map_equal(struct slice_arity_binding_option_map a, struct slice_arity_binding_option_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && arity_binding_option_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int slice_arity_binding_option_map_compare(struct slice_arity_binding_option_map a, struct slice_arity_binding_option_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = arity_binding_option_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
