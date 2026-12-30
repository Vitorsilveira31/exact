// contract/types/src/vnext.rs
#include "types.h"

static void vnext_check_preview_nodes(struct ast_node_list nodes, const struct types_scope *scope,
                                      const struct types *types, const struct ast_file *file,
                                      struct sink_sink *sink);

// The index of the component named `name`, or the count when there is none.
static uint32_t vnext_component_index(struct ast_component_list components, struct slice name) {
    for (uint32_t i = 0; i < components.count; i++)
        if (slice_equal(components.at[i].name, name))
            return i;
    return components.count;
}

static uint32_t vnext_action_index(struct ast_action_list actions, struct slice name) {
    for (uint32_t i = 0; i < actions.count; i++)
        if (slice_equal(actions.at[i].name, name))
            return i;
    return actions.count;
}

static uint32_t vnext_param_index(struct syntax_ast_param_list params, struct slice name) {
    for (uint32_t i = 0; i < params.count; i++)
        if (slice_equal(params.at[i].name, name))
            return i;
    return params.count;
}

static const struct ast_attr *vnext_attr_named(struct ast_attr_list attrs, struct slice name) {
    for (uint32_t i = 0; i < attrs.count; i++)
        if (slice_equal(attrs.at[i].name, name))
            return &attrs.at[i];
    return nullptr;
}

// Infers `e` in `scope`; a refusal is recorded in `sink` and gives `?`.
static struct types_ty vnext_keep_infer(const struct expr *e, const struct types_scope *scope,
                                        const struct types_shapes *shapes, struct sink_sink *sink) {
    struct types_ty ty = {};
    struct type_error error = {};
    struct types_ty_type_error_result result = {};
    if (inference_infer(e, scope, shapes, &ty, &error))
        result = (struct types_ty_type_error_result){.ok = true, .value = ty};
    else
        result.error = error;
    return sink_sink_keep(sink, result);
}

// vnext.rs:587-737
void vnext_check_assert_scenarios(const struct ast_file *file, const struct types *types,
                                  const struct expanded *expanded, struct sink_sink *sink) {
    struct types_scope top_scope = types_scope_default();
    EACH (sc, ast_file_assert_scenarios(file)) {
        uint32_t ci = vnext_component_index(file->components, sc->component);
        if (ci == file->components.count) {
            sink_sink_push(sink,
                           type_error_new(TEXT("type-unknown-component"),
                                          ast_file_unknown_component_message(file, sc->component), sc->span));
            continue;
        }
        const struct ast_component *comp = &file->components.at[ci];
        const struct component_types *ct = &types->components.at[ci];

        // Check passed prop arguments in pure top-level scope.
        struct slice_set provided = {};
        EACH (arg, sc->args) {
            slice_set_add(&provided, arg->name);
            uint32_t pi = vnext_param_index(comp->props, arg->name);
            if (pi == comp->props.count) {
                sink_sink_push(
                    sink, type_error_new(TEXT("type-unknown-prop"),
                                         format("component `{}` has no prop `{}`", comp->name, arg->name),
                                         arg->span));
                continue;
            }
            struct types_ty got = {};
            struct type_error error = {};
            if (inference_infer(&arg->value, &top_scope, &types->shapes, &got, &error)) {
                const struct types_ty *expected = &ct->props.at[pi];
                if (expected->kind != TYPES_TY_ACTION && !types_ty_unify(&got, expected).some)
                    sink_sink_push(
                        sink, type_error_new(TEXT("type-mismatch"),
                                             format("prop `{}.{}` expects `{}`, got `{}`", comp->name,
                                                    arg->name, types_ty_text(expected), types_ty_text(&got)),
                                             arg->span));
            } else {
                sink_sink_push(sink, error);
            }
        }
        // Check required non-action, non-default props are supplied.
        for (uint32_t pi = 0; pi < comp->props.count; pi++) {
            const struct syntax_ast_param *p = &comp->props.at[pi];
            if (slice_set_has(provided, p->name))
                continue;
            // Omitted `action(...)` props receive `noop` stubs (`LLP 1223.002` D2).
            if (pi < ct->props.count && ct->props.at[pi].kind == TYPES_TY_ACTION)
                continue;
            if (ast_file_prop_default(file, comp->name, p->name))
                continue;
            sink_sink_push(
                sink, type_error_new(TEXT("type-missing-prop"),
                                     format("`assert {}` is missing required prop `{}`", comp->name, p->name),
                                     sc->span));
        }

        struct types_scope comp_scope =
            ci == 0 ? types_component_scope(types, &expanded->root, &types->components.at[0])
                    : types_component_scope(types, comp, ct);

        EACH (step, sc->steps) {
            if (step->kind == ASSERT_STEP_DO) {
                struct slice action = step->do_.action;
                uint32_t ai = vnext_action_index(comp->actions, action);
                if (ai == comp->actions.count) {
                    sink_sink_push(
                        sink, type_error_new(TEXT("type-unknown-action"),
                                             format("component `{}` has no action `{}`", comp->name, action),
                                             step->do_.span));
                    continue;
                }
                struct types_ty_list expected_params =
                    ai < ct->actions.count ? ct->actions.at[ai] : (struct types_ty_list){};
                if (step->do_.args.count != expected_params.count) {
                    sink_sink_push(
                        sink,
                        type_error_new(TEXT("type-action-arity"),
                                       format("action `{}.{}` expects {} argument(s), got {}", comp->name,
                                              action, expected_params.count, step->do_.args.count),
                                       step->do_.span));
                    continue;
                }
                for (uint32_t i = 0; i < step->do_.args.count; i++) {
                    const struct expr *arg = &step->do_.args.at[i];
                    const struct types_ty *expected = &expected_params.at[i];
                    struct types_ty got = {};
                    struct type_error error = {};
                    if (inference_infer(arg, &top_scope, &types->shapes, &got, &error)) {
                        if (!types_ty_unify(&got, expected).some)
                            sink_sink_push(sink,
                                           type_error_new(TEXT("type-mismatch"),
                                                          format("argument to `{}.{}` expects `{}`, got `{}`",
                                                                 comp->name, action, types_ty_text(expected),
                                                                 types_ty_text(&got)),
                                                          expr_span(arg)));
                    } else {
                        sink_sink_push(sink, error);
                    }
                }
            } else {
                struct types_ty tl = {};
                struct type_error error = {};
                if (!inference_infer(&step->expect.lhs, &comp_scope, &types->shapes, &tl, &error)) {
                    sink_sink_push(sink, error);
                    continue;
                }
                if (step->expect.rhs.some) {
                    const struct expr *r = &step->expect.rhs.value;
                    struct types_ty tr = {};
                    if (!inference_infer(r, &comp_scope, &types->shapes, &tr, &error)) {
                        sink_sink_push(sink, error);
                        continue;
                    }
                    if (!types_ty_unify(&tl, &tr).some)
                        sink_sink_push(
                            sink,
                            type_error_new(TEXT("type-assert-mismatch"),
                                           format("cannot expect `{}` === `{}`: sides have different types",
                                                  types_ty_text(&tl), types_ty_text(&tr)),
                                           step->expect.span));
                } else if (!types_ty_equal(&tl, &(struct types_ty){.kind = TYPES_TY_BOOL})
                           && !types_ty_equal(&tl, &(struct types_ty){.kind = TYPES_TY_UNKNOWN})) {
                    sink_sink_push(sink, type_error_new(TEXT("type-assert-mismatch"),
                                                        format("`expect` expects a `bool`, given `{}`",
                                                               types_ty_text(&tl)),
                                                        step->expect.span));
                }
            }
        }
    }
}

// vnext.rs:740-751
void vnext_check_previews(const struct ast_file *file, const struct types *types, struct sink_sink *sink) {
    struct types_scope scope = types_scope_default();
    EACH (p, ast_file_previews(file)) {
        EACH (opt, p->options)
            vnext_keep_infer(&opt->value, &scope, &types->shapes, sink);
        EACH (prov, p->provides)
            vnext_keep_infer(&prov->expr, &scope, &types->shapes, sink);
        vnext_check_preview_nodes(p->body, &scope, types, file, sink);
    }
}

// vnext.rs:753-901
static void vnext_check_preview_nodes(struct ast_node_list nodes, const struct types_scope *scope,
                                      const struct types *types, const struct ast_file *file,
                                      struct sink_sink *sink) {
    EACH (n, nodes) {
        switch (n->kind) {
        case AST_NODE_USE: {
            vnext_check_preview_nodes(n->use.children, scope, types, file, sink);
            uint32_t ci = vnext_component_index(file->components, n->use.name);
            if (ci == file->components.count) {
                sink_sink_push(sink, type_error_new(TEXT("type-preview-unknown-component"),
                                                    ast_file_unknown_component_message(file, n->use.name),
                                                    n->use.span));
                continue;
            }
            const struct ast_component *target_c = &file->components.at[ci];
            const struct component_types *target_t = &types->components.at[ci];
            for (uint32_t i = 0; i < target_c->props.count; i++) {
                const struct syntax_ast_param *prop = &target_c->props.at[i];
                const struct ast_attr *arg = vnext_attr_named(n->use.args, prop->name);
                if (!arg) {
                    if (ast_file_prop_default(file, target_c->name, prop->name)
                        || target_t->props.at[i].kind == TYPES_TY_ACTION)
                        continue;
                    sink_sink_push(sink,
                                   type_error_new(TEXT("type-preview-prop"),
                                                  format("preview of `{}` is missing required prop `{}`",
                                                         n->use.name, prop->name),
                                                  n->use.span));
                    continue;
                }
                if (target_t->props.at[i].kind == TYPES_TY_ACTION)
                    continue;
                struct types_ty got = {};
                struct type_error error = {};
                if (inference_infer(&arg->value, scope, &types->shapes, &got, &error)) {
                    if (!enums_accepts_expr(&target_t->props.at[i], &arg->value, &got, scope, &types->shapes))
                        sink_sink_push(
                            sink,
                            type_error_new(TEXT("type-preview-prop"),
                                           format("preview prop `{}` expects `{}`, given `{}`", prop->name,
                                                  types_ty_text(&target_t->props.at[i]), types_ty_text(&got)),
                                           arg->span));
                } else {
                    sink_sink_push(sink, error);
                }
            }
            break;
        }
        case AST_NODE_ELEMENT:
            EACH (e, n->element.positional)
                vnext_keep_infer(e, scope, &types->shapes, sink);
            EACH (a, n->element.attrs)
                vnext_keep_infer(&a->value, scope, &types->shapes, sink);
            vnext_check_preview_nodes(n->element.children, scope, types, file, sink);
            break;
        case AST_NODE_WHEN:
            vnext_keep_infer(&n->when.cond, scope, &types->shapes, sink);
            vnext_check_preview_nodes(n->when.then, scope, types, file, sink);
            vnext_check_preview_nodes(n->when.otherwise, scope, types, file, sink);
            break;
        case AST_NODE_EACH: {
            struct types_scope inner = types_scope_clone(scope);
            struct types_ty list = vnext_keep_infer(&n->each.list, scope, &types->shapes, sink);
            types_scope_push_each_of(&inner, n->each.var, n->each.index, list);
            match_arms_check_each_key(&n->each.key, &inner, &types->shapes, sink);
            vnext_check_preview_nodes(n->each.body, &inner, types, file, sink);
            break;
        }
        case AST_NODE_MATCH:
            vnext_keep_infer(&n->match.subject, scope, &types->shapes, sink);
            vnext_check_preview_nodes(n->match.some.second, scope, types, file, sink);
            vnext_check_preview_nodes(n->match.none, scope, types, file, sink);
            break;
        case AST_NODE_MATCH_ARMS:
            vnext_keep_infer(&n->match_arms.subject, scope, &types->shapes, sink);
            EACH (arm, n->match_arms.arms)
                vnext_check_preview_nodes(arm->body, scope, types, file, sink);
            break;
        case AST_NODE_LET: {
            struct types_ty ty = vnext_keep_infer(&n->let.value, scope, &types->shapes, sink);
            struct types_scope inner = types_scope_clone(scope);
            struct ref local = {.kind = REF_LOCAL, .local = 0};
            struct slice_ref_types_ty_triple_list names = {};
            PUSH(&names, {n->let.name, local, ty});
            types_scope_push(&inner, names);
            vnext_check_preview_nodes(n->let.body, &inner, types, file, sink);
            break;
        }
        case AST_NODE_WITH_STYLE:
            EACH (a, n->with_style.attrs)
                vnext_keep_infer(&a->value, scope, &types->shapes, sink);
            vnext_check_preview_nodes(n->with_style.body, scope, types, file, sink);
            break;
        case AST_NODE_SECTION:
            EACH (a, n->section.attrs)
                vnext_keep_infer(&a->value, scope, &types->shapes, sink);
            if (n->section.when.some)
                vnext_keep_infer(&n->section.when.value, scope, &types->shapes, sink);
            vnext_check_preview_nodes(n->section.body, scope, types, file, sink);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}
