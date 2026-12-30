// contract/lower/src/svg/hoist.rs
#include "../lower.h"

enum : size_t { MAX_HOISTED_SVG_ARMS = 32 };

static bool hoist_any_when(struct ast_node_list nodes) {
    EACH (node, nodes)
        if (node->kind == AST_NODE_WHEN)
            return true;
    return false;
}

static bool hoist_any_folded_when(struct ast_node_ref_keyframes_limit_option_pair_list folded) {
    EACH (pair, folded)
        if (pair->first->kind == AST_NODE_WHEN)
            return true;
    return false;
}

// hoist.rs:49-57 (the closure `wrap_svg`)
static struct ast_node hoist_wrap(void *context, struct ast_node_list children) {
    const struct ast_node *node = context;
    return (struct ast_node){
        .kind = AST_NODE_ELEMENT,
        .element =
            {
                .tag = node->element.tag,
                .positional = expr_list_clone(node->element.positional),
                .attrs = ast_attr_list_clone(node->element.attrs),
                .children = children,
                .span = node->element.span,
                .instance = node->element.instance,
            },
    };
}

// hoist.rs:92-100 (the closure `arm`)
static bool hoist_arm(struct ast_node_ref_keyframes_limit_option_pair_list folded, uint32_t index,
                      struct ast_node_list children,
                      bool (*decide)(void *context, const struct expr *, struct bool_option *out,
                                     enum keyframes_limit *error),
                      void *decide_context, struct u32_set arm_owners,
                      struct ast_node (*wrap_svg)(void *context, struct ast_node_list),
                      void *wrap_svg_context, size_t *remaining_splits, struct ast_node_list *out) {
    // Substitute at the original paint position. Clone shapes only at the leaves.
    struct ast_node_ref_keyframes_limit_option_pair_list branch = {};
    struct ast_node_ref_keyframes_limit_option_pair_list items =
        svg_constant_children(children, decide, decide_context, arm_owners);
    for (uint32_t i = 0; i < index; i++)
        PUSH(&branch, folded.at[i]);
    EXTEND(&branch, items);
    for (uint32_t i = index + 1; i < folded.count; i++)
        PUSH(&branch, folded.at[i]);
    struct ast_node_option selected = hoist_distribute(branch, decide, decide_context, arm_owners, wrap_svg,
                                                       wrap_svg_context, remaining_splits);
    if (!selected.some)
        return false;
    PUSH(out, selected.value);
    return true;
}

// hoist.rs:15-59
struct ast_node_option hoist_conditional_svg(const struct ast_node *node,
                                             bool (*decide)(void *context, const struct expr *,
                                                            struct bool_option *out,
                                                            enum keyframes_limit *error),
                                             void *context, struct u32_set arm_owners) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "svg")
        || !hoist_any_when(node->element.children))
        return (struct ast_node_option){};

    struct ast_node_ref_keyframes_limit_option_pair_list folded =
        svg_constant_children(node->element.children, decide, context, arm_owners);
    if (!hoist_any_folded_when(folded) || !svg_plain_svg(node->element.children, arm_owners))
        return (struct ast_node_option){};

    // Each split replaces one leaf with two, including an empty drawing.
    size_t remaining_splits = MAX_HOISTED_SVG_ARMS - 1;
    return hoist_distribute(folded, decide, context, arm_owners, hoist_wrap, (void *)node, &remaining_splits);
}

// hoist.rs:61-109
struct ast_node_option hoist_distribute(struct ast_node_ref_keyframes_limit_option_pair_list folded,
                                        bool (*decide)(void *context, const struct expr *,
                                                       struct bool_option *out, enum keyframes_limit *error),
                                        void *decide_context, struct u32_set arm_owners,
                                        struct ast_node (*wrap_svg)(void *context, struct ast_node_list),
                                        void *wrap_svg_context, size_t *remaining_splits) {
    uint32_t index = 0;
    while (index < folded.count && folded.at[index].first->kind != AST_NODE_WHEN)
        index++;
    if (index == folded.count) {
        struct ast_node_list children = {};
        EACH (pair, folded)
            PUSH(&children, ast_node_clone(pair->first));
        return (struct ast_node_option){true, wrap_svg(wrap_svg_context, children)};
    }
    // Independent conditions would multiply the number of drawings.
    for (uint32_t j = index + 1; j < folded.count; j++)
        if (folded.at[j].first->kind == AST_NODE_WHEN)
            return (struct ast_node_option){};
    const struct ast_node *when = folded.at[index].first;
    if (folded.at[index].second.some)
        return (struct ast_node_option){};

    if (!*remaining_splits)
        return (struct ast_node_option){};
    (*remaining_splits)--;
    struct ast_node_list then = {};
    struct ast_node_list otherwise = {};
    if (!hoist_arm(folded, index, when->when.then, decide, decide_context, arm_owners, wrap_svg,
                   wrap_svg_context, remaining_splits, &then))
        return (struct ast_node_option){};
    if (!hoist_arm(folded, index, when->when.otherwise, decide, decide_context, arm_owners, wrap_svg,
                   wrap_svg_context, remaining_splits, &otherwise))
        return (struct ast_node_option){};
    return (struct ast_node_option){true,
                                    {.kind = AST_NODE_WHEN,
                                     .when = {.tag = when->when.tag,
                                              .cond = expr_clone(&when->when.cond),
                                              .then = then,
                                              .otherwise = otherwise,
                                              .span = when->when.span}}};
}
