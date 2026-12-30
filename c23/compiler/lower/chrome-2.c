// contract/lower/src/chrome.rs
#include "lower.h"

static struct expr chrome_hide_routes_cond(struct slice route_slot, struct slice_list hide_routes,
                                           struct syntax_span span);

// Whether an attribute `role=` holds `role`.
static bool chrome_has_role(struct ast_attr_list attrs, struct slice role) {
    EACH (a, attrs)
        if (slice_is(a->name, "role") && a->value.kind == EXPR_STR && slice_equal(a->value.str.text, role))
            return true;
    return false;
}

// The attributes as references, the form `Overflow::of` reads.
static struct ast_attr_ref_list chrome_attr_refs(struct ast_attr_list attrs) {
    struct ast_attr_ref_list refs = {};
    EACH (a, attrs)
        PUSH(&refs, a);
    return refs;
}

// `top(route_slot).name == name`.
static struct expr chrome_route_is(struct slice route_slot, struct slice name, struct syntax_span span) {
    struct expr slot = {EXPR_IDENT, .ident = {route_slot, span}};
    struct expr top = {EXPR_CALL, .call = {TEXT("top"), LIST_OF(struct expr_list, slot), span}};
    struct expr top_name = {EXPR_MEMBER, .member = {BOX(top), TEXT("name"), span}};
    struct expr text = {EXPR_STR, .str = {name, span}};
    return (struct expr){EXPR_BINARY, .binary = {BIN_OP_EQ, BOX(top_name), BOX(text), span}};
}

// chrome.rs:272-281
struct ast_node *chrome_find_route_root_element_mut(struct ast_node_list *nodes) {
    bool guarded = refused_asks_guards(*nodes);
    if (!nodes->count)
        return nullptr;
    struct ast_node *first = nodes->at;
    switch (first->kind) {
    case AST_NODE_ELEMENT:
        return first;
    case AST_NODE_LET:
        return chrome_find_route_root_element_mut(&first->let.body);
    case AST_NODE_WITH_STYLE:
        return chrome_find_route_root_element_mut(&first->with_style.body);
    case AST_NODE_WHEN:
        if (!guarded)
            return nullptr;
        return chrome_find_route_root_element_mut(&first->when.then);
    default:
        return nullptr;
    }
}

// chrome.rs:286-347
struct expr_option chrome_find_or_synth_vertical_scroller_id(struct ast_node *node, struct slice entry_var,
                                                             struct syntax_span chrome_span) {
    if (node->kind == AST_NODE_ELEMENT) {
        struct ast_attr_list *attrs = &node->element.attrs;
        bool is_vertical_scroller = slice_is(node->element.tag, "list");
        if (!is_vertical_scroller && slice_is(node->element.tag, "scroll")) {
            struct overflow_overflow overflow =
                overflow_overflow_of(chrome_attr_refs(*attrs), TEXT("scroll"));
            struct bool_option scrolls_y = overflow_overflow_scrolls_y(&overflow);
            is_vertical_scroller = !scrolls_y.some || scrolls_y.value;
        }
        if (is_vertical_scroller) {
            EACH (a, *attrs)
                if (slice_is(a->name, "id"))
                    return (struct expr_option){true, expr_clone(&a->value)};
            struct expr entry = {EXPR_IDENT, .ident = {entry_var, node->element.span}};
            struct expr entry_id = {EXPR_MEMBER, .member = {BOX(entry), TEXT("id"), node->element.span}};
            struct template_part_list parts =
                LIST_OF(struct template_part_list, {TEMPLATE_PART_TEXT, .text = TEXT("primary-scroll-")},
                        {TEMPLATE_PART_EXPR, .expr = entry_id});
            struct expr id_expr = {EXPR_TEMPLATE, .template = {parts, node->element.span}};
            PUSH(attrs, {TEXT("id"), expr_clone(&id_expr), node->element.span, false});
            return (struct expr_option){true, id_expr};
        }
        EACH (child, node->element.children) {
            struct expr_option found =
                chrome_find_or_synth_vertical_scroller_id(child, entry_var, chrome_span);
            if (found.some)
                return found;
        }
        return (struct expr_option){};
    }
    EACH (lists, ast_node_scoped_child_lists_mut(node))
        EACH (child, *lists->first) {
            struct expr_option found =
                chrome_find_or_synth_vertical_scroller_id(child, entry_var, chrome_span);
            if (found.some)
                return found;
        }
    return (struct expr_option){};
}

// chrome.rs:351-439
size_t chrome_wire_root_tablists(struct ast_node_list *nodes, struct slice route_slot,
                                 struct slice_list hide_routes, struct syntax_span span,
                                 struct lower_error_list *errors) {
    size_t wired = 0;
    EACH (node, *nodes) {
        switch (node->kind) {
        // Never enter route stack loops or tabpanels — in-route segmented tablists belong to routes.
        case AST_NODE_EACH: {
            struct expr *list = &node->each.list;
            bool is_route_loop = routes_is_stack_list(list, route_slot)
                                 || (list->kind == EXPR_MEMBER && slice_is(list->member.field, "tabs")
                                     && list->member.base->kind == EXPR_IDENT
                                     && slice_equal(list->member.base->ident.name, route_slot));
            if (!is_route_loop)
                wired += chrome_wire_root_tablists(&node->each.body, route_slot, hide_routes, span, errors);
            break;
        }
        case AST_NODE_ELEMENT: {
            struct ast_attr_list *attrs = &node->element.attrs;
            if (chrome_has_role(*attrs, TEXT("tabpanel")))
                continue;
            bool is_root_tablist = node->element.instance == 0 && chrome_has_role(*attrs, TEXT("tablist"));
            if (!is_root_tablist) {
                wired +=
                    chrome_wire_root_tablists(&node->element.children, route_slot, hide_routes, span, errors);
                break;
            }
            uint32_t display = attrs->count;
            for (uint32_t i = attrs->count; i-- > 0;) {
                if (slice_is(attrs->at[i].name, "display")) {
                    display = i;
                    break;
                }
            }
            struct expr base_display;
            if (display == attrs->count) {
                bool flex = slice_in(node->element.tag, "row", "column", "nav", "view");
                base_display =
                    (struct expr){EXPR_STR, .str = {flex ? TEXT("flex") : TEXT("block"), node->element.span}};
            } else if (attrs->at[display].value.kind == EXPR_STR) {
                struct slice text = attrs->at[display].value.str.text;
                struct syntax_span text_span = attrs->at[display].value.str.span;
                base_display = (struct expr){EXPR_STR, .str = {text, text_span}};
                REMOVE(attrs, display, 1);
            } else {
                PUSH(errors, {TEXT("lower-chrome-tab-bar-conflict"),
                              TEXT("`chrome` sets `tab-bar = false`, which conflicts with a dynamic "
                                   "`display=` expression on the root `role=\"tablist\"`"),
                              expr_span(&attrs->at[display].value)});
                continue;
            }
            struct expr hide = chrome_hide_routes_cond(route_slot, hide_routes, span);
            struct expr none = {EXPR_STR, .str = {TEXT("none"), node->element.span}};
            struct expr display_value = {
                EXPR_TERNARY, .ternary = {BOX(hide), BOX(none), BOX(base_display), node->element.span}};
            PUSH(attrs, {TEXT("display"), display_value, node->element.span, false});
            wired += 1;
            break;
        }
        default:
            EACH (lists, ast_node_scoped_child_lists_mut(node))
                wired += chrome_wire_root_tablists(lists->first, route_slot, hide_routes, span, errors);
            break;
        }
    }
    return wired;
}

// chrome.rs:441-471
static struct expr chrome_hide_routes_cond(struct slice route_slot, struct slice_list hide_routes,
                                           struct syntax_span span) {
    if (!hide_routes.count)
        UNREACHABLE("non-empty hide_routes");
    struct expr acc = chrome_route_is(route_slot, hide_routes.at[0], span);
    for (uint32_t i = 1; i < hide_routes.count; i++) {
        struct expr next = chrome_route_is(route_slot, hide_routes.at[i], span);
        acc = (struct expr){EXPR_BINARY, .binary = {BIN_OP_OR, BOX(acc), BOX(next), span}};
    }
    return acc;
}
