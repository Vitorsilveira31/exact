// contract/lower/src/controls/multiple.rs
#include "../lower.h"

static bool multiple_check_list(bool multiple, struct ast_node_list siblings, struct slice_set around,
                                struct lower_error *error);

// The first attribute named `name`, or null.
static const struct ast_attr *multiple_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// multiple.rs:12-44
bool multiple_check_multiple(struct ast_attr_list attrs, struct lower_error *error) {
    const struct ast_attr *word = multiple_attr(attrs, TEXT("multiple"));
    if (word->value.kind != EXPR_BOOL || !word->value.bool_.value)
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("`multiple` on a `select` is the bare word: it decides what `change` carries when the "
                 "view compiles. Leave it out for a select of one value"),
            word->span, error);
    const struct ast_attr *a = multiple_attr(attrs, TEXT("value"));
    if (a)
        return error_err(TEXT("lower-attr-tag"),
                         TEXT("`select multiple` takes no `value`. Write `selected=` on each `option`"),
                         a->span, error);
    a = multiple_attr(attrs, TEXT("input"));
    if (a)
        return error_err(
            TEXT("lower-attr-tag"),
            TEXT("`select multiple` takes no `input`. Write `change=`, which hands its action the chosen "
                 "values as a `string[]`"),
            a->span, error);
    if (!multiple_attr(attrs, TEXT("change")))
        return error_err(
            TEXT("lower-attr-tag"),
            TEXT("`select multiple` needs `change=` with an action that takes the chosen values, a "
                 "`string[]`"),
            word->span, error);
    return true;
}

// multiple.rs:50-59
bool multiple_check_options(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children,
                            struct lower_error *error) {
    if (!slice_is(tag, "select"))
        return true;
    return multiple_check_list(controls_select_multiple(tag, attrs), children, (struct slice_set){}, error);
}

// multiple.rs:62-90
// `around` holds the values that show beside this list.
static bool multiple_check_list(bool multiple, struct ast_node_list siblings, struct slice_set around,
                                struct lower_error *error) {
    struct slice_set values = slice_set_clone(around);
    struct ast_node_list_list arms = {};
    struct ast_node_ref_list nodes = {};
    EACH_BACK (node, siblings)
        PUSH(&nodes, node);
    const struct ast_node **popped;
    while ((popped = POP(&nodes))) {
        const struct ast_node *node = *popped;
        if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "optgroup")) {
            EACH_BACK (child, node->element.children)
                PUSH(&nodes, child);
        } else if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "option")) {
            TRY(multiple_check_option(multiple, node->element.positional, node->element.attrs,
                                      node->element.span, &values, error));
        } else {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EXTEND(&arms, lists);
        }
    }
    // Two arms may never show together, so each is held only against what is around it.
    EACH (arm, arms)
        TRY(multiple_check_list(multiple, *arm, values, error));
    return true;
}

// multiple.rs:92-136
bool multiple_check_option(bool multiple, struct expr_list positional, struct ast_attr_list attrs,
                           struct syntax_span span, struct slice_set *values, struct lower_error *error) {
    const struct ast_attr *selected = multiple_attr(attrs, TEXT("selected"));
    if (!multiple) {
        if (selected)
            return error_err(
                TEXT("lower-attr-tag"),
                TEXT("`selected` belongs to an `option` of `select multiple`. This `select` names its "
                     "chosen option in `value=`"),
                selected->span, error);
        return true;
    }
    if (!selected)
        return error_err(
            TEXT("lower-attr-tag"),
            TEXT("an `option` of `select multiple` needs `selected=`, a bool that says whether it is "
                 "chosen"),
            span, error);
    // Without a `value`, an option's value is its text, whose runs of spaces HTML reads as one.
    const struct ast_attr *value_attr = multiple_attr(attrs, TEXT("value"));
    struct slice value = {};
    struct syntax_span at = {};
    if (value_attr) {
        if (value_attr->value.kind != EXPR_STR)
            return true;
        value = value_attr->value.str.text;
        at = value_attr->value.str.span;
    } else {
        if (!positional.count || positional.at[0].kind != EXPR_STR)
            return true;
        value = slice_join(slice_split_ascii_whitespace(positional.at[0].str.text), TEXT(" "));
        at = positional.at[0].str.span;
    }
    if (slice_set_has(*values, value))
        return error_err(
            TEXT("lower-attr-value"),
            format("two options of this `select multiple` have the value \"{}\". Give each its own "
                   "`value`; their labels can be the same",
                   value),
            at, error);
    slice_set_add(values, value);
    return true;
}
