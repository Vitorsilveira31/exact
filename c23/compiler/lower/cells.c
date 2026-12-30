// contract/lower/src/cells.rs
#include "lower.h"

static bool cells_runs_down(struct slice tag, struct ast_attr_list attrs);

// cells.rs:31-43
struct slice_option_option cells_literal(struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *a = nullptr;
    EACH_BACK (x, attrs)
        if (slice_equal(x->name, name)) {
            a = x;
            break;
        }
    if (!a)
        return (struct slice_option_option){};
    // A component argument ascribed to an enum is its string.
    const struct expr *value = &a->value;
    while (value->kind == EXPR_TYPED)
        value = value->typed.value;
    if (value->kind != EXPR_STR)
        return (struct slice_option_option){true, {}};
    return (struct slice_option_option){true, {true, value->str.text}};
}

// cells.rs:47-53
bool cells_sectioned(struct ast_node_list children) {
    EACH (child, children) {
        if (child->kind == AST_NODE_ELEMENT) {
            if (slice_is(child->element.tag, "section"))
                return true;
        } else if (child->kind != AST_NODE_USE && child->kind != AST_NODE_CHILDREN) {
            EACH (list, ast_node_child_lists(child))
                if (cells_sectioned(*list))
                    return true;
        }
    }
    return false;
}

// cells.rs:58-66
bool cells_rows(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children, bool grouped) {
    return slice_is(tag, "list") && !grouped && !cells_literal(attrs, TEXT("listStyle")).some
           && cells_runs_down(tag, attrs) && !cells_sectioned(children);
}

// cells.rs:70-76
bool cells_cards(struct slice tag, struct ast_attr_list attrs) {
    bool holds = false;
    if (slice_is(tag, "list")) {
        struct slice_option_option style = cells_literal(attrs, TEXT("listStyle"));
        holds = style.some && style.value.some && slice_is(style.value.value, "none");
    } else {
        holds = slice_list_has(WARNINGS_BOXES, tag) || slice_in(tag, "scroll", "form");
    }
    return holds && cells_runs_down(tag, attrs);
}

// cells.rs:78-94
static bool cells_runs_down(struct slice tag, struct ast_attr_list attrs) {
    struct slice_option_option direction = cells_literal(attrs, TEXT("flex-direction"));
    bool column = direction.some ? (direction.value.some && slice_is(direction.value.value, "column"))
                                 : slice_is(tag, "column");
    struct slice_option_option display = cells_literal(attrs, TEXT("display"));
    bool down = false;
    if (!display.some && slice_in(tag, "row", "column"))
        down = column;
    else if (!display.some || (display.value.some && slice_is(display.value.value, "block")))
        down = true;
    else if (display.value.some && slice_is(display.value.value, "flex"))
        down = column;
    bool sideways = false;
    EACH (a, attrs)
        if (slice_is(a->name, "estimated-item-width"))
            sideways = true;
    struct slice_option_option overflow_x = cells_literal(attrs, TEXT("overflow-x"));
    struct slice_option_option overflow_y = cells_literal(attrs, TEXT("overflow-y"));
    bool scrolls =
        overflow_x.some && overflow_x.value.some && slice_in(overflow_x.value.value, "scroll", "auto");
    bool shut =
        overflow_y.some && overflow_y.value.some && slice_in(overflow_y.value.value, "hidden", "clip");
    sideways = sideways || (scrolls && shut);
    return down && !sideways;
}
