// contract/syntax/src/inline/routes.rs
#include "../syntax.h"

static void routes_normalize_tab_panels(struct routes_decl *routes, struct ast_node_list *nodes,
                                        struct slice_option tab);
static void routes_normalize_stacks(struct routes_decl *routes, struct ast_node_list *nodes,
                                    struct slice_option tab, bool allow_split);
static void routes_normalize_arms(struct routes_decl *routes, struct slice var, struct ast_node_list *body,
                                  bool allow_split);
static bool routes_member_of(const struct expr *expr, struct slice object, struct slice name);
static struct size_option routes_keyed_split(struct ast_attr_list attrs, struct slice entry);
static bool routes_keyed_pane(struct ast_attr_list attrs, struct slice entry);
static struct slice_slice_pair_option routes_entry_route(const struct expr *inner);

// The index of the first attribute called `name`, or the count when there is none.
static uint32_t routes_attr_index(struct ast_attr_list attrs, struct slice name) {
    uint32_t i = 0;
    while (i < attrs.count && !slice_equal(attrs.at[i].name, name))
        i++;
    return i;
}

static bool routes_has_attr(struct ast_attr_list attrs, struct slice name) {
    return routes_attr_index(attrs, name) < attrs.count;
}

// Whether an attribute called `name` is written as the literal text `text`.
static bool routes_has_str_attr(struct ast_attr_list attrs, struct slice name, const char *text) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name) && attr->value.kind == EXPR_STR
            && slice_is(attr->value.str.text, text))
            return true;
    return false;
}

// Rust `Binds::contains`: a name bound by the names or by the position.
static bool routes_binds_has(struct binds binds, struct slice name) {
    return slice_list_has(binds.names, name) || (binds.index.some && slice_equal(binds.index.value, name));
}

static bool routes_is_child(const struct route_decl *row, size_t index) {
    return row->mount.some && row->parent.some && row->parent.value == index;
}

static struct expr routes_member(struct expr base, struct slice field, struct syntax_span span) {
    return (struct expr){EXPR_MEMBER, .member = {BOX(base), field, span}};
}

// The loop variable of an expanded `outlet`, as an expression.
static struct expr routes_entry(struct syntax_span span) {
    return (struct expr){EXPR_IDENT, .ident = {ROUTE_ENTRY_VAR, span}};
}

static struct expr routes_entry_field(struct slice field, struct syntax_span span) {
    return routes_member(routes_entry(span), field, span);
}

// `path("<child>", args…)`, with the arguments copied.
static struct expr routes_child_path(struct slice child, struct expr_list args, struct syntax_span span) {
    struct expr_list prefix = {};
    PUSH(&prefix, ((struct expr){EXPR_STR, .str = {child, span}}));
    struct expr_list copy = expr_list_clone(args);
    EXTEND(&prefix, copy);
    return (struct expr){EXPR_CALL, .call = {TEXT("path"), prefix, span}};
}

// The name and entry variable of `<var>.name == "<route>"`.
static struct slice_slice_pair_option routes_name_check(const struct expr *base, struct slice field,
                                                        struct slice name) {
    if (slice_is(field, "name") && base->kind == EXPR_IDENT)
        return (struct slice_slice_pair_option){true, {name, base->ident.name}};
    return (struct slice_slice_pair_option){};
}

// The child name as written in a relative `path()` call.
// routes.rs:798-803
struct slice_option routes_relative_path(struct expr_list args) {
    if (!args.count || args.at[0].kind != EXPR_STR || !slice_starts(args.at[0].str.text, TEXT("./")))
        return (struct slice_option){};
    return (struct slice_option){true, args.at[0].str.text};
}

// routes.rs:807-860
void routes_bind_child_paths(const struct routes_decl *routes, size_t index, struct slice entry,
                             uint32_t instance, struct slice_expr_map *view,
                             struct slice_expr_pair_list *actions,
                             struct syntax_ast_param_expr_slice_triple_list *captures) {
    const struct route_decl *row = &routes->rows.at[index];
    bool has_child = false;
    EACH (r, routes->rows)
        has_child |= routes_is_child(r, index);
    if (!has_child)
        return;
    struct syntax_span span = row->span;
    struct expr entry_ident = {EXPR_IDENT, .ident = {entry, span}};
    struct expr params = routes_member(entry_ident, TEXT("params"), span);
    struct expr_list values = {};
    struct expr_list held = {};
    struct slice_list pieces = slice_split(row->pattern, TEXT("/"));
    EACH (piece, pieces) {
        struct slice name;
        if (!slice_strip_prefix(*piece, TEXT(":"), &name))
            continue;
        struct route_param_option param = route_decl_param(row, name);
        if (!param.some)
            UNREACHABLE("path capture");
        enum route_param_kind_ast_kind kind = param.value.kind->kind;
        struct slice carrier = TEXT("string");
        if (kind == ROUTE_PARAM_KIND_AST_SAFE_INT || kind == ROUTE_PARAM_KIND_AST_SAFE_UINT)
            carrier = TEXT("number");
        else if (kind == ROUTE_PARAM_KIND_AST_BOOL)
            carrier = TEXT("bool");
        struct type_expr ty = {TYPE_EXPR_NAMED, .named = {carrier, span}};
        struct expr raw = routes_member(expr_clone(&params), name, span);
        struct expr value = routes_decode_typed_route_value(raw, param.value, &ty, span);
        struct slice hidden = format("@capture:{}:path:{}", instance, name);
        struct syntax_ast_param binding = {hidden, {true, ty}, span};
        PUSH(captures,
             ((struct syntax_ast_param_expr_slice_triple){binding, expr_clone(&value), (struct slice){}}));
        PUSH(&values, value);
        PUSH(&held, ((struct expr){EXPR_IDENT, .ident = {hidden, span}}));
    }
    EACH (child, routes->rows) {
        if (!routes_is_child(child, index))
            continue;
        struct slice last = child->name;
        struct slice after;
        if (slice_rsplit_once(child->name, TEXT("."), nullptr, &after))
            last = after;
        struct slice key = format("./{}", last);
        slice_expr_map_put(view, key, routes_child_path(child->name, values, span));
        PUSH(actions, ((struct slice_expr_pair){key, routes_child_path(child->name, held, span)}));
    }
}

// routes.rs:862-908
struct ast_attr_list routes_route_component_args(const struct ast_file *file, const struct route_decl *row,
                                                 struct slice comp_name) {
    struct syntax_span span = row->span;
    const struct ast_component *comp = nullptr;
    EACH (c, file->components)
        if (slice_equal(c->name, comp_name)) {
            comp = c;
            break;
        }
    if (!comp)
        return (struct ast_attr_list){};
    struct ast_attr_list args = {};
    EACH (prop, comp->props) {
        struct route_param_option param = route_decl_param(row, prop->name);
        struct expr value;
        if (param.some) {
            struct expr raw;
            if (param.value.is_query)
                raw = (struct expr){EXPR_CALL,
                                    .call = {TEXT("searchParam"),
                                             LIST_OF(struct expr_list, routes_entry(span),
                                                     (struct expr){EXPR_STR, .str = {prop->name, span}}),
                                             span}};
            else
                raw = routes_member(routes_entry_field(TEXT("params"), span), prop->name, span);
            struct type_expr *prop_ty = prop->ty.some ? &prop->ty.value : nullptr;
            value = routes_decode_typed_route_value(raw, param.value, prop_ty, span);
        } else if (slice_is(prop->name, "url")) {
            value = routes_entry_field(TEXT("url"), span);
        } else if (slice_is(prop->name, "entry")) {
            value = routes_entry(span);
        } else if (slice_is(prop->name, "visitId")) {
            struct template_part id = {TEMPLATE_PART_EXPR, .expr = routes_entry_field(TEXT("id"), span)};
            value = (struct expr){EXPR_TEMPLATE, .template = {LIST_OF(struct template_part_list, id), span}};
        } else {
            continue;
        }
        // Apply the ID type only after decoding the carrier and its default.
        if (prop->ty.some && prop->ty.value.kind == TYPE_EXPR_ID) {
            struct type_expr id_ty = prop->ty.value;
            value = (struct expr){EXPR_PARSE_ID,
                                  .parse_id = {id_ty.id.entity, id_ty.id.carrier, BOX(value), span}};
        }
        PUSH(&args, ((struct ast_attr){prop->name, value, span, false}));
    }
    return args;
}

// routes.rs:912-933
void routes_normalize_stack_splits(struct ast_file *file) {
    if (!file->routes.some || !file->components.count)
        return;
    struct routes_decl *routes = &file->routes.value;
    struct ast_component *root = &file->components.at[0];
    if (root->view.count != 1 || root->view.at[0].kind != AST_NODE_ELEMENT)
        return;
    struct ast_node *node = &root->view.at[0];
    if (!routes_has_attr(node->element.attrs, TEXT("navigationKey")))
        return;
    bool allow_split =
        slice_is(node->element.tag, "main") && routes_has_attr(node->element.attrs, TEXT("navigationBack"));
    routes_normalize_stacks(routes, &node->element.children, (struct slice_option){}, allow_split);
    bool any_tab = false;
    EACH (r, routes->rows)
        any_tab |= r->tab;
    if (any_tab)
        routes_normalize_tab_panels(routes, &node->element.children, (struct slice_option){});
}

// Only a tab from this router can supply a panel's stack. Stop at a
// keyed screen so its local tabs cannot declare a route presentation.
// routes.rs:937-965
static void routes_normalize_tab_panels(struct routes_decl *routes, struct ast_node_list *nodes,
                                        struct slice_option tab) {
    for (uint32_t i = 0; i < nodes->count; i++) {
        struct ast_node *node = &nodes->at[i];
        if (node->kind == AST_NODE_USE)
            continue;
        if (node->kind == AST_NODE_EACH && routes_member_of(&node->each.list, routes->slot, TEXT("tabs"))) {
            routes_normalize_tab_panels(routes, &node->each.body,
                                        (struct slice_option){true, node->each.var});
            continue;
        }
        if (node->kind == AST_NODE_ELEMENT) {
            if (routes_has_attr(node->element.attrs, TEXT("navigationKey")))
                continue;
            if (tab.some && routes_has_str_attr(node->element.attrs, TEXT("role"), "tabpanel")) {
                routes_normalize_stacks(routes, &node->element.children, tab, false);
                continue;
            }
        }
        struct ast_node_list_mut_binds_pair_list scopes = ast_node_scoped_child_lists_mut(node);
        EACH (scope, scopes) {
            bool bound = routes_binds_has(scope->second, routes->slot)
                         || (tab.some && routes_binds_has(scope->second, tab.value));
            if (!bound)
                routes_normalize_tab_panels(routes, scope->first, tab);
        }
    }
}

// routes.rs:967-992
static void routes_normalize_stacks(struct routes_decl *routes, struct ast_node_list *nodes,
                                    struct slice_option tab, bool allow_split) {
    EACH (node, *nodes) {
        if (node->kind != AST_NODE_EACH)
            continue;
        bool stack;
        if (tab.some)
            stack = routes_member_of(&node->each.list, tab.value, TEXT("stack"));
        else
            stack = node->each.list.kind == EXPR_CALL && routes_is_stack_list(&node->each.list, routes->slot);
        if (stack && routes_member_of(&node->each.key, node->each.var, TEXT("id")))
            routes_normalize_arms(routes, node->each.var, &node->each.body, allow_split);
    }
}

// routes.rs:994-1064
static void routes_normalize_arms(struct routes_decl *routes, struct slice var, struct ast_node_list *body,
                                  bool allow_split) {
    for (uint32_t i = 0; i < body->count; i++) {
        // Each `elif` is the sole node of the preceding else arm.
        for (struct ast_node *branch = &body->at[i]; branch && branch->kind == AST_NODE_WHEN;) {
            struct ast_node *when = branch;
            branch = when->when.otherwise.count == 1 ? &when->when.otherwise.at[0] : nullptr;
            struct slice_slice_pair_option found = routes_entry_route(&when->when.cond);
            if (!found.some || !slice_equal(found.value.second, var))
                continue;
            struct slice name = found.value.first;
            struct route_decl *route = nullptr;
            EACH (r, routes->rows)
                if (slice_equal(r->name, name)) {
                    route = r;
                    break;
                }
            if (!route)
                continue;
            if (!route->parent.some) {
                if (!allow_split)
                    continue;
                if (when->when.then.count == 1 && when->when.then.at[0].kind == AST_NODE_ELEMENT) {
                    struct ast_attr_list *attrs = &when->when.then.at[0].element.attrs;
                    struct size_option split = routes_keyed_split(*attrs, var);
                    if (split.some) {
                        route->split = true;
                        REMOVE(attrs, split.value, 1);
                    }
                }
                continue;
            }
            // An item lookup can wrap the pane in a keyed loop. It may not
            // shadow the entry that supplies the pane's navigation key.
            struct ast_node_list *pane = &when->when.then;
            if (pane->count == 1 && pane->at[0].kind == AST_NODE_EACH) {
                struct ast_node *loop = &pane->at[0];
                bool shadows = slice_equal(loop->each.var, var)
                               || (loop->each.index.some && slice_equal(loop->each.index.value, var));
                if (!shadows)
                    pane = &loop->each.body;
            }
            if (pane->count != 1 || pane->at[0].kind != AST_NODE_ELEMENT)
                continue;
            struct ast_attr_list *attrs = &pane->at[0].element.attrs;
            bool presentation_ok = !route->presentation.some || slice_is(route->presentation.value, "modal")
                                   || slice_is(route->presentation.value, "inspector");
            if (!presentation_ok || !routes_has_str_attr(*attrs, TEXT("navigationPresentation"), "modal")
                || !routes_keyed_pane(*attrs, var))
                continue;
            uint32_t inspector = routes_attr_index(*attrs, TEXT("navigationInspector"));
            if (inspector < attrs->count) {
                struct expr *value = &attrs->at[inspector].value;
                if (value->kind == EXPR_BOOL && value->bool_.value) {
                    route->presentation = (struct slice_option){true, TEXT("inspector")};
                    REMOVE(attrs, inspector, 1);
                }
            } else if (!route->presentation.some) {
                route->presentation = (struct slice_option){true, TEXT("modal")};
            }
        }
    }
}

// routes.rs:1066-1069
static bool routes_member_of(const struct expr *expr, struct slice object, struct slice name) {
    return expr->kind == EXPR_MEMBER && slice_equal(expr->member.field, name)
           && expr->member.base->kind == EXPR_IDENT && slice_equal(expr->member.base->ident.name, object);
}

// routes.rs:1071-1081
static struct size_option routes_keyed_split(struct ast_attr_list attrs, struct slice entry) {
    uint32_t splits = 0;
    size_t index = 0;
    for (size_t i = 0; i < attrs.count; i++)
        if (slice_is(attrs.at[i].name, "navigationSplit")) {
            splits++;
            index = i;
        }
    if (splits != 1)
        return (struct size_option){};
    const struct expr *value = &attrs.at[index].value;
    if (value->kind != EXPR_STR || !slice_is(value->str.text, "split"))
        return (struct size_option){};
    return routes_keyed_pane(attrs, entry) ? (struct size_option){true, index} : (struct size_option){};
}

// routes.rs:1083-1091
static bool routes_keyed_pane(struct ast_attr_list attrs, struct slice entry) {
    uint32_t i = routes_attr_index(attrs, TEXT("navigationKey"));
    if (i == attrs.count)
        return false;
    const struct expr *value = &attrs.at[i].value;
    return value->kind == EXPR_TEMPLATE && value->template.parts.count == 1
           && value->template.parts.at[0].kind == TEMPLATE_PART_EXPR
           && routes_member_of(&value->template.parts.at[0].expr, entry, TEXT("id"));
}

// routes.rs:1095-1108
struct slice_slice_pair_option inline_routes_route_arm_match(const struct expr *cond) {
    const struct expr *inner = cond;
    if (cond->kind == EXPR_BINARY && cond->binary.op == BIN_OP_AND) {
        const struct expr *guard = cond->binary.right;
        if (guard->kind == EXPR_UNARY && guard->unary.op == UN_OP_NOT
            && guard->unary.operand->kind == EXPR_IDENT
            && slice_equal(guard->unary.operand->ident.name, ROUTE_HOLD_SLOT))
            inner = cond->binary.left;
    }
    struct slice_slice_pair_option found = routes_entry_route(inner);
    if (found.some && !routes_is_outlet_entry(found.value.second))
        return (struct slice_slice_pair_option){};
    return found;
}

// routes.rs:1111-1114
bool routes_is_outlet_entry(struct slice var) {
    struct slice rest;
    return slice_strip_prefix(var, ROUTE_ENTRY_VAR, &rest) && (rest.length == 0 || rest.at[0] == '#');
}

// routes.rs:1116-1137
static struct slice_slice_pair_option routes_entry_route(const struct expr *inner) {
    if (inner->kind != EXPR_BINARY || inner->binary.op != BIN_OP_EQ)
        return (struct slice_slice_pair_option){};
    const struct expr *left = inner->binary.left;
    const struct expr *right = inner->binary.right;
    if (left->kind == EXPR_MEMBER && right->kind == EXPR_STR)
        return routes_name_check(left->member.base, left->member.field, right->str.text);
    if (left->kind == EXPR_STR && right->kind == EXPR_MEMBER)
        return routes_name_check(right->member.base, right->member.field, left->str.text);
    return (struct slice_slice_pair_option){};
}

// routes.rs:1141-1170
struct stmt_expr_ref_expr_ref_triple_option routes_result_call(struct stmt_list body, struct slice slot) {
    if (body.count != 1 || body.at[0].kind != STMT_ASSIGN || body.at[0].assign.expr.kind != EXPR_CALL)
        return (struct stmt_expr_ref_expr_ref_triple_option){};
    const struct stmt *stmt = &body.at[0];
    const struct expr *call = &stmt->assign.expr;
    struct expr_list args = call->call.args;
    if (!args.count || args.at[args.count - 1].kind != EXPR_NAMED_ARG)
        return (struct stmt_expr_ref_expr_ref_triple_option){};
    const struct expr *named = &args.at[args.count - 1];
    struct expr_list positional = SUBLIST(args, 0, args.count - 1);
    if (!slice_equal(stmt->assign.target, slot) || !slice_is(named->named_arg.name, "result"))
        return (struct stmt_expr_ref_expr_ref_triple_option){};
    if (!positional.count || positional.at[0].kind != EXPR_IDENT
        || !slice_equal(positional.at[0].ident.name, slot))
        return (struct stmt_expr_ref_expr_ref_triple_option){};
    struct slice name = call->call.name;
    bool push = slice_is(name, "push") && positional.count == 2;
    bool back = slice_is(name, "back") && positional.count == 1;
    if (!push && !back)
        return (struct stmt_expr_ref_expr_ref_triple_option){};
    struct stmt assignment = {
        STMT_ASSIGN, .assign = {stmt->assign.target,
                                {EXPR_CALL, .call = {name, expr_list_clone(positional), call->call.span}},
                                stmt->assign.span}};
    const struct expr *second = positional.count > 1 ? &positional.at[1] : nullptr;
    return (struct stmt_expr_ref_expr_ref_triple_option){true, {assignment, named->named_arg.value, second}};
}
