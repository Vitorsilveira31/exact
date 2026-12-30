// contract/types/src/closed.rs
#include "types.h"

static const struct slice CLOSED_BODY_TAGS_1[] = {
    TEXT("view"), TEXT("column"),   TEXT("row"),    TEXT("text"), TEXT("image"),
    TEXT("hr"),   TEXT("progress"), TEXT("button"), TEXT("link"),
};
static const struct slice_list CLOSED_BODY_TAGS = {(void *)CLOSED_BODY_TAGS_1, 9, 0};
static const struct slice CLOSED_ROOTS_1[] = {
    TEXT("view"), TEXT("column"), TEXT("row"), TEXT("text"), TEXT("progress"), TEXT("button"), TEXT("link"),
};
static const struct slice_list CLOSED_ROOTS = {(void *)CLOSED_ROOTS_1, 7, 0};
static const struct slice CLOSED_PLACED_ATTRS_1[] = {
    TEXT("-exact-menu-keys"),
    TEXT("-exact-menu-remove"),
    TEXT("a11y-merge"),
    TEXT("action"),
    TEXT("class"),
    TEXT("contextTarget"),
    TEXT("delete"),
    TEXT("historyswipe"),
    TEXT("listStyle"),
    TEXT("navigate"),
    TEXT("popover"),
    TEXT("requires"),
    TEXT("role"),
    TEXT("surface"),
    TEXT("swipeLeading"),
    TEXT("swipeTrailing"),
    TEXT("wrap-flow"),
};
static const struct slice_list CLOSED_PLACED_ATTRS = {(void *)CLOSED_PLACED_ATTRS_1, 17, 0};

static bool closed_attr_ok(const struct ast_attr *a);
static bool closed_stmts_pure_local(struct stmt_list stmts);
static bool closed_has_arg(struct ast_attr_list args, struct slice name);
static bool closed_all_complete(struct types_ty_list tys);
static bool closed_prop_complete(const struct types_ty *t);
static bool closed_action_ok(const struct ast_component *c, const struct ast_action *a);
static bool closed_node_ok(const struct ast_node *node);
static bool closed_control_named(const struct ast_node *node);
static void closed_taint_node(const struct ast_node *node, bool plain, bool bad, const struct ast_file *file,
                              struct slice_size_map by_name, struct slice_set closed,
                              struct slice_set *tainted);

// closed.rs:51-79
static bool closed_attr_ok(const struct ast_attr *a) {
    if (slice_list_has(CLOSED_PLACED_ATTRS, a->name) || slice_starts(a->name, TEXT("navigation"))
        || slice_starts(a->name, TEXT("aria-")) || slice_starts(a->name, TEXT(":"))
        || slice_contains(a->name, TEXT(":")))
        return false;
    EACH (e, expr_walk(&a->value))
        if ((*e)->kind == EXPR_IDENT && slice_equal((*e)->ident.name, EXACT_RM_RESOURCE))
            return false;
    // Keep components whose style/prop attributes depend on component inputs/props conservative
    // unless the attribute is a handler (`press=...`) or a simple literal/text/testId binding.
    if (a->value.kind == EXPR_STR || a->value.kind == EXPR_NUMBER || a->value.kind == EXPR_BOOL
        || a->value.kind == EXPR_NONE)
        return true;
    if (payload_is_handler(a->name, &a->value))
        return true;
    // `testId` and `id` take arbitrary computed strings safely without literal style validation.
    return slice_in(a->name, "testId", "id", "alt", "href");
}

// closed.rs:81-91
static bool closed_stmts_pure_local(struct stmt_list stmts) {
    EACH (s, stmts) {
        switch (s->kind) {
        case STMT_LET:
        case STMT_ASSIGN:
            break;
        case STMT_IF:
            if (!closed_stmts_pure_local(s->if_.then) || !closed_stmts_pure_local(s->if_.otherwise))
                return false;
            break;
        case STMT_MATCH:
            if (!closed_stmts_pure_local(s->match.some.second) || !closed_stmts_pure_local(s->match.none))
                return false;
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms)
                if (!closed_stmts_pure_local(arm->body))
                    return false;
            break;
        default:
            return false;
        }
    }
    return true;
}

// closed.rs:93-101
struct slice_option closed_root_element_tag(struct ast_node_list view) {
    if (view.count != 1)
        return (struct slice_option){};
    const struct ast_node *node = &view.at[0];
    if (node->kind == AST_NODE_ELEMENT && slice_list_has(CLOSED_ROOTS, node->element.tag))
        return (struct slice_option){true, node->element.tag};
    return (struct slice_option){};
}

// closed.rs:103-111
struct slice_list closed_direct_use_targets(const struct ast_component *c) {
    struct slice_list out = {};
    EACH (n, ast_node_walk(c->view))
        if ((*n)->kind == AST_NODE_USE)
            PUSH(&out, (*n)->use.name);
    return out;
}

// closed.rs:115-219
bool closed_is_closed_candidate(const struct ast_file *file, const struct ast_component *c,
                                const struct component_types *ct) {
    // Must not be a route component or have any ambient/host-lifted declarations.
    bool own = !c->resources.count && !c->mutations.count && !c->tasks.count && !c->sequences.count
               && !c->tools.count && !c->provides.count && !c->exposes.count && !c->injects.count
               && !c->params.list.count && anatomy_is_empty(&c->anatomy) && !c->requires.count
               && !c->properties.count;
    if (!own)
        return false;
    // Every prop, action-prop parameter, local state, derive, and local action parameter must
    // be completely typed from the component's own declaration + body check.
    bool props_ok = true;
    EACH (t, ct->props)
        props_ok &= closed_prop_complete(t);
    bool states_ok = closed_all_complete(ct->slots);
    EACH (s, c->states)
        states_ok &= !ast_component_persists(c, s->name);
    bool derives_ok = closed_all_complete(ct->derives);
    bool actions_ok = true;
    EACH (params, ct->actions)
        actions_ok &= closed_all_complete(*params);
    EACH (a, c->actions)
        actions_ok &= closed_action_ok(c, a);
    if (!(props_ok && states_ok && derives_ok && actions_ok))
        return false;
    // Must not use prop defaults (inlining synthesizes missing default args).
    EACH (p, c->props)
        if (ast_file_prop_default(file, c->name, p->name))
            return false;
    // Must have a single safe element root and only safe closed tags/attrs/nodes.
    if (!closed_root_element_tag(c->view).some)
        return false;
    EACH (n, ast_node_walk(c->view))
        if (!closed_node_ok(*n))
            return false;
    // Keep components with unnamed buttons/controls on the regular path so V11 name checks run.
    // Check that every interactive control inside `c` has a visible label or text child.
    EACH (n, ast_node_walk(c->view))
        if (!closed_control_named(*n))
            return false;
    return true;
}

// closed.rs:224-256
struct slice_size_map_bool_pair closed_reachable_stats(const struct ast_file *file,
                                                       const struct types *types) {
    struct slice_size_map by_name = {};
    for (size_t i = 0; i < file->components.count; i++)
        slice_size_map_put(&by_name, file->components.at[i].name, i);
    struct slice_set visited = {};
    struct slice_list stack = {};
    if (!file->components.count)
        UNREACHABLE("components[0] of a file with no components");
    PUSH(&stack, file->components.at[0].name);
    EACH (route_comp, types->shapes.route_components)
        PUSH(&stack, *route_comp);
    struct slice_size_map counts = {};
    bool has_multi_slot_use = false;
    struct slice *popped;
    while ((popped = POP(&stack))) {
        struct slice name = *popped;
        if (!slice_set_add(&visited, name))
            continue;
        const size_t *index = slice_size_map_get(by_name, name);
        if (!index)
            continue;
        const struct ast_component *c = &file->components.at[*index];
        size_t slot_yields = 0;
        EACH (n, ast_node_walk(c->view))
            if ((*n)->kind == AST_NODE_CHILDREN)
                slot_yields++;
        if (slot_yields >= 2)
            has_multi_slot_use = true;
        EACH (target, closed_direct_use_targets(c)) {
            *slice_size_map_entry(&counts, *target, nullptr) += 1;
            PUSH(&stack, *target);
        }
    }
    return (struct slice_size_map_bool_pair){counts, has_multi_slot_use};
}

// closed.rs:262-323
struct slice_set closed_all_sites_plain_and_complete(const struct ast_file *file, struct slice_set closed) {
    struct slice_size_map by_name = {};
    for (size_t i = 1; i < file->components.count; i++)
        slice_size_map_put(&by_name, file->components.at[i].name, i);
    struct slice_set tainted = {};
    EACH (c, file->components)
        EACH (n, c->view)
            closed_taint_node(n, false, false, file, by_name, closed, &tainted);
    return tainted;
}

static bool closed_has_arg(struct ast_attr_list args, struct slice name) {
    EACH (a, args)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

static bool closed_all_complete(struct types_ty_list tys) {
    EACH (t, tys)
        if (!types_ty_is_complete(t))
            return false;
    return true;
}

// An action-typed prop is complete when its parameters are; a bare `action` wildcard is not.
static bool closed_prop_complete(const struct types_ty *t) {
    if (t->kind != TYPES_TY_ACTION)
        return types_ty_is_complete(t);
    return t->action.some && closed_all_complete(t->action.value);
}

static bool closed_action_ok(const struct ast_component *c, const struct ast_action *a) {
    EACH (p, a->params)
        if (!p->ty.some)
            return false;
    EACH (e, ast_action_effects(a)) {
        bool to_state = false;
        EACH (s, c->states)
            if (slice_equal(s->name, e->target)) {
                to_state = true;
                break;
            }
        if (!to_state)
            return false;
    }
    return closed_stmts_pure_local(a->body);
}

static bool closed_node_ok(const struct ast_node *node) {
    switch (node->kind) {
    case AST_NODE_ELEMENT: {
        struct slice tag = node->element.tag;
        bool native_button = slice_is(tag, "button");
        EACH (a, node->element.attrs)
            if (slice_is(a->name, "appearance") && a->value.kind == EXPR_STR
                && slice_is(a->value.str.text, "none"))
                native_button = false;
        bool image_prop_src = false;
        if (slice_is(tag, "image") && node->element.positional.count) {
            EACH (e, expr_walk(&node->element.positional.at[0]))
                if ((*e)->kind == EXPR_IDENT) {
                    image_prop_src = true;
                    break;
                }
        }
        if (native_button || image_prop_src || !slice_list_has(CLOSED_BODY_TAGS, tag))
            return false;
        EACH (a, node->element.attrs)
            if (!closed_attr_ok(a))
                return false;
        return true;
    }
    case AST_NODE_USE:
    case AST_NODE_CHILDREN:
        return true;
    case AST_NODE_WITH_STYLE:
    case AST_NODE_MATCH_ARMS:
    case AST_NODE_EMPTY:
    case AST_NODE_SECTION:
    case AST_NODE_SLOT:
    case AST_NODE_HOLE:
        return false;
    default:
        return true;
    }
}

// Whether a control of the view names itself: an argument, an aria label or a text child.
static bool closed_control_named(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || !slice_in(node->element.tag, "button", "link"))
        return true;
    if (node->element.positional.count)
        return true;
    EACH (a, node->element.attrs)
        if (slice_in(a->name, "aria-label", "aria-labelledby"))
            return true;
    EACH (ch, ast_node_walk(node->element.children))
        if ((*ch)->kind == AST_NODE_ELEMENT && slice_is((*ch)->element.tag, "text"))
            return true;
    return false;
}

// Visits `node` and the nodes under it, as `closed_all_sites_plain_and_complete` does: `plain` and `bad`
// are those of the nearest enclosing element or container.
static void closed_taint_node(const struct ast_node *node, bool plain, bool bad, const struct ast_file *file,
                              struct slice_size_map by_name, struct slice_set closed,
                              struct slice_set *tainted) {
    if (node->kind == AST_NODE_USE) {
        struct slice name = node->use.name;
        if (slice_set_has(closed, name)) {
            bool missing_prop = false, unexpected_children = false;
            const size_t *index = slice_size_map_get(by_name, name);
            if (index) {
                const struct ast_component *target = &file->components.at[*index];
                EACH (p, target->props)
                    if (!closed_has_arg(node->use.args, p->name)) {
                        missing_prop = true;
                        break;
                    }
                unexpected_children = node->use.children.count && !target->slot;
            }
            if (!plain || bad || missing_prop || unexpected_children)
                slice_set_add(tainted, name);
        }
        EACH (ch, node->use.children)
            closed_taint_node(ch, plain, bad, file, by_name, closed, tainted);
        return;
    }
    bool child_plain = plain, child_bad = bad;
    switch (node->kind) {
    case AST_NODE_WITH_STYLE:
        child_bad = true;
        break;
    case AST_NODE_ELEMENT: {
        struct slice tag = node->element.tag;
        bool is_bad = bad
                      || slice_in(tag, "button", "canvas", "dialog", "dl", "g", "list", "ol", "option", "p",
                                  "select", "svg", "table", "text", "time", "tr", "ul");
        EACH (a, node->element.attrs)
            if (slice_in(a->name, "a11y-merge", "popover", "role"))
                is_bad = true;
        child_plain = slice_in(tag, "view", "column", "row") && !is_bad;
        child_bad = is_bad;
        break;
    }
    default:
        break;
    }
    EACH (kids, ast_node_child_lists(node))
        EACH (ch, *kids)
            closed_taint_node(ch, child_plain, child_bad, file, by_name, closed, tainted);
}
