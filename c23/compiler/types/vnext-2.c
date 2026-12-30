// contract/types/src/vnext.rs
#include "types.h"

// The type of `e`, or unknown when it has none.
static struct types_ty vnext_infer_or_unknown(const struct expr *e, const struct types_scope *scope,
                                              const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error error = {};
    if (!inference_infer(e, scope, shapes, &ty, &error))
        ty = (struct types_ty){TYPES_TY_UNKNOWN};
    return ty;
}

// The scope of a node's children: `scope` with one frame that binds `binds` as locals.
static struct types_scope vnext_bound(const struct types_scope *scope,
                                      struct slice_types_ty_pair_list binds) {
    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list locals = {};
    for (uint32_t i = 0; i < binds.count; i++)
        PUSH(&locals, {binds.at[i].first, {.kind = REF_LOCAL, .local = i}, binds.at[i].second});
    types_scope_push(&inner, locals);
    return inner;
}

// `action(params)`, as a type.
static struct slice vnext_action_text(struct types_ty_list params) {
    struct types_ty ty = {.kind = TYPES_TY_ACTION, .action = {true, params}};
    return types_ty_text(&ty);
}

// Each argument's type must unify with the type its parameter declares; the pairs both lists have are checked.
static void vnext_check_argument_types(struct slice name, struct expr_list args,
                                       const struct types_ty_list *expected, const struct types_scope *scope,
                                       const struct types_shapes *shapes, struct sink_sink *sink) {
    uint32_t count = args.count < expected->count ? args.count : expected->count;
    for (uint32_t i = 0; i < count; i++) {
        struct types_ty got = {};
        struct type_error error = {};
        if (!inference_infer(&args.at[i], scope, shapes, &got, &error))
            continue;
        const struct types_ty *want = &expected->at[i];
        if (!types_ty_unify(want, &got).some)
            sink_sink_push(sink, type_error_new(TEXT("type-action-signature"),
                                                format("argument {} of `{}` expects `{}`, given `{}`", i + 1,
                                                       name, types_ty_text(want), types_ty_text(&got)),
                                                expr_span(&args.at[i])));
    }
}

// vnext.rs:289-376
void vnext_visit_scoped(struct ast_node_list nodes, const struct types_scope *scope,
                        const struct types_shapes *shapes,
                        void (*visit)(void *context, const struct ast_node *, const struct types_scope *),
                        void *context) {
    EACH (n, nodes) {
        if (n->kind != AST_NODE_USE)
            visit(context, n, scope);
        switch (n->kind) {
        case AST_NODE_USE:
            vnext_visit_scoped(n->use.children, scope, shapes, visit, context);
            visit(context, n, scope);
            break;
        case AST_NODE_ELEMENT:
            vnext_visit_scoped(n->element.children, scope, shapes, visit, context);
            break;
        case AST_NODE_WHEN:
            vnext_visit_scoped(n->when.then, scope, shapes, visit, context);
            vnext_visit_scoped(n->when.otherwise, scope, shapes, visit, context);
            break;
        case AST_NODE_EACH: {
            struct types_ty list = vnext_infer_or_unknown(&n->each.list, scope, shapes);
            struct types_ty item = {TYPES_TY_UNKNOWN};
            if (list.kind == TYPES_TY_LIST)
                item = *list.list;
            else if (list.kind == TYPES_TY_BOUNDED_LIST)
                item = *list.bounded_list.item;
            struct slice_types_ty_pair_list binds = {};
            PUSH(&binds, {n->each.var, item});
            if (n->each.index.some)
                PUSH(&binds, {n->each.index.value, {.kind = TYPES_TY_NUMBER}});
            struct types_scope inner = vnext_bound(scope, binds);
            vnext_visit_scoped(n->each.body, &inner, shapes, visit, context);
            break;
        }
        case AST_NODE_MATCH: {
            struct types_ty subject = vnext_infer_or_unknown(&n->match.subject, scope, shapes);
            struct types_ty payload = {TYPES_TY_UNKNOWN};
            if (subject.kind == TYPES_TY_OPTION)
                payload = *subject.option;
            struct slice_types_ty_pair_list binds = {};
            PUSH(&binds, {n->match.some.first, payload});
            struct types_scope inner = vnext_bound(scope, binds);
            vnext_visit_scoped(n->match.some.second, &inner, shapes, visit, context);
            vnext_visit_scoped(n->match.none, scope, shapes, visit, context);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            struct match_kind kind = {};
            struct type_error error = {};
            if (!match_arms_classify(&n->match_arms.subject, n->match_arms.outcome, scope, shapes, &kind,
                                     &error))
                kind = (struct match_kind){.kind = MATCH_KIND_UNKNOWN};
            EACH (arm, n->match_arms.arms) {
                struct slice_types_ty_pair_list binds =
                    match_arms_arm_bindings_lenient(&kind, &arm->pattern, shapes);
                struct types_scope inner = vnext_bound(scope, binds);
                vnext_visit_scoped(arm->body, &inner, shapes, visit, context);
            }
            break;
        }
        case AST_NODE_LET: {
            struct types_ty ty = vnext_infer_or_unknown(&n->let.value, scope, shapes);
            struct slice_types_ty_pair_list binds = {};
            PUSH(&binds, {n->let.name, ty});
            struct types_scope inner = vnext_bound(scope, binds);
            vnext_visit_scoped(n->let.body, &inner, shapes, visit, context);
            break;
        }
        case AST_NODE_WITH_STYLE:
            vnext_visit_scoped(n->with_style.body, scope, shapes, visit, context);
            break;
        case AST_NODE_SECTION:
            vnext_visit_scoped(n->section.body, scope, shapes, visit, context);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// vnext.rs:379-439
void vnext_check_typed_action_args(const struct ast_node *node, const struct types_scope *scope,
                                   const struct types *types, const struct ast_file *file,
                                   struct sink_sink *sink) {
    if (node->kind != AST_NODE_USE)
        return;
    const struct ast_component *target = nullptr;
    EACH (c, file->components) {
        if (slice_equal(c->name, node->use.name)) {
            target = c;
            break;
        }
    }
    if (!target)
        return;
    EACH (p, target->props) {
        if (!p->ty.some || p->ty.value.kind != TYPE_EXPR_ACTION || !p->ty.value.action.params.some)
            continue;
        const struct ast_attr *arg = nullptr;
        EACH (a, node->use.args) {
            if (slice_equal(a->name, p->name)) {
                arg = a;
                break;
            }
        }
        if (!arg)
            continue;
        struct types_ty resolved = {};
        struct type_error error = {};
        if (!types_shapes_resolve_action_ty(&types->shapes, p->ty.value.action.params.value, &resolved,
                                            &error)
            || resolved.kind != TYPES_TY_ACTION || !resolved.action.some)
            continue;
        const struct types_ty_list expected = resolved.action.value;
        struct types_ty actual = {};
        if (!inference_infer(&arg->value, scope, &types->shapes, &actual, &error))
            continue;
        if (actual.kind != TYPES_TY_ACTION) {
            sink_sink_push(sink, type_error_new(TEXT("type-action-signature"),
                                                format("prop `{}` expects `{}`, given `{}`", p->name,
                                                       vnext_action_text(expected), types_ty_text(&actual)),
                                                arg->span));
            continue;
        }
        // Legacy bare `action` prop (`Ty::Action(None)`) is an untyped wildcard.
        if (!actual.action.some)
            continue;
        const struct types_ty_list given = actual.action.value;
        bool matches = given.count == expected.count;
        for (uint32_t i = 0; matches && i < expected.count; i++)
            matches = types_ty_unify(&expected.at[i], &given.at[i]).some;
        if (!matches)
            sink_sink_push(sink, type_error_new(TEXT("type-action-signature"),
                                                format("prop `{}` expects `{}`, given `{}`", p->name,
                                                       vnext_action_text(expected), vnext_action_text(given)),
                                                arg->span));
    }
}

// vnext.rs:441-485
void vnext_check_handler_expr(struct slice attr, struct slice_option control, const struct expr *expr,
                              struct slice_types_ty_list_map typed_props, const struct types_scope *scope,
                              const struct types_shapes *shapes, struct sink_sink *sink) {
    struct slice name = {};
    struct expr_list args = {};
    struct syntax_span span = {};
    switch (expr->kind) {
    case EXPR_IDENT:
        name = expr->ident.name;
        span = expr->ident.span;
        break;
    case EXPR_CALL:
        name = expr->call.name;
        args = expr->call.args;
        span = expr->call.span;
        break;
    default:
        return;
    }
    const struct types_ty_list *expected = slice_types_ty_list_map_get(typed_props, name);
    if (!expected)
        return;
    struct slice checked_attr = syntax_typed_event(attr, control);
    if (!payload_handler_accepts(checked_attr, args.count, *expected)) {
        sink_sink_push(sink,
                       type_error_new(TEXT("type-action-signature"),
                                      format("`{}` is declared `{}`, but `{}=` calls it with {} explicit "
                                             "argument(s)",
                                             name, vnext_action_text(*expected), attr, args.count),
                                      span));
        return;
    }
    vnext_check_argument_types(name, args, expected, scope, shapes, sink);
}

// vnext.rs:487-548
void vnext_check_child_action_calls_in_stmts(struct stmt_list stmts,
                                             struct slice_types_ty_list_map typed_props,
                                             const struct types_scope *scope,
                                             const struct types_shapes *shapes, struct sink_sink *sink) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_COMMAND: {
            const struct types_ty_list *expected =
                slice_types_ty_list_map_get(typed_props, stmt->command.name);
            if (!expected)
                break;
            if (stmt->command.args.count != expected->count)
                sink_sink_push(sink,
                               type_error_new(TEXT("type-action-signature"),
                                              format("`{}` is declared `{}`, but called with {} argument(s)",
                                                     stmt->command.name, vnext_action_text(*expected),
                                                     stmt->command.args.count),
                                              stmt->command.span));
            else
                vnext_check_argument_types(stmt->command.name, stmt->command.args, expected, scope, shapes,
                                           sink);
            break;
        }
        case STMT_IF:
            vnext_check_child_action_calls_in_stmts(stmt->if_.then, typed_props, scope, shapes, sink);
            vnext_check_child_action_calls_in_stmts(stmt->if_.otherwise, typed_props, scope, shapes, sink);
            break;
        case STMT_MATCH:
            vnext_check_child_action_calls_in_stmts(stmt->match.some.second, typed_props, scope, shapes,
                                                    sink);
            vnext_check_child_action_calls_in_stmts(stmt->match.none, typed_props, scope, shapes, sink);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                vnext_check_child_action_calls_in_stmts(arm->body, typed_props, scope, shapes, sink);
            break;
        case STMT_CALL:
            vnext_check_child_action_calls_in_stmts(stmt->call.body, typed_props, scope, shapes, sink);
            break;
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// vnext.rs:551-584
void vnext_check_asserts(const struct ast_file *file, const struct types *types, struct sink_sink *sink) {
    const struct types_scope scope = types_scope_default();
    struct assert_decl_list asserts = ast_file_asserts(file);
    EACH (a, asserts) {
        struct types_ty tl = {};
        struct type_error error = {};
        if (!inference_infer(&a->lhs, &scope, &types->shapes, &tl, &error)) {
            sink_sink_push(sink, error);
            continue;
        }
        if (a->rhs.some) {
            struct types_ty tr = {};
            if (!inference_infer(&a->rhs.value, &scope, &types->shapes, &tr, &error)) {
                sink_sink_push(sink, error);
                continue;
            }
            if (!types_ty_unify(&tl, &tr).some)
                sink_sink_push(
                    sink, type_error_new(TEXT("type-assert-mismatch"),
                                         format("cannot assert `{}` === `{}`: sides have different types",
                                                types_ty_text(&tl), types_ty_text(&tr)),
                                         a->span));
        } else if (tl.kind != TYPES_TY_BOOL && tl.kind != TYPES_TY_UNKNOWN) {
            sink_sink_push(sink,
                           type_error_new(TEXT("type-assert-mismatch"),
                                          format("`assert` expects a `bool`, given `{}`", types_ty_text(&tl)),
                                          a->span));
        }
    }
}
