// contract/syntax/src/inline/routes.rs
#include "../syntax.h"

static bool routes_waits_for_resource(const struct ast_file *file, const struct route_decl *row);
static struct expr routes_open_page_waits(const struct routes_decl *routes);
static bool routes_reads_route_hold(const struct ast_node *node);
static bool routes_has_outlet(struct ast_node_list nodes);
static bool routes_rewrite_nodes(struct ast_node_list *nodes, const struct ast_file *file,
                                 const struct routes_decl *routes);
static struct ast_node_list routes_build_outlet(const struct ast_file *file, const struct routes_decl *routes,
                                                struct syntax_span span);

// routes.rs:29-41
const struct routes_decl *routes_declared_router(const struct ast_file *file) {
    if (!file->routes.some)
        return nullptr;
    const struct routes_decl *routes = &file->routes.value;
    EACH (f, routes->fields)
        if (slice_is(f->name, "shell") || (slice_is(f->name, "back") && f->value.kind == EXPR_STR))
            return routes;
    EACH (row, routes->rows) {
        if (row->component.some || row->presentation.some)
            return routes;
        EACH (f, row->fields)
            if (slice_is(f->name, "scroll"))
                return routes;
    }
    return nullptr;
}

// routes.rs:44-52
bool routes_is_stack_list(const struct expr *list, struct slice slot) {
    if (list->kind == EXPR_CALL)
        return slice_is(list->call.name, "stack") && list->call.args.count == 1
               && list->call.args.at[0].kind == EXPR_IDENT
               && slice_equal(list->call.args.at[0].ident.name, slot);
    return list->kind == EXPR_MEMBER && slice_is(list->member.field, "stack");
}

// routes.rs:55-167
void routes_collect_expr_idents(const struct expr *expr, struct slice_set *bound, struct slice_set *out) {
    switch (expr->kind) {
    case EXPR_IDENT:
        if (!slice_set_has(*bound, expr->ident.name))
            slice_set_add(out, expr->ident.name);
        break;
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
        break;
    case EXPR_TEMPLATE:
        EACH (part, expr->template.parts)
            if (part->kind == TEMPLATE_PART_EXPR)
                routes_collect_expr_idents(&part->expr, bound, out);
        break;
    case EXPR_LIST:
        EACH (item, expr->list.items)
            routes_collect_expr_idents(item, bound, out);
        break;
    case EXPR_TYPED:
        routes_collect_expr_idents(expr->typed.value, bound, out);
        break;
    case EXPR_SOME:
        routes_collect_expr_idents(expr->some.value, bound, out);
        break;
    case EXPR_UNARY:
        routes_collect_expr_idents(expr->unary.operand, bound, out);
        break;
    case EXPR_MEMBER:
        routes_collect_expr_idents(expr->member.base, bound, out);
        break;
    case EXPR_NAMED_ARG:
        routes_collect_expr_idents(expr->named_arg.value, bound, out);
        break;
    case EXPR_OUTCOME_IS:
        routes_collect_expr_idents(expr->outcome_is.subject, bound, out);
        break;
    case EXPR_PARSE_ID:
        routes_collect_expr_idents(expr->parse_id.expr, bound, out);
        break;
    case EXPR_BINARY:
        routes_collect_expr_idents(expr->binary.left, bound, out);
        routes_collect_expr_idents(expr->binary.right, bound, out);
        break;
    case EXPR_TERNARY:
        routes_collect_expr_idents(expr->ternary.condition, bound, out);
        routes_collect_expr_idents(expr->ternary.yes, bound, out);
        routes_collect_expr_idents(expr->ternary.no, bound, out);
        break;
    case EXPR_CALL:
        EACH (arg, expr->call.args)
            routes_collect_expr_idents(arg, bound, out);
        break;
    case EXPR_ENUM_VARIANT:
        EACH (arg, expr->enum_variant.args)
            routes_collect_expr_idents(arg, bound, out);
        break;
    case EXPR_RECORD_UPDATE:
        routes_collect_expr_idents(expr->record_update.base, bound, out);
        EACH (field, expr->record_update.fields)
            routes_collect_expr_idents(field, bound, out);
        break;
    case EXPR_LET: {
        routes_collect_expr_idents(expr->let.value, bound, out);
        bool inserted = slice_set_add(bound, expr->let.name);
        routes_collect_expr_idents(expr->let.body, bound, out);
        if (inserted)
            slice_set_remove(bound, expr->let.name);
        break;
    }
    case EXPR_MATCH: {
        routes_collect_expr_idents(expr->match.subject, bound, out);
        bool inserted = slice_set_add(bound, expr->match.var);
        routes_collect_expr_idents(expr->match.some, bound, out);
        if (inserted)
            slice_set_remove(bound, expr->match.var);
        routes_collect_expr_idents(expr->match.none, bound, out);
        break;
    }
    case EXPR_ENUM_MATCH:
        routes_collect_expr_idents(expr->enum_match.subject, bound, out);
        if (expr->enum_match.outcome && expr->enum_match.outcome->gate)
            routes_collect_expr_idents(expr->enum_match.outcome->gate, bound, out);
        EACH (arm, expr->enum_match.arms) {
            struct slice_list added = {};
            EACH (name, match_pattern_bindings(&arm->pattern))
                if (slice_set_add(bound, *name))
                    PUSH(&added, *name);
            routes_collect_expr_idents(&arm->body, bound, out);
            EACH (name, added)
                slice_set_remove(bound, *name);
        }
        break;
    case EXPR_ARROW: {
        struct slice_list added = {};
        EACH (param, expr->arrow.params)
            if (slice_set_add(bound, *param))
                PUSH(&added, *param);
        routes_collect_expr_idents(expr->arrow.body, bound, out);
        EACH (param, added)
            slice_set_remove(bound, *param);
        break;
    }
    }
}

// routes.rs:169-184
struct slice_list routes_guard_root_resources(const struct ast_file *file, const struct expr *cond) {
    if (!file->components.count)
        return (struct slice_list){};
    const struct ast_component *root = &file->components.at[0];
    if (!root->resources.count)
        return (struct slice_list){};
    struct slice_set names = refused_names_read(file, cond);
    struct slice_list found = {};
    EACH (resource, root->resources)
        if (slice_set_has(names, resource->name))
            PUSH(&found, resource->name);
    SORT(&found, slice_order);
    return found;
}

// routes.rs:187-190
bool routes_has_settled_route_guards(const struct ast_file *file) {
    if (!file->routes.some)
        return false;
    EACH (row, file->routes.value.rows)
        if (routes_waits_for_resource(file, row))
            return true;
    return false;
}

// routes.rs:192-195
static bool routes_waits_for_resource(const struct ast_file *file, const struct route_decl *row) {
    return row->guard.some && routes_guard_root_resources(file, &row->guard.value.condition).count > 0;
}

// routes.rs:199-211
// While a guard waits and the open page has one, its own or that of a route around it. The guard
// that waits can be that of a page below, and the guards of the pages above it are not asked
// until then.
static struct expr routes_open_page_waits(const struct routes_decl *routes) {
    struct syntax_span span = routes->span;
    struct expr *open = nullptr;
    EACH (row, routes->rows) {
        if (!refused_guards_around(routes, row).count)
            continue;
        struct expr *top = BOX(routes_top_is(routes, row->name, span));
        open = open ? BOX((struct expr){EXPR_BINARY, .binary = {BIN_OP_OR, open, top, span}}) : top;
    }
    struct expr hold = {EXPR_IDENT, .ident = {ROUTE_HOLD_SLOT, span}};
    if (!open)
        return hold;
    return (struct expr){EXPR_BINARY, .binary = {BIN_OP_AND, BOX(hold), open, span}};
}

// routes.rs:214-227
struct expr routes_top_is(const struct routes_decl *routes, struct slice name, struct syntax_span span) {
    struct expr slot = {EXPR_IDENT, .ident = {routes->slot, span}};
    struct expr top = {EXPR_CALL, .call = {TEXT("top"), LIST_OF(struct expr_list, slot), span}};
    struct expr current = {EXPR_MEMBER, .member = {BOX(top), TEXT("name"), span}};
    struct expr text = {EXPR_STR, .str = {name, span}};
    return (struct expr){EXPR_BINARY, .binary = {BIN_OP_EQ, BOX(current), BOX(text), span}};
}

// routes.rs:229-235
struct expr routes_not_route_hold(struct syntax_span span) {
    struct expr hold = {EXPR_IDENT, .ident = {ROUTE_HOLD_SLOT, span}};
    return (struct expr){EXPR_UNARY, .unary = {UN_OP_NOT, BOX(hold), span}};
}

// routes.rs:240-279
struct ast_node_list_option routes_expand_outlets(const struct ast_file *file, struct ast_node_list view) {
    if (!file->routes.some)
        return (struct ast_node_list_option){};
    const struct routes_decl *routes = &file->routes.value;
    bool outlet = routes_has_outlet(view);
    if (!outlet) {
        if (!routes_has_settled_route_guards(file))
            return (struct ast_node_list_option){};
        EACH (node, ast_node_walk(view))
            if (routes_reads_route_hold(*node))
                return (struct ast_node_list_option){};
    }
    struct ast_node_list out = ast_node_list_clone(view);
    if (outlet) {
        if (!routes_rewrite_nodes(&out, file, routes))
            return (struct ast_node_list_option){};
        return (struct ast_node_list_option){true, out};
    }
    struct ast_node held = routes_build_pending_outlet_node(routes, routes->span);
    if (held.kind != AST_NODE_WHEN)
        return (struct ast_node_list_option){};
    held.when.cond = routes_open_page_waits(routes);
    if (out.count == 1 && out.at[0].kind == AST_NODE_ELEMENT && out.at[0].element.children.count) {
        // The root of a view is an element, so the condition goes inside it.
        struct ast_node_list *children = &out.at[0].element.children;
        held.when.otherwise = TAKE(children);
        PUSH(children, held);
    } else if (out.count == 1 && (out.at[0].kind == AST_NODE_ELEMENT || out.at[0].kind == AST_NODE_USE)) {
        struct ast_node *root = &out.at[0];
        struct syntax_span span = ast_node_span(root);
        held.when.otherwise = LIST_OF(struct ast_node_list, ast_node_clone(root));
        *root =
            (struct ast_node){AST_NODE_ELEMENT, .element = {.tag = TEXT("column"),
                                                            .children = LIST_OF(struct ast_node_list, held),
                                                            .span = span}};
    } else {
        return (struct ast_node_list_option){};
    }
    return (struct ast_node_list_option){true, out};
}

// routes.rs:281-290
static bool routes_reads_route_hold(const struct ast_node *node) {
    if (node->kind != AST_NODE_WHEN)
        return false;
    const struct expr *first = &node->when.cond;
    if (first->kind == EXPR_BINARY && first->binary.op == BIN_OP_AND)
        first = first->binary.left;
    return first->kind == EXPR_IDENT && slice_equal(first->ident.name, ROUTE_HOLD_SLOT);
}

// routes.rs:292-297
static bool routes_has_outlet(struct ast_node_list nodes) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            if (slice_is(node->element.tag, "outlet") || routes_has_outlet(node->element.children))
                return true;
        } else {
            EACH (kids, ast_node_child_lists(node))
                if (routes_has_outlet(*kids))
                    return true;
        }
    }
    return false;
}

// routes.rs:299-347
static bool routes_rewrite_nodes(struct ast_node_list *nodes, const struct ast_file *file,
                                 const struct routes_decl *routes) {
    bool changed = false;
    for (uint32_t i = 0; i < nodes->count;) {
        struct ast_node *node = &nodes->at[i];
        if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "outlet")) {
            struct syntax_span span = node->element.span;
            struct ast_node_list replacement = routes_build_outlet(file, routes, span);
            REMOVE(nodes, i, 1);
            for (uint32_t k = 0; k < replacement.count; k++)
                INSERT(nodes, i + k, replacement.at[k]);
            i += replacement.count;
            changed = true;
            continue;
        }
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            changed |= routes_rewrite_nodes(&node->element.children, file, routes);
            break;
        case AST_NODE_USE:
            changed |= routes_rewrite_nodes(&node->use.children, file, routes);
            break;
        case AST_NODE_WHEN:
            changed |= routes_rewrite_nodes(&node->when.then, file, routes);
            changed |= routes_rewrite_nodes(&node->when.otherwise, file, routes);
            break;
        case AST_NODE_EACH:
            changed |= routes_rewrite_nodes(&node->each.body, file, routes);
            break;
        case AST_NODE_MATCH:
            changed |= routes_rewrite_nodes(&node->match.some.second, file, routes);
            changed |= routes_rewrite_nodes(&node->match.none, file, routes);
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms)
                changed |= routes_rewrite_nodes(&arm->body, file, routes);
            break;
        case AST_NODE_LET:
            changed |= routes_rewrite_nodes(&node->let.body, file, routes);
            break;
        case AST_NODE_WITH_STYLE:
            changed |= routes_rewrite_nodes(&node->with_style.body, file, routes);
            break;
        case AST_NODE_SECTION:
            changed |= routes_rewrite_nodes(&node->section.body, file, routes);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
        i++;
    }
    return changed;
}

// routes.rs:349-358
struct expr routes_stack_key_expr(const struct ast_file *_file, const struct routes_decl *_routes,
                                  struct syntax_span span) {
    (void)_file;
    (void)_routes;
    // @ref LLP 1209 D1/D2 — `replace` natively mints a fresh `VisitId` (`@e.id`)
    // when route, path parameter, or identity query changes, so `@e.id` alone is
    // the single screen-owner key with zero param-concatenation workaround.
    struct expr entry = {EXPR_IDENT, .ident = {ROUTE_ENTRY_VAR, span}};
    return (struct expr){EXPR_MEMBER, .member = {BOX(entry), TEXT("id"), span}};
}

// routes.rs:360-373
static struct ast_node_list routes_build_outlet(const struct ast_file *file, const struct routes_decl *routes,
                                                struct syntax_span span) {
    struct ast_node_list inner = routes_build_outlet_inner(file, routes, span);
    EACH (field, routes->fields)
        if (slice_is(field->name, "shell")) {
            if (field->value.kind == EXPR_IDENT) {
                struct ast_node use = {
                    AST_NODE_USE, .use = {.name = field->value.ident.name, .children = inner, .span = span}};
                return LIST_OF(struct ast_node_list, use);
            }
            break;
        }
    return inner;
}
