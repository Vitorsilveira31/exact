// contract/types/src/component.rs
#include "types.h"

static struct syntax_span_option component_expression_call(const struct ast_component *c, struct slice name);

// The name `name` with its first character in ASCII uppercase.
static struct slice ascii_capitalized(struct slice name) {
    if (!name.length)
        return name;
    struct builder b = {};
    put(&b, slice_ascii_upper(slice_to(name, 1)));
    put(&b, slice_from(name, 1));
    return built(&b);
}

static bool expression_call_named(void *context, struct slice call, struct syntax_span span) {
    (void)span;
    return slice_equal(call, *(const struct slice *)context);
}

static bool no_value_hit(void *context, struct slice name) {
    (void)context;
    (void)name;
    return false;
}

// The span of the first call of `name` in `e`, not counting a value named `name`.
static struct syntax_span_option expr_call_span(const struct expr *e, struct slice name) {
    struct slice_syntax_span_pair_option found =
        dependencies_first_free(e, expression_call_named, &name, no_value_hit, nullptr);
    if (!found.some)
        return (struct syntax_span_option){};
    return (struct syntax_span_option){true, found.value.second};
}

// The first call of `name` in a handler attribute, as the handler's own call does not count.
static struct syntax_span_option attr_expression_call(const struct ast_attr *a, struct slice name) {
    struct expr_ref_handler_switch_option_pair switched = syntax_switched_handler(a->name, &a->value);
    if (switched.second.some) {
        struct syntax_span_option condition = expr_call_span(switched.second.value.condition, name);
        if (condition.some)
            return condition;
    }
    const struct expr *action = switched.first;
    if (action->kind == EXPR_CALL && slice_equal(action->call.name, name)
        && component_handler_attr(a->name)) {
        EACH (e, action->call.args) {
            struct syntax_span_option found = expr_call_span(e, name);
            if (found.some)
                return found;
        }
        return (struct syntax_span_option){};
    }
    return expr_call_span(action, name);
}

static struct syntax_span_option element_expression_call(const struct ast_node *n, struct slice name) {
    EACH (e, n->element.positional) {
        struct syntax_span_option found = expr_call_span(e, name);
        if (found.some)
            return found;
    }
    EACH (a, n->element.attrs) {
        struct syntax_span_option found = attr_expression_call(a, name);
        if (found.some)
            return found;
    }
    return (struct syntax_span_option){};
}

static struct syntax_span_option node_expression_call(const struct ast_node *n, struct slice name) {
    if (n->kind == AST_NODE_ELEMENT)
        return element_expression_call(n, name);
    EACH (e, ast_node_exprs(n)) {
        struct syntax_span_option found = expr_call_span(*e, name);
        if (found.some)
            return found;
    }
    return (struct syntax_span_option){};
}

static struct syntax_span_option nodes_expression_call(struct ast_node_list nodes, struct slice name) {
    EACH (n, ast_node_walk(nodes)) {
        struct syntax_span_option found = node_expression_call(*n, name);
        if (found.some)
            return found;
    }
    return (struct syntax_span_option){};
}

static struct syntax_span_option bindings_expression_call(struct ast_binding_list bindings,
                                                          struct slice name) {
    EACH (b, bindings) {
        struct syntax_span_option found = expr_call_span(&b->expr, name);
        if (found.some)
            return found;
    }
    return (struct syntax_span_option){};
}

// component.rs:669-681
void types_scope_enter_body(struct types_scope *self, const struct ast_action *action,
                            struct types_ty_list params) {
    if (action->params.count) {
        struct slice_ref_types_ty_triple_list names = {};
        for (uint32_t i = 0; i < action->params.count; i++) {
            struct ref r = {.kind = REF_PARAM, .param = i};
            PUSH(&names, {action->params.at[i].name, r, types_ty_clone(&params.at[i])});
        }
        types_scope_push(self, names);
    }
    types_scope_enter_action(self);
}

// component.rs:683-690
void types_scope_push_name(struct types_scope *self, struct slice_ref_types_ty_triple name) {
    if (!self->frames.count)
        UNREACHABLE("initializer scope frame");
    types_scope_push_name_at(self, self->frames.count - 1, name);
}

// component.rs:693-695
void types_scope_retype(struct types_scope *self, size_t index, struct types_ty ty) {
    // The frame is copied before the write, as `Arc::make_mut` does when it is shared, so the
    // scopes that share the old frame keep their types.
    self->frames.at[0] = BOX(frame_frame_clone(self->frames.at[0]));
    self->frames.at[0]->names.at[index].third = ty;
}

// component.rs:701-710
void types_scope_retype_written(struct types_scope *self, const struct ast_component *c,
                                const struct component_types *ct, struct size_list written) {
    size_t first = c->props.count + c->injects.count;
    EACH (i, written) {
        size_t slot = first + *i;
        if (!types_ty_equal(&self->frames.at[0]->names.at[slot].third, &ct->slots.at[*i]))
            types_scope_retype(self, slot, types_ty_clone(&ct->slots.at[*i]));
    }
}

// component.rs:718-736
struct type_error_option component_hides_fn(const struct ast_component *c, const struct syntax_ast_param *p,
                                            const struct types_ty *ty, struct slice kind,
                                            const struct types_shapes *shapes) {
    if (ty->kind != TYPES_TY_ACTION || !slice_types_ty_list_types_ty_pair_map_has(shapes->fns, p->name))
        return (struct type_error_option){};
    struct syntax_span_option call = component_expression_call(c, p->name);
    if (!call.some)
        return (struct type_error_option){};
    struct slice name = p->name;
    struct slice what = format("action {} `{}` (as in `on{}`)", kind, name, ascii_capitalized(name));
    struct slice message = format("rename the {} or `fn {}`: in `{}` the call `{}(…)` at line {} "
                                  "cannot be both the {} and the fn",
                                  what, name, c->name, name, call.value.line, kind);
    return (struct type_error_option){true, type_error_new(TEXT("type-prop-hides-fn"), message, p->span)};
}

// component.rs:743-775
// The first call of `name` in the component's derives, states, provides or view that is not a
// handler's own (`press=name(…)`): a handler's arguments count, as does a use's argument.
// Expression binders protect call heads from substitution; node binders rename only value
// references, so calls under a node `for` or `match` still count.
static struct syntax_span_option component_expression_call(const struct ast_component *c, struct slice name) {
    struct syntax_span_option found = bindings_expression_call(c->derives, name);
    if (found.some)
        return found;
    found = bindings_expression_call(c->states, name);
    if (found.some)
        return found;
    EACH (b, ast_component_provider_bindings(c)) {
        found = expr_call_span(&(*b)->expr, name);
        if (found.some)
            return found;
    }
    return nodes_expression_call(c->view, name);
}

// component.rs:779-781
bool component_handler_attr(struct slice name) {
    return slice_list_has(PAYLOAD_HANDLERS, name);
}

// component.rs:784-786
bool component_is_bind_setter(struct slice name) {
    return slice_starts(name, TEXT("@__bind_"));
}
