// contract/lower/src/warnings/root_replace.rs
#include "../lower.h"

static void root_replace_empty_path_parameters(const struct types_checked *checked,
                                               struct lower_error_list *out);
static struct slice_expr_list_pair_option root_replace_link_path(struct ast_attr_list attrs);
static struct lower_error_list root_replace_open_window_activation(const struct types_checked *checked);
static struct lower_error_list root_replace_select_after_push(const struct types_checked *checked);
static void root_replace_pushed_block(struct stmt_list body, struct slice nav,
                                      struct slice_slice_option_pair_list *scope,
                                      struct lower_error_list *out);
static bool root_replace_current_top(const struct expr *router, const struct expr *location,
                                     struct slice_slice_option_pair_list scope);

// Whether the app declares a `fn` by this name.
static bool root_replace_has_fn(const struct types_checked *checked, struct slice name) {
    return slice_types_ty_list_types_ty_pair_map_has(checked->types.shapes.fns, name);
}

// Whether `span` is a place no earlier message named, which it then counts as named.
static bool root_replace_new_span(struct u32_u32_u32_triple_set *seen, struct syntax_span span) {
    return u32_u32_u32_triple_set_add(seen, (struct u32_u32_u32_triple){span.source_id, span.line, span.col});
}

// root_replace.rs:46-52
struct lower_error_list root_replace_router(const struct types_checked *checked) {
    struct lower_error_list out = root_replace(checked);
    EXTEND(&out, root_replace_select_after_push(checked));
    EXTEND(&out, root_replace_open_window_activation(checked));
    root_replace_empty_path_parameters(checked, &out);
    return out;
}

// The comparison of `visit` (a route's name, or the top's) with a route's text, in either order.
static struct slice_option root_replace_named_at(const struct expr *visit, const struct expr *value,
                                                 struct slice slot, struct slice_option entry) {
    if (visit->kind != EXPR_MEMBER || value->kind != EXPR_STR || !slice_is(visit->member.field, "name"))
        return (struct slice_option){};
    const struct expr *base = visit->member.base;
    bool current = false;
    if (base->kind == EXPR_IDENT) {
        current = entry.some && slice_equal(base->ident.name, entry.value);
    } else if (base->kind == EXPR_CALL) {
        struct expr_list args = base->call.args;
        current = slice_is(base->call.name, "top") && args.count == 1 && args.at[0].kind == EXPR_IDENT
                  && slice_equal(args.at[0].ident.name, slot);
    }
    return current ? (struct slice_option){true, value->str.text} : (struct slice_option){};
}

// Recognize a test of the top route or the current entry of a stack loop.
// root_replace.rs:55-73
struct slice_option root_replace_route_named(const struct expr *cond, struct slice slot,
                                             struct slice_option entry) {
    if (cond->kind != EXPR_BINARY || cond->binary.op != BIN_OP_EQ)
        return (struct slice_option){};
    struct slice_option named = root_replace_named_at(cond->binary.left, cond->binary.right, slot, entry);
    if (named.some)
        return named;
    return root_replace_named_at(cond->binary.right, cond->binary.left, slot, entry);
}

// What the walk of `empty_path_parameters` checks against.
struct empty_path_scan {
    struct slice slot;
    bool top_fn;
    struct slice_set empty;
    struct lower_error_list *out;
};

static void empty_path_check(struct ast_attr_list attrs, const struct empty_path_scan *scan) {
    struct slice_expr_list_pair_option link = root_replace_link_path(attrs);
    if (!link.some)
        return;
    EACH (arg, link.value.second) {
        // Named query arguments can be empty.
        if (arg->kind != EXPR_IDENT || !slice_set_has(scan->empty, arg->ident.name))
            continue;
        struct lower_error error = {
            TEXT("lower-empty-path-parameter"),
            format("`{}` starts empty. The view cannot open while `path` uses that empty segment for `{}`. "
                   "Put the link inside `if {} != \"\":`.",
                   arg->ident.name, link.value.first, arg->ident.name),
            arg->ident.span,
        };
        PUSH(scan->out, error);
    }
}

static void empty_path_visit(struct ast_node_list nodes, const struct empty_path_scan *scan) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            empty_path_check(node->element.attrs, scan);
            empty_path_visit(node->element.children, scan);
            break;
        case AST_NODE_WHEN:
            if (!scan->top_fn
                && root_replace_route_named(&node->when.cond, scan->slot, (struct slice_option){}).some) {
                empty_path_visit(node->when.then, scan);
                empty_path_visit(node->when.otherwise, scan);
            }
            break;
        // A checked view let cannot shadow a state (LLP 1223.001 D5).
        case AST_NODE_LET:
            empty_path_visit(node->let.body, scan);
            break;
        case AST_NODE_WITH_STYLE:
            empty_path_visit(node->with_style.body, scan);
            break;
        default:
            break;
        }
    }
}

// root_replace.rs:77-145
// A route can open directly with the root's initial state. Other conditions and repeated rows can
// delay the link until the state has changed.
static void root_replace_empty_path_parameters(const struct types_checked *checked,
                                               struct lower_error_list *out) {
    if (!checked->file->routes.some || !checked->file->components.count)
        return;
    const struct routes_decl *routes = &checked->file->routes.value;
    const struct ast_component *root = &checked->file->components.at[0];
    if (root_replace_has_fn(checked, TEXT("path")))
        return;
    struct slice_set empty = {};
    EACH (state, root->states) {
        const struct expr *init = &state->expr;
        while (init->kind == EXPR_TYPED)
            init = init->typed.value;
        if (init->kind == EXPR_STR && !init->str.text.length)
            slice_set_add(&empty, state->name);
    }
    if (!empty.count)
        return;
    struct empty_path_scan scan = {routes->slot, root_replace_has_fn(checked, TEXT("top")), empty, out};
    empty_path_visit(root->view, &scan);
}

// root_replace.rs:147-160
static struct slice_expr_list_pair_option root_replace_link_path(struct ast_attr_list attrs) {
    const struct ast_attr *href = nullptr;
    EACH_BACK (attr, attrs) {
        if (slice_is(attr->name, "href")) {
            href = attr;
            break;
        }
    }
    if (!href)
        return (struct slice_expr_list_pair_option){};
    const struct expr *base = &href->value;
    while (base->kind == EXPR_BINARY && base->binary.op == BIN_OP_ADD)
        base = base->binary.left;
    if (base->kind != EXPR_CALL || !slice_is(base->call.name, "path"))
        return (struct slice_expr_list_pair_option){};
    struct expr_list args = base->call.args;
    if (!args.count || args.at[0].kind != EXPR_STR)
        return (struct slice_expr_list_pair_option){};
    return (struct slice_expr_list_pair_option){true, {args.at[0].str.text, SUBLIST(args, 1, args.count)}};
}

// The `openWindow` calls that an action makes, in the order they stand, each callee walked once.
static void open_window_walk(struct stmt_list stmts, struct slice_ast_action_ref_map actions,
                             struct slice_set *visited, struct syntax_span_list *found) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_COMMAND:
            if (slice_is(stmt->command.name, "openWindow"))
                PUSH(found, stmt->command.span);
            break;
        case STMT_CALL:
            open_window_walk(stmt->call.body, actions, visited, found);
            if (slice_set_add(visited, stmt->call.action)) {
                const struct ast_action **callee = slice_ast_action_ref_map_get(actions, stmt->call.action);
                if (callee)
                    open_window_walk((*callee)->body, actions, visited, found);
            }
            break;
        case STMT_IF:
            open_window_walk(stmt->if_.then, actions, visited, found);
            open_window_walk(stmt->if_.otherwise, actions, visited, found);
            break;
        case STMT_MATCH:
            open_window_walk(stmt->match.some.second, actions, visited, found);
            open_window_walk(stmt->match.none, actions, visited, found);
            break;
        case STMT_MATCH_ARMS: {
            EACH (arm, stmt->match_arms.arms) {
                open_window_walk(arm->body, actions, visited, found);
            }
            break;
        }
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

// One action reached from a root handler: its first openWindow, unless an earlier handler named it.
static void open_window_check(struct slice_ast_action_ref_map actions, struct slice action_name,
                              struct slice label, struct u32_u32_u32_triple_set *seen,
                              struct lower_error_list *out) {
    const struct ast_action **action = slice_ast_action_ref_map_get(actions, action_name);
    if (!action)
        return;
    struct slice_set visited = {};
    slice_set_add(&visited, action_name);
    struct syntax_span_list found = {};
    open_window_walk((*action)->body, actions, &visited, &found);
    RETAIN(span, &found, root_replace_new_span(seen, *span));
    const struct syntax_span *first = FIRST(found);
    if (!first)
        return;
    struct slice calls = found.count == 1 ? (struct slice){} : format(" in {} calls", found.count);
    struct lower_error error = {
        TEXT("warn-open-window-activation"),
        format("`openWindow(...)` is called from {} (`{}`){}, outside direct user activation; "
               "browsers block popups opened asynchronously",
               label, action_name, calls),
        *first,
    };
    PUSH(out, error);
}

// `warn-open-window-activation`: `openWindow(...)` reached from a `task` timer
// or `mutation ... then` completion action runs outside user activation, where
// browsers block popups (`LLP 1212.002` D3). One for each such action, at its first call.
// root_replace.rs:165-258
static struct lower_error_list root_replace_open_window_activation(const struct types_checked *checked) {
    struct lower_error_list out = {};
    if (!checked->file->routes.some)
        return out;
    const struct ast_component *root = &checked->expanded.root;
    struct slice_ast_action_ref_map actions = {};
    EACH (action, root->actions) {
        if (!slice_ast_action_ref_map_has(actions, action->name))
            slice_ast_action_ref_map_put(&actions, action->name, action);
    }
    struct u32_u32_u32_triple_set seen = {};
    EACH (t, root->tasks) {
        open_window_check(actions, t->timer.second, TEXT("a timer task"), &seen, &out);
    }
    EACH (m, root->mutations) {
        if (m->failed.some)
            open_window_check(actions, m->failed.value.first, TEXT("a mutation failure handler"), &seen,
                              &out);
    }
    EACH (m, root->mutations) {
        if (m->then.some)
            open_window_check(actions, m->then.value.first, TEXT("a `mutation ... then` completion"), &seen,
                              &out);
    }
    return out;
}

// root_replace.rs:260-310
struct lower_error_list root_replace(const struct types_checked *checked) {
    if (!checked->file->routes.some || !checked->types.shapes.routes.some)
        return (struct lower_error_list){};
    const struct routes_decl *decl = &checked->file->routes.value;
    const struct route_table *table = &checked->types.shapes.routes.value;
    if (root_replace_has_fn(checked, TEXT("replace")) || root_replace_has_fn(checked, TEXT("back"))
        || root_replace_has_fn(checked, TEXT("path")) || root_replace_has_fn(checked, TEXT("stack"))
        || root_replace_has_fn(checked, TEXT("top")))
        return (struct lower_error_list){};
    struct route_destination_list chain = route_table_chain(table, TEXT("/"));
    if (chain.count != 1)
        return (struct lower_error_list){};
    const struct ast_component *root = &checked->expanded.root;
    struct slice_ast_action_ref_map actions = {};
    EACH (action, root->actions) {
        if (!slice_ast_action_ref_map_has(actions, action->name))
            slice_ast_action_ref_map_put(&actions, action->name, action);
    }
    struct root_replace_app app = {
        .root = root,
        .actions = actions,
        .slot = decl->slot,
        .table = table,
        .launched = chain.at[0].name,
    };
    struct ast_attr_list_ast_node_list_pair_option navigation = root_replace_app_navigation_root(&app);
    if (!navigation.some)
        return (struct lower_error_list){};
    if (!root_replace_app_still_at_launch(&app, navigation.value.first))
        return (struct lower_error_list){};
    struct expr_ref_list presses = {};
    root_replace_app_routes(&app, navigation.value.second, &presses);
    struct lower_error_list out = {};
    struct u32_u32_u32_triple_set seen = {};
    EACH (handler, presses) {
        struct slice_syntax_span_pair_option refused = root_replace_app_refused(&app, *handler);
        if (refused.some && root_replace_new_span(&seen, refused.value.second)) {
            struct lower_error error = {
                TEXT("lower-replace-root"),
                root_replace_app_message(&app, refused.value.first),
                refused.value.second,
            };
            PUSH(&out, error);
        }
    }
    return out;
}

// `lower-select-after-push`: `select` of a router a `go` or `push` of the same action
// made, directly or through a `let`. By LLP 1038 §3's verb table, `push` adds the visit to
// the selected tab's stack, whatever tab declares its route, and so does `go` unless the
// location is on the selected stack (it pops to it) or another tab's top (it selects that
// tab). A `select` after either is wrong both ways: on a push the visit waits on the tab
// left, a deep link into another tab that opens nothing; where `go` selected the named
// tab, selecting it again pops it to its root. It warns only where the router is surely
// pushed: a choice only when every arm is, a name only while no nearer binder hides the
// `let`.
// root_replace.rs:321-347
static struct lower_error_list root_replace_select_after_push(const struct types_checked *checked) {
    struct lower_error_list out = {};
    if (!checked->file->routes.some)
        return out;
    const struct routes_decl *decl = &checked->file->routes.value;
    // A `fn` of the app's by one of these names is called in the router's place.
    if (root_replace_has_fn(checked, TEXT("go")) || root_replace_has_fn(checked, TEXT("push"))
        || root_replace_has_fn(checked, TEXT("select")))
        return out;
    EACH (action, checked->expanded.root.actions) {
        struct slice_slice_option_pair_list scope = {};
        EACH (p, action->params) {
            PUSH(&scope, {p->name, {}});
        }
        // A same-top no-op needs the builtin, not an app function named `top`.
        if (root_replace_has_fn(checked, TEXT("top")))
            PUSH(&scope, {TEXT("top"), {}});
        root_replace_pushed_block(action->body, decl->slot, &scope, &out);
    }
    return out;
}

// A block's statements, its `let`s and `case some(…)` binders scoped to it.
// root_replace.rs:354-417
static void root_replace_pushed_block(struct stmt_list body, struct slice nav,
                                      struct slice_slice_option_pair_list *scope,
                                      struct lower_error_list *out) {
    uint32_t depth = scope->count;
    EACH (s, body) {
        switch (s->kind) {
        case STMT_LET: {
            root_replace_selects(&s->let.expr, nav, scope, out);
            struct slice_option verb = root_replace_pushes(&s->let.expr, *scope);
            PUSH(scope, {s->let.name, verb});
            break;
        }
        case STMT_ASSIGN:
            root_replace_selects(&s->assign.expr, nav, scope, out);
            break;
        case STMT_COMMAND:
        case STMT_SEND: {
            struct expr_list args = s->kind == STMT_COMMAND ? s->command.args : s->send.args;
            EACH (a, args) {
                root_replace_selects(a, nav, scope, out);
            }
            const struct expr *key = stmt_send_key(s);
            if (key)
                root_replace_selects(key, nav, scope, out);
            break;
        }
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_CALL:
            root_replace_pushed_block(s->call.body, nav, scope, out);
            break;
        case STMT_IF:
            root_replace_selects(&s->if_.cond, nav, scope, out);
            root_replace_pushed_block(s->if_.then, nav, scope, out);
            root_replace_pushed_block(s->if_.otherwise, nav, scope, out);
            break;
        case STMT_MATCH:
            root_replace_selects(&s->match.subject, nav, scope, out);
            PUSH(scope, {s->match.some.first, {}});
            root_replace_pushed_block(s->match.some.second, nav, scope, out);
            (void)POP(scope);
            root_replace_pushed_block(s->match.none, nav, scope, out);
            break;
        case STMT_MATCH_ARMS: {
            root_replace_selects(&s->match_arms.subject, nav, scope, out);
            const struct outcome_subject *outcome = s->match_arms.outcome;
            if (outcome && outcome->gate)
                root_replace_selects(outcome->gate, nav, scope, out);
            EACH (arm, s->match_arms.arms) {
                uint32_t mark = scope->count;
                EACH (b, match_pattern_bindings(&arm->pattern)) {
                    if (!slice_is(*b, "_"))
                        PUSH(scope, {*b, {}});
                }
                root_replace_pushed_block(arm->body, nav, scope, out);
                scope->count = mark;
            }
            break;
        }
        }
    }
    scope->count = depth;
}

// The verb, `go` or `push`, that surely made a router value: a choice's
// only when every arm's is.
// root_replace.rs:421-431
struct slice_option root_replace_pushes(const struct expr *e, struct slice_slice_option_pair_list scope) {
    switch (e->kind) {
    case EXPR_CALL: {
        struct expr_list args = e->call.args;
        if (!slice_is(e->call.name, "go") && !slice_is(e->call.name, "push"))
            return (struct slice_option){};
        if (args.count == 2 && root_replace_current_top(&args.at[0], &args.at[1], scope))
            return root_replace_pushes(&args.at[0], scope);
        return (struct slice_option){true, e->call.name};
    }
    case EXPR_IDENT:
        EACH_BACK (p, scope) {
            if (slice_equal(p->first, e->ident.name))
                return p->second;
        }
        return (struct slice_option){};
    case EXPR_TERNARY: {
        struct slice_option no = root_replace_pushes(e->ternary.no, scope);
        struct slice_option yes = root_replace_pushes(e->ternary.yes, scope);
        return no.some ? yes : (struct slice_option){};
    }
    default:
        return (struct slice_option){};
    }
}

// root_replace.rs:433-444
static bool root_replace_current_top(const struct expr *router, const struct expr *location,
                                     struct slice_slice_option_pair_list scope) {
    if (router->kind != EXPR_IDENT || location->kind != EXPR_MEMBER
        || location->member.base->kind != EXPR_CALL)
        return false;
    const struct expr *base = location->member.base;
    if (!slice_is(location->member.field, "url") || !slice_is(base->call.name, "top"))
        return false;
    EACH (p, scope) {
        if (slice_is(p->first, "top"))
            return false;
    }
    struct expr_list args = base->call.args;
    return args.count == 1 && args.at[0].kind == EXPR_IDENT
           && slice_equal(args.at[0].ident.name, router->ident.name);
}

// Each `select` in `e` of a router a `go` or `push` made.
// root_replace.rs:447-489
void root_replace_selects(const struct expr *e, struct slice nav, struct slice_slice_option_pair_list *scope,
                          struct lower_error_list *out) {
    if (e->kind == EXPR_CALL && slice_is(e->call.name, "select")) {
        struct expr_list args = e->call.args;
        if (args.count == 2) {
            const struct expr *router = &args.at[0];
            const struct expr *tab = &args.at[1];
            struct slice_option verb = root_replace_pushes(router, *scope);
            if (verb.some) {
                struct slice tab_text = tab->kind == EXPR_STR ? format("\"{}\"", tab->str.text) : TEXT("tab");
                struct slice why =
                    slice_is(verb.value, "go")
                        ? format("where `go` pushes, it pushes onto the selected tab's stack, whatever tab "
                                 "declares "
                                 "the route, so the visit stays on the tab being left; where the location is "
                                 "already "
                                 "{}'s top, `go` selects {} itself and this `select` pops it to its root",
                                 tab_text, tab_text)
                        : format("`{}` adds its visit to the selected tab's stack, whatever tab declares the "
                                 "route, "
                                 "so the visit stays on the tab being left",
                                 verb.value);
                struct lower_error error = {
                    TEXT("lower-select-after-push"),
                    format(
                        "this `select` does not land the visit on {}: {}. To open a location on its route's "
                        "declared tab, write `open({}, url)`, which puts the route's declared chain in place "
                        "of "
                        "that tab's stack (docs/recipes/tabs.md)",
                        tab_text, why, nav),
                    e->call.span,
                };
                PUSH(out, error);
            }
        }
    } else if (e->kind == EXPR_LET) {
        // A `let` of a push names the push.
        root_replace_selects(e->let.value, nav, scope, out);
        struct slice_option verb = root_replace_pushes(e->let.value, *scope);
        PUSH(scope, {e->let.name, verb});
        root_replace_selects(e->let.body, nav, scope, out);
        (void)POP(scope);
        return;
    }
    // Another binder hides an outer name of its own for its body.
    EACH (operand, expr_scoped_operands(e)) {
        uint32_t depth = scope->count;
        EACH (name, operand->second.names) {
            PUSH(scope, {*name, {}});
        }
        if (operand->second.index.some)
            PUSH(scope, {operand->second.index.value, {}});
        root_replace_selects(operand->first, nav, scope, out);
        scope->count = depth;
    }
}
