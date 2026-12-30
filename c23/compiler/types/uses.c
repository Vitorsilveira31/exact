// contract/types/src/uses.rs
#include "types.h"

static bool uses_walk_use(const struct ast_node *n, const struct types_scope *scope,
                          const struct types *types, const struct ast_file *file, struct slice_size_map index,
                          bool actions, struct sink_sink *sink, struct type_error *error);

static struct types_ty unknown_ty(void) {
    return (struct types_ty){.kind = TYPES_TY_UNKNOWN};
}

// A written type's type, `?` when it cannot be resolved.
static struct types_ty resolve_or_unknown(const struct types_shapes *shapes, const struct type_expr *t) {
    struct types_ty ty = {};
    struct type_error error;
    return types_shapes_resolve(shapes, t, &ty, &error) ? ty : unknown_ty();
}

// An expression's type in `scope`, `?` when it cannot be inferred.
static struct types_ty infer_or_unknown(const struct expr *e, const struct types_scope *scope,
                                        const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error;
    return inference_infer(e, scope, shapes, &ty, &error) ? ty : unknown_ty();
}

static struct types_ty param_ty(const struct types_shapes *shapes, const struct syntax_ast_param *p) {
    return p->ty.some ? resolve_or_unknown(shapes, &p->ty.value) : unknown_ty();
}

static bool declares_prop(const struct ast_component *component, struct slice name) {
    EACH (p, component->props)
        if (slice_equal(p->name, name))
            return true;
    return false;
}

static bool names_arg(struct ast_attr_list args, struct slice name) {
    EACH (a, args)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// The first attribute of a use that names no prop of `component`, or null.
static const struct ast_attr *first_unknown(const struct ast_component *component,
                                            struct ast_attr_list args) {
    EACH (a, args)
        if (!declares_prop(component, a->name))
            return a;
    return nullptr;
}

static bool never_called(void *, struct slice, struct syntax_span) {
    return false;
}

// What `record_reader` needs: the scope, the readers of each derive, and the derive that reads.
struct derive_reader {
    const struct types_scope *scope;
    struct size_list_list *readers;
    size_t reader;
};

static bool record_reader(void *context, struct slice name) {
    struct derive_reader *r = context;
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(r->scope, name);
    if (found.some && found.value.first.kind == REF_DERIVE)
        PUSH(&r->readers->at[found.value.first.derive], r->reader);
    return false;
}

// uses.rs:10-29
// The declaration applies even if every caller supplies both props explicitly.
void uses_check_binding_pair(const struct ast_component *c, const struct component_types *ct,
                             struct sink_sink *sink) {
    const struct binding_pair *pair = c->binding;
    if (!pair)
        return;
    const struct types_ty *value = &ct->props.at[pair->value];
    const struct types_ty *edit = &ct->props.at[pair->edit];
    if (value->kind == TYPES_TY_UNKNOWN || edit->kind == TYPES_TY_UNKNOWN)
        return;
    bool signature = edit->kind == TYPES_TY_ACTION && edit->action.some && edit->action.value.count == 1
                     && types_ty_equal(&edit->action.value.at[0], value);
    if (!signature) {
        struct slice read = c->props.at[pair->value].name;
        struct slice write = c->props.at[pair->edit].name;
        sink_sink_push(
            sink,
            type_error_new(TEXT("type-action-signature"),
                           format("`bind {} = {}` reads `{}` but `{}` is `{}`. Declare `{}: action({})`",
                                  read, write, types_ty_text(value), write, types_ty_text(edit), write,
                                  types_ty_text(value)),
                           pair->span));
    }
}

// uses.rs:31-37
struct slice_size_map uses_component_index(const struct ast_file *file) {
    struct slice_size_map index = {};
    for (size_t i = 0; i < file->components.count; i++)
        if (!slice_size_map_has(index, file->components.at[i].name))
            slice_size_map_put(&index, file->components.at[i].name, i);
    return index;
}

// uses.rs:41-77
// Check prop names at each use. Return the sites where a misspelling explains a missing prop
// reported by expansion.
struct syntax_span_list uses_check_prop_names(const struct ast_file *file, struct slice_size_map index,
                                              struct sink_sink *sink) {
    struct syntax_span_list explained = {};
    EACH (c, file->components) {
        struct ast_node_ref_list nodes = ast_node_walk(c->view);
        EACH (np, nodes) {
            const struct ast_node *n = *np;
            if (n->kind != AST_NODE_USE)
                continue;
            const size_t *found = slice_size_map_get(index, n->use.name);
            if (!found)
                continue;
            const struct ast_component *target = &file->components.at[*found];
            const struct ast_attr *given = first_unknown(target, n->use.args);
            if (!given)
                continue;
            sink_sink_push(sink, uses_unknown_props(file, target, n->use.args, given->span));
            uint32_t unknown = 0;
            EACH (a, n->use.args)
                if (!declares_prop(target, a->name))
                    unknown++;
            struct slice_list missing = {};
            EACH (p, target->props)
                if (syntax_ast_param_is_authored(p) && !names_arg(n->use.args, p->name))
                    PUSH(&missing, p->name);
            if (unknown == 1 && missing.count == 1) {
                struct slice meant = missing.at[0];
                struct slice_option suggestion =
                    spelling_suggestion(given->name, LIST_OF(struct slice_list, meant));
                if (suggestion.some && slice_equal(suggestion.value, meant))
                    PUSH(&explained, n->use.span);
            }
        }
    }
    return explained;
}

// uses.rs:80-129
// Describe unknown props and declared choices after the first unknown is found.
struct type_error uses_unknown_props(const struct ast_file *file, const struct ast_component *component,
                                     struct ast_attr_list args, struct syntax_span span) {
    struct slice_set seen = {};
    struct slice_list unknown = {};
    EACH (arg, args)
        if (!declares_prop(component, arg->name) && slice_set_add(&seen, arg->name))
            PUSH(&unknown, format("`{}`", arg->name));
    const char *noun = unknown.count == 1 ? "prop" : "props";
    struct slice_list prop_names = ast_file_prop_names(file, component);
    struct slice_list names = {};
    EACH (name, prop_names)
        PUSH(&names, format("`{}`", *name));
    struct slice choices = names.count == 0 ? TEXT("this component declares no props")
                                            : format("available props: {}", slice_join(names, TEXT(", ")));
    // One misspelling of one prop the call leaves out is named outright.
    struct slice hint = TEXT("");
    if (unknown.count == 1) {
        struct slice_list missing = {};
        EACH (name, prop_names)
            if (!names_arg(args, *name))
                PUSH(&missing, *name);
        struct slice_option suggestion = spelling_suggestion(first_unknown(component, args)->name, missing);
        if (suggestion.some)
            hint = format("; did you mean `{}`?", suggestion.value);
    }
    if (slice_set_has(seen, TEXT("style")))
        hint = format(
            "{}. A call sizes a component that agrees to it: declare `style: sizing?` in `{}` and write "
            "`style=[style]` on its outer element",
            hint, ast_component_declared_name(component));
    return type_error_new(TEXT("type-unknown-prop"),
                          format("`{}` has no {} {}; {}{}", component->name, noun,
                                 slice_join(unknown, TEXT(", ")), choices, hint),
                          span);
}

// uses.rs:135-204
// The root's scope as far as its declarations alone type it, for checking its call sites before the
// expanded view: anything not yet known is `?`, which unifies with every type, so this scope can hide an
// error from `prefer_call_sites` but never invent one.
struct types_scope uses_provisional_scope(const struct ast_component *c, const struct types *types,
                                          bool routes) {
    const struct types_shapes *shapes = &types->shapes;
    struct component_types ct = component_types_default();
    EACH (p, c->props)
        PUSH(&ct.props, param_ty(shapes, p));
    EACH (p, c->injects)
        PUSH(&ct.props, param_ty(shapes, p));
    for (size_t i = 0; i < c->states.count; i++)
        PUSH(&ct.slots, unknown_ty());
    for (size_t i = 0; i < c->derives.count; i++)
        PUSH(&ct.derives, unknown_ty());
    EACH (r, c->resources)
        PUSH(&ct.resources, each_visible(r, resolve_or_unknown(shapes, &r->shape)));
    EACH (m, c->mutations)
        PUSH(&ct.mutations, resolve_or_unknown(shapes, &m->shape));
    ct.send_keys = types->components.at[0].send_keys;
    EACH (a, c->actions) {
        struct types_ty_list params = {};
        EACH (p, a->params)
            PUSH(&params, param_ty(shapes, p));
        PUSH(&ct.actions, params);
    }

    // One scope, each name retyped as it is learned: building it again for each state is quadratic in a
    // large expanded root, and only a refused build gets here.
    struct types_scope scope = types_component_scope(types, c, &ct);
    size_t first = c->props.count + c->injects.count;
    for (size_t i = 0; i < c->states.count; i++) {
        ct.slots.at[i] = i == 0 && routes
                             ? (struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("Router")}
                             : infer_or_unknown(&c->states.at[i].expr, &scope, shapes);
        types_scope_retype(&scope, first + i, types_ty_clone(&ct.slots.at[i]));
    }
    size_t derive_first = first + c->states.count;

    // Only a changed input can change a derive's provisional type. Resolve readers in this scope, where even
    // duplicate declarations have a winner.
    struct size_list_list readers = {};
    for (size_t i = 0; i < c->derives.count; i++)
        PUSH(&readers, (struct size_list){});
    for (size_t i = 0; i < c->derives.count; i++) {
        struct derive_reader reader = {&scope, &readers, i};
        dependencies_first_free(&c->derives.at[i].expr, never_called, nullptr, record_reader, &reader);
    }
    struct size_set pending = {};
    for (size_t i = 0; i < c->derives.count; i++)
        size_set_add(&pending, i);
    for (size_t pass = 0; pass <= c->derives.count; pass++) {
        // A cycle must still read the previous round's types.
        struct size_list changed = {};
        struct types_ty_list changed_types = {};
        struct size_set taken = TAKE(&pending);
        EACH (i, taken) {
            struct types_ty ty = infer_or_unknown(&c->derives.at[*i].expr, &scope, shapes);
            if (!types_ty_equal(&ty, &ct.derives.at[*i])) {
                PUSH(&changed, *i);
                PUSH(&changed_types, ty);
                EACH (reader, readers.at[*i])
                    size_set_add(&pending, *reader);
            }
        }
        for (uint32_t k = 0; k < changed.count; k++) {
            types_scope_retype(&scope, derive_first + changed.at[k], types_ty_clone(&changed_types.at[k]));
            ct.derives.at[changed.at[k]] = changed_types.at[k];
        }
        if (!pending.count)
            break;
    }
    return scope;
}

// uses.rs:208-221
// `actions: false` checks only data arguments. Action bindings are checked by the full walk; their errors do
// not suppress independent child errors.
void uses_walk_uses(struct ast_node_list nodes, const struct types_scope *scope, const struct types *types,
                    const struct ast_file *file, struct slice_size_map index, bool actions,
                    struct sink_sink *sink) {
    EACH (n, nodes) {
        struct type_error error;
        bool checked = uses_walk_use(n, scope, types, file, index, actions, sink, &error);
        sink_sink_keep_unit(sink, checked ? (struct unit_type_error_result){.ok = true}
                                          : (struct unit_type_error_result){.ok = false, .error = error});
    }
}

// uses.rs:225-308
// One node's uses; a refusal ends only this node's walk.
static bool uses_walk_use(const struct ast_node *n, const struct types_scope *scope,
                          const struct types *types, const struct ast_file *file, struct slice_size_map index,
                          bool actions, struct sink_sink *sink, struct type_error *error) {
    switch (n->kind) {
    case AST_NODE_USE:
        return uses_walk_use_node(n->use.name, n->use.args, n->use.children, n->use.span, scope, types, file,
                                  index, actions, sink, error);
    case AST_NODE_ELEMENT:
        uses_walk_uses(n->element.children, scope, types, file, index, actions, sink);
        return true;
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_HOLE:
    case AST_NODE_SLOT:
        return true;
    case AST_NODE_WHEN:
        uses_walk_uses(n->when.then, scope, types, file, index, actions, sink);
        uses_walk_uses(n->when.otherwise, scope, types, file, index, actions, sink);
        return true;
    case AST_NODE_EACH:
        return uses_walk_uses_each(n->each.var, n->each.index, &n->each.list, n->each.body, scope, types,
                                   file, index, actions, sink, error);
    case AST_NODE_MATCH:
        return uses_walk_uses_match(&n->match.subject, &n->match.some, n->match.none, scope, types, file,
                                    index, actions, sink, error);
    case AST_NODE_MATCH_ARMS:
        return uses_walk_uses_match_arms(&n->match_arms.subject, n->match_arms.outcome, n->match_arms.arms,
                                         scope, types, file, index, actions, sink, error);
    case AST_NODE_LET:
        uses_walk_uses_let(n->let.name, &n->let.value, n->let.body, scope, types, file, index, actions, sink);
        return true;
    case AST_NODE_WITH_STYLE:
        uses_walk_uses(n->with_style.body, scope, types, file, index, actions, sink);
        return true;
    case AST_NODE_SECTION:
        uses_walk_uses(n->section.body, scope, types, file, index, actions, sink);
        return true;
    }
    UNREACHABLE("every node kind is handled above");
}
