// contract/lower/src/warnings/routeless_header.rs
#include "../lower.h"

static bool routeless_header_has_route(struct ast_node_list nodes, const struct nav_place *place,
                                       bool first_root);

// routeless_header.rs:12-52
void routeless_header_check(const struct types_checked *checked, struct lower_error_list *out) {
    struct ast_node_list view = checked->expanded.root.view;
    struct nav_place outside = {.kind = NAV_PLACE_OUTSIDE};
    if (routeless_header_has_route(view, &outside, true))
        return;
    struct style_decl_list styles = checked->file->styles;
    struct ast_node_list at = view;
    for (;;) {
        struct ast_node_list rest = warnings_after_metadata(at);
        if (!rest.count || rest.at[0].kind != AST_NODE_ELEMENT)
            return;
        const struct ast_node *node = &rest.at[0];
        struct slice tag = node->element.tag;
        struct ast_attr_list attrs = node->element.attrs;
        struct ast_node_list children = node->element.children;
        if (warnings_has(attrs, TEXT("popover")))
            return;
        struct ast_attr_ref_list_option rows = width_rows(attrs, styles);
        if (!rows.some)
            return;
        if (routeless_header_none_or_computed(rows.value, TEXT("display")))
            return;
        if (slice_is(tag, "header")) {
            if (!routeless_header_none_or_computed(rows.value, TEXT("appearance"))) {
                struct size_option h = routeless_header_headings(children, (struct style_decl_list){});
                if (h.some && h.value == 1)
                    PUSH(out, ((struct lower_error){
                                  TEXT("lower-header-routeless"),
                                  TEXT("this app has no navigation route (a keyed screen directly inside the "
                                       "app's first, keyed "
                                       "element or one of its linked tabpanels), so on iOS this `header` is "
                                       "drawn in the page, not "
                                       "as the navigation bar. Make the app's first element a navigation "
                                       "root holding a separately "
                                       "keyed screen (both have `navigationKey`), with this header as the "
                                       "screen's first child, or "
                                       "set `appearance=\"none\"` on the header to keep it drawn as written "
                                       "(docs/recipes/navigation-stack.md)"),
                                  ast_node_span(node),
                              }));
            }
            return;
        }
        if (!slice_list_has(WRAPPERS, tag))
            return;
        at = children;
    }
}

// routeless_header.rs:55-76
static bool routeless_header_has_route(struct ast_node_list nodes, const struct nav_place *place,
                                       bool first_root) {
    // A route in any branch counts, including one that is initially hidden.
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = &nodes.at[i];
        if (node->kind == AST_NODE_ELEMENT) {
            struct nav_place next = {};
            struct lower_error refusal = {};
            if (!nav_place_enter(place, first_root && i == 0, node->element.tag, node->element.attrs,
                                 node->element.children, node->element.span, &next, &refusal))
                continue;
            if (nav_place_is_route(place, node->element.attrs)
                || routeless_header_has_route(node->element.children, &next, false))
                return true;
        } else if (node->kind == AST_NODE_USE || node->kind == AST_NODE_CHILDREN) {
            continue;
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            for (uint32_t j = 0; j < lists.count; j++)
                if (routeless_header_has_route(lists.at[j], place, false))
                    return true;
        }
    }
    return false;
}

// routeless_header.rs:78-84
bool routeless_header_none_or_computed(struct ast_attr_ref_list rows, struct slice name) {
    const struct ast_attr *a = width_last(rows, name);
    if (!a)
        return false;
    if (a->value.kind == EXPR_STR)
        return slice_is(a->value.str.text, "none");
    return true;
}

// routeless_header.rs:89-142
struct size_option routeless_header_headings(struct ast_node_list nodes, struct style_decl_list styles) {
    // A branch with differing counts or a computed display or role can make
    // the heading count uncertain. A class that hides a heading counts only with `styles`.
    // Dialogs and popovers belong to the top layer, not to the bar.
    size_t count = 0;
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = &nodes.at[i];
        if (node->kind == AST_NODE_WHEN || node->kind == AST_NODE_MATCH
            || node->kind == AST_NODE_MATCH_ARMS) {
            struct ast_node_list_list arms = ast_node_child_lists(node);
            if (!arms.count)
                return (struct size_option){};
            struct size_option first = routeless_header_headings(arms.at[0], styles);
            if (!first.some)
                return (struct size_option){};
            for (uint32_t j = 1; j < arms.count; j++) {
                struct size_option arm = routeless_header_headings(arms.at[j], styles);
                if (!arm.some || arm.value != first.value)
                    return (struct size_option){};
            }
            count += first.value;
            continue;
        }
        if (node->kind == AST_NODE_LET || node->kind == AST_NODE_WITH_STYLE
            || node->kind == AST_NODE_SECTION) {
            struct ast_node_list body = node->kind == AST_NODE_LET          ? node->let.body
                                        : node->kind == AST_NODE_WITH_STYLE ? node->with_style.body
                                                                            : node->section.body;
            struct size_option h = routeless_header_headings(body, styles);
            if (!h.some)
                return (struct size_option){};
            count += h.value;
            continue;
        }
        if (node->kind == AST_NODE_EACH) {
            struct size_option h = routeless_header_headings(node->each.body, styles);
            if (h.some && h.value == 0)
                continue;
            return (struct size_option){};
        }
        if (node->kind != AST_NODE_ELEMENT)
            return (struct size_option){};

        struct slice tag = node->element.tag;
        struct ast_attr_list attrs = node->element.attrs;
        struct ast_node_list children = node->element.children;
        if (warnings_has(attrs, TEXT("class"))) {
            struct ast_attr_list_option styled = warnings_styled_attrs(tag, attrs, styles);
            if (styled.some)
                attrs = styled.value;
        }
        struct slice_option display = warnings_literal(attrs, TEXT("display"));
        if ((display.some && slice_is(display.value, "none")) || slice_is(tag, "dialog")
            || warnings_has(attrs, TEXT("popover")))
            continue;

        struct slice_option role = warnings_literal(attrs, TEXT("role"));
        struct size_option found;
        if (slice_is(tag, "text") && warnings_computed(attrs, TEXT("role")))
            found = (struct size_option){};
        else if (slice_is(tag, "text") && role.some && slice_is(role.value, "heading"))
            found = (struct size_option){true, 1};
        else if (role.some && slice_is(role.value, "tablist"))
            found = (struct size_option){true, 0};
        else
            found = routeless_header_headings(children, styles);
        // Styles cannot supply a role. Unknown presentation cannot change
        // the heading count of a subtree that cannot contain a heading.
        if (found.some && found.value == 0)
            continue;
        if (warnings_computed(attrs, TEXT("display")) || warnings_computed(attrs, TEXT("role")))
            return (struct size_option){};
        if (!found.some)
            return (struct size_option){};
        count += found.value;
    }
    return (struct size_option){true, count};
}
