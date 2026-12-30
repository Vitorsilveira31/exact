// contract/lower/src/row_look.rs
#include "lower.h"

// row_look.rs:16-20
bool row_look_look(const struct ast_attr *a) {
    return slice_starts(a->name, TEXT("background")) || slice_starts(a->name, TEXT("border"))
           || slice_starts(a->name, TEXT("padding")) || slice_starts(a->name, TEXT("box-shadow"));
}

// row_look.rs:24-51
struct ast_node_option row_look_yielded(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct ast_node_option){};
    bool marked = false;
    EACH (a, node->element.attrs)
        marked |= slice_equal(a->name, ROW_LOOK);
    if (!marked)
        return (struct ast_node_option){};
    struct ast_attr_list attrs = {};
    EACH (a, node->element.attrs)
        if (!slice_equal(a->name, ROW_LOOK) && !row_look_look(a))
            PUSH(&attrs, ast_attr_clone(a));
    struct ast_node out = {.kind = AST_NODE_ELEMENT,
                           .element = {.tag = node->element.tag,
                                       .positional = expr_list_clone(node->element.positional),
                                       .attrs = attrs,
                                       .children = ast_node_list_clone(node->element.children),
                                       .span = node->element.span,
                                       .instance = node->element.instance}};
    return (struct ast_node_option){true, out};
}
