// contract/analyze/src/lib.rs
#include "analyze.h"

static void analyze_check_node(const struct ast_node *n, const struct types_scope *scope,
                               const struct view *view, struct analyze_error_list *errors);

// Push a refusal with its id, message and place.
static void analyze_push(struct analyze_error_list *errors, struct slice id, struct slice message,
                         struct syntax_span span) {
    struct analyze_error error = {};
    analyze_err(id, message, span, &error);
    PUSH(errors, error);
}

// lib.rs:380-400
static void analyze_check_task(const struct ast_component *c, struct slice name, struct syntax_span span,
                               struct analyze_error_list *errors) {
    EACH (a, c->actions) {
        if (!slice_equal(a->name, name))
            continue;
        if (a->params.count)
            analyze_push(errors, TEXT("analyze-handler-arity"),
                         format("`{}` takes {} parameter(s); a timer passes none", a->name, a->params.count),
                         span);
        return;
    }
    analyze_push(errors, TEXT("analyze-unknown-action"), format("`{}` is not an action", name), span);
}

// lib.rs:369-404
struct analyze_error_list analyze_check_tasks(const struct ast_component *c) {
    struct analyze_error_list errors = {};
    // A task's action, and a sequence's `ended=` (LLP 1125 D2): each runs
    // as a timer does, with no arguments.
    EACH (t, c->tasks)
        analyze_check_task(c, t->timer.second, t->timer.third, &errors);
    EACH (q, c->sequences) {
        if (q->ended.some)
            analyze_check_task(c, q->ended.value.first, q->ended.value.second, &errors);
    }
    return errors;
}

// lib.rs:414-420
struct analyze_error_list analyze_check_view(struct ast_node_list nodes, const struct types_scope *scope,
                                             const struct view *view) {
    struct analyze_error_list errors = {};
    EACH (n, nodes)
        analyze_check_node(n, scope, view, &errors);
    return errors;
}

// A hyphenated tag is a native module's (LLP 1024 D1): an event's name there is the box's handler,
// never a prop.
static void analyze_hint_handler(struct analyze_error *e, struct slice tag, const struct ast_attr *a) {
    bool shape_or_action = slice_in(e->id, "analyze-handler-shape", "analyze-unknown-action");
    if (slice_contains(tag, TEXT("-")) && shape_or_action)
        e->message = format("{}; on `{}` `{}` is an event, so give the module prop another name", e->message,
                            tag, a->name);
    if (slice_in(a->name, "key", "keydown") && shape_or_action && a->value.kind != EXPR_TERNARY)
        e->message = format(
            "{}. Put a list key on the `for` clause. On an element, `keydown` takes a keyboard action.",
            e->message);
}

// lib.rs:422-545
static void analyze_check_node(const struct ast_node *n, const struct types_scope *scope,
                               const struct view *view, struct analyze_error_list *errors) {
    switch (n->kind) {
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_HOLE:
    case AST_NODE_SLOT:
        break;
    case AST_NODE_ELEMENT: {
        struct slice_option control = controls_payload_control(n->element.tag, n->element.attrs);
        EACH (a, n->element.attrs) {
            if (!types_shapes_is_host_handler(view->shapes, n->element.tag, a))
                continue;
            struct analyze_error e = {};
            if (!analyze_check_handler(a->name, &a->value, scope, a->span, control, view, &e)) {
                analyze_hint_handler(&e, n->element.tag, a);
                PUSH(errors, e);
            }
        }
        EXTEND(errors, analyze_check_view(n->element.children, scope, view));
        break;
    }
    case AST_NODE_USE: {
        EXTEND(errors, analyze_check_view(n->use.children, scope, view));
        bool known = false;
        EACH (x, view->file->components) {
            if (slice_equal(x->name, n->use.name)) {
                known = true;
                break;
            }
        }
        if (!known) {
            analyze_push(errors, TEXT("analyze-unknown-component"),
                         ast_file_unknown_component_message(view->file, n->use.name), n->use.span);
            return;
        }
        struct slice_set seen = {};
        EACH (a, n->use.args) {
            if (!slice_set_add(&seen, a->name)) {
                analyze_push(errors, TEXT("analyze-duplicate-arg"), format("`{}` given twice", a->name),
                             a->span);
                return;
            }
        }
        break;
    }
    case AST_NODE_WHEN:
        EXTEND(errors, analyze_check_view(n->when.then, scope, view));
        EXTEND(errors, analyze_check_view(n->when.otherwise, scope, view));
        break;
    case AST_NODE_EACH: {
        struct types_ty list_type = {};
        struct slice_syntax_span_pair refusal;
        bool probed = types_scope_probe(scope, &n->each.list, view->shapes, &list_type, &refusal);
        struct types_ty item = {TYPES_TY_UNKNOWN};
        if (probed && list_type.kind == TYPES_TY_LIST)
            item = *list_type.list;
        else if (probed && list_type.kind == TYPES_TY_BOUNDED_LIST)
            item = *list_type.bounded_list.item;
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push_each(&inner, n->each.var, n->each.index, item);
        EXTEND(errors, analyze_check_view(n->each.body, &inner, view));
        break;
    }
    case AST_NODE_MATCH: {
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_option bound = {
            .some = true,
            .value = {n->match.some.first, {.kind = REF_BOUND, .bound = 0}, {.kind = TYPES_TY_UNKNOWN}},
        };
        types_scope_push_region(&inner, bound);
        EXTEND(errors, analyze_check_view(n->match.some.second, &inner, view));
        struct types_scope none_scope = types_scope_clone(scope);
        types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
        EXTEND(errors, analyze_check_view(n->match.none, &none_scope, view));
        break;
    }
    case AST_NODE_MATCH_ARMS:
        EACH (arm, n->match_arms.arms) {
            struct types_scope inner = types_scope_clone(scope);
            types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){});
            struct slice_ref_types_ty_triple_list binds = {};
            EACH (b, match_pattern_bindings(&arm->pattern)) {
                if (!slice_is(*b, "_"))
                    PUSH(&binds, {*b, {.kind = REF_LOCAL, .local = binds.count}, {.kind = TYPES_TY_UNKNOWN}});
            }
            if (binds.count)
                types_scope_push(&inner, binds);
            EXTEND(errors, analyze_check_view(arm->body, &inner, view));
        }
        break;
    case AST_NODE_LET: {
        struct types_ty ty = {};
        struct slice_syntax_span_pair refusal;
        if (!types_scope_probe(scope, &n->let.value, view->shapes, &ty, &refusal))
            ty = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
        struct types_scope inner = types_scope_clone(scope);
        struct slice_ref_types_ty_triple_list binding = {};
        PUSH(&binding, {n->let.name, {.kind = REF_LOCAL, .local = 0}, ty});
        types_scope_push(&inner, binding);
        EXTEND(errors, analyze_check_view(n->let.body, &inner, view));
        break;
    }
    case AST_NODE_WITH_STYLE:
        EXTEND(errors, analyze_check_view(n->with_style.body, scope, view));
        break;
    case AST_NODE_SECTION:
        EXTEND(errors, analyze_check_view(n->section.body, scope, view));
        break;
    }
}

// lib.rs:547-656
bool analyze_check_handler(struct slice attr, const struct expr *value, const struct types_scope *scope,
                           struct syntax_span span, struct slice_option control, const struct view *view,
                           struct analyze_error *error) {
    struct slice name = {};
    struct expr_list args = {};
    const struct expr *target = syntax_switched_handler(attr, value).first;
    switch (target->kind) {
    case EXPR_IDENT:
        name = target->ident.name;
        break;
    case EXPR_CALL:
        name = target->call.name;
        args = target->call.args;
        break;
    // A handler chosen by a condition is one action that chooses (LLP 1156.002 D8).
    case EXPR_TERNARY: {
        struct slice message =
            format("`{}=` needs an action name or `action(args)`, not a condition: write one action "
                   "that chooses, `action pick {{ if cond {{ a() }} else {{ b() }} }}`, and `{}=pick`",
                   attr, attr);
        if (slice_is(attr, "pan"))
            message = format("{}. To turn the pan off, write `pan=(cond ? none : a)`", message);
        return analyze_err(TEXT("analyze-handler-shape"), message, span, error);
    }
    default:
        return analyze_err(TEXT("analyze-handler-shape"),
                           format("`{}=` needs an action name or `action(args)`", attr), span, error);
    }
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    bool callable = found.some && found.value.second->kind == TYPES_TY_ACTION
                    && (found.value.first.kind == REF_ACTION || found.value.first.kind == REF_PROP);
    if (!callable)
        return analyze_err(TEXT("analyze-unknown-action"), format("`{}` is not an action", name), span,
                           error);
    // A prop of bare `action` type has unknown arity; only a real action is checked.
    if (found.value.first.kind == REF_ACTION) {
        uint32_t index = found.value.first.action;
        struct types_ty_list params = {};
        if (found.value.second->action.some)
            params = found.value.second->action.value;
        size_t given = args.count;
        struct slice checked_attr = syntax_typed_event(attr, control);
        if (!payload_handler_accepts(checked_attr, given, params)) {
            struct slice_types_ty_pair_list named = {};
            if (index < view->actions->actions.count) {
                const struct ast_action *declared = &view->actions->actions.at[index];
                for (uint32_t i = 0; i < declared->params.count && i < params.count; i++)
                    PUSH(&named, {declared->params.at[i].name, params.at[i]});
            }
            struct types_ty_option_list arg_types = {};
            EACH (a, args) {
                struct types_ty ty = {};
                struct slice_syntax_span_pair refusal;
                bool ok = types_scope_probe(scope, a, view->shapes, &ty, &refusal);
                PUSH(&arg_types, {ok, ty});
            }
            return analyze_err(TEXT("analyze-handler-arity"),
                               payload_handler_arity_message(attr, control, name, args, named, arg_types),
                               span, error);
        }
        // Then optionally its `ReorderEvent` (LLP 1094 D2), which
        // `handler_accepts` holds to its type.
        if (slice_is(attr, "reorderdrop")
            && !(given + 2 <= params.count && types_ty_reorder_drop(SUBLIST(params, given, given + 2))))
            return analyze_err(
                TEXT("analyze-handler-type"),
                TEXT("`reorderdrop` supplies string and option<string>, then optionally a "
                     "`ReorderEvent`. To move all the rows that the list's `bind` selects, take their "
                     "keys as `string[]` in place of the string"),
                span, error);
        if (slice_in(attr, "pan", "panrelease", "detentrelease", "heightrelease", "transformgeometry",
                     "transformrelease")) {
            size_t take = payload_handler_arity(attr, 0).value.start;
            for (size_t i = given; i < params.count && i - given < take; i++) {
                if (params.at[i].kind != TYPES_TY_NUMBER)
                    return analyze_err(TEXT("analyze-handler-type"),
                                       format("`{}` supplies only numeric payload parameters", attr), span,
                                       error);
            }
        }
    }
    return true;
}

// lib.rs:659-687
bool analyze_check_controls(struct ast_node_list nodes, bool in_canvas, struct analyze_error *error) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            EACH (attr, node->element.attrs) {
                if (slice_is(attr->name, "action") && (!in_canvas || !slice_is(node->element.tag, "button")))
                    return analyze_err(TEXT("analyze-control-parent"),
                                       TEXT("`action` requires a button inside a canvas"), attr->span, error);
            }
            if (!analyze_check_controls(node->element.children,
                                        in_canvas || slice_is(node->element.tag, "canvas"), error))
                return false;
        } else {
            EACH (children, ast_node_child_lists(node)) {
                if (!analyze_check_controls(*children, in_canvas, error))
                    return false;
            }
        }
    }
    return true;
}
