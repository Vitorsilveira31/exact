// contract/analyze/src/arity.rs
#include "analyze.h"

// arity.rs:294-362
bool arity_graph_require(struct arity_graph *self, size_t id, struct need need,
                         struct syntax_span_option binding, struct analyze_error *error) {
    struct arity_interface *entry = &self->interfaces.at[id];
    if (!entry->need.some) {
        entry->need = (struct need_option){true, need};
        PUSH(&self->queue, id);
        return true;
    }
    struct need *old = &entry->need.value;
    // A count one invocation fills with its event's record and the
    // other with an argument or payload serves neither: narrow both
    // ranges to the counts they agree on (`Need::record_only`).
    size_t from = need.min > old->min ? need.min : old->min;
    size_t to = need.max < old->max ? need.max : old->max;
    struct size_list agreed = {};
    for (size_t n = from; n <= to; n++)
        if (slice_option_equal(need_record_only(&need, n), need_record_only(old, n)))
            PUSH(&agreed, n);
    if (need.min > old->max || old->min > need.max || agreed.count == 0) {
        bool incoming_first = need.min > old->max;
        struct arity_origin incoming = incoming_first ? need.low : need.high;
        struct arity_origin previous = incoming_first ? old->high : old->low;
        struct analyze_error refused = arity_refusal(
            format("`{}` has incompatible action requirements: {} and {} parameter(s)", entry->name,
                   need_description(old), need_description(&need)),
            incoming.invocation, entry->declaration.some ? entry->declaration.value : incoming.declaration,
            previous.invocation, TEXT("incompatible invocation required here"));
        if (binding.some)
            PUSH(&refused.related, {binding.value, TEXT("forwarded through this binding")});
        *error = refused;
        return false;
    }
    need.min = agreed.at[0];
    need.max = agreed.at[agreed.count - 1];
    bool narrowed = (old->list_action && !need.list_action) || (old->range && !need.range);
    old->list_action = old->list_action && need.list_action;
    old->range = old->range && need.range;
    if (!narrowed && need.min <= old->min && need.max >= old->max)
        return true;
    if (need.min > old->min) {
        old->min = need.min;
        old->low = need.low;
    }
    if (need.max < old->max) {
        // Below its record's count, the record no longer ends it.
        if (need_record_only(old, old->max).some)
            old->record = need.record;
        old->max = need.max;
        old->high = need.high;
    }
    PUSH(&self->queue, id);
    return true;
}

// arity.rs:364-391
struct arity_binding_option arity_graph_binding(const struct arity_graph *self, size_t ci,
                                                const struct expr *expr, const struct types_scope *scope,
                                                struct syntax_span span) {
    struct slice name = {};
    size_t bound = 0;
    if (expr->kind == EXPR_IDENT) {
        name = expr->ident.name;
    } else if (expr->kind == EXPR_CALL) {
        // Expression calls use the function namespace before actions.
        if (slice_types_ty_list_types_ty_pair_map_has(self->types->shapes.fns, expr->call.name))
            return (struct arity_binding_option){};
        name = expr->call.name;
        bound = expr->call.args.count;
    } else {
        return (struct arity_binding_option){};
    }
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    if (!found.some || found.value.second->kind != TYPES_TY_ACTION)
        return (struct arity_binding_option){};
    struct arity_target target = {};
    if (found.value.first.kind == REF_ACTION) {
        target.kind = ARITY_TARGET_ACTION;
        target.action.name = name;
        target.action.params = found.value.second->action.some
                                   ? types_ty_list_clone(found.value.second->action.value)
                                   : (struct types_ty_list){};
    } else if (found.value.first.kind == REF_PROP) {
        struct size_option param = self->params.at[ci].at[found.value.first.prop];
        if (!param.some)
            return (struct arity_binding_option){};
        target.kind = ARITY_TARGET_INTERFACE;
        target.interface = param.value;
    } else {
        return (struct arity_binding_option){};
    }
    return (struct arity_binding_option){true, {target, bound, span}};
}

// arity.rs:393-402
void arity_graph_connect(struct arity_graph *self, size_t id, struct arity_binding binding) {
    if (binding.target.kind == ARITY_TARGET_INTERFACE)
        PUSH(&self->edges.at[id], {binding.target.interface, binding.bound, binding.span});
    else
        PUSH(&self->concrete, {id, binding});
}

// arity.rs:404-582
bool arity_graph_nodes(struct arity_graph *self, size_t ci, struct ast_node_list nodes,
                       struct types_scope *scope, struct slice_arity_binding_option_map providers,
                       struct analyze_error *error) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct slice_option control = controls_payload_control(node->element.tag, node->element.attrs);
            EACH (attr, node->element.attrs) {
                if (!types_shapes_is_host_handler(&self->types->shapes, node->element.tag, attr))
                    continue;
                struct slice event = syntax_typed_event(attr->name, control);
                const struct expr *action = syntax_switched_handler(attr->name, &attr->value).first;
                struct slice name = {};
                size_t given = 0;
                if (action->kind == EXPR_IDENT) {
                    name = action->ident.name;
                } else if (action->kind == EXPR_CALL) {
                    name = action->call.name;
                    given = action->call.args.count;
                } else {
                    continue;
                }
                struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
                if (!found.some || found.value.first.kind != REF_PROP
                    || found.value.second->kind != TYPES_TY_ACTION)
                    continue;
                struct size_option param = self->params.at[ci].at[found.value.first.prop];
                if (!param.some)
                    continue;
                size_t id = param.value;
                struct syntax_span_option declaration = self->interfaces.at[id].declaration;
                if (!declaration.some)
                    UNREACHABLE("authored action parameter");
                struct size_range_option range = payload_handler_arity(event, given);
                if (!range.some) {
                    *error =
                        arity_refusal(format("`{}=` does not accept explicitly bound arguments", attr->name),
                                      attr->span, declaration.value, expr_span(&attr->value),
                                      TEXT("remove the explicit arguments here"));
                    return false;
                }
                struct arity_origin origin = {expr_span(&attr->value), declaration.value};
                struct need need = {
                    .min = range.value.start,
                    .max = range.value.end,
                    .low = origin,
                    .high = origin,
                    .record = selection_event_record(event),
                    .list_action = given == 0 && slice_in(event, "press", "delete"),
                    .range = selection_event_hands(event, TEXT_RANGE),
                };
                if (!arity_graph_require(self, id, need, (struct syntax_span_option){}, error))
                    return false;
            }
            if (!arity_graph_nodes(self, ci, node->element.children, scope, providers, error))
                return false;
            break;
        }
        case AST_NODE_USE: {
            size_t target = *slice_size_map_get(self->component_ids, node->use.name);
            const struct ast_component *receiver = &self->file->components.at[target];
            if (receiver->exposes.count == 0 || node->use.children.count == 0) {
                if (!arity_graph_nodes(self, ci, node->use.children, scope, providers, error))
                    return false;
            } else {
                struct types_scope group =
                    types_component_scope(self->types, receiver, &self->types->components.at[target]);
                struct slice_arity_binding_option_map fill = slice_arity_binding_option_map_clone(providers);
                EACH (b, receiver->exposes)
                    slice_arity_binding_option_map_put(
                        &fill, b->name, arity_graph_binding(self, target, &b->expr, &group, b->span));
                EACH (child, node->use.children) {
                    struct slice_arity_binding_option_map active =
                        child->kind == AST_NODE_SECTION ? providers : fill;
                    if (!arity_graph_nodes(self, ci, (struct ast_node_list){child, 1, 1}, scope, active,
                                           error))
                        return false;
                }
            }
            for (uint32_t i = 0; i < receiver->props.count; i++) {
                struct size_option param = self->params.at[target].at[i];
                if (!param.some)
                    continue;
                const struct ast_attr *arg = nullptr;
                EACH (a, node->use.args) {
                    if (slice_equal(a->name, receiver->props.at[i].name)) {
                        arg = a;
                        break;
                    }
                }
                if (!arg)
                    continue;
                struct arity_binding_option binding =
                    arity_graph_binding(self, ci, &arg->value, scope, arg->span);
                if (binding.some)
                    arity_graph_connect(self, param.value, binding.value);
            }
            EACH (context, self->contexts.at[target]) {
                struct arity_binding_option *provided =
                    slice_arity_binding_option_map_get(providers, context->key);
                if (!provided) {
                    PUSH(&self->edges.at[context->value],
                         {*slice_size_map_get(self->contexts.at[ci], context->key), 0, ast_node_span(node)});
                } else if (provided->some) {
                    arity_graph_connect(self, context->value, arity_binding_clone(&provided->value));
                } // A non-action provider still shadows an outer one.
            }
            break;
        }
        case AST_NODE_CHILDREN:
            break;
        case AST_NODE_WHEN:
            if (!arity_graph_nodes(self, ci, node->when.then, scope, providers, error))
                return false;
            if (!arity_graph_nodes(self, ci, node->when.otherwise, scope, providers, error))
                return false;
            break;
        case AST_NODE_EACH:
            types_scope_push_each(scope, node->each.var, node->each.index,
                                  (struct types_ty){TYPES_TY_UNKNOWN});
            if (!arity_graph_nodes(self, ci, node->each.body, scope, providers, error))
                return false;
            types_scope_pop(scope);
            break;
        case AST_NODE_MATCH:
            types_scope_push_region(
                scope,
                (struct slice_ref_types_ty_triple_option){
                    true,
                    {node->match.some.first, {.kind = REF_BOUND, .bound = 0}, {.kind = TYPES_TY_UNKNOWN}}});
            if (!arity_graph_nodes(self, ci, node->match.some.second, scope, providers, error))
                return false;
            types_scope_pop(scope);
            if (!arity_graph_nodes(self, ci, node->match.none, scope, providers, error))
                return false;
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms) {
                types_scope_push_region(scope, (struct slice_ref_types_ty_triple_option){});
                struct slice_ref_types_ty_triple_list binds = {};
                uint32_t local = 0;
                EACH (bound_name, match_pattern_bindings(&arm->pattern)) {
                    if (slice_is(*bound_name, "_"))
                        continue;
                    PUSH(&binds,
                         {*bound_name, {.kind = REF_LOCAL, .local = local}, {.kind = TYPES_TY_UNKNOWN}});
                    local++;
                }
                bool pushed = binds.count > 0;
                if (pushed)
                    types_scope_push(scope, binds);
                if (!arity_graph_nodes(self, ci, arm->body, scope, providers, error))
                    return false;
                if (pushed)
                    types_scope_pop(scope);
                types_scope_pop(scope);
            }
            break;
        case AST_NODE_LET:
            types_scope_push(
                scope,
                LIST_OF(struct slice_ref_types_ty_triple_list,
                        {node->let.name, {.kind = REF_LOCAL, .local = 0}, {.kind = TYPES_TY_UNKNOWN}}));
            if (!arity_graph_nodes(self, ci, node->let.body, scope, providers, error))
                return false;
            types_scope_pop(scope);
            break;
        case AST_NODE_WITH_STYLE:
            if (!arity_graph_nodes(self, ci, node->with_style.body, scope, providers, error))
                return false;
            break;
        case AST_NODE_SECTION:
            if (!arity_graph_nodes(self, ci, node->section.body, scope, providers, error))
                return false;
            break;
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
    return true;
}
