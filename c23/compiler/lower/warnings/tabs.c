// contract/lower/src/warnings/tabs.rs
#include "../lower.h"

static bool tabs_native_bar(const struct ast_node *node);

struct tabs_tab {
    struct ast_attr_list attrs;
    struct syntax_span span;
};
LIST(tabs_tab_list, struct tabs_tab);

// tabs.rs:11-42
void tabs_single_tab(const struct ast_node *tablist, struct lower_error_list *out) {
    uint32_t tabs = 0;
    bool controls = false, doubt = false;
    struct ast_node_ref_list stack = {};
    struct ast_node_list kids = warnings_kids(tablist);
    EACH (kid, kids)
        PUSH(&stack, kid);
    const struct ast_node **popped;
    while ((popped = POP(&stack))) {
        const struct ast_node *node = *popped;
        if (node->kind != AST_NODE_ELEMENT) {
            doubt = true;
            continue;
        }
        if (warnings_computed(node->element.attrs, TEXT("role"))) {
            doubt = true;
            continue;
        }
        struct slice_option role = warnings_literal(node->element.attrs, TEXT("role"));
        if (role.some && slice_is(role.value, "tab")) {
            tabs += 1;
            controls |= warnings_has(node->element.attrs, TEXT("aria-controls"));
        } else {
            EACH (child, node->element.children)
                PUSH(&stack, child);
        }
    }
    if (controls && !doubt && tabs < 2)
        PUSH(out, {.id = TEXT("lower-single-tab"),
                   .message = format(
                       "this tab bar has {} tab{}: a tab bar is for moving between two or more sections, "
                       "and one tab is a bar that does nothing. For a single screen, drop the "
                       "`role=\"tablist\"` and the `tabpanel` around the routes, so the routes are the "
                       "navigation root's children (one stack); add the other tabs if the app has them "
                       "(docs/site/pages/navigation.md)",
                       tabs, tabs == 1 ? TEXT("") : TEXT("s")),
                   .span = ast_node_span(tablist)});
}

// tabs.rs:49-92
void tabs_search_tab(const struct ast_node *tablist, struct lower_error_list *out) {
    struct tabs_tab_list tabs = {};
    struct ast_node_ref_list stack = {};
    struct ast_node_list kids = warnings_kids(tablist);
    EACH_BACK (kid, kids)
        PUSH(&stack, kid);
    const struct ast_node **popped;
    while ((popped = POP(&stack))) {
        const struct ast_node *node = *popped;
        // A computed tab list is not judged.
        if (node->kind != AST_NODE_ELEMENT)
            return;
        struct slice_option role = warnings_literal(node->element.attrs, TEXT("role"));
        if (role.some && slice_is(role.value, "tab")) {
            PUSH(&tabs, {node->element.attrs, ast_node_span(node)});
        } else {
            EACH_BACK (child, node->element.children)
                PUSH(&stack, child);
        }
    }
    struct size_list search = {};
    for (uint32_t i = 0; i < tabs.count; i++) {
        struct slice_option rel = warnings_literal(tabs.at[i].attrs, TEXT("rel"));
        if (rel.some && bars_rel_has(rel.value, TEXT("search")))
            PUSH(&search, i);
    }
    if (search.count > 1)
        PUSH(out,
             {.id = TEXT("lower-search-tab-second"),
              .message = TEXT(
                  "this tablist already has a search tab (the first tab with `rel=\"search\"`); this one "
                  "is an ordinary tab on every host. Drop its `rel`, or move the word to the tab that is "
                  "the app's search"),
              .span = tabs.at[search.at[1]].span});
    if (search.count && search.at[0] + 1 != tabs.count)
        PUSH(out,
             {.id = TEXT("lower-search-tab-last"),
              .message = TEXT(
                  "write the search tab last: iOS 26 draws it at the trailing end of the tab bar, and "
                  "the hosts that keep the written order (the web, the Mac's sidebar, Android) then agree "
                  "with it"),
              .span = tabs.at[search.at[0]].span});
}

static bool tabs_has_navigation_key(void *context, const struct ast_node *node) {
    (void)context;
    struct ast_attr_list_option attrs = tabs_attrs(node);
    return attrs.some && warnings_has(attrs.value, TEXT("navigationKey"));
}

// tabs.rs:96-135
void tabs_above_tabs(struct ast_node_list level, struct style_decl_list styles,
                     struct lower_error_list *out) {
    uint32_t bar = 0;
    while (bar < level.count && !tabs_native_bar(&level.at[bar]))
        bar++;
    if (bar == level.count)
        return;
    uint32_t pages = bar;
    while (pages > 0 && !tabs_any(&level.at[pages - 1], tabs_has_navigation_key, nullptr))
        pages--;
    if (!pages)
        return;
    uint32_t page = pages - 1;
    struct ast_node_ref_list stack = {};
    for (uint32_t i = bar; i-- > page + 1;)
        PUSH(&stack, &level.at[i]);
    const struct ast_node **popped;
    while ((popped = POP(&stack))) {
        const struct ast_node *node = *popped;
        if (node->kind != AST_NODE_ELEMENT) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            for (uint32_t l = lists.count; l-- > 0;) {
                struct ast_node_list list = lists.at[l];
                for (uint32_t j = list.count; j-- > 0;)
                    PUSH(&stack, &list.at[j]);
            }
            continue;
        }
        bool empty = node->element.positional.count == 0 && node->element.children.count == 0;
        struct ast_attr_list_option styled =
            warnings_styled_attrs(node->element.tag, node->element.attrs, styles);
        struct ast_attr_list rows = styled.some ? styled.value : node->element.attrs;
        // A box that floats over the pages takes no space of its own.
        struct slice_option position = warnings_literal(rows, TEXT("position"));
        bool floats = warnings_computed(rows, TEXT("position"))
                      || (position.some && slice_in(position.value, "absolute", "fixed"));
        if (empty || floats || warnings_metadata(node)
            || warnings_has(node->element.attrs, TEXT("navigationTabAccessory")))
            continue;
        PUSH(out, {.id = TEXT("lower-row-above-tabs"),
                   .message = TEXT(
                       "iOS does not show this between the pages and the tab bar: its space stays empty, "
                       "because the system's tab bar covers it. Add `navigationTabAccessory=true` here, and "
                       "iOS 26 and later show it in a capsule above the tabs; or put it inside each page, or "
                       "write `appearance=\"none\"` on the tablist to draw your own bar"),
                   .span = node->element.span});
    }
}

// tabs.rs:137-142
struct ast_attr_list_option tabs_attrs(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct ast_attr_list_option){};
    return (struct ast_attr_list_option){true, node->element.attrs};
}

// tabs.rs:144-146
bool tabs_any(const struct ast_node *node, bool (*test)(void *context, const struct ast_node *),
              void *context) {
    if (test(context, node))
        return true;
    struct ast_node_ref_list children = ast_node_children(node);
    for (uint32_t i = 0; i < children.count; i++)
        if (tabs_any(children.at[i], test, context))
            return true;
    return false;
}

static bool tabs_has_role(const struct ast_node *node, struct slice role) {
    struct ast_attr_list_option attrs = tabs_attrs(node);
    if (!attrs.some)
        return false;
    struct slice_option value = warnings_literal(attrs.value, TEXT("role"));
    return value.some && slice_equal(value.value, role);
}

static bool tabs_is_picture(void *context, const struct ast_node *node) {
    (void)context;
    return node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "image");
}

static bool tabs_tab_with_picture(void *context, const struct ast_node *node) {
    (void)context;
    return tabs_has_role(node, TEXT("tab")) && tabs_any(node, tabs_is_picture, nullptr);
}

// tabs.rs:149-156
// A horizontal tablist whose tabs have pictures: the shape of UIKit's tab bar.
static bool tabs_native_bar(const struct ast_node *node) {
    struct ast_attr_list_option attrs = tabs_attrs(node);
    bool own = false;
    if (attrs.some) {
        struct slice_option orientation = warnings_literal(attrs.value, TEXT("aria-orientation"));
        own = warnings_has(attrs.value, TEXT("appearance"))
              || (orientation.some && slice_is(orientation.value, "vertical"));
    }
    return tabs_has_role(node, TEXT("tablist")) && !own && tabs_any(node, tabs_tab_with_picture, nullptr);
}
