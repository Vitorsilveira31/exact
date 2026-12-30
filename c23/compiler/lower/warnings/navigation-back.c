// contract/lower/src/warnings/navigation_back.rs
#include "../lower.h"

// The attribute named `name` that is written last, or null.
static const struct ast_attr *navigation_back_attr(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// navigation_back.rs:10-61
void navigation_back_unnamed(const struct types_checked *checked, struct lower_error_list *out) {
    struct ast_node_list view = checked->expanded.root.view;
    const struct ast_node *first = FIRST(view);
    if (!first || first->kind != AST_NODE_ELEMENT)
        return;
    struct ast_attr_list attrs = first->element.attrs;
    if (!warnings_has(attrs, TEXT("navigationKey")))
        return;
    const struct ast_attr *back = navigation_back_attr(attrs, TEXT("navigationBack"));
    if (!back || back->value.kind != EXPR_STR)
        return;
    struct slice name = back->value.str.text;
    if (!name.length)
        return;

    struct slice_set ids = {}, test_ids = {};
    struct ast_node_ref_list walked = ast_node_walk(view);
    EACH (node, walked) {
        const struct ast_node *n = *node;
        if (n->kind == AST_NODE_ELEMENT) {
            struct ast_attr_list node_attrs = n->element.attrs;
            const struct ast_attr *id = navigation_back_attr(node_attrs, TEXT("id"));
            if (id) {
                if (id->value.kind != EXPR_STR)
                    return;
                slice_set_add(&ids, id->value.str.text);
            }
            struct slice_option test_id = warnings_literal(node_attrs, TEXT("testId"));
            if (test_id.some)
                slice_set_add(&test_ids, test_id.value);
        } else if (n->kind == AST_NODE_USE || n->kind == AST_NODE_CHILDREN) {
            return;
        }
    }
    if (slice_set_has(ids, name))
        return;

    struct slice_list candidates = {};
    EACH (id, ids)
        PUSH(&candidates, *id);
    bool tested = slice_set_has(test_ids, name);
    struct slice_option near = tested ? (struct slice_option){} : spelling_suggestion(name, candidates);
    struct slice repair;
    if (tested)
        repair =
            format("`testId=\"{}\"` names a control for tests and the agent; give it `id=\"{}\"` as well",
                   name, name);
    else if (near.some)
        repair = format(
            "did you mean `navigationBack=\"{}\"`? Otherwise give the intended control `id=\"{}\"` and a "
            "`press` handler",
            near.value, name);
    else
        repair = format(
            "give the intended control `id=\"{}\"` and a `press` handler, or omit `navigationBack` to use "
            "the fallback",
            name);
    PUSH(out,
         ((struct lower_error){
             TEXT("lower-navigation-back-id"),
             format("`navigationBack=\"{}\"` names a control's `id`, not an action, but no element in the "
                    "view has "
                    "that id. Back falls back to the root's `navigate` handler, or to the router's Back when "
                    "there "
                    "is no handler; {}. The control must be in the active route or outside every route, and "
                    "enabled, for Back to press it (docs/recipes/navigation-stack.md)",
                    name, repair),
             back->span,
         }));
}
