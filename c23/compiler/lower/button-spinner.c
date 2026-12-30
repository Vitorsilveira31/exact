// contract/lower/src/button_spinner.rs
#include "lower.h"

static bool button_spinner_replace_within(struct ast_node *node, struct lower_error *error);

static bool button_spinner_has_progress(struct ast_node_list nodes) {
    struct ast_node_ref_list walk = ast_node_walk(nodes);
    EACH (node, walk)
        if (button_spinner_is_progress(*node))
            return true;
    return false;
}

// button_spinner.rs:10-14
bool button_spinner_takes_spinner(struct ast_attr_ref_list attrs) {
    EACH (a, attrs)
        if (slice_is((*a)->name, "buttonStyle") || components_frames_native_look(*a))
            return true;
    return false;
}

// button_spinner.rs:18-25
bool button_spinner_spinner_as_image(struct ast_node_list children, struct ast_node_list_option *out,
                                     struct lower_error *error) {
    if (!button_spinner_has_progress(children)) {
        *out = (struct ast_node_list_option){};
        return true;
    }
    struct ast_node_list copy = ast_node_list_clone(children);
    EACH (node, copy)
        if (!button_spinner_replace(node, error))
            return false;
    *out = (struct ast_node_list_option){true, copy};
    return true;
}

static void button_spinner_narrow(struct ast_node *node) {
    if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "progress")) {
        struct expr value = {EXPR_STR, .str = {TEXT("3rem"), node->element.span}};
        struct ast_attr width = {TEXT("width"), value, node->element.span, false};
        PUSH(&node->element.attrs, width);
    }
    EACH (group, ast_node_child_lists_mut(node))
        EACH (child, **group)
            button_spinner_narrow(child);
}

// button_spinner.rs:29-52
struct ast_node_list_option button_spinner_narrow_progress(struct ast_node_list children) {
    if (!button_spinner_has_progress(children))
        return (struct ast_node_list_option){};
    struct ast_node_list copy = ast_node_list_clone(children);
    EACH (node, copy)
        button_spinner_narrow(node);
    return (struct ast_node_list_option){true, copy};
}

// button_spinner.rs:55-59
bool button_spinner_bottom_toolbar(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    EACH (a, node->element.attrs)
        if (slice_is(a->name, "toolbarPlacement") && a->value.kind == EXPR_STR
            && slice_is(a->value.str.text, "bottom"))
            return true;
    return false;
}

// button_spinner.rs:61-63
bool button_spinner_is_progress(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "progress");
}

// button_spinner.rs:65-102
bool button_spinner_replace(struct ast_node *node, struct lower_error *error) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "progress"))
        return button_spinner_replace_within(node, error);
    struct ast_attr_list *attrs = &node->element.attrs;
    EACH (a, *attrs)
        if (!slice_in(a->name, "aria-label", "testId"))
            return error_err(TEXT("lower-button-style-attr"),
                             format("a native button shows a `progress` as the system's spinner, which takes "
                                    "an `aria-label` and no `{}`; write a custom `button` for other progress",
                                    a->name),
                             a->span, error);
    bool has_words = false;
    uint32_t words = 0;
    for (uint32_t i = attrs->count; i-- > 0;)
        if (slice_is(attrs->at[i].name, "aria-label")) {
            has_words = true;
            words = i;
            break;
        }
    struct expr source = {};
    if (!has_words) {
        source = (struct expr){EXPR_STR, .str = {BUTTON_SPINNER, node->element.span}};
    } else {
        struct expr value = attrs->at[words].value;
        REMOVE(attrs, words, 1);
        if (value.kind == EXPR_STR) {
            struct slice text = format("{}|{}", BUTTON_SPINNER, value.str.text);
            source = (struct expr){EXPR_STR, .str = {text, value.str.span}};
        } else {
            struct syntax_span at = expr_span(&value);
            struct template_part prefix = {.kind = TEMPLATE_PART_TEXT, .text = format("{}|", BUTTON_SPINNER)};
            struct template_part part = {.kind = TEMPLATE_PART_EXPR, .expr = value};
            struct template_part_list parts = {};
            PUSH(&parts, prefix);
            PUSH(&parts, part);
            source = (struct expr){EXPR_TEMPLATE, .template = {parts, at}};
        }
    }
    node->element.tag = TEXT("image");
    struct expr_list positional = {};
    PUSH(&positional, source);
    node->element.positional = positional;
    return true;
}

// button_spinner.rs:104-107
static bool button_spinner_replace_within(struct ast_node *node, struct lower_error *error) {
    struct ast_node_list_mut_list lists = ast_node_child_lists_mut(node);
    EACH (group, lists)
        EACH (child, **group)
            if (!button_spinner_replace(child, error))
                return false;
    return true;
}
