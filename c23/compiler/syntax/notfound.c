// contract/syntax/src/notfound.rs
#include "syntax.h"

static bool notfound_asks_route(const struct ast_node *node);
static struct slice_option notfound_root_pattern(const struct routes_decl *routes);
static bool notfound_is_route_each(const struct ast_node *node, struct slice slot);
static bool notfound_holds_route(struct ast_node_list nodes);
static bool notfound_holds_route_each(const struct ast_node *node, struct slice slot);
static struct ast_attr *notfound_link_href(struct ast_node_list *nodes);

// Whether `e`, or an expression under it, is the text `notfound`.
static bool notfound_names_in(const struct expr *e) {
    EACH (sub, expr_walk(e))
        if ((*sub)->kind == EXPR_STR && slice_is((*sub)->str.text, "notfound"))
            return true;
    return false;
}

// notfound.rs:31-43
bool notfound_implicit_notfound(const struct ast_file *file) {
    if (!file->routes.some)
        return false;
    const struct routes_decl *routes = &file->routes.value;
    EACH (r, routes->rows)
        if (r->notfound)
            return false;
    struct slice_option home = notfound_root_pattern(routes);
    if (!home.some || slice_contains(home.value, TEXT(":")))
        return false;
    const struct ast_component *first = FIRST(file->components);
    const struct ast_node *view = first ? FIRST(first->view) : nullptr;
    if (!view || view->kind != AST_NODE_ELEMENT)
        return false;
    bool navigation = false;
    EACH (attr, view->element.attrs)
        if (slice_is(attr->name, "navigationKey")) {
            navigation = true;
            break;
        }
    bool drawn = false;
    EACH (child, view->element.children)
        if (notfound_holds_route_each(child, routes->slot)) {
            drawn = true;
            break;
        }
    return navigation && drawn;
}

// notfound.rs:49-62
bool notfound_undrawn_notfound(const struct ast_file *file, struct ast_node_list view) {
    if (!file->routes.some)
        return false;
    const struct routes_decl *routes = &file->routes.value;
    bool bare = false;
    EACH (r, routes->rows)
        if (r->notfound && !r->component.some) {
            bare = true;
            break;
        }
    if (!bare)
        return false;
    EACH (n, ast_node_walk(view)) {
        if (!notfound_is_route_each(*n, routes->slot))
            continue;
        struct ast_node_ref_list children = ast_node_children(*n);
        EACH (child, children)
            if (!notfound_asks_route(*child))
                return false;
    }
    EACH (c, file->components) {
        EACH (d, c->derives)
            if (notfound_names_in(&d->expr))
                return false;
        EACH (n, ast_node_walk(c->view))
            EACH (e, ast_node_exprs(*n))
                if (notfound_names_in(*e))
                    return false;
    }
    return true;
}

// notfound.rs:65-68
// Whether `node` is an `if entry.name == "<route>"`, and its `else` holds only others.
static bool notfound_asks_route(const struct ast_node *node) {
    if (node->kind != AST_NODE_WHEN)
        return false;
    bool named = false;
    EACH (e, expr_walk(&node->when.cond)) {
        const struct expr *x = *e;
        if (x->kind == EXPR_BINARY && x->binary.op == BIN_OP_EQ && x->binary.left->kind == EXPR_MEMBER
            && slice_is(x->binary.left->member.field, "name")) {
            named = true;
            break;
        }
    }
    if (!named)
        return false;
    EACH (other, node->when.otherwise)
        if (!notfound_asks_route(other))
            return false;
    return true;
}

// notfound.rs:71-74
// The first tab's root route's pattern: the first `tab` row, else the first.
static struct slice_option notfound_root_pattern(const struct routes_decl *routes) {
    const struct route_decl *row = nullptr;
    EACH (r, routes->rows)
        if (r->tab) {
            row = r;
            break;
        }
    if (!row)
        row = FIRST(routes->rows);
    if (!row)
        return (struct slice_option){};
    return (struct slice_option){true, row->pattern};
}

// notfound.rs:79-88
// A `for` that draws a route per stack entry: over `stack(<the router>)` or a tab's `.stack`, its
// body holding (directly, or in an `if` or `match` arm) an element with a `navigationKey`, or the
// `for` of an expanded `outlet`.
static bool notfound_is_route_each(const struct ast_node *node, struct slice slot) {
    if (node->kind != AST_NODE_EACH)
        return false;
    return routes_is_stack_list(&node->each.list, slot)
           && (slice_equal(node->each.var, ROUTE_ENTRY_VAR) || notfound_holds_route(node->each.body));
}

// notfound.rs:90-103
static bool notfound_holds_route(struct ast_node_list nodes) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            EACH (attr, node->element.attrs)
                if (slice_is(attr->name, "navigationKey"))
                    return true;
            break;
        case AST_NODE_WHEN:
            if (notfound_holds_route(node->when.then) || notfound_holds_route(node->when.otherwise))
                return true;
            break;
        case AST_NODE_MATCH:
            if (notfound_holds_route(node->match.some.second) || notfound_holds_route(node->match.none))
                return true;
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms)
                if (notfound_holds_route(arm->body))
                    return true;
            break;
        case AST_NODE_LET:
            if (notfound_holds_route(node->let.body))
                return true;
            break;
        case AST_NODE_WITH_STYLE:
            if (notfound_holds_route(node->with_style.body))
                return true;
            break;
        case AST_NODE_SECTION:
            if (notfound_holds_route(node->section.body))
                return true;
            break;
        default:
            break;
        }
    }
    return false;
}

// notfound.rs:106-109
// Whether `node`, or something inside it that is not a use, is a route `for`.
static bool notfound_holds_route_each(const struct ast_node *node, struct slice slot) {
    if (notfound_is_route_each(node, slot))
        return true;
    if (node->kind == AST_NODE_USE)
        return false;
    EACH (child, ast_node_children(node))
        if (notfound_holds_route_each(*child, slot))
            return true;
    return false;
}

// notfound.rs:113-119
struct ast_node_list_option notfound_implicit_notfound_view(const struct routes_decl *routes,
                                                            struct ast_node_list view) {
    struct ast_node_list copy = ast_node_list_clone(view);
    struct ast_node *first = FIRST(copy);
    if (!first || first->kind != AST_NODE_ELEMENT)
        return (struct ast_node_list_option){};
    if (!notfound_wrap(&first->element.children, routes))
        return (struct ast_node_list_option){};
    return (struct ast_node_list_option){true, copy};
}

// notfound.rs:122-145
bool notfound_wrap(struct ast_node_list *nodes, const struct routes_decl *routes) {
    bool wrapped = false;
    EACH (node, *nodes) {
        if (notfound_is_route_each(node, routes->slot)) {
            struct ast_node_option screen = notfound_screen(routes, node->each.var);
            if (screen.some) {
                if (screen.value.kind == AST_NODE_WHEN)
                    screen.value.when.otherwise = TAKE(&node->each.body);
                node->each.body = LIST_OF(struct ast_node_list, screen.value);
                wrapped = true;
            }
            continue;
        }
        if (node->kind != AST_NODE_USE)
            EACH (list, ast_node_child_lists_mut(node))
                wrapped |= notfound_wrap(*list, routes);
    }
    return wrapped;
}

// Sets a span to the routes line's span, which the screen takes (see `notfound_screen`).
static void notfound_set_span(void *context, struct syntax_span *span) {
    *span = *(const struct syntax_span *)context;
}

// notfound.rs:154-184
// The screen for the entry bound to `entry`: an `if` with no `else` yet.
// "Go Home" is a link to the first screen, so it works where the page is a document and goes where
// any link to a route goes. Its `href` is set after the parse: the pattern is not Contract text.
struct ast_node_option notfound_screen(const struct routes_decl *routes, struct slice entry) {
    struct slice_option home = notfound_root_pattern(routes);
    if (!home.some)
        return (struct ast_node_option){};
    // A page that reads its URL cannot be built without a script, so a declared route does not.
    bool declared = false;
    EACH (r, routes->rows)
        if (r->notfound) {
            declared = true;
            break;
        }
    struct slice address = declared ? TEXT("this address") : TEXT("${entry.url}");
    struct builder b = {};
    put(&b, TEXT("component NotFound\n  view\n    if entry.name == \"notfound\"\n"));
    put(&b, TEXT("      column navigationKey=`${entry.id}` position=\"absolute\" inset=0 display=\"flex\" "
                 "flex-direction=\"column\" testId=\"not-found\"\n"));
    put(&b, TEXT("        header display=\"flex\" align-items=\"center\" padding=\"8px 16px\"\n"));
    put(&b, TEXT("          text \"Not Found\" role=\"heading\" aria-level=2\n"));
    put(&b, TEXT("        column flex=1 min-height=0 align-items=\"center\" justify-content=\"center\" gap=8 "
                 "padding=\"48px 24px\" text-align=\"center\"\n"));
    put(&b, TEXT("          image \"symbol:alert\" width=48 height=48 object-fit=\"contain\" margin-bottom=8 "
                 "aria-hidden=true\n"));
    put(&b, TEXT("            color=\"-exact-secondary-label\"\n"));
    put(&b, TEXT("          text \"Page not found\" font=\"-exact-title3\" testId=\"not-found-title\"\n"));
    put(&b, TEXT("          text `There is no page at "));
    put(&b, address);
    put(&b, TEXT(".` color=\"-exact-secondary-label\" max-width=360 testId=\"not-found-message\"\n"));
    put(&b, TEXT("          link href=\"\" margin-top=8 testId=\"not-found-home\"\n"));
    put(&b, TEXT("            text \"Go Home\"\n"));
    struct ast_file parsed = {};
    struct syntax_error error = {};
    if (!parser_parse(built(&b), &parsed, &error))
        return (struct ast_node_option){};
    struct ast_component *component = POP(&parsed.components);
    struct ast_node *last = component ? POP(&component->view) : nullptr;
    if (!last)
        return (struct ast_node_option){};
    struct ast_node node = *last;
    struct ast_node_list one = {&node, 1, 1};
    struct ast_attr *href = notfound_link_href(&one);
    if (!href)
        return (struct ast_node_option){};
    href->value = (struct expr){.kind = EXPR_STR, .str = {home.value, expr_span(&href->value)}};
    struct syntax_span at = routes->span;
    ast_node_visit_spans(&node, notfound_set_span, &at);
    // An expanded `outlet` names its entry as no author can.
    struct slice_slice_map names = {};
    slice_slice_map_put(&names, TEXT("entry"), entry);
    struct ast_node_list renamed =
        rename_nodes(LIST_OF(struct ast_node_list, node), names, 0, (struct slice_set){});
    struct ast_node *out = POP(&renamed);
    if (!out)
        return (struct ast_node_option){};
    return (struct ast_node_option){true, *out};
}

// notfound.rs:187-197
// The `href` of the first `link` in `nodes`.
static struct ast_attr *notfound_link_href(struct ast_node_list *nodes) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "link")) {
            EACH (attr, node->element.attrs)
                if (slice_is(attr->name, "href"))
                    return attr;
            continue;
        }
        EACH (list, ast_node_child_lists_mut(node)) {
            struct ast_attr *found = notfound_link_href(*list);
            if (found)
                return found;
        }
    }
    return nullptr;
}
