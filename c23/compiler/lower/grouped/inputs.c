// contract/lower/src/grouped/inputs.rs
#include "../lower.h"

// The last attribute with this name, as `iter().rev().find` gives it.
static const struct ast_attr *last_attr_named(struct ast_attr_list attrs, struct slice name) {
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_equal(attrs.at[i].name, name))
            return &attrs.at[i];
    return nullptr;
}

// The first attribute with this name, as `iter_mut().find` gives it.
static struct ast_attr *first_attr_named(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// The next child that is not `display="none"`, advancing `*at` past it.
static const struct ast_node *next_shown(struct ast_node_list children, uint32_t *at) {
    for (; *at < children.count; (*at)++) {
        const struct ast_node *node = &children.at[*at];
        if (!inputs_hidden(node)) {
            (*at)++;
            return node;
        }
    }
    return nullptr;
}

// The field of the first shown child after `*at` that has one.
static struct inputs_field_option first_field(struct ast_node_list children, uint32_t *at) {
    const struct ast_node *node;
    while ((node = next_shown(children, at))) {
        struct inputs_field_option field = inputs_field_kind(node);
        if (field.some)
            return field;
    }
    return (struct inputs_field_option){};
}

// inputs.rs:8-13
bool inputs_column_row(struct slice tag, struct ast_attr_list attrs) {
    const struct ast_attr *a = last_attr_named(attrs, TEXT("flex-direction"));
    if (a)
        return a->value.kind == EXPR_STR && slice_starts(a->value.str.text, TEXT("column"));
    return slice_is(tag, "column");
}

// inputs.rs:16-27
struct slice_option inputs_input_type(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct slice_option){};
    const struct ast_attr *a = last_attr_named(node->element.attrs, TEXT("type"));
    if (!a)
        return (struct slice_option){true, TEXT("text")};
    if (a->value.kind != EXPR_STR)
        return (struct slice_option){};
    return (struct slice_option){true, slice_ascii_lower(a->value.str.text)};
}

// inputs.rs:31-37
bool inputs_switch(const struct ast_node *node) {
    struct slice_option type = inputs_input_type(node);
    if (!type.some || !slice_is(type.value, "checkbox") || node->kind != AST_NODE_ELEMENT)
        return false;
    EACH (word, node->element.positional)
        if (controls_is_input_switch(node->element.tag, word))
            return true;
    EACH (a, node->element.attrs)
        if (slice_is(a->name, "role") && a->value.kind == EXPR_STR && slice_is(a->value.str.text, "switch"))
            return true;
    return false;
}

// inputs.rs:47-61
struct inputs_field_option inputs_field_kind(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct inputs_field_option){};
    if (slice_is(node->element.tag, "select"))
        return (struct inputs_field_option){true, INPUTS_FIELD_PICKER};
    if (!slice_is(node->element.tag, "input"))
        return (struct inputs_field_option){};
    if (inputs_text_field(node))
        return (struct inputs_field_option){true, INPUTS_FIELD_TEXT};
    struct slice_option type = inputs_input_type(node);
    bool picker = type.some && slice_in(type.value, "date", "time", "datetime-local", "month", "week");
    return picker ? (struct inputs_field_option){true, INPUTS_FIELD_PICKER} : (struct inputs_field_option){};
}

// inputs.rs:66-75
struct inputs_field_option inputs_field_beside_label(struct slice tag, struct ast_node_list children) {
    uint32_t at = 0;
    if (slice_is(tag, "label"))
        return first_field(children, &at);
    const struct ast_node *first = next_shown(children, &at);
    if (!first || first->kind != AST_NODE_ELEMENT || !slice_is(first->element.tag, "text"))
        return (struct inputs_field_option){};
    return first_field(children, &at);
}

// inputs.rs:78-83
bool inputs_text_field(const struct ast_node *node) {
    struct slice_option type = inputs_input_type(node);
    return type.some && slice_in(type.value, "text", "email", "url", "tel", "password", "number");
}

// inputs.rs:86-89
bool inputs_hidden(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    const struct ast_attr *a = last_attr_named(node->element.attrs, TEXT("display"));
    return a && a->value.kind == EXPR_STR && slice_is(a->value.str.text, "none");
}

// inputs.rs:91-121
void inputs_automatic_switch(struct ast_node_list *parts, bool labelled) {
    EACH (part, *parts) {
        if (part->kind != AST_NODE_ELEMENT)
            continue;
        if (!slice_is(part->element.tag, "input")) {
            inputs_automatic_switch(&part->element.children,
                                    labelled || slice_is(part->element.tag, "label"));
            continue;
        }
        if (!labelled || part->element.positional.count)
            continue;
        struct slice_option control = controls_input_control(part->element.tag, part->element.attrs);
        if (!control.some || !slice_is(control.value, "checkbox"))
            continue;
        struct ast_attr *role = first_attr_named(part->element.attrs, TEXT("role"));
        if (!role) {
            struct expr sw = {EXPR_IDENT, .ident = {TEXT("switch"), part->element.span}};
            PUSH(&part->element.positional, sw);
        } else if (role->value.kind == EXPR_STR && slice_is(role->value.str.text, "checkbox")) {
            role->value = (struct expr){EXPR_STR, .str = {TEXT("switch"), role->span}};
        }
    }
}
