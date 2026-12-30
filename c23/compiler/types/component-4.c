// contract/types/src/component.rs
#include "types.h"

static struct types_ty component_without_inferred_maxima(struct types_ty ty);
static bool component_visit_request_reads(const struct ast_component *c, struct slice state);
static struct slice_option component_member_path(const struct expr *e, struct slice name);

// The text before the first `#`, which marks a name's instance suffix.
static struct slice component_stem(struct slice name) {
    uint32_t hash = slice_find(name, TEXT("#"), 0);
    return hash == NONE ? name : slice_to(name, hash);
}

static bool resource_named(const struct ast_component *c, struct slice name) {
    EACH (r, c->resources)
        if (slice_equal(r->name, name))
            return true;
    return false;
}

static bool derive_named(const struct ast_component *c, struct slice name) {
    EACH (d, c->derives)
        if (slice_equal(d->name, name))
            return true;
    return false;
}

static bool action_named(const struct ast_component *c, struct slice name) {
    EACH (a, c->actions)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

static const struct mutation_decl *mutation_named(const struct ast_component *c, struct slice name) {
    EACH (m, c->mutations)
        if (slice_equal(m->name, name))
            return m;
    return nullptr;
}

// Whether a state, derive, resource, mutation or action of `c` from state `i` on is called `name`.
static bool component_declared_from(const struct ast_component *c, size_t i, struct slice name) {
    for (size_t k = i; k < c->states.count; k++)
        if (slice_equal(c->states.at[k].name, name))
            return true;
    return derive_named(c, name) || resource_named(c, name) || mutation_named(c, name)
           || action_named(c, name);
}

// component.rs:1139-1159
bool component_refine_each(struct slice var, struct slice_option index, const struct expr *list,
                           struct ast_node_list body, const struct types_scope *scope,
                           const struct ast_component *c, struct handlers *names, struct component_types *ct,
                           const struct types_shapes *shapes, struct size_type_error_pair_list *miscounted,
                           struct type_error *error) {
    struct type_error ignored;
    struct types_ty ty;
    if (inference_infer(list, scope, shapes, &ty, &ignored)
        && (ty.kind == TYPES_TY_LIST || ty.kind == TYPES_TY_BOUNDED_LIST)) {
        struct types_ty *item = ty.kind == TYPES_TY_LIST ? ty.list : ty.bounded_list.item;
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push_each(&inner, var, index, *item);
        return component_refine_params_from_view(body, &inner, c, names, ct, shapes, miscounted, error);
    }
    handlers_skip(names, body);
    return true;
}

// component.rs:1163-1184
bool component_refine_match(const struct expr *subject, const struct slice_ast_node_list_pair *some,
                            struct ast_node_list none, const struct types_scope *scope,
                            const struct ast_component *c, struct handlers *names, struct component_types *ct,
                            const struct types_shapes *shapes, struct size_type_error_pair_list *miscounted,
                            struct type_error *error) {
    struct type_error ignored;
    struct types_ty ty;
    if (inference_infer(subject, scope, shapes, &ty, &ignored) && ty.kind == TYPES_TY_OPTION) {
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){
                                            true, {some->first, {REF_BOUND, .bound = 0}, *ty.option}});
        if (!component_refine_params_from_view(some->second, &inner, c, names, ct, shapes, miscounted, error))
            return false;
    } else {
        handlers_skip(names, some->second);
    }
    struct types_scope none_scope = types_scope_clone(scope);
    types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
    return component_refine_params_from_view(none, &none_scope, c, names, ct, shapes, miscounted, error);
}

// component.rs:1188-1217
bool component_refine_match_arms(const struct expr *subject, const struct outcome_subject *outcome,
                                 struct view_match_arm_list arms, const struct types_scope *scope,
                                 const struct ast_component *c, struct handlers *names,
                                 struct component_types *ct, const struct types_shapes *shapes,
                                 struct size_type_error_pair_list *miscounted, struct type_error *error) {
    struct type_error ignored;
    struct match_kind kind;
    if (!match_arms_classify(subject, outcome, scope, shapes, &kind, &ignored))
        kind = (struct match_kind){.kind = MATCH_KIND_UNKNOWN};
    EACH (arm, arms) {
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){});
        struct slice_types_ty_pair_list binds = match_arms_arm_bindings_lenient(&kind, &arm->pattern, shapes);
        if (binds.count) {
            struct slice_ref_types_ty_triple_list locals = {};
            for (uint32_t i = 0; i < binds.count; i++)
                PUSH(&locals, {binds.at[i].first, {REF_LOCAL, .local = i}, binds.at[i].second});
            types_scope_push(&inner, locals);
        }
        if (!component_refine_params_from_view(arm->body, &inner, c, names, ct, shapes, miscounted, error))
            return false;
    }
    return true;
}

// component.rs:1221-1236
bool component_refine_let(struct slice name, const struct expr *value, struct ast_node_list body,
                          const struct types_scope *scope, const struct ast_component *c,
                          struct handlers *names, struct component_types *ct,
                          const struct types_shapes *shapes, struct size_type_error_pair_list *miscounted,
                          struct type_error *error) {
    struct type_error ignored;
    struct types_ty ty;
    if (!inference_infer(value, scope, shapes, &ty, &ignored))
        ty = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list frame = {};
    PUSH(&frame, {name, {REF_LOCAL, .local = 0}, ty});
    types_scope_push(&inner, frame);
    return component_refine_params_from_view(body, &inner, c, names, ct, shapes, miscounted, error);
}

static struct slice component_state_holder(void *context) {
    const struct ast_binding *s = context;
    return format("state `{}`", s->name);
}

// A state's initializer's type. A declared type (`state n: number = …`,
// LLP 1116.015 D2) is checked here, where a refusal can name the state.
// component.rs:1240-1258
bool component_state_type(const struct ast_binding *s, const struct types_scope *scope,
                          const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    if (s->expr.kind != EXPR_TYPED) {
        struct types_ty ty;
        if (!inference_infer(&s->expr, scope, shapes, &ty, error))
            return false;
        *out = component_without_inferred_maxima(ty);
        return true;
    }
    const struct expr *value = s->expr.typed.value;
    const struct type_expr *declared = &s->expr.typed.type;
    // A substituted input bounds the initial value alone. Later writes
    // are constrained by a list maximum declared on the state itself.
    struct types_ty *input = syntax_span_types_ty_map_get(shapes->defaulted_inputs, type_expr_span(declared));
    if (input) {
        *out = component_without_inferred_maxima(types_ty_clone(input));
        return true;
    }
    struct types_ty declared_ty;
    if (!types_shapes_resolve_value_with(shapes, declared, component_state_holder, (void *)s, &declared_ty,
                                         error))
        return false;
    struct types_ty t;
    if (!inference_infer(value, scope, shapes, &t, error))
        return false;
    struct types_ty_option fits = types_fits(&declared_ty, &t, value, scope, shapes);
    if (fits.some) {
        *out = fits.value;
        return true;
    }
    *error = type_error_new(TEXT("type-state-initializer"),
                            enums_initializer_error(s->name, &declared_ty, value, &t), expr_span(value));
    return false;
}

// component.rs:1260-1268
static struct types_ty component_without_inferred_maxima(struct types_ty ty) {
    if (ty.kind == TYPES_TY_LIST || ty.kind == TYPES_TY_BOUNDED_LIST) {
        struct types_ty *inner = ty.kind == TYPES_TY_LIST ? ty.list : ty.bounded_list.item;
        return (struct types_ty){.kind = TYPES_TY_LIST,
                                 .list = BOX(component_without_inferred_maxima(*inner))};
    }
    if (ty.kind == TYPES_TY_OPTION)
        return (struct types_ty){.kind = TYPES_TY_OPTION,
                                 .option = BOX(component_without_inferred_maxima(*ty.option))};
    return ty;
}

struct initializer_names {
    const struct ast_component *c;
    size_t i;
    const struct types_scope *scope;
    const struct types_shapes *shapes;
};

// A call's name resolves as `infer` resolves it: `failed`/`pending`, a
// record's constructor and a file `fn` come before the component's
// names, and of those only an action is callable; any other name a
// call makes is the roster's (`state length = length("abc")`).
static bool initializer_call_free(void *context, struct slice name, struct syntax_span span) {
    const struct initializer_names *n = context;
    return !slice_list_has(STATUS_CALLS, name) && !records_is_record_call(name, n->shapes)
           && !slice_types_ty_list_types_ty_pair_map_has(n->shapes->fns, name) && action_named(n->c, name)
           && !syntax_span_set_has(n->shapes->unbound_calls, span)
           && !types_scope_lookup(n->scope, name).some;
}

static bool initializer_name_free(void *context, struct slice name) {
    const struct initializer_names *n = context;
    return !types_scope_lookup(n->scope, name).some && component_declared_from(n->c, n->i, name);
}

// Normalization puts dependencies before their readers. A state still
// following its reader belongs to the same cycle (LLP 1172.013 E2).
// Leave unknown names to inference for its near-name suggestion.
// component.rs:1273-1337
struct type_error_option component_initializer_scope(const struct ast_component *c, size_t i,
                                                     const struct types_scope *scope,
                                                     const struct types_shapes *shapes) {
    struct slice state = component_stem(c->states.at[i].name);
    struct initializer_names names = {c, i, scope, shapes};
    struct slice_syntax_span_pair_option first = dependencies_first_free(
        &c->states.at[i].expr, initializer_call_free, &names, initializer_name_free, &names);
    if (!first.some)
        return (struct type_error_option){};
    struct slice name = first.value.first;
    struct syntax_span span = first.value.second;
    struct slice shown = component_stem(name);
    struct slice reads = TEXT("State initializers run before resources answer and can read props, injects, "
                              "static data and other states");
    const struct mutation_decl *mutation = mutation_named(c, name);
    struct slice message;
    if (resource_named(c, name)) {
        struct slice_option path = component_member_path(&c->states.at[i].expr, name);
        message = format("`{}` is a resource. {}. Derive it from `{}`, or keep per-row state in a component "
                         "used inside `for … in {}`",
                         shown, reads, shown, path.some ? path.value : shown);
    } else if (derive_named(c, name)) {
        message = format("`{}` is a derive. {}. Make `{}` a derive too, or start it from a value and write "
                         "it in an action",
                         shown, reads, state);
    } else if (mutation) {
        struct slice fix;
        if (mutation->mode == AST_MUTATION_MODE_PARALLEL)
            fix = format("Read `{}` in the view, or make `{}` a derive", shown, state);
        else
            fix = format("Write its answer into `{}` from the mutation's `then` action", state);
        message = format("`{}` is a mutation. {}. {}", shown, reads, fix);
    } else if (action_named(c, name)) {
        message = format("`{}` is an action. {}", shown, reads);
    } else if (slice_equal(c->states.at[i].name, name)) {
        message =
            format("`{}` cannot initialize itself. Start it from a value and write it in an action", shown);
    } else {
        message = format("The initializers for `{}` and `{}` depend on each other, directly or through other "
                         "states. Start one from a value and write it in an action",
                         state, shown);
    }
    if (slice_set_has(shapes->route_components, c->name)
        && component_visit_request_reads(c, c->states.at[i].name))
        message = format(
            "{}. For a visit request, initialize `{}` from a route parameter or move the source to the root.",
            message, state);
    return (struct type_error_option){true, type_error_new(TEXT("type-initializer-scope"), message, span)};
}

// component.rs:1339-1363
static bool component_visit_request_reads(const struct ast_component *c, struct slice state) {
    struct slice_set pending = {};
    EACH (r, c->resources) {
        if (inline_device_fact(r))
            continue;
        struct slice_set reads = resource_decl_request_reads(r);
        EACH (name, reads)
            slice_set_add(&pending, *name);
    }
    struct slice_expr_map bindings = {};
    EACH (d, c->derives)
        slice_expr_map_put(&bindings, d->name, d->expr);
    EACH (s, c->states)
        slice_expr_map_put(&bindings, s->name, s->expr);
    while (pending.count) {
        struct slice name = pending.at[0];
        REMOVE(&pending, 0, 1);
        if (slice_equal(name, state))
            return true;
        struct expr found;
        if (slice_expr_map_remove(&bindings, name, &found)) {
            struct slice_set bound = {};
            routes_collect_expr_idents(&found, &bound, &pending);
        }
    }
    return false;
}

// The member chain `a.b.c` of `e`, as written, when `e` is a name or a member of one.
static struct slice_option component_member_chain(const struct expr *e) {
    if (e->kind == EXPR_IDENT)
        return (struct slice_option){true, component_stem(e->ident.name)};
    if (e->kind != EXPR_MEMBER)
        return (struct slice_option){};
    struct slice_option base = component_member_chain(e->member.base);
    if (!base.some)
        return (struct slice_option){};
    return (struct slice_option){true, format("{}.{}", base.value, e->member.field)};
}

// The name at the root of the member chain `e`, as written.
static struct slice_option component_member_root(const struct expr *e) {
    while (e->kind == EXPR_MEMBER)
        e = e->member.base;
    if (e->kind == EXPR_IDENT)
        return (struct slice_option){true, e->ident.name};
    return (struct slice_option){};
}

// component.rs:1366-1391
// The longest member chain in `e` rooted at `name`, as written (`board.cols`).
static struct slice_option component_member_path(const struct expr *e, struct slice name) {
    struct slice_option best = {};
    struct expr_ref_list walked = expr_walk(e);
    EACH (item, walked) {
        const struct expr *x = *item;
        struct slice_option root = component_member_root(x);
        if (x->kind != EXPR_MEMBER || !root.some || !slice_equal(root.value, name))
            continue;
        struct slice_option chain = component_member_chain(x);
        if (chain.some && (!best.some || chain.value.length > best.value.length))
            best = chain;
    }
    return best;
}

// A curried action reference, `action(args)`: the leading parameters
// bound, the rest left to the event; its type is what remains.
// component.rs:1395-1431
bool component_action_call(struct slice name, struct ref target, struct types_ty_list_option params,
                           struct expr_list args, struct syntax_span span, const struct types_scope *scope,
                           const struct types_shapes *shapes, struct types_ty *out,
                           struct type_error *error) {
    if (!params.some) {
        EACH (arg, args) {
            struct types_ty ignored;
            if (!inference_infer(arg, scope, shapes, &ignored, error))
                return false;
        }
        *out = (struct types_ty){.kind = TYPES_TY_ACTION};
        return true;
    }
    if (args.count > params.value.count && params.value.count) {
        // A lifted action's captures lead both lists: the author wrote neither.
        size_t captures = types_scope_action_captures(scope, target);
        size_t arity = params.value.count > captures ? params.value.count - captures : 0;
        size_t given = args.count > captures ? args.count - captures : 0;
        return sink_err(
            TEXT("type-arity"),
            format("`{}` takes at most {} argument(s), given {}{}", calls_shown(name), arity, given,
                   shadows_note(name, (struct slice_option){true, types_scope_component(scope)}, shapes)),
            span, error);
    }
    for (uint32_t i = 0; i < args.count && i < params.value.count; i++)
        if (!calls_argument_type(name, &args.at[i], &params.value.at[i], scope, shapes, true, error))
            return false;
    struct types_ty_list rest = {};
    for (uint32_t i = args.count; i < params.value.count; i++)
        PUSH(&rest, types_ty_clone(&params.value.at[i]));
    *out = (struct types_ty){.kind = TYPES_TY_ACTION, .action = {true, rest}};
    return true;
}
