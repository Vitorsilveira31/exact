// contract/lower/src/components_drawings.rs
#include "lower.h"

enum : size_t { MAX_ARMS = 32 };

// Whether the component declares a prop called `name`.
static bool drawings_names_prop(const struct ast_component *c, struct slice name) {
    EACH (p, c->props)
        if (slice_equal(p->name, name))
            return true;
    return false;
}

// Whether `node` and every node under it has the shape of a drawing's element.
static bool drawings_all_shaped(const struct ast_node *node) {
    EACH (n, ast_node_walk((struct ast_node_list){(struct ast_node *)node, 1, 1}))
        if (!components_drawings_shape(*n))
            return false;
    return true;
}

static bool drawings_sized(const struct ast_attr *a) {
    return slice_in(a->name, "width", "height") || components_drawings_fixed(a);
}

static bool drawings_span_listed(struct syntax_span_list sites, struct syntax_span span) {
    EACH (site, sites)
        if (syntax_span_equal(*site, span))
            return true;
    return false;
}

// components_drawings.rs:21-44
struct drawings_option components_drawings_drawings(const struct ast_component *c) {
    if (c->view.count != 1 || c->view.at[0].kind != AST_NODE_ELEMENT)
        return (struct drawings_option){};
    const struct ast_node *node = &c->view.at[0];
    struct slice_set chosen_by = {};
    struct size_option arms = components_drawings_arms(node->element.children, &chosen_by);
    if (!arms.some)
        return (struct drawings_option){};
    bool props_only = true;
    EACH (name, chosen_by) {
        if (!drawings_names_prop(c, *name)) {
            props_only = false;
            break;
        }
    }
    bool sized = true;
    EACH (a, node->element.attrs) {
        if (!drawings_sized(a)) {
            sized = false;
            break;
        }
    }
    bool fits = slice_is(node->element.tag, "svg") && arms.value >= 2 && arms.value <= MAX_ARMS && sized
                && !c->states.count && !c->actions.count && props_only;
    if (!fits)
        return (struct drawings_option){};
    return (struct drawings_option){true, {arms.value, chosen_by}};
}

// components_drawings.rs:46-48
bool components_drawings_fixed(const struct ast_attr *a) {
    return a->value.kind == EXPR_STR || a->value.kind == EXPR_NUMBER || a->value.kind == EXPR_BOOL;
}

// components_drawings.rs:50-71
struct size_option components_drawings_arms(struct ast_node_list nodes, struct slice_set *read) {
    struct size_option found = {};
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = &nodes.at[i];
        if (node->kind == AST_NODE_WHEN && !found.some) {
            EACH (e, expr_walk(&node->when.cond))
                if ((*e)->kind == EXPR_IDENT)
                    slice_set_add(read, (*e)->ident.name);
            struct size_option then = components_drawings_arms(node->when.then, read);
            if (!then.some)
                return (struct size_option){};
            struct size_option otherwise = components_drawings_arms(node->when.otherwise, read);
            if (!otherwise.some)
                return (struct size_option){};
            found = (struct size_option){true, then.value + otherwise.value};
        } else if (node->kind == AST_NODE_ELEMENT && drawings_all_shaped(node)) {
            continue;
        } else {
            return (struct size_option){};
        }
    }
    return (struct size_option){true, found.some ? found.value : 1};
}

// components_drawings.rs:73-76
bool components_drawings_shape(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || !slice_list_has(SVG_INNER_TAGS, node->element.tag))
        return false;
    EACH (a, node->element.attrs)
        if (!components_drawings_fixed(a))
            return false;
    return true;
}

// components_drawings.rs:82-115
bool drawings_repay(const struct drawings *self, struct slice name, struct syntax_span_list sites,
                    struct ast_node_ref_list nodes, bool web) {
    size_t expanded = 0;
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = nodes.at[i];
        if (node->kind != AST_NODE_USE || !slice_equal(node->use.name, name)
            || !drawings_span_listed(sites, node->use.span))
            continue;
        bool settled = true;
        EACH (a, node->use.args)
            settled &= components_drawings_fixed(a) || !slice_set_has(self->chosen_by, a->name);
        expanded += settled ? 1 : self->arms;
    }
    if (web)
        return expanded >= self->arms * 2 + 10;
    return expanded * 4 > self->arms * 5 + sites.count;
}
