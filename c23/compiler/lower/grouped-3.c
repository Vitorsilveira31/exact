// contract/lower/src/grouped.rs
#include "lower.h"

#define NAMED_SYMBOL TEXT("symbol")

// grouped.rs:886-915
struct slice_option grouped_symbol(struct lower_cx *cx, const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct slice_option){};
    struct slice tag = node->element.tag;
    const struct expr *first = FIRST(node->element.positional);
    if (slice_is(tag, "image") && first && first->kind == EXPR_STR) {
        struct slice role;
        if (!slice_strip_prefix(first->str.text, TEXT("symbol:"), &role))
            return (struct slice_option){};
        struct slice_option named = cx ? icons_role_or_accessory(cx, role) : generated_symbol_role(role);
        if (named.some)
            role = named.value;
        if (slice_is(role, "forward-chevron"))
            return (struct slice_option){true, TEXT("chevron.forward")};
        if (slice_is(role, "info"))
            return (struct slice_option){true, TEXT("info.circle")};
        struct slice rest;
        if (slice_strip_prefix(role, TEXT("sf/"), &rest))
            role = rest;
        return (struct slice_option){true, role};
    }
    if (slice_is(tag, "image") && first && first->kind == EXPR_TEMPLATE) {
        const struct template_part *part = FIRST(first->template.parts);
        if (part && part->kind == TEMPLATE_PART_TEXT && slice_starts(part->text, TEXT("symbol:")))
            return (struct slice_option){true, NAMED_SYMBOL};
    }
    return (struct slice_option){};
}

// grouped.rs:918-924
struct slice_option grouped_accessory(struct slice apple) {
    if (slice_in(apple, "chevron.forward", "chevron.right"))
        return (struct slice_option){true, TEXT("disclosure")};
    if (slice_is(apple, "checkmark"))
        return (struct slice_option){true, TEXT("checkmark")};
    return (struct slice_option){};
}

// grouped.rs:926-948
struct ast_node grouped_with(const struct ast_node *node, struct ast_attr_list sheet) {
    if (node->kind != AST_NODE_ELEMENT)
        return ast_node_clone(node);
    EXTEND(&sheet, ast_attr_list_clone(node->element.attrs));
    return (struct ast_node){
        .kind = AST_NODE_ELEMENT,
        .element =
            {
                .tag = node->element.tag,
                .positional = expr_list_clone(node->element.positional),
                .attrs = sheet,
                .children = ast_node_list_clone(node->element.children),
                .span = node->element.span,
                .instance = node->element.instance,
            },
    };
}

// The attribute `a` with its name and number value, as `grouped_grown_field` writes it.
static struct ast_attr grown_longhand(const struct ast_attr *a, struct slice name, double value) {
    return (struct ast_attr){
        .name = name,
        .value = {.kind = EXPR_NUMBER, .number = {value, a->span}},
        .span = a->span,
        .written = a->written,
    };
}

// grouped.rs:953-980
struct ast_node_option grouped_grown_field(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return (struct ast_node_option){};
    const struct ast_attr_list *attrs = &node->element.attrs;
    bool found = false;
    uint32_t flex = 0;
    for (uint32_t i = 0; i < attrs->count; i++) {
        if (slice_is(attrs->at[i].name, "flex")) {
            found = true;
            flex = i;
        }
    }
    if (!found)
        return (struct ast_node_option){};
    const struct expr *value = &attrs->at[flex].value;
    double grow;
    if (value->kind == EXPR_STR) {
        if (!slice_f64(slice_trim(value->str.text), &grow))
            return (struct ast_node_option){};
    } else {
        struct f64_option number = values_numeric_literal(value);
        if (!number.some)
            return (struct ast_node_option){};
        grow = number.value;
    }
    for (uint32_t i = flex; i < attrs->count; i++) {
        if (slice_is(attrs->at[i].name, "flex-basis"))
            return (struct ast_node_option){};
    }
    struct ast_node out = ast_node_clone(node);
    struct ast_attr_list *out_attrs = &out.element.attrs;
    struct ast_attr a = out_attrs->at[flex];
    REMOVE(out_attrs, flex, 1);
    INSERT(out_attrs, flex, grown_longhand(&a, TEXT("flex-grow"), grow));
    INSERT(out_attrs, flex + 1, grown_longhand(&a, TEXT("flex-shrink"), 1.0));
    return (struct ast_node_option){true, out};
}

// grouped.rs:984-986
struct expr grouped_by_flag(struct ast_attr_list attrs, struct slice name, struct slice yes,
                            struct expr otherwise, struct syntax_span span) {
    return grouped_flagged(attrs, name, (struct expr){.kind = EXPR_STR, .str = {yes, span}}, otherwise, span);
}

// grouped.rs:989-1007
struct expr grouped_flagged(struct ast_attr_list attrs, struct slice name, struct expr yes,
                            struct expr otherwise, struct syntax_span span) {
    const struct ast_attr *found = nullptr;
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            found = a;
    if (!found)
        return otherwise;
    if (found->value.kind == EXPR_BOOL)
        return found->value.bool_.value ? yes : otherwise;
    return (struct expr){
        .kind = EXPR_TERNARY,
        .ternary = {BOX(expr_clone(&found->value)), BOX(yes), BOX(otherwise), span},
    };
}

// grouped.rs:1010-1012
struct ast_attr_option grouped_separator(bool separated, struct syntax_span span) {
    if (!separated)
        return (struct ast_attr_option){};
    return (struct ast_attr_option){
        true,
        grouped_attr(TEXT("grouped-row-separator"), (struct expr){.kind = EXPR_BOOL, .bool_ = {true, span}},
                     span),
    };
}

// grouped.rs:1022-1031
struct ast_node grouped_row(const struct ast_node *node, bool separated, struct grouped_class_rows class) {
    struct ast_node_option adjusted = actions_setting_row(class, node);
    if (adjusted.some)
        node = &adjusted.value;
    struct ast_node_option paired = pair_laid_out(node, class);
    if (paired.some)
        node = &paired.value;
    struct ast_node_option own = row_look_yielded(node);
    if (own.some)
        return grouped_styled(&own.value, separated, class);
    return grouped_styled(node, separated, class);
}

// grouped.rs:1036-1093
struct ast_node grouped_disclosed(const struct ast_node *node, bool separated,
                                  struct grouped_class_rows class, struct ast_attr_list sheet) {
    struct syntax_span span = ast_node_span(node);
    struct ast_attr_option divider = grouped_separator(separated, span);
    if (divider.some)
        PUSH(&sheet, divider.value);
    struct ast_node out = grouped_with(node, sheet);
    if (out.kind != AST_NODE_ELEMENT)
        return out;
    struct ast_node_list *children = &out.element.children;
    // `Lowerer::disclosure` refuses any other first child.
    if (!children->count || !grouped_is(&children->at[0], TEXT("summary")))
        return out;
    struct ast_node_list content = COPY(SUBLIST(*children, 1, children->count));
    children->count = 1;
    children->at[0] = grouped_row(&children->at[0], false, class);
    if (class.cx && !class.cx->native_scene) {
        // A browser draws its marker only while the summary is a list item.
        struct slice_list flex = LIST_OF(
            struct slice_list, format("{}display", GROUPED_MARK), format("{}flex-direction", GROUPED_MARK),
            format("{}align-items", GROUPED_MARK), format("{}gap", GROUPED_MARK));
        struct ast_node *summary = &children->at[0];
        if (summary->kind == AST_NODE_ELEMENT) {
            RETAIN(a, &summary->element.attrs, !slice_list_has(flex, a->name));
        }
    }
    if (content.count) {
        bool lined = class.cx && class.cx->shortcut_platform.some
                     && slice_is(class.cx->shortcut_platform.value, "ios");
        struct slice left = lined ? TEXT("margin-left") : TEXT("padding-left");
        struct slice right = lined ? TEXT("margin-right") : TEXT("padding-right");
        struct ast_attr_list attrs = LIST_OF(
            struct ast_attr_list, grouped_s(TEXT("box-sizing"), TEXT("border-box"), span),
            grouped_m(left, TEXT("row-inset"), span), grouped_m(right, TEXT("row-padding-end"), span),
            grouped_m(TEXT("padding-bottom"), TEXT("row-padding-block"), span),
            grouped_s(TEXT("font-size"), GROUPED_BODY, span), grouped_s(TEXT("color"), GROUPED_LABEL, span));
        if (lined) {
            EXTEND(&attrs, LIST_OF(struct ast_attr_list,
                                   grouped_m(TEXT("padding-top"), TEXT("row-padding-block"), span),
                                   grouped_n(TEXT("border-top-width"), 1.0, span),
                                   grouped_s(TEXT("border-top-style"), TEXT("solid"), span),
                                   grouped_m(TEXT("border-top-color"), TEXT("separator"), span)));
        }
        PUSH(children, {
                           .kind = AST_NODE_ELEMENT,
                           .element =
                               {
                                   .tag = TEXT("column"),
                                   .positional = {},
                                   .attrs = attrs,
                                   .children = content,
                                   .span = span,
                                   .instance = out.element.instance,
                               },
                       });
    }
    return out;
}
