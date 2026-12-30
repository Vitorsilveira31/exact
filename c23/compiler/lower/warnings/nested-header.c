// contract/lower/src/warnings/nested_header.rs
#include "../lower.h"

static const struct slice WRAPPERS_1[] = {TEXT("view"), TEXT("box"),  TEXT("column"),
                                          TEXT("row"),  TEXT("main"), TEXT("article")};
const struct slice_list WRAPPERS = {(void *)WRAPPERS_1, 6, 0};

// nested_header.rs:22-66
void nested_header(struct ast_node_list children, struct lower_error_list *out) {
    struct ast_node_list first_children = warnings_after_metadata(children);
    const struct ast_node *node = FIRST(first_children);
    if (!node || node->kind != AST_NODE_ELEMENT)
        return;
    struct slice outer = node->element.tag;
    if (!slice_list_has(WRAPPERS, outer) || nested_header_hidden(node->element.attrs))
        return;
    struct ast_node_list at = node->element.children;
    for (;;) {
        struct ast_node_list rest = warnings_after_metadata(at);
        node = FIRST(rest);
        if (!node || node->kind != AST_NODE_ELEMENT)
            return;
        if (nested_header_hidden(node->element.attrs))
            return;
        if (slice_is(node->element.tag, "header")) {
            // A header that draws itself is no bar wherever it sits: moving
            // it would project nothing.
            if (nested_header_no_bar(node->element.attrs))
                return;
            PUSH(
                out,
                ((struct lower_error){
                    TEXT("lower-header-nested"),
                    format(
                        "this `header` is not its route's first child (it is inside the `{}` that is), so on "
                        "iOS it is not the navigation bar: {} Make it the route's first child: move the "
                        "route's `navigationKey`, with its `navigationPresentation`, `navigationScroll` and "
                        "the rest, onto the box that holds the header (a screen component's root), or move "
                        "the header up{} (docs/recipes/navigation-stack.md)",
                        outer, NOT_THE_BAR, OR_NO_BAR),
                    ast_node_span(node),
                }));
            return;
        }
        if (!slice_list_has(WRAPPERS, node->element.tag))
            return;
        at = node->element.children;
    }
}

// nested_header.rs:68-70
bool nested_header_hidden(struct ast_attr_list attrs) {
    struct slice_option display = warnings_literal(attrs, TEXT("display"));
    return (display.some && slice_is(display.value, "none")) || warnings_computed(attrs, TEXT("display"));
}

// nested_header.rs:75-77
bool nested_header_no_bar(struct ast_attr_list attrs) {
    struct slice_option appearance = warnings_literal(attrs, TEXT("appearance"));
    return nested_header_hidden(attrs) || (appearance.some && slice_is(appearance.value, "none"))
           || warnings_computed(attrs, TEXT("appearance"));
}
