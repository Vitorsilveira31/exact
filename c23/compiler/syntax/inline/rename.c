// contract/syntax/src/inline/rename.rs
#include "../syntax.h"

// Renames the locals of `e` with the map that `context` points to.
static struct expr rename_local_expr(void *context, const struct expr *e) {
    return subst_renamed_locals(e, *(const struct slice_slice_map *)context);
}

// rename.rs:4-14
struct ast_attr_list rename_renamed_values(struct ast_attr_list attrs, struct slice_slice_map map) {
    struct ast_attr_list out = {};
    EACH (a, attrs)
        PUSH(&out, {.name = a->name,
                    .value = subst_renamed_locals(&a->value, map),
                    .span = a->span,
                    .written = a->written});
    return out;
}

// rename.rs:28-182
static struct ast_node rename_node(const struct ast_node *node, struct slice_slice_map map, uint32_t n,
                                   struct slice_set discarded_slots) {
    switch (node->kind) {
    case AST_NODE_ELEMENT: {
        struct expr_list positional = {};
        EACH (e, node->element.positional)
            PUSH(&positional, rename_map_positional(node->element.tag, e, rename_local_expr, &map));
        struct ast_attr_list attrs = {};
        EACH (a, node->element.attrs)
            PUSH(&attrs, {.name = a->name,
                          .value = rename_map_attr_value(a, rename_local_expr, &map),
                          .span = a->span,
                          .written = a->written});
        struct ast_node_list children = rename_nodes(node->element.children, map, n, discarded_slots);
        return (struct ast_node){.kind = AST_NODE_ELEMENT,
                                 .element = {.tag = node->element.tag,
                                             .positional = positional,
                                             .attrs = attrs,
                                             .children = children,
                                             .span = node->element.span,
                                             .instance = node->element.instance}};
    }
    case AST_NODE_USE: {
        struct ast_attr_list args = rename_renamed_values(node->use.args, map);
        // A fill no one renders is not copied; one placeholder keeps the
        // span `syntax-no-slot` names for a slotless component.
        struct ast_node_list children = {};
        if (slice_set_has(discarded_slots, node->use.name)) {
            if (node->use.children.count) {
                struct ast_node placeholder = {.kind = AST_NODE_CHILDREN,
                                               .children = {ast_node_span(&node->use.children.at[0])}};
                PUSH(&children, placeholder);
            }
        } else {
            children = rename_nodes(node->use.children, map, n, discarded_slots);
        }
        return (struct ast_node){
            .kind = AST_NODE_USE,
            .use = {.name = node->use.name, .args = args, .children = children, .span = node->use.span}};
    }
    case AST_NODE_CHILDREN:
        return (struct ast_node){.kind = AST_NODE_CHILDREN, .children = {node->children.span}};
    case AST_NODE_WHEN: {
        struct expr cond = subst_renamed_locals(&node->when.cond, map);
        struct ast_node_list then = rename_nodes(node->when.then, map, n, discarded_slots);
        struct ast_node_list otherwise = rename_nodes(node->when.otherwise, map, n, discarded_slots);
        return (struct ast_node){.kind = AST_NODE_WHEN,
                                 .when = {.tag = node->when.tag,
                                          .cond = cond,
                                          .then = then,
                                          .otherwise = otherwise,
                                          .span = node->when.span}};
    }
    case AST_NODE_EACH: {
        struct slice_slice_map inner = slice_slice_map_clone(map);
        struct slice fresh = vnext_view_binder(node->each.var, map, n);
        slice_slice_map_put(&inner, node->each.var, fresh);
        struct slice_option index = {};
        if (node->each.index.some) {
            index.some = true;
            index.value = vnext_view_binder(node->each.index.value, map, n);
            slice_slice_map_put(&inner, node->each.index.value, index.value);
        }
        struct expr list = subst_renamed_locals(&node->each.list, map);
        struct expr key = subst_renamed_locals(&node->each.key, inner);
        struct ast_node_list body = rename_nodes(node->each.body, inner, n, discarded_slots);
        return (struct ast_node){.kind = AST_NODE_EACH,
                                 .each = {.tag = node->each.tag,
                                          .var = fresh,
                                          .index = index,
                                          .list = list,
                                          .key = key,
                                          .body = body,
                                          .span = node->each.span}};
    }
    case AST_NODE_MATCH: {
        struct slice_slice_map inner = slice_slice_map_clone(map);
        struct slice fresh = vnext_view_binder(node->match.some.first, map, n);
        slice_slice_map_put(&inner, node->match.some.first, fresh);
        struct expr subject = subst_renamed_locals(&node->match.subject, map);
        struct ast_node_list some = rename_nodes(node->match.some.second, inner, n, discarded_slots);
        struct ast_node_list none = rename_nodes(node->match.none, map, n, discarded_slots);
        return (struct ast_node){.kind = AST_NODE_MATCH,
                                 .match = {.tag = node->match.tag,
                                           .subject = subject,
                                           .some = {.first = fresh, .second = some},
                                           .none = none,
                                           .span = node->match.span}};
    }
    case AST_NODE_MATCH_ARMS:
        return vnext_rename_match_arms(node->match_arms.tag, &node->match_arms.subject,
                                       node->match_arms.outcome, node->match_arms.arms, node->match_arms.span,
                                       map, n, discarded_slots);
    case AST_NODE_EMPTY:
        return (struct ast_node){.kind = AST_NODE_EMPTY, .empty = node->empty};
    case AST_NODE_HOLE:
        return (struct ast_node){.kind = AST_NODE_HOLE, .hole = node->hole};
    case AST_NODE_SLOT:
        return (struct ast_node){.kind = AST_NODE_SLOT,
                                 .slot = {.name = node->slot.name, .span = node->slot.span}};
    case AST_NODE_LET:
        return vnext_rename_let(node->let.name, &node->let.value, node->let.body, node->let.span, map, n,
                                discarded_slots);
    case AST_NODE_WITH_STYLE:
        return vnext_rename_with_style(node->with_style.attrs, node->with_style.body, node->with_style.span,
                                       map, n, discarded_slots);
    case AST_NODE_SECTION:
        return vnext_rename_section(node->section.name, node->section.attrs,
                                    node->section.when.some ? &node->section.when.value : nullptr,
                                    node->section.body, node->section.span, map, n, discarded_slots);
    }
    UNREACHABLE("rename_node: unknown node kind");
}

// rename.rs:19-184
struct ast_node_list rename_nodes(struct ast_node_list nodes, struct slice_slice_map map, uint32_t n,
                                  struct slice_set discarded_slots) {
    // View binders must differ from lifted declarations as well as parent names:
    // a substituted derive or provider still reads its component's scope.
    // Borrow renamed strings directly; subst_expr retains each reference's span.
    struct ast_node_list out = {};
    EACH (node, nodes)
        PUSH(&out, rename_node(node, map, n, discarded_slots));
    return out;
}

// Class names, surface names and transfer constructors are syntax. Share only their values.
// rename.rs:195-204
struct attr_value rename_attr_value(const struct ast_attr *a) {
    if (slice_is(a->name, "class") && a->value.kind == EXPR_TERNARY)
        return (struct attr_value){.kind = ATTR_VALUE_CLASS_CHOICE, .class_choice = &a->value};
    if (slice_in(a->name, "surface", "dataTransfer") && a->value.kind == EXPR_CALL)
        return (struct attr_value){
            .kind = ATTR_VALUE_ATTRIBUTE_CALL,
            .attribute_call = {a->value.call.name, a->value.call.args, a->value.call.span}};
    if (slice_in(a->name, "class", "surface"))
        return (struct attr_value){.kind = ATTR_VALUE_SYNTAX};
    return (struct attr_value){.kind = ATTR_VALUE_VALUE, .value = &a->value};
}

static void push_expr_ref(void *context, const struct expr *e) {
    struct expr_ref_list *out = context;
    PUSH(out, e);
}

// Expressions read by an attribute, excluding syntax such as class names.
// rename.rs:207-219
struct expr_ref_list rename_attribute_values(const struct ast_attr *a) {
    struct expr_ref_list out = {};
    struct attr_value value = rename_attr_value(a);
    if (value.kind == ATTR_VALUE_CLASS_CHOICE)
        class_for_each_cond(value.class_choice, push_expr_ref, &out);
    else if (value.kind == ATTR_VALUE_ATTRIBUTE_CALL)
        EACH (arg, value.attribute_call.args)
            PUSH(&out, arg);
    else if (value.kind == ATTR_VALUE_VALUE)
        PUSH(&out, value.value);
    return out;
}

// rename.rs:221-236
struct expr rename_map_attr_value(const struct ast_attr *a,
                                  struct expr (*f)(void *context, const struct expr *), void *context) {
    struct attr_value value = rename_attr_value(a);
    if (value.kind == ATTR_VALUE_CLASS_CHOICE)
        return class_map_conds(value.class_choice, f, context);
    if (value.kind == ATTR_VALUE_ATTRIBUTE_CALL) {
        struct expr_list fields = {};
        EACH (arg, value.attribute_call.args) {
            if (arg->kind == EXPR_NAMED_ARG && slice_is(a->name, "dataTransfer")) {
                struct expr renamed = f(context, arg->named_arg.value);
                PUSH(&fields,
                     {.kind = EXPR_NAMED_ARG,
                      .named_arg = {
                          .name = arg->named_arg.name, .value = BOX(renamed), .span = arg->named_arg.span}});
            } else {
                PUSH(&fields, f(context, arg));
            }
        }
        return (struct expr){
            .kind = EXPR_CALL,
            .call = {.name = value.attribute_call.name, .args = fields, .span = value.attribute_call.span}};
    }
    if (value.kind == ATTR_VALUE_SYNTAX)
        return expr_clone(&a->value);
    return f(context, value.value);
}

// rename.rs:238-244
struct expr rename_map_positional(struct slice tag, const struct expr *e,
                                  struct expr (*f)(void *context, const struct expr *), void *context) {
    if (controls_is_positional_keyword(tag, e))
        return expr_clone(e);
    return f(context, e);
}
