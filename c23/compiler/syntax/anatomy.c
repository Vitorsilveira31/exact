// contract/syntax/src/anatomy.rs
#include "syntax.h"

// anatomy.rs:52-54
bool anatomy_is_empty(const struct anatomy *self) {
    return !self->parts.count && !self->marks.count;
}

// anatomy.rs:66-68
struct slice anatomy_declared(struct slice name, struct slice_list groups) {
    return format("{}: {}", name, slice_join(groups, TEXT(" ")));
}

// anatomy.rs:71-73
struct slice anatomy_written(struct slice name) {
    return format("{}=\"{}\"", PART, name);
}

// anatomy.rs:77-81
struct mark_list anatomy_take_marks(struct ast_node_list *view) {
    struct mark_list marks = {};
    anatomy_walk(view, true, &marks);
    return marks;
}

// anatomy.rs:83-120
void anatomy_walk(struct ast_node_list *nodes, bool own, struct mark_list *marks) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            EACH (attr, node->element.attrs) {
                if (!slice_equal(attr->name, PART))
                    continue;
                struct slice part = attr->value.kind == EXPR_STR ? attr->value.str.text : (struct slice){};
                PUSH(marks, {part, attr->span, node->element.span, own});
            }
            RETAIN(attr, &node->element.attrs, !slice_equal(attr->name, PART));
            anatomy_walk(&node->element.children, own, marks);
        } else {
            // A use's slot fill is the user's view, not the component's.
            bool child_own = own && node->kind != AST_NODE_USE;
            EACH (lists, ast_node_child_lists_mut(node))
                anatomy_walk(*lists, child_own, marks);
        }
    }
}
