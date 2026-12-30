// contract/lower/src/text_children.rs
#include "lower.h"

// Regions have no node of their own: a `for`, `if` or `match`
// among a paragraph's runs produces only its runs (LLP 1011.002
// D1). An image in the text is a child of the paragraph or of a
// `text` in it.
// text_children.rs:17-26
static bool text_children_run(const struct ast_node *c, bool images) {
    switch (c->kind) {
    case AST_NODE_ELEMENT:
        return slice_in(c->element.tag, "text", "strong", "em", "time")
               || (images && slice_is(c->element.tag, "image"));
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
        return false;
    default: {
        struct ast_node_ref_list children = ast_node_children(c);
        EACH (child, children)
            if (!text_children_run(*child, images))
                return false;
        return true;
    }
    }
}

// text_children.rs:32-38
static bool text_children_has_image(const struct ast_node *c) {
    if (c->kind == AST_NODE_USE || c->kind == AST_NODE_CHILDREN)
        return false;
    if (c->kind == AST_NODE_ELEMENT && slice_is(c->element.tag, "image"))
        return true;
    struct ast_node_ref_list children = ast_node_children(c);
    EACH (child, children)
        if (text_children_has_image(*child))
            return true;
    return false;
}

// text_children.rs:6-73
bool text_children_check(struct slice tag, struct expr_list positional, struct ast_attr_list expanded,
                         const struct ast_attr *vertical, struct ast_node_list children,
                         struct lower_error *error) {
    // A `text` that holds runs, not a string or a `time` value.
    bool text_attr = false;
    EACH (a, expanded)
        text_attr |= slice_is(a->name, "text");
    bool paragraph = tags_paragraph(tag) && !positional.count && !text_attr;

    // Columns lay a paragraph's lines out apart, which an image's
    // place is not read from (LLP 1011.002, "Not built").
    const struct ast_attr *columns = vertical;
    if (!columns) {
        EACH (a, expanded) {
            if (slice_in(a->name, "columns", "column-count", "column-width")) {
                columns = a;
                break;
            }
        }
    }
    if (columns) {
        bool image = false;
        EACH (c, children) {
            if (text_children_has_image(c)) {
                image = true;
                break;
            }
        }
        if (image) {
            if (slice_is(columns->name, "writing-mode"))
                return error_err(TEXT("lower-attr-tag"),
                                 TEXT("Move the inline `image` outside the `text` or remove `writing-mode`."),
                                 columns->span, error);
            return error_err(
                TEXT("lower-attr-tag"),
                format("`{}`: a multi-column `text` holds no `image` in its text", columns->name),
                columns->span, error);
        }
    }
    EACH (c, children) {
        if (!text_children_run(c, paragraph))
            return error_err(
                TEXT("lower-leaf-children"),
                paragraph ? TEXT("a text paragraph holds `text`, `strong`, `em` or `time` runs and `image`s")
                          : TEXT("this holds `text`, `strong`, `em` or `time` runs; an `image` is the child "
                                 "of a `text` that holds runs alone"),
                ast_node_span(c), error);
    }
    return true;
}
