// contract/lower/src/chrome.rs
#include "lower.h"

static void chrome_wire_route_chrome(struct ast_node_list *nodes, struct slice route_slot,
                                     struct slice_option entry_var,
                                     struct slice_chrome_decl_ref_map route_chrome,
                                     struct lower_error_list *errors);
static struct slice_option chrome_match_route_arm(const struct expr *cond);
static void chrome_attach_route_chrome(struct ast_node_list *arm_body, struct slice entry_var,
                                       const struct chrome_decl *decl, struct lower_error_list *errors);

// chrome.rs:20-22
bool chrome_needs_pass(const struct ast_file *file) {
    const struct v_next_syntax *vnext = name_spans_vnext(&file->names);
    return vnext && vnext->chrome.count;
}

// chrome.rs:25-132
bool chrome_lower_chrome(struct ast_node_list *view, const struct ast_file *file,
                         struct lower_error_list *error) {
    const struct v_next_syntax *vnext = name_spans_vnext(&file->names);
    if (!vnext)
        return true;
    if (!vnext->chrome.count)
        return true;

    struct lower_error_list errors = {};
    const struct routes_decl *routes_decl = file->routes.some ? &file->routes.value : nullptr;
    if (!routes_decl) {
        EACH (e, vnext->chrome)
            PUSH(&errors, {TEXT("lower-chrome-non-route"),
                           format("`chrome` on `{}` requires a `routes` declaration binding `{}` to a route",
                                  e->key, e->key),
                           e->value.span});
        *error = errors;
        return false;
    }

    // Map component name -> route names bound to that component in `routes`.
    struct slice_slice_list_map routes_for_comp = {};
    EACH (row, routes_decl->rows) {
        if (row->component.some)
            PUSH(slice_slice_list_map_entry(&routes_for_comp, row->component.value, nullptr), row->name);
    }

    struct slice_chrome_decl_ref_map route_chrome = {};
    struct slice_syntax_span_pair_list hide_tab_bar_routes = {};

    EACH (e, vnext->chrome) {
        const struct slice_list *bound_routes = slice_slice_list_map_get(routes_for_comp, e->key);
        if (!bound_routes) {
            PUSH(&errors,
                 {TEXT("lower-chrome-non-route"),
                  format("`chrome` is only valid on a route component; `{}` is not bound to any route in "
                         "`routes`",
                         e->key),
                  e->value.span});
            continue;
        }
        const struct chrome_decl *decl = &e->value;
        if (decl->scroll_edge_primary || decl->title.some || decl->bar.some) {
            EACH (rname, *bound_routes)
                slice_chrome_decl_ref_map_put(&route_chrome, *rname, decl);
        }
        if (decl->tab_bar.some) {
            const struct expr *tb = &decl->tab_bar.value;
            if (tb->kind == EXPR_BOOL && !tb->bool_.value) {
                EACH (rname, *bound_routes)
                    PUSH(&hide_tab_bar_routes, {*rname, tb->bool_.span});
            } else if (tb->kind == EXPR_BOOL) {
                // `tab-bar = true` keeps the bar.
            } else {
                PUSH(&errors,
                     {TEXT("lower-chrome-tab-bar-literal"),
                      TEXT("`chrome` `tab-bar` requires a compile-time boolean literal (`true` or `false`)"),
                      expr_span(tb)});
            }
        }
    }

    if (errors.count) {
        *error = errors;
        return false;
    }

    // 1. Wire `title`, `bar`, and `scroll-edge = primary` on expanded route arms inside route stack loops.
    if (route_chrome.count)
        chrome_wire_route_chrome(view, routes_decl->slot, (struct slice_option){}, route_chrome, &errors);

    // 2. Wire `tab-bar = false` strictly onto root-authored `role="tablist"` elements
    //    outside route stack loops / `tabpanel`s.
    if (hide_tab_bar_routes.count) {
        struct syntax_span first_span = hide_tab_bar_routes.at[0].second;
        struct slice_list route_names = {};
        EACH (pair, hide_tab_bar_routes)
            PUSH(&route_names, pair->first);
        size_t wired = chrome_wire_root_tablists(view, routes_decl->slot, route_names, first_span, &errors);
        if (wired == 0 && errors.count == 0)
            PUSH(&errors, {TEXT("lower-chrome-tab-bar-unwired"),
                           TEXT("`chrome` sets `tab-bar = false`, but the root component's view contains no "
                                "`role=\"tablist\"` element to hide"),
                           first_span});
    }

    if (errors.count) {
        *error = errors;
        return false;
    }
    return true;
}

// chrome.rs:134-176
static void chrome_wire_route_chrome(struct ast_node_list *nodes, struct slice route_slot,
                                     struct slice_option entry_var,
                                     struct slice_chrome_decl_ref_map route_chrome,
                                     struct lower_error_list *errors) {
    EACH (node, *nodes) {
        switch (node->kind) {
        case AST_NODE_EACH: {
            struct slice_option next_entry = routes_is_stack_list(&node->each.list, route_slot)
                                                 ? (struct slice_option){true, node->each.var}
                                                 : entry_var;
            chrome_wire_route_chrome(&node->each.body, route_slot, next_entry, route_chrome, errors);
            break;
        }
        case AST_NODE_WHEN: {
            if (entry_var.some) {
                struct slice_option route_name = chrome_match_route_arm(&node->when.cond);
                if (route_name.some) {
                    const struct chrome_decl *const *decl =
                        slice_chrome_decl_ref_map_get(route_chrome, route_name.value);
                    if (decl)
                        chrome_attach_route_chrome(&node->when.then, entry_var.value, *decl, errors);
                }
            }
            chrome_wire_route_chrome(&node->when.then, route_slot, entry_var, route_chrome, errors);
            chrome_wire_route_chrome(&node->when.otherwise, route_slot, entry_var, route_chrome, errors);
            break;
        }
        default: {
            struct ast_node_list_mut_binds_pair_list lists = ast_node_scoped_child_lists_mut(node);
            EACH (pair, lists)
                chrome_wire_route_chrome(pair->first, route_slot, entry_var, route_chrome, errors);
            break;
        }
        }
    }
}

// chrome.rs:179-187
// Match `@e.name == "<route>"` even when conjoined with a guard (e.g. `&& !@route_hold`).
static struct slice_option chrome_match_route_arm(const struct expr *cond) {
    struct slice_option route = lower_routes_route_arm_match(cond);
    if (route.some)
        return route;
    if (cond->kind == EXPR_BINARY && cond->binary.op == BIN_OP_AND) {
        struct slice_option left = chrome_match_route_arm(cond->binary.left);
        return left.some ? left : chrome_match_route_arm(cond->binary.right);
    }
    return (struct slice_option){};
}

// chrome.rs:189-270
static void chrome_attach_route_chrome(struct ast_node_list *arm_body, struct slice entry_var,
                                       const struct chrome_decl *decl, struct lower_error_list *errors) {
    // Route arms may start with `Node::Let` or `Node::WithStyle` wrapping the route root element.
    struct ast_node *root_el = chrome_find_route_root_element_mut(arm_body);
    if (!root_el) {
        PUSH(errors,
             {TEXT("lower-chrome-root"),
              TEXT("`chrome` requires the route component's expanded root to be an element"), decl->span});
        return;
    }
    if (decl->scroll_edge_primary) {
        struct expr_option scroll_id =
            chrome_find_or_synth_vertical_scroller_id(root_el, entry_var, decl->span);
        if (scroll_id.some) {
            if (root_el->kind == AST_NODE_ELEMENT) {
                struct ast_attr_list *attrs = &root_el->element.attrs;
                bool has_scroll = false;
                EACH (a, *attrs)
                    has_scroll |= slice_is(a->name, "navigationScroll");
                if (!has_scroll)
                    PUSH(attrs, {.name = TEXT("navigationScroll"),
                                 .value = scroll_id.value,
                                 .span = decl->span,
                                 .written = false});
            }
        } else {
            PUSH(errors,
                 {TEXT("lower-chrome-no-scroll"),
                  TEXT("`chrome` sets `scroll-edge = primary`, but this route contains no vertical `scroll` "
                       "or `list` element"),
                  decl->span});
        }
    }
    if (root_el->kind == AST_NODE_ELEMENT) {
        struct ast_attr_list *attrs = &root_el->element.attrs;
        struct ast_node_list *children = &root_el->element.children;
        if (decl->title.some) {
            const struct expr *title = &decl->title.value;
            bool has_head = false;
            EACH (n, *children)
                has_head |= n->kind == AST_NODE_ELEMENT && slice_is(n->element.tag, "head");
            if (!has_head) {
                struct ast_node head = {
                    .kind = AST_NODE_ELEMENT,
                    .element = {
                        .tag = TEXT("head"),
                        .attrs = LIST_OF(struct ast_attr_list, {.name = TEXT("title"),
                                                                .value = expr_clone(title),
                                                                .span = expr_span(title),
                                                                .written = true}),
                        .span = decl->span,
                        .instance = root_el->element.instance,
                    }};
                INSERT(children, 0, head);
            }
        }
        if (decl->bar.some) {
            bool has_bar = false;
            EACH (a, *attrs)
                has_bar |= slice_is(a->name, "navigationBar");
            if (!has_bar)
                PUSH(attrs, {.name = TEXT("navigationBar"),
                             .value = expr_clone(&decl->bar.value),
                             .span = decl->span,
                             .written = false});
        }
    }
}
