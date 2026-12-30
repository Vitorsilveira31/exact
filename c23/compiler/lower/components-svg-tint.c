// contract/lower/src/components_svg_tint.rs
#include "lower.h"

static bool components_svg_tint_proved_tint_expr(const struct expr *expr);

// components_svg_tint.rs:22-24
static bool components_svg_tint_fixed_attr(const struct ast_attr *a) {
    return slice_is(a->name, "color") || a->value.kind == EXPR_STR || a->value.kind == EXPR_NUMBER
           || a->value.kind == EXPR_BOOL;
}

// components_svg_tint.rs:131
static bool components_svg_tint_declares_prop(const struct ast_component *c, struct slice name) {
    EACH (prop, c->props)
        if (slice_equal(prop->name, name))
            return true;
    return false;
}

// components_svg_tint.rs:12-38
bool components_svg_tint_is_self_contained_svg_component(const struct ast_component *c) {
    if (c->view.count != 1 || c->view.at[0].kind != AST_NODE_ELEMENT)
        return false;
    const struct ast_node *node = &c->view.at[0];
    if (c->states.count || c->actions.count || !slice_is(node->element.tag, "svg"))
        return false;
    EACH (a, node->element.attrs)
        if (!slice_in(a->name, "width", "height") && !components_svg_tint_fixed_attr(a))
            return false;
    struct ast_node_ref_list inner = ast_node_walk(node->element.children);
    EACH (n, inner) {
        const struct ast_node *child = *n;
        if (child->kind != AST_NODE_ELEMENT || !slice_list_has(SVG_INNER_TAGS, child->element.tag))
            return false;
        EACH (a, child->element.attrs)
            if (!components_svg_tint_fixed_attr(a))
                return false;
    }
    return true;
}

// components_svg_tint.rs:41-64
struct slice_option components_svg_tint_direct_svg_tint_prop(struct slice node_tag, const struct ast_attr *a,
                                                             struct generated_style_id_list rows,
                                                             struct slice_types_ty_ref_map props,
                                                             struct slice_expr_ref_map derives) {
    if (!slice_is(a->name, "color") || rows.count != 1 || rows.at[0] != GENERATED_STYLE_ID_TEXT_COLOR)
        return (struct slice_option){};
    if (!slice_in(node_tag, "svg", "path"))
        return (struct slice_option){};
    const struct expr *value = components_svg_tint_strip_typed(&a->value);
    if (value->kind != EXPR_IDENT)
        return (struct slice_option){};
    struct slice name = value->ident.name;
    if (slice_expr_ref_map_has(derives, name))
        return (struct slice_option){};
    const struct types_ty **ty = slice_types_ty_ref_map_get(props, name);
    if (!ty || (*ty)->kind != TYPES_TY_STRING)
        return (struct slice_option){};
    return (struct slice_option){true, name};
}

// components_svg_tint.rs:67-72
const struct expr *components_svg_tint_strip_typed(const struct expr *e) {
    while (e->kind == EXPR_TYPED)
        e = e->typed.value;
    return e;
}

// components_svg_tint.rs:77-107
// Whether a caller's tint argument expression is proved to evaluate exclusively to static color
// string leaves (literal hex, design token, `light-dark(...)`, `currentColor`, role, or
// conditional branches over them) with no unrewritten composite `var(...)` call.
static bool components_svg_tint_proved_tint_expr(const struct expr *expr) {
    struct expr_ref_list pending = {};
    PUSH(&pending, expr);
    while (pending.count) {
        const struct expr *cur = components_svg_tint_strip_typed(*POP(&pending));
        switch (cur->kind) {
        case EXPR_TERNARY:
            PUSH(&pending, cur->ternary.no);
            PUSH(&pending, cur->ternary.yes);
            break;
        case EXPR_MATCH:
            PUSH(&pending, cur->match.none);
            PUSH(&pending, cur->match.some);
            break;
        case EXPR_LET:
            PUSH(&pending, cur->let.body);
            break;
        case EXPR_STR:
            // Unrewritten composite `var(--...)` relies on `var_tokens::carry`; keep it inline.
            if (slice_contains(slice_ascii_lower(cur->str.text), TEXT("var(")))
                return false;
            break;
        default:
            return false;
        }
    }
    return true;
}

// components_svg_tint.rs:110-123
bool components_svg_tint_use_tint_proved(struct slice name, struct ast_attr_list args,
                                         struct slice_slice_set_map svg_tint_props) {
    struct slice_set *required = slice_slice_set_map_get(svg_tint_props, name);
    if (!required)
        return true;
    EACH (prop, *required) {
        bool proved = false;
        EACH (a, args) {
            if (slice_equal(a->name, *prop)) {
                proved = components_svg_tint_proved_tint_expr(&a->value);
                break;
            }
        }
        if (!proved)
            return false;
    }
    return true;
}

// components_svg_tint.rs:127-148
bool components_svg_tint_has_inline_unproved_svg_tint(const struct ast_component *target,
                                                      struct ast_attr_list args) {
    if (!components_svg_tint_is_self_contained_svg_component(target))
        return false;
    struct ast_node_ref_list nodes = ast_node_walk(target->view);
    EACH (n, nodes) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_ELEMENT || !slice_in(node->element.tag, "svg", "path"))
            continue;
        EACH (a, node->element.attrs) {
            if (!slice_is(a->name, "color"))
                continue;
            const struct expr *value = components_svg_tint_strip_typed(&a->value);
            if (value->kind != EXPR_IDENT || !components_svg_tint_declares_prop(target, value->ident.name))
                continue;
            bool proved = false;
            EACH (arg, args) {
                if (slice_equal(arg->name, value->ident.name)) {
                    proved = components_svg_tint_proved_tint_expr(&arg->value);
                    break;
                }
            }
            if (!proved)
                return true;
        }
    }
    return false;
}
