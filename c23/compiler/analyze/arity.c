// contract/analyze/src/arity.rs
#include "analyze.h"

// The record's slot takes the record (`handler_accepts`).
static bool arity_record_fits(const struct need *need, struct types_ty_list params, size_t n) {
    if (!need->record.some || n != need->max || need->min >= need->max)
        return true;
    const struct types_ty *last = LAST(params);
    if (!last)
        return false;
    if (last->kind == TYPES_TY_UNKNOWN)
        return true;
    return last->kind == TYPES_TY_RECORD
           && (slice_equal(last->record, need->record.value)
               || (need->range && slice_equal(last->record, TEXT_RANGE)));
}

// arity.rs:31-38
struct need need_shifted(const struct need *self, size_t bound) {
    struct need out = *self;
    out.min += bound;
    out.max += bound;
    out.list_action = self->list_action && bound == 0;
    return out;
}

// arity.rs:41-43
struct slice_option need_record_only(const struct need *self, size_t n) {
    if (self->record.some && n == self->max && self->min < self->max)
        return self->record;
    return (struct slice_option){};
}

// arity.rs:44-50
struct slice need_description(const struct need *self) {
    if (self->min == self->max)
        return format("{}", self->min);
    if (self->record.some)
        return format("{} (or {}, the last its `{}`)", self->min, self->max, self->record.value);
    return format("{} or {}", self->min, self->max);
}

// arity.rs:88-203
bool arity_check(const struct ast_file *file, const struct types *types, const struct ast_component *expanded,
                 struct analyze_error *error) {
    struct arity_graph graph = {.file = file, .types = types};
    for (uint32_t i = 0; i < file->components.count; i++)
        slice_size_map_put(&graph.component_ids, file->components.at[i].name, i);
    struct slice_set_list carried = arity_carried(file, types, graph.component_ids);
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        struct slice_size_map contexts = {};
        EACH (name, carried.at[ci]) {
            struct syntax_span_option declared = {};
            EACH (p, c->injects) {
                if (slice_equal(p->name, *name)) {
                    declared = (struct syntax_span_option){true, p->span};
                    break;
                }
            }
            size_t id = arity_graph_interface(&graph, format("{}.{}", c->name, *name), declared);
            slice_size_map_put(&contexts, *name, id);
        }
        struct size_option_list params = {};
        for (uint32_t i = 0; i < c->props.count; i++) {
            struct size_option value = {};
            if (types->components.at[ci].props.at[i].kind == TYPES_TY_ACTION) {
                struct syntax_span_option declaration = {true, c->props.at[i].span};
                size_t id =
                    arity_graph_interface(&graph, format("{}.{}", c->name, c->props.at[i].name), declaration);
                value = (struct size_option){true, id};
            }
            PUSH(&params, value);
        }
        for (uint32_t i = 0; i < c->injects.count; i++) {
            struct size_option value = {};
            if (types->components.at[ci].props.at[c->props.count + i].kind == TYPES_TY_ACTION)
                value = (struct size_option){true, *slice_size_map_get(contexts, c->injects.at[i].name)};
            PUSH(&params, value);
        }
        PUSH(&graph.params, params);
        PUSH(&graph.contexts, contexts);
    }
    if (!graph.interfaces.count)
        return true;
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        const struct ast_component *scoped = ci == 0 ? expanded : c;
        struct types_scope scope = types_component_scope(types, scoped, &types->components.at[ci]);
        struct slice_arity_binding_option_map providers = {};
        EACH (b, c->provides)
            slice_arity_binding_option_map_put(&providers, b->name,
                                               arity_graph_binding(&graph, ci, &b->expr, &scope, b->span));
        TRY(arity_graph_nodes(&graph, ci, c->view, &scope, providers, error));
    }
    while (graph.queue.count) {
        size_t id = graph.queue.at[0];
        REMOVE(&graph.queue, 0, 1);
        struct need_option queued = graph.interfaces.at[id].need;
        if (!queued.some)
            UNREACHABLE("queued requirement");
        struct need need = queued.value;
        EACH (edge, graph.edges.at[id])
            TRY(arity_graph_require(&graph, edge->to, need_shifted(&need, edge->bound),
                                    (struct syntax_span_option){true, edge->span}, error));
    }
    EACH (pair, graph.concrete) {
        const struct arity_interface *iface = &graph.interfaces.at[pair->first];
        if (!iface->need.some)
            continue;
        const struct need *need = &iface->need.value;
        const struct arity_binding *binding = &pair->second;
        if (binding->target.kind != ARITY_TARGET_ACTION)
            UNREACHABLE("entered unreachable code");
        struct slice name = binding->target.action.name;
        const struct types_ty_list *params = &binding->target.action.params;
        if (need->list_action && binding->bound == 0 && types_ty_list_action(*params))
            continue;
        size_t arity = params->count;
        struct size_option remaining = arity >= binding->bound
                                           ? (struct size_option){true, arity - binding->bound}
                                           : (struct size_option){};
        if (remaining.some && need->min <= remaining.value && remaining.value <= need->max
            && arity_record_fits(need, *params, remaining.value))
            continue;
        const struct arity_origin *origin =
            remaining.some && remaining.value < need->min ? &need->low : &need->high;
        struct slice note = remaining.some
                                ? format("bound to `{}` here; {} parameter(s) remain", name, remaining.value)
                                : format("binding to `{}` supplies more arguments than it accepts", name);
        struct slice message =
            format("`{}` requires {} action parameter(s), but this binding to `{}` supplies {} of its {}",
                   iface->name, need_description(need), name, binding->bound, arity);
        struct analyze_error found =
            arity_refusal(message, origin->invocation, origin->declaration, binding->span, note);
        if (iface->declaration.some && !syntax_span_equal(iface->declaration.value, origin->declaration))
            PUSH(&found.related,
                 {iface->declaration.value, TEXT("forwarded action interface declared here")});
        *error = found;
        return false;
    }
    return true;
}

// The components that `nodes`, and the nodes under them, use.
static void arity_used(struct ast_node_list nodes, struct slice_size_map component_ids,
                       struct size_set *out) {
    struct ast_node_ref_list walked = ast_node_walk(nodes);
    EACH (node, walked) {
        if ((*node)->kind != AST_NODE_USE)
            continue;
        const size_t *target = slice_size_map_get(component_ids, (*node)->use.name);
        if (target)
            size_set_add(out, *target);
    }
}

// arity.rs:206-259
struct slice_set_list arity_carried(const struct ast_file *file, const struct types *types,
                                    struct slice_size_map component_ids) {
    struct size_set_list uses = {};
    EACH (c, file->components) {
        struct size_set out = {};
        arity_used(c->view, component_ids, &out);
        PUSH(&uses, out);
    }
    struct slice_set_list provided = {};
    EACH (c, file->components) {
        struct slice_set names = {};
        EACH (b, c->provides)
            slice_set_add(&names, b->name);
        PUSH(&provided, names);
    }
    struct slice_set_list carried = {};
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        struct slice_set names = {};
        for (uint32_t i = 0; i < c->injects.count; i++) {
            if (types->components.at[ci].props.at[c->props.count + i].kind == TYPES_TY_ACTION)
                slice_set_add(&names, c->injects.at[i].name);
        }
        PUSH(&carried, names);
    }
    struct size_list_list parents = {};
    for (uint32_t i = 0; i < carried.count; i++)
        PUSH(&parents, {});
    for (uint32_t parent = 0; parent < uses.count; parent++)
        EACH (child, uses.at[parent])
            PUSH(&parents.at[*child], parent);
    struct size_slice_pair_list queue = {};
    for (uint32_t ci = 0; ci < carried.count; ci++)
        EACH (name, carried.at[ci])
            PUSH(&queue, {ci, *name});
    while (queue.count) {
        struct size_slice_pair pair = queue.at[0];
        REMOVE(&queue, 0, 1);
        EACH (parent, parents.at[pair.first]) {
            if (slice_set_has(provided.at[*parent], pair.second))
                continue;
            if (slice_set_add(&carried.at[*parent], pair.second))
                PUSH(&queue, {*parent, pair.second});
        }
    }
    return carried;
}

// arity.rs:261-280
struct analyze_error arity_refusal(struct slice message, struct syntax_span span,
                                   struct syntax_span declaration, struct syntax_span other,
                                   struct slice note) {
    struct analyze_error error = {TEXT("analyze-action-arity"), message, span};
    PUSH(&error.related, {declaration, TEXT("action interface declared here")});
    PUSH(&error.related, {other, note});
    return error;
}

// arity.rs:283-292
size_t arity_graph_interface(struct arity_graph *self, struct slice name,
                             struct syntax_span_option declaration) {
    size_t id = self->interfaces.count;
    PUSH(&self->interfaces, {name, declaration, {}});
    PUSH(&self->edges, {});
    return id;
}
