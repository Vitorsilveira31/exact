// contract/lower/src/options.rs
#include "lower.h"

// The first attribute named `name`, or null.
static const struct ast_attr *options_find_attr(struct ast_attr_list attrs, const char *name) {
    for (uint32_t i = 0; i < attrs.count; i++)
        if (slice_is(attrs.at[i].name, name))
            return &attrs.at[i];
    return nullptr;
}

// An `id` attribute whose value is a literal, not empty.
static bool options_literal_id(const struct ast_attr *a) {
    return slice_is(a->name, "id") && a->value.kind == EXPR_STR && a->value.str.text.length;
}

// options.rs:8-24
bool options_check_nesting(struct slice tag, struct slice_option parent, struct syntax_span span,
                           struct lower_error *error) {
    const bool option = slice_is(tag, "option");
    const bool optgroup = slice_is(tag, "optgroup");
    if (option && parent.some && slice_in(parent.value, "select", "optgroup", "datalist"))
        return true;
    if (optgroup && parent.some && slice_is(parent.value, "select"))
        return true;
    struct slice message;
    if (optgroup && parent.some && slice_is(parent.value, "optgroup"))
        message = TEXT("an `optgroup` holds no other `optgroup`: put both directly in the `select`");
    else if (option)
        message = TEXT("`option` belongs in a `select` or a `datalist`");
    else if (optgroup)
        message = TEXT("`optgroup` belongs in a `select`");
    else if (parent.some && slice_is(parent.value, "datalist"))
        message = format("a `datalist` holds `option`s, not `{}`", tag);
    else if (parent.some && slice_is(parent.value, "select"))
        message = format("a `select` holds `option`s and `optgroup`s, not `{}`", tag);
    else if (parent.some && slice_is(parent.value, "optgroup"))
        message = format("an `optgroup` holds `option`s, not `{}`", tag);
    else
        return true;
    return error_err(TEXT("lower-option-parent"), message, span, error);
}

// options.rs:27-56
bool options_check_optgroup(struct slice tag, struct ast_attr_list attrs, struct syntax_span span,
                            struct lower_error *error) {
    if (!slice_is(tag, "optgroup"))
        return true;
    for (uint32_t i = 0; i < attrs.count; i++) {
        const struct ast_attr *a = &attrs.at[i];
        if (slice_in(a->name, "label", "disabled", "id", "testId") || slice_starts(a->name, TEXT("data-")))
            continue;
        return error_err(TEXT("lower-attr-tag"),
                         format("`optgroup` takes no `{}`: the platform draws its heading. It takes `label`, "
                                "`disabled`, `id`, `testId` and `data-*`",
                                a->name),
                         a->span, error);
    }
    if (!options_find_attr(attrs, "label"))
        return error_err(TEXT("lower-attr-value"),
                         TEXT("`optgroup` needs a `label`, the heading over its options: `optgroup "
                              "label=\"Installed\":`"),
                         span, error);
    return true;
}

// options.rs:58-60
bool options_datalist_attr(struct slice name) {
    return slice_in(name, "id", "testId") || slice_starts(name, TEXT("data-"));
}

// options.rs:64-118
bool options_check_datalist(struct slice tag, struct slice_option parent, struct expr_list positional,
                            struct ast_attr_list attrs, struct ast_node_list children,
                            struct syntax_span span, struct lower_error *error) {
    if (slice_is(tag, "option") && parent.some && slice_is(parent.value, "datalist")) {
        if (!positional.count && !children.count && !options_find_attr(attrs, "value"))
            return error_err(
                TEXT("lower-option-value"),
                TEXT("an `option` of a `datalist` needs a `value` or a text: `option value=\"5\"`"), span,
                error);
        const struct ast_attr *selected = options_find_attr(attrs, "selected");
        if (selected)
            return error_err(
                TEXT("lower-attr-tag"),
                TEXT("an `option` of a `datalist` takes no `selected`: the `input` that names the "
                     "list holds the value"),
                selected->span, error);
        if (children.count > 1)
            return error_err(TEXT("lower-option-text"),
                             TEXT("an `option` of a `datalist` has one line: a string or one `text`"), span,
                             error);
    }
    if (!slice_is(tag, "datalist"))
        return true;
    for (uint32_t i = 0; i < attrs.count; i++) {
        const struct ast_attr *a = &attrs.at[i];
        if (!options_datalist_attr(a->name))
            return error_err(TEXT("lower-attr-tag"),
                             format("`datalist` takes no `{}`: it shows nothing itself. It takes `id`, "
                                    "`testId` and `data-*`",
                                    a->name),
                             a->span, error);
    }
    for (uint32_t i = 0; i < attrs.count; i++)
        if (options_literal_id(&attrs.at[i]))
            return true;
    return error_err(TEXT("lower-attr-value"),
                     TEXT("a `datalist` needs a literal `id`, which an `input` names with `list`: `datalist "
                          "id=\"goals\"` and `list=\"goals\"`"),
                     span, error);
}

// options.rs:125-181
bool options_held_text(struct slice tag, struct expr_list positional, struct ast_attr_list attrs,
                       struct ast_node_list children, struct syntax_span span,
                       struct expr_bool_pair_option *out, struct lower_error *error) {
    if (!slice_is(tag, "option")) {
        *out = (struct expr_bool_pair_option){};
        return true;
    }
    const struct ast_attr *rows = options_find_attr(attrs, "rows");
    if (rows)
        return error_err(TEXT("lower-attr-tag"), TEXT("`rows` belongs on a `textarea`"), rows->span, error);
    if (!children.count) {
        *out = (struct expr_bool_pair_option){};
        return true;
    }
    // Each child is a plain `text` element, or the whole list is refused.
    struct expr_list lines = {};
    bool plain = true;
    for (uint32_t i = 0; i < children.count && plain; i++) {
        const struct ast_node *node = &children.at[i];
        if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "text")
            && node->element.positional.count == 1 && !node->element.attrs.count
            && !node->element.children.count)
            PUSH(&lines, expr_clone(&node->element.positional.at[0]));
        else
            plain = false;
    }
    if (plain && lines.count == 1 && !positional.count) {
        *out = (struct expr_bool_pair_option){true, {lines.at[0], false}};
        return true;
    }
    if (!plain || lines.count != 2 || positional.count)
        return error_err(
            TEXT("lower-option-text"),
            TEXT("an `option` holds a string, one `text`, or two: its title and the line under it. "
                 "The menu draws them, so they take no attributes, and an `option` holds nothing else"),
            span, error);
    const struct expr *title = &lines.at[0];
    const struct expr *line = &lines.at[1];
    if (!options_find_attr(attrs, "value"))
        return error_err(
            TEXT("lower-option-value"),
            TEXT("an `option` with two `text`s needs a `value`: without one HTML takes both texts as "
                 "its value"),
            span, error);
    if (title->kind == EXPR_STR && line->kind == EXPR_STR) {
        struct expr value = {EXPR_STR,
                             .str = {format("{}{}{}", title->str.text, OPTIONS_LINE, line->str.text), span}};
        *out = (struct expr_bool_pair_option){true, {value, true}};
        return true;
    }
    struct template_part_list parts = {};
    PUSH(&parts, ((struct template_part){.kind = TEMPLATE_PART_EXPR, .expr = expr_clone(title)}));
    PUSH(&parts, ((struct template_part){.kind = TEMPLATE_PART_TEXT, .text = OPTIONS_LINE}));
    PUSH(&parts, ((struct template_part){.kind = TEMPLATE_PART_EXPR, .expr = expr_clone(line)}));
    struct expr value = {EXPR_TEMPLATE, .template = {parts, span}};
    *out = (struct expr_bool_pair_option){true, {value, true}};
    return true;
}
