// contract/syntax/src/normalize_vnext.rs
#include "syntax.h"

static struct ast_node_list normalize_vnext_substitute_fragment_children(struct ast_node_list nodes,
                                                                         struct ast_node_list fill);

// A boxed copy of a `match` outcome, as a node holds it.
static struct outcome_subject *clone_outcome(const struct outcome_subject *outcome) {
    return outcome ? BOX(outcome_subject_clone(outcome)) : nullptr;
}

// normalize_vnext.rs:956-1141
static bool expand_fragment_call(const struct ast_node *node, const struct fragment_decl *frag,
                                 struct slice_fragment_decl_ref_map frags, struct slice_list *stack,
                                 struct ast_node_list *out, struct syntax_error *error) {
    if (slice_list_has(*stack, node->element.tag)) {
        *error = (struct syntax_error){
            TEXT("syntax-fragment-cycle"),
            format("local fragment `{}` calls itself recursively; fragments must be acyclic",
                   node->element.tag),
            node->element.span};
        return false;
    }
    struct ast_node_list body = ast_node_list_clone(frag->body);
    if (node->element.children.count) {
        struct ast_node_list fill = {};
        TRY(normalize_vnext_expand_fragments(node->element.children, frags, stack, &fill, error));
        body = normalize_vnext_substitute_fragment_children(body, fill);
    }
    // Each parameter wraps the body in a `let`, so bindings stay shared and handler-safe.
    for (uint32_t idx = frag->params.count; idx-- > 0;) {
        const struct syntax_ast_param *param = &frag->params.at[idx];
        const struct ast_attr *given = nullptr;
        EACH (attr, node->element.attrs)
            if (slice_equal(attr->name, param->name)) {
                given = attr;
                break;
            }
        struct expr arg = {};
        if (given)
            arg = expr_clone(&given->value);
        else if (idx < node->element.positional.count)
            arg = expr_clone(&node->element.positional.at[idx]);
        else {
            *error = (struct syntax_error){
                TEXT("syntax-missing-prop"),
                format("fragment `{}` requires argument `{}`", frag->name, param->name), node->element.span};
            return false;
        }
        struct expr value = arg;
        if (param->ty.some)
            value = (struct expr){EXPR_TYPED,
                                  .typed = {BOX(arg), type_expr_clone(&param->ty.value), node->element.span}};
        struct ast_node binding = {.kind = AST_NODE_LET, .let = {param->name, value, body, param->span}};
        body = LIST_OF(struct ast_node_list, binding);
    }
    PUSH(stack, node->element.tag);
    struct ast_node_list expanded = {};
    TRY(normalize_vnext_expand_fragments(body, frags, stack, &expanded, error));
    POP(stack);
    EXTEND(out, expanded);
    return true;
}

// normalize_vnext.rs:956-1141
bool normalize_vnext_expand_fragments(struct ast_node_list nodes, struct slice_fragment_decl_ref_map frags,
                                      struct slice_list *stack, struct ast_node_list *out,
                                      struct syntax_error *error) {
    struct ast_node_list result = {};
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            const struct fragment_decl **frag = slice_fragment_decl_ref_map_get(frags, node->element.tag);
            if (frag) {
                TRY(expand_fragment_call(node, *frag, frags, stack, &result, error));
                break;
            }
            struct ast_node_list children = {};
            TRY(normalize_vnext_expand_fragments(node->element.children, frags, stack, &children, error));
            struct ast_node element = {.kind = AST_NODE_ELEMENT,
                                       .element = {node->element.tag,
                                                   expr_list_clone(node->element.positional),
                                                   ast_attr_list_clone(node->element.attrs), children,
                                                   node->element.span, node->element.instance}};
            PUSH(&result, element);
            break;
        }
        case AST_NODE_USE: {
            struct ast_node_list children = {};
            TRY(normalize_vnext_expand_fragments(node->use.children, frags, stack, &children, error));
            struct ast_node use = {
                .kind = AST_NODE_USE,
                .use = {node->use.name, ast_attr_list_clone(node->use.args), children, node->use.span}};
            PUSH(&result, use);
            break;
        }
        case AST_NODE_WHEN: {
            struct ast_node_list then = {};
            struct ast_node_list otherwise = {};
            TRY(normalize_vnext_expand_fragments(node->when.then, frags, stack, &then, error));
            TRY(normalize_vnext_expand_fragments(node->when.otherwise, frags, stack, &otherwise, error));
            struct ast_node when = {
                .kind = AST_NODE_WHEN,
                .when = {node->when.tag, expr_clone(&node->when.cond), then, otherwise, node->when.span}};
            PUSH(&result, when);
            break;
        }
        case AST_NODE_EACH: {
            struct ast_node_list body = {};
            TRY(normalize_vnext_expand_fragments(node->each.body, frags, stack, &body, error));
            struct ast_node each = {.kind = AST_NODE_EACH,
                                    .each = {node->each.tag, node->each.var, node->each.index,
                                             expr_clone(&node->each.list), expr_clone(&node->each.key), body,
                                             node->each.span}};
            PUSH(&result, each);
            break;
        }
        case AST_NODE_MATCH: {
            struct slice_ast_node_list_pair some = {.first = node->match.some.first};
            TRY(normalize_vnext_expand_fragments(node->match.some.second, frags, stack, &some.second, error));
            struct ast_node_list none = {};
            TRY(normalize_vnext_expand_fragments(node->match.none, frags, stack, &none, error));
            struct ast_node match = {
                .kind = AST_NODE_MATCH,
                .match = {node->match.tag, expr_clone(&node->match.subject), some, none, node->match.span}};
            PUSH(&result, match);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            struct view_match_arm_list arms = {};
            EACH (arm, node->match_arms.arms) {
                struct ast_node_list body = {};
                TRY(normalize_vnext_expand_fragments(arm->body, frags, stack, &body, error));
                struct view_match_arm copy = {match_pattern_clone(&arm->pattern), body, arm->span};
                PUSH(&arms, copy);
            }
            struct ast_node match_arms = {
                .kind = AST_NODE_MATCH_ARMS,
                .match_arms = {node->match_arms.tag, expr_clone(&node->match_arms.subject),
                               clone_outcome(node->match_arms.outcome), arms, node->match_arms.span}};
            PUSH(&result, match_arms);
            break;
        }
        case AST_NODE_LET: {
            struct ast_node_list body = {};
            TRY(normalize_vnext_expand_fragments(node->let.body, frags, stack, &body, error));
            struct ast_node let = {
                .kind = AST_NODE_LET,
                .let = {node->let.name, expr_clone(&node->let.value), body, node->let.span}};
            PUSH(&result, let);
            break;
        }
        case AST_NODE_WITH_STYLE: {
            struct ast_node_list body = {};
            TRY(normalize_vnext_expand_fragments(node->with_style.body, frags, stack, &body, error));
            struct ast_node with_style = {
                .kind = AST_NODE_WITH_STYLE,
                .with_style = {ast_attr_list_clone(node->with_style.attrs), body, node->with_style.span}};
            PUSH(&result, with_style);
            break;
        }
        case AST_NODE_SECTION: {
            struct ast_node_list body = {};
            TRY(normalize_vnext_expand_fragments(node->section.body, frags, stack, &body, error));
            struct ast_node section = {
                .kind = AST_NODE_SECTION,
                .section = {node->section.name, ast_attr_list_clone(node->section.attrs),
                            expr_option_clone(node->section.when), body, node->section.span}};
            PUSH(&result, section);
            break;
        }
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            PUSH(&result, ast_node_clone(node));
            break;
        }
    }
    *out = result;
    return true;
}

// normalize_vnext.rs:1143-1270
static struct ast_node_list normalize_vnext_substitute_fragment_children(struct ast_node_list nodes,
                                                                         struct ast_node_list fill) {
    struct ast_node_list out = {};
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_CHILDREN:
            EXTEND(&out, ast_node_list_clone(fill));
            break;
        case AST_NODE_ELEMENT: {
            struct ast_node element = {
                .kind = AST_NODE_ELEMENT,
                .element = {node->element.tag, expr_list_clone(node->element.positional),
                            ast_attr_list_clone(node->element.attrs),
                            normalize_vnext_substitute_fragment_children(node->element.children, fill),
                            node->element.span, node->element.instance}};
            PUSH(&out, element);
            break;
        }
        case AST_NODE_USE: {
            struct ast_node use = {
                .kind = AST_NODE_USE,
                .use = {node->use.name, ast_attr_list_clone(node->use.args),
                        normalize_vnext_substitute_fragment_children(node->use.children, fill),
                        node->use.span}};
            PUSH(&out, use);
            break;
        }
        case AST_NODE_WHEN: {
            struct ast_node when = {
                .kind = AST_NODE_WHEN,
                .when = {node->when.tag, expr_clone(&node->when.cond),
                         normalize_vnext_substitute_fragment_children(node->when.then, fill),
                         normalize_vnext_substitute_fragment_children(node->when.otherwise, fill),
                         node->when.span}};
            PUSH(&out, when);
            break;
        }
        case AST_NODE_EACH: {
            struct ast_node each = {
                .kind = AST_NODE_EACH,
                .each = {node->each.tag, node->each.var, node->each.index, expr_clone(&node->each.list),
                         expr_clone(&node->each.key),
                         normalize_vnext_substitute_fragment_children(node->each.body, fill),
                         node->each.span}};
            PUSH(&out, each);
            break;
        }
        case AST_NODE_MATCH: {
            struct slice_ast_node_list_pair some = {
                node->match.some.first,
                normalize_vnext_substitute_fragment_children(node->match.some.second, fill)};
            struct ast_node match = {
                .kind = AST_NODE_MATCH,
                .match = {node->match.tag, expr_clone(&node->match.subject), some,
                          normalize_vnext_substitute_fragment_children(node->match.none, fill),
                          node->match.span}};
            PUSH(&out, match);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            struct view_match_arm_list arms = {};
            EACH (arm, node->match_arms.arms) {
                struct view_match_arm copy = {match_pattern_clone(&arm->pattern),
                                              normalize_vnext_substitute_fragment_children(arm->body, fill),
                                              arm->span};
                PUSH(&arms, copy);
            }
            struct ast_node match_arms = {
                .kind = AST_NODE_MATCH_ARMS,
                .match_arms = {node->match_arms.tag, expr_clone(&node->match_arms.subject),
                               clone_outcome(node->match_arms.outcome), arms, node->match_arms.span}};
            PUSH(&out, match_arms);
            break;
        }
        case AST_NODE_LET: {
            struct ast_node let = {.kind = AST_NODE_LET,
                                   .let = {node->let.name, expr_clone(&node->let.value),
                                           normalize_vnext_substitute_fragment_children(node->let.body, fill),
                                           node->let.span}};
            PUSH(&out, let);
            break;
        }
        case AST_NODE_WITH_STYLE: {
            struct ast_node with_style = {
                .kind = AST_NODE_WITH_STYLE,
                .with_style = {ast_attr_list_clone(node->with_style.attrs),
                               normalize_vnext_substitute_fragment_children(node->with_style.body, fill),
                               node->with_style.span}};
            PUSH(&out, with_style);
            break;
        }
        case AST_NODE_SECTION: {
            struct ast_node section = {
                .kind = AST_NODE_SECTION,
                .section = {node->section.name, ast_attr_list_clone(node->section.attrs),
                            expr_option_clone(node->section.when),
                            normalize_vnext_substitute_fragment_children(node->section.body, fill),
                            node->section.span}};
            PUSH(&out, section);
            break;
        }
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            PUSH(&out, ast_node_clone(node));
            break;
        }
    }
    return out;
}

static struct ast_component *component_named(struct ast_component_list components, struct slice name) {
    EACH (c, components)
        if (slice_equal(c->name, name))
            return c;
    return nullptr;
}

static struct syntax_ast_param *prop_named(struct ast_component *c, struct slice name) {
    EACH (p, c->props)
        if (slice_equal(p->name, name))
            return p;
    return nullptr;
}

// normalize_vnext.rs:1272-1288
void normalize_vnext_mark_noops(struct ast_file *file) {
    struct v_next_syntax *vn = file->names.vnext;
    if (!vn)
        return;
    EACH (entry, vn->prop_defaults) {
        struct ast_component *owner = component_named(file->components, entry->key.first);
        struct syntax_ast_param *prop = owner ? prop_named(owner, entry->key.second) : nullptr;
        bool callback = prop && prop->ty.some && inline_is_callback(&prop->ty.value, file->shapes);
        if (entry->value.kind == EXPR_IDENT && slice_is(entry->value.ident.name, "noop") && callback)
            entry->value.ident.name = NOOP;
    }
}

struct declare_noop {
    struct slice owner, prop;
    struct ast_action action;
};
LIST(declare_noop_list, struct declare_noop);

// Whether `n` uses `owner` without giving it an argument named `prop`.
static bool use_omits_prop(const struct ast_node *n, struct slice owner, struct slice prop) {
    if (n->kind != AST_NODE_USE || !slice_equal(n->use.name, owner))
        return false;
    EACH (arg, n->use.args)
        if (slice_equal(arg->name, prop))
            return false;
    return true;
}

static bool any_use_omits_prop(struct ast_node_list view, struct slice owner, struct slice prop) {
    EACH (n, ast_node_walk(view))
        if (use_omits_prop(*n, owner, prop))
            return true;
    return false;
}

static bool declares_action(const struct ast_component *c, struct slice name) {
    EACH (a, c->actions)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// normalize_vnext.rs:1292-1350
void normalize_vnext_declare_noops(struct ast_file *file) {
    struct v_next_syntax *vn = file->names.vnext;
    if (!vn)
        return;
    struct declare_noop_list noops = {};
    EACH (entry, vn->prop_defaults) {
        if (entry->value.kind != EXPR_IDENT)
            continue;
        struct ast_component *owned = component_named(file->components, entry->key.first);
        struct syntax_ast_param *declared = owned ? prop_named(owned, entry->key.second) : nullptr;
        if (!declared || !declared->ty.some)
            continue;
        struct slice *marked = &entry->value.ident.name;
        if (!slice_starts(*marked, NOOP))
            continue;
        struct syntax_span span = entry->value.ident.span;
        struct type_expr *ty = &declared->ty.value;
        struct type_expr_list types = {};
        if (ty->kind == TYPE_EXPR_ACTION && ty->action.params.some) {
            types = type_expr_list_clone(ty->action.params.value);
        } else {
            // A bare `action` leaves its arguments open. The empty action takes none.
            struct syntax_span ty_span = type_expr_span(ty);
            *ty = (struct type_expr){.kind = TYPE_EXPR_ACTION,
                                     .action = {.params = {true, {}}, .span = ty_span}};
        }
        struct syntax_ast_param_list params = {};
        for (uint32_t i = 0; i < types.count; i++) {
            struct syntax_ast_param param = {format("_p{}", i), {true, types.at[i]}, span};
            PUSH(&params, param);
        }
        *marked = format("{}{}:{}", NOOP, entry->key.second, entry->key.first);
        struct ast_action action = {.name = *marked, .params = params, .span = span};
        struct declare_noop noop = {entry->key.first, entry->key.second, action};
        PUSH(&noops, noop);
    }
    if (!noops.count)
        return;
    // The root's outlet uses the components of the routes.
    const struct ast_component *root = FIRST(file->components);
    struct ast_node_list_option routed = {};
    if (root)
        routed = routes_expand_outlets(file, root->view);
    EACH (noop, noops) {
        for (uint32_t i = 0; i < file->components.count; i++) {
            struct ast_component *c = &file->components.at[i];
            struct ast_node_list view = i == 0 && routed.some ? routed.value : c->view;
            if (!any_use_omits_prop(view, noop->owner, noop->prop) || declares_action(c, noop->action.name))
                continue;
            PUSH(&c->actions, ast_action_clone(&noop->action));
        }
    }
}
