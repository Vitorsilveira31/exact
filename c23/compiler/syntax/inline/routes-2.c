// contract/syntax/src/inline/routes.rs
#include "../syntax.h"

static struct ast_node_list routes_build_split_empty_nodes(const struct routes_decl *routes, bool tabbed,
                                                           bool settled_guards, struct syntax_span span);
static struct slice_option routes_pending_component_name(struct ast_attr_list fields);
static struct expr routes_compare_tab(enum bin_op op, const struct routes_decl *routes,
                                      struct syntax_span span);
static struct ast_node_list routes_build_route_arms(const struct ast_file *file,
                                                    const struct routes_decl *routes, bool settled_guards);

static struct expr routes_str(struct slice text, struct syntax_span span) {
    return (struct expr){.kind = EXPR_STR, .str = {text, span}};
}

static struct expr routes_number(double value, struct syntax_span span) {
    return (struct expr){.kind = EXPR_NUMBER, .number = {value, span}};
}

static struct expr routes_ident(struct slice name, struct syntax_span span) {
    return (struct expr){.kind = EXPR_IDENT, .ident = {name, span}};
}

static struct expr routes_member(struct expr base, struct slice field, struct syntax_span span) {
    return (struct expr){.kind = EXPR_MEMBER, .member = {BOX(base), field, span}};
}

static struct expr routes_binary(enum bin_op op, struct expr left, struct expr right,
                                 struct syntax_span span) {
    return (struct expr){.kind = EXPR_BINARY, .binary = {op, BOX(left), BOX(right), span}};
}

static struct expr routes_call1(struct slice name, struct expr arg, struct syntax_span span) {
    return (struct expr){.kind = EXPR_CALL, .call = {name, LIST_OF(struct expr_list, arg), span}};
}

static struct ast_node routes_column(struct ast_attr_list attrs, struct ast_node_list children,
                                     struct syntax_span span) {
    return (struct ast_node){
        .kind = AST_NODE_ELEMENT,
        .element = {.tag = TEXT("column"), .attrs = attrs, .children = children, .span = span}};
}

static struct ast_node routes_use(struct slice name, struct ast_attr_list args, struct syntax_span span) {
    return (struct ast_node){.kind = AST_NODE_USE, .use = {.name = name, .args = args, .span = span}};
}

static struct ast_node routes_when(struct expr cond, struct ast_node_list then,
                                   struct ast_node_list otherwise, struct syntax_span span) {
    return (struct ast_node){.kind = AST_NODE_WHEN,
                             .when = {.cond = cond, .then = then, .otherwise = otherwise, .span = span}};
}

// The column that holds the pending component of a route, or nothing when it has none.
static struct ast_node_list routes_pending_wrap(struct slice_option comp, struct syntax_span span) {
    struct ast_node_list children = {};
    if (comp.some)
        PUSH(&children, routes_use(comp.value, (struct ast_attr_list){}, span));
    struct ast_attr_list attrs = {};
    PUSH(&attrs, {.name = TEXT("position"), .value = routes_str(TEXT("absolute"), span), .span = span});
    PUSH(&attrs, {.name = TEXT("inset"), .value = routes_number(0.0, span), .span = span});
    struct ast_node_list out = {};
    PUSH(&out, routes_column(attrs, children, span));
    return out;
}

// routes.rs:375-477
static struct ast_node_list routes_build_split_empty_nodes(const struct routes_decl *routes, bool tabbed,
                                                           bool settled_guards, struct syntax_span span) {
    struct ast_node_list out = {};
    EACH (row, routes->rows) {
        if (!row->split)
            continue;
        struct slice_option comp = {};
        EACH (f, row->fields)
            if (slice_is(f->name, "empty") && f->value.kind == EXPR_IDENT) {
                comp = (struct slice_option){true, f->value.ident.name};
                break;
            }
        if (!comp.some)
            continue;
        struct expr cond = routes_top_is(routes, row->name, span);
        if (tabbed)
            cond = routes_binary(BIN_OP_AND, routes_compare_tab(BIN_OP_EQ, routes, span), cond, span);
        if (settled_guards)
            cond = routes_binary(BIN_OP_AND, cond, routes_not_route_hold(span), span);
        struct ast_attr_list attrs = {};
        PUSH(&attrs,
             {.name = TEXT("navigationSplit"), .value = routes_str(TEXT("placeholder"), span), .span = span});
        PUSH(&attrs, {.name = TEXT("position"), .value = routes_str(TEXT("absolute"), span), .span = span});
        PUSH(&attrs, {.name = TEXT("inset"), .value = routes_number(0.0, span), .span = span});
        PUSH(&attrs, {.name = TEXT("display"), .value = routes_str(TEXT("none"), span), .span = span});
        struct ast_node_list children = {};
        PUSH(&children, routes_use(comp.value, (struct ast_attr_list){}, span));
        struct ast_node placeholder = routes_column(attrs, children, span);
        struct ast_node_list then = {};
        PUSH(&then, placeholder);
        PUSH(&out, routes_when(cond, then, (struct ast_node_list){}, span));
    }
    return out;
}

// routes.rs:479-488
static struct slice_option routes_pending_component_name(struct ast_attr_list fields) {
    EACH (f, fields)
        if (slice_is(f->name, "pending") && f->value.kind == EXPR_IDENT)
            return (struct slice_option){true, f->value.ident.name};
    return (struct slice_option){};
}

// routes.rs:490-551
struct ast_node routes_build_pending_outlet_node(const struct routes_decl *routes, struct syntax_span span) {
    struct slice_option default_comp = routes_pending_component_name(routes->fields);
    struct ast_node_list fallback = routes_pending_wrap(default_comp, span);
    // Each route with a component of its own wraps the fallback, so the first such route is tested first.
    for (uint32_t i = routes->rows.count; i-- > 0;) {
        const struct route_decl *row = &routes->rows.at[i];
        struct slice_option comp = routes_pending_component_name(row->fields);
        if (!comp.some)
            continue;
        struct ast_node arm = routes_when(routes_top_is(routes, row->name, span),
                                          routes_pending_wrap(comp, span), fallback, span);
        fallback = LIST_OF(struct ast_node_list, arm);
    }
    return routes_when(routes_ident(ROUTE_HOLD_SLOT, span), fallback, (struct ast_node_list){}, span);
}

// routes.rs:554-564
// Compare a panel's tab with the selected one.
static struct expr routes_compare_tab(enum bin_op op, const struct routes_decl *routes,
                                      struct syntax_span span) {
    struct expr tab = routes_member(routes_ident(ROUTE_TAB_VAR, span), TEXT("name"), span);
    return routes_binary(op, tab, routes_member(routes_ident(routes->slot, span), TEXT("tab"), span), span);
}

// routes.rs:566-683
struct ast_node_list routes_build_outlet_inner(const struct ast_file *file, const struct routes_decl *routes,
                                               struct syntax_span span) {
    bool tabbed = false;
    EACH (row, routes->rows)
        tabbed |= row->tab;
    bool settled_guards = routes_has_settled_route_guards(file);
    struct ast_node_list arms = routes_build_route_arms(file, routes, settled_guards);
    struct expr key = routes_stack_key_expr(file, routes, span);
    struct ast_node_list empty_nodes = routes_build_split_empty_nodes(routes, tabbed, settled_guards, span);
    struct ast_node_list result = {};
    if (tabbed) {
        struct template_part_list parts = {};
        PUSH(&parts, {.kind = TEMPLATE_PART_TEXT, .text = TEXT("panel-")});
        PUSH(&parts, {.kind = TEMPLATE_PART_EXPR,
                      .expr = routes_member(routes_ident(ROUTE_TAB_VAR, span), TEXT("name"), span)});
        struct expr panel_id = {.kind = EXPR_TEMPLATE, .template = {parts, span}};
        struct ast_node stack_each = {
            .kind = AST_NODE_EACH,
            .each = {.var = ROUTE_ENTRY_VAR,
                     .list = routes_member(routes_ident(ROUTE_TAB_VAR, span), TEXT("stack"), span),
                     .key = key,
                     .body = arms,
                     .span = span}};
        struct ast_attr_list attrs = {};
        PUSH(&attrs, {.name = TEXT("role"), .value = routes_str(TEXT("tabpanel"), span), .span = span});
        PUSH(&attrs, {.name = TEXT("id"), .value = panel_id, .span = span});
        PUSH(&attrs, {.name = TEXT("position"), .value = routes_str(TEXT("absolute"), span), .span = span});
        PUSH(&attrs, {.name = TEXT("inset"), .value = routes_number(0.0, span), .span = span});
        // An empty detail is no visit, so the panel cannot take its inertness from its visits.
        if (empty_nodes.count)
            PUSH(&attrs,
                 {.name = TEXT("inert"), .value = routes_compare_tab(BIN_OP_NE, routes, span), .span = span});
        struct ast_node_list panel_children = {};
        PUSH(&panel_children, stack_each);
        EXTEND(&panel_children, empty_nodes);
        struct ast_node panel = routes_column(attrs, panel_children, span);
        struct ast_node_list body = {};
        PUSH(&body, panel);
        PUSH(&result, {.kind = AST_NODE_EACH,
                       .each = {.var = ROUTE_TAB_VAR,
                                .list = routes_member(routes_ident(routes->slot, span), TEXT("tabs"), span),
                                .key = routes_member(routes_ident(ROUTE_TAB_VAR, span), TEXT("name"), span),
                                .body = body,
                                .span = span}});
    } else {
        PUSH(&result, {.kind = AST_NODE_EACH,
                       .each = {.var = ROUTE_ENTRY_VAR,
                                .list = routes_call1(TEXT("stack"), routes_ident(routes->slot, span), span),
                                .key = key,
                                .body = arms,
                                .span = span}});
        EXTEND(&result, empty_nodes);
    }
    if (settled_guards)
        PUSH(&result, routes_build_pending_outlet_node(routes, span));
    return result;
}

// routes.rs:685-734
static struct ast_node_list routes_build_route_arms(const struct ast_file *file,
                                                    const struct routes_decl *routes, bool settled_guards) {
    struct ast_node_list arms = {};
    EACH (row, routes->rows) {
        if (!row->component.some)
            continue;
        struct syntax_span span = row->span;
        struct slice comp_name = row->component.value;
        struct ast_attr_list args = routes_route_component_args(file, row, comp_name);
        struct expr cond =
            routes_binary(BIN_OP_EQ, routes_member(routes_ident(ROUTE_ENTRY_VAR, span), TEXT("name"), span),
                          routes_str(row->name, span), span);
        if (settled_guards)
            cond = routes_binary(BIN_OP_AND, cond, routes_not_route_hold(span), span);
        // The branch that names the route stays plain, since later passes look for it.
        struct ast_node page = routes_use(comp_name, args, span);
        struct expr_option drawn = refused_not_refused(file, routes, row, ROUTE_ENTRY_VAR);
        if (drawn.some) {
            struct ast_node_list then = {};
            PUSH(&then, page);
            page = routes_when(drawn.value, then, (struct ast_node_list){}, span);
        }
        struct ast_node_list then = {};
        PUSH(&then, page);
        PUSH(&arms, routes_when(cond, then, (struct ast_node_list){}, span));
    }
    return arms;
}

// routes.rs:736-795
struct expr routes_decode_typed_route_value(struct expr raw, struct route_param param,
                                            const struct type_expr *prop_ty, struct syntax_span span) {
    if (!prop_ty)
        return raw;
    struct slice carrier = {};
    if (prop_ty->kind == TYPE_EXPR_NAMED)
        carrier = prop_ty->named.name;
    else if (prop_ty->kind == TYPE_EXPR_ID)
        carrier = prop_ty->id.carrier == ID_CARRIER_NUMBER ? TEXT("number") : TEXT("string");
    else
        return raw;
    struct slice_option default_value = param.default_value;
    enum route_param_kind_ast_kind kind = param.kind->kind;
    if ((kind == ROUTE_PARAM_KIND_AST_SAFE_UINT || kind == ROUTE_PARAM_KIND_AST_SAFE_INT)
        && slice_is(carrier, "number")) {
        double fallback = 0.0, parsed = 0.0;
        if (default_value.some && slice_f64(default_value.value, &parsed))
            fallback = parsed;
        struct expr subject = routes_call1(TEXT("parseNumber"), raw, span);
        return (struct expr){.kind = EXPR_MATCH,
                             .match = {.subject = BOX(subject),
                                       .var = TEXT("@n"),
                                       .some = BOX(routes_ident(TEXT("@n"), span)),
                                       .none = BOX(routes_number(fallback, span)),
                                       .span = span}};
    }
    if (kind == ROUTE_PARAM_KIND_AST_BOOL && slice_is(carrier, "bool")) {
        if (default_value.some && slice_is(default_value.value, "true"))
            return routes_binary(BIN_OP_NE, raw, routes_str(TEXT("false"), span), span);
        return routes_binary(BIN_OP_EQ, raw, routes_str(TEXT("true"), span), span);
    }
    if (slice_is(carrier, "string") && default_value.some && default_value.value.length) {
        struct expr is_empty = routes_call1(TEXT("isEmpty"), expr_clone(&raw), span);
        return (struct expr){.kind = EXPR_TERNARY,
                             .ternary = {.condition = BOX(is_empty),
                                         .yes = BOX(routes_str(default_value.value, span)),
                                         .no = BOX(raw),
                                         .span = span}};
    }
    return raw;
}
