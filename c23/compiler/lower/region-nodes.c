// contract/lower/src/region_nodes.rs
#include "lower.h"

static bool lower_lowerer_lower_when_node(struct lower_lowerer *self, uint32_t tag, const struct expr *cond,
                                          struct ast_node_list then, struct ast_node_list otherwise,
                                          struct syntax_span span, struct u32_option parent,
                                          struct u32_option arm, uint32_t order,
                                          const struct types_scope *scope, uint16_t locals,
                                          struct slice_option parent_tag,
                                          struct keyframes_limit_option svg_limit, struct lower_error *error);
static bool lower_lowerer_lower_each_node(struct lower_lowerer *self, uint32_t tag, struct slice var,
                                          struct slice_option index, const struct expr *list,
                                          const struct expr *key, struct ast_node_list body,
                                          struct syntax_span span, struct u32_option parent,
                                          struct u32_option arm, uint32_t order,
                                          const struct types_scope *scope, uint16_t locals,
                                          struct slice_option parent_tag, struct lower_error *error);
static bool lower_lowerer_lower_match_node(struct lower_lowerer *self, uint32_t tag,
                                           const struct expr *subject,
                                           const struct slice_ast_node_list_pair *some,
                                           struct ast_node_list none, struct syntax_span span,
                                           struct u32_option parent, struct u32_option arm, uint32_t order,
                                           const struct types_scope *scope, uint16_t locals,
                                           struct slice_option parent_tag, struct lower_error *error);

// region_nodes.rs:7-145
bool lower_lowerer_lower_other_node(struct lower_lowerer *self, const struct ast_node *n,
                                    struct u32_option parent, struct u32_option arm, uint32_t order,
                                    const struct types_scope *scope, uint16_t locals,
                                    struct slice_option parent_tag, struct keyframes_limit_option svg_limit,
                                    struct lower_error *error) {
    switch (n->kind) {
    case AST_NODE_ELEMENT:
        UNREACHABLE("an element has a function of its own");
    case AST_NODE_USE:
        return lower_lowerer_lower_component_use(self, n->use.name, n->use.args, n->use.children, n->use.span,
                                                 parent, arm, order, scope, locals, parent_tag, error);
    case AST_NODE_CHILDREN:
        return lower_lowerer_lower_component_slot(self, n->children.span, parent, arm, order, error);
    case AST_NODE_EACH:
        // An inlined editor keeps its state and mutation in the key's own arm.
        if (ast_node_is_keyed_use(n) && !u32_set_has(self->sharing.mutation_arms, n->each.tag)
            && !(n->each.body.count == 1 && n->each.body.at[0].kind == AST_NODE_USE
                 && syntax_span_equal(n->each.body.at[0].use.span, n->each.span)))
            return error_err(TEXT("lower-component-key"),
                             TEXT("This call cannot keep a component frame for `key=`. Put the display in "
                                  "`for id in [selected] key=id:` and keep any task in the parent with "
                                  "`key=selected`."),
                             n->each.span, error);
        return lower_lowerer_lower_each_node(self, n->each.tag, n->each.var, n->each.index, &n->each.list,
                                             &n->each.key, n->each.body, n->each.span, parent, arm, order,
                                             scope, locals, parent_tag, error);
    case AST_NODE_WHEN:
        return lower_lowerer_lower_when_node(self, n->when.tag, &n->when.cond, n->when.then,
                                             n->when.otherwise, n->when.span, parent, arm, order, scope,
                                             locals, parent_tag, svg_limit, error);
    case AST_NODE_MATCH:
        return lower_lowerer_lower_match_node(self, n->match.tag, &n->match.subject, &n->match.some,
                                              n->match.none, n->match.span, parent, arm, order, scope, locals,
                                              parent_tag, error);
    case AST_NODE_MATCH_ARMS:
        return lower_lowerer_lower_match_arms(self, n->match_arms.tag, &n->match_arms.subject,
                                              n->match_arms.outcome, n->match_arms.arms, n->match_arms.span,
                                              parent, arm, order, scope, locals, parent_tag, error);
    case AST_NODE_LET: {
        size_t next_order = order;
        return lower_lowerer_lower_let_node(self, n->let.name, &n->let.value, n->let.body, n->let.span,
                                            parent, arm, &next_order, scope, locals, parent_tag, error);
    }
    case AST_NODE_WITH_STYLE: {
        size_t next_order = order;
        return lower_lowerer_lower_with_style_node(self, n->with_style.attrs, n->with_style.body, parent, arm,
                                                   &next_order, scope, locals, parent_tag, error);
    }
    case AST_NODE_EMPTY:
    case AST_NODE_SECTION:
    case AST_NODE_SLOT: {
        struct syntax_span span = n->kind == AST_NODE_EMPTY     ? n->empty
                                  : n->kind == AST_NODE_SECTION ? n->section.span
                                                                : n->slot.span;
        return error_err(TEXT("lower-unexpanded-node"),
                         TEXT("pre-expansion vNext node survived into lowering"), span, error);
    }
    case AST_NODE_HOLE:
        return error_err(TEXT("lower-typed-hole"), TEXT("typed hole `?` cannot be lowered into a plan"),
                         n->hole, error);
    }
    UNREACHABLE("every node kind is handled above");
}

// region_nodes.rs:149-181
static bool lower_lowerer_lower_when_node(
    struct lower_lowerer *self, uint32_t tag, const struct expr *cond, struct ast_node_list then,
    struct ast_node_list otherwise, struct syntax_span span, struct u32_option parent, struct u32_option arm,
    uint32_t order, const struct types_scope *scope, uint16_t locals, struct slice_option parent_tag,
    struct keyframes_limit_option svg_limit, struct lower_error *error) {
    struct u32_u32_types_scope_slice_option_option_tuple prepared = {};
    TRY(lower_lowerer_prepare_when(self, tag, cond, span, parent, arm, order, scope, locals, svg_limit,
                                   &prepared, error));
    size_t then_order = 0;
    lower_lowerer_nodes_ordered(self, then, (struct u32_option){}, (struct u32_option){true, prepared.first},
                                &then_order, &prepared.third, locals, parent_tag);
    if (prepared.fourth.some)
        self->route_arm_name = prepared.fourth.value;
    size_t otherwise_order = 0;
    lower_lowerer_nodes_ordered(self, otherwise, (struct u32_option){},
                                (struct u32_option){true, prepared.second}, &otherwise_order, &prepared.third,
                                locals, parent_tag);
    return true;
}

// region_nodes.rs:185-217
static bool lower_lowerer_lower_each_node(struct lower_lowerer *self, uint32_t tag, struct slice var,
                                          struct slice_option index, const struct expr *list,
                                          const struct expr *key, struct ast_node_list body,
                                          struct syntax_span span, struct u32_option parent,
                                          struct u32_option arm, uint32_t order,
                                          const struct types_scope *scope, uint16_t locals,
                                          struct slice_option parent_tag, struct lower_error *error) {
    struct u32_types_scope_slice_option_option_triple prepared = {};
    TRY(lower_lowerer_prepare_each(self, tag, var, index, list, key, span, parent, arm, order, scope, locals,
                                   &prepared, error));
    uint32_t arm0 = prepared.first;
    struct u32_expr_pair_option outer = TAKE(&self->list_actions.row);
    if (self->list_actions.actions.count > 0
        && ((self->row_depth == 1 && !outer.some)
            || (self->row_depth != 3 && parent_tag.some && slice_is(parent_tag.value, "list"))))
        self->list_actions.row = (struct u32_expr_pair_option){true, {arm0, expr_clone(key)}};
    size_t body_order = 0;
    lower_lowerer_nodes_ordered(self, body, (struct u32_option){}, (struct u32_option){true, arm0},
                                &body_order, &prepared.second, locals, parent_tag);
    self->list_actions.row = outer;
    if (prepared.third.some)
        self->route_entry_var = prepared.third.value;
    return true;
}

// region_nodes.rs:221-257
static bool lower_lowerer_lower_match_node(struct lower_lowerer *self, uint32_t tag,
                                           const struct expr *subject,
                                           const struct slice_ast_node_list_pair *some,
                                           struct ast_node_list none, struct syntax_span span,
                                           struct u32_option parent, struct u32_option arm, uint32_t order,
                                           const struct types_scope *scope, uint16_t locals,
                                           struct slice_option parent_tag, struct lower_error *error) {
    struct u32_u32_types_scope_types_scope_tuple prepared = {};
    TRY(lower_lowerer_prepare_match(self, tag, subject, some->first, span, parent, arm, order, scope, locals,
                                    &prepared, error));
    size_t some_order = 0;
    lower_lowerer_nodes_ordered(self, some->second, (struct u32_option){},
                                (struct u32_option){true, prepared.first}, &some_order, &prepared.third,
                                locals, parent_tag);
    size_t none_order = 0;
    lower_lowerer_nodes_ordered(self, none, (struct u32_option){}, (struct u32_option){true, prepared.second},
                                &none_order, &prepared.fourth, locals, parent_tag);
    return true;
}
