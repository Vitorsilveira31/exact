// contract/lower/src/warnings/screens.rs
#include "../lower.h"

static const struct slice SCREENS_CONTROLS_1[] = {TEXT("button"), TEXT("link"), TEXT("input"), TEXT("select"),
                                                  TEXT("textarea")};
const struct slice_list SCREENS_CONTROLS = {(void *)SCREENS_CONTROLS_1, 5, 0};

static bool screens_app_wraps_slot(const struct screens_app *self, struct syntax_span span);

struct screens_page {
    size_t index;
    struct slice state, page;
    const struct expr *test;
    struct ast_node_list body;
};
LIST(screens_page_list, struct screens_page);

struct screens_screen {
    size_t index;
    const struct expr *cond;
    struct ast_node_list body;
};
LIST(screens_screen_list, struct screens_screen);

static const struct ast_binding *screens_find_derive(const struct ast_component *root, struct slice name) {
    for (uint32_t i = 0; i < root->derives.count; i++)
        if (slice_equal(root->derives.at[i].name, name))
            return &root->derives.at[i];
    return nullptr;
}

static const struct resource_decl *screens_find_resource(const struct ast_component *root,
                                                         struct slice name) {
    for (uint32_t i = 0; i < root->resources.count; i++)
        if (slice_equal(root->resources.at[i].name, name))
            return &root->resources.at[i];
    return nullptr;
}

static bool screens_has_mutation(const struct ast_component *root, struct slice name) {
    for (uint32_t i = 0; i < root->mutations.count; i++)
        if (slice_equal(root->mutations.at[i].name, name))
            return true;
    return false;
}

static bool screens_file_declares(const struct ast_file *file, struct slice name) {
    for (uint32_t i = 0; i < file->fns.count; i++)
        if (slice_equal(file->fns.at[i].name, name))
            return true;
    return false;
}

// Whether the attribute `name` is written with the literal text `value`.
static bool screens_literal_is(struct ast_attr_list attrs, struct slice name, struct slice value) {
    struct slice_option text = warnings_literal(attrs, name);
    return text.some && slice_equal(text.value, value);
}

// screens.rs:34-47
struct lower_error_list screens_screen_by_state(const struct types_checked *checked) {
    const struct ast_component *root = &checked->expanded.root;
    // A game's screens are its art.
    EACH (r, root->resources)
        if (slice_is(r->source, "exactSurface"))
            return (struct lower_error_list){};
    struct screens_app app = screens_app_new(root, checked->file);
    struct lower_error_list out = {};
    screens_app_walk(&app, root->view, false, &out);
    // A slot's fill is walked once in each arm of its wrapper.
    struct syntax_span_set seen = {};
    RETAIN(w, &out, syntax_span_set_add(&seen, w->span));
    return out;
}

// screens.rs:62-91
struct screens_app screens_app_new(const struct ast_component *root, const struct ast_file *file) {
    struct screens_app app = {.root = root, .file = file};
    EACH (a, root->actions) {
        bool fresh;
        const struct ast_action **first = slice_ast_action_ref_map_entry(&app.actions, a->name, &fresh);
        if (fresh)
            *first = a;
    }
    EACH (s, root->states)
        slice_set_add(&app.states, s->name);
    struct ast_node_ref_list stack = {};
    EACH (n, root->view)
        PUSH(&stack, n);
    const struct ast_node **node;
    while ((node = POP(&stack))) {
        const struct ast_node *n = *node;
        if (n->kind == AST_NODE_ELEMENT
            && (screens_literal_is(n->element.attrs, TEXT("role"), TEXT("tab"))
                || screens_literal_is(n->element.attrs, TEXT("role"), TEXT("radio")))) {
            EACH (a, n->element.attrs) {
                if (slice_in(a->name, "aria-selected", "aria-checked")) {
                    struct screens_reads reads = screens_app_reads(&app, &a->value);
                    EACH (s, reads.states)
                        slice_set_add(&app.picked, *s);
                }
            }
        }
        EXTEND(&stack, ast_node_children(n));
    }
    return app;
}

// screens.rs:94-131
struct screens_reads screens_app_reads(const struct screens_app *self, const struct expr *e) {
    struct screens_reads reads = {};
    struct expr_ref_list pending = {};
    struct slice_set seen = {};
    PUSH(&pending, e);
    const struct expr **next;
    while ((next = POP(&pending))) {
        const struct expr *expr = *next;
        if (expr->kind == EXPR_CALL && slice_is(expr->call.name, "splitCollapsed")
            && !screens_file_declares(self->file, TEXT("splitCollapsed"))) {
            reads.viewport = true;
            continue;
        }
        if (expr->kind != EXPR_IDENT) {
            EXTEND(&pending, expr_operands(expr));
            continue;
        }
        struct slice name = expr->ident.name;
        if (!slice_set_add(&seen, name))
            continue;
        const struct ast_binding *derive = screens_find_derive(self->root, name);
        const struct resource_decl *resource = screens_find_resource(self->root, name);
        if (derive) {
            PUSH(&pending, &derive->expr);
        } else if (slice_set_has(self->states, name)) {
            slice_set_add(&reads.states, name);
        } else if (resource) {
            if (slice_is(resource->source, "exactViewport"))
                reads.viewport = true;
            else
                reads.data = true;
        } else if (screens_has_mutation(self->root, name)) {
            reads.data = true;
        } else {
            reads.unknown = true;
        }
    }
    return reads;
}

// Whether `e` reads the router slot `router` other than through `.name`, following derives.
static bool screens_router_check(const struct ast_component *root, const struct expr *e, struct slice router,
                                 struct slice_set *seen) {
    switch (e->kind) {
    case EXPR_MEMBER: {
        const struct expr *base = e->member.base;
        if (base->kind == EXPR_CALL && slice_is(base->call.name, "top") && base->call.args.count == 1
            && base->call.args.at[0].kind == EXPR_IDENT
            && slice_equal(base->call.args.at[0].ident.name, router))
            return slice_is(e->member.field, "name");
        return screens_router_check(root, base, router, seen);
    }
    case EXPR_IDENT: {
        struct slice name = e->ident.name;
        if (slice_equal(name, router))
            return false;
        const struct ast_binding *derive = screens_find_derive(root, name);
        if (!derive)
            return true;
        if (!slice_set_add(seen, name))
            return true;
        return screens_router_check(root, &derive->expr, router, seen);
    }
    case EXPR_BINARY:
        return screens_router_check(root, e->binary.left, router, seen)
               && screens_router_check(root, e->binary.right, router, seen);
    case EXPR_UNARY:
        return screens_router_check(root, e->unary.operand, router, seen);
    case EXPR_TERNARY:
        return screens_router_check(root, e->ternary.condition, router, seen)
               && screens_router_check(root, e->ternary.yes, router, seen)
               && screens_router_check(root, e->ternary.no, router, seen);
    case EXPR_CALL:
        EACH (a, e->call.args)
            if (!screens_router_check(root, a, router, seen))
                return false;
        return true;
    default:
        return true;
    }
}

// screens.rs:135-175
bool screens_app_router_name_only(const struct screens_app *self, const struct expr *e, struct slice router) {
    struct slice_set seen = {};
    return screens_router_check(self->root, e, router, &seen);
}

// screens.rs:178-188
struct slice_set screens_app_assigns(const struct screens_app *self, const struct expr *handler) {
    struct slice name = {};
    if (handler->kind == EXPR_IDENT)
        name = handler->ident.name;
    else if (handler->kind == EXPR_CALL)
        name = handler->call.name;
    else
        return (struct slice_set){};
    struct slice_set out = {};
    const struct ast_action **action = slice_ast_action_ref_map_get(self->actions, name);
    if (action)
        screens_assigned((*action)->body, &out);
    return out;
}

// Whether a `when` at `node` pairs with the screens of its page test, or with a screen under a complementary
// condition, and marks the screens it pairs with as paired.
static bool screens_grouped(const struct screens_app *self, const struct ast_node *node, size_t i,
                            struct screens_page_list pages, struct screens_screen_list screens,
                            struct size_set *paired) {
    struct expr_ref_ast_node_list_pair_option when = screens_single_when(node);
    if (!when.some)
        return false;
    const struct expr *cond = when.value.first;
    struct ast_node_list body = when.value.second;
    struct slice_slice_expr_ref_triple_option test = screens_app_page_test(self, cond);
    if (test.some) {
        struct slice_set names = {};
        struct expr_ref_ast_node_list_pair_list group = {};
        struct size_list members = {};
        EACH (p, pages) {
            if (slice_equal(p->state, test.value.first) && p->index >= i && !size_set_has(*paired, p->index)
                && slice_set_add(&names, p->page)) {
                PUSH(&group, {p->test, p->body});
                PUSH(&members, p->index);
            }
        }
        if (screens_app_swaps(self, group)) {
            EACH (m, members)
                size_set_add(paired, *m);
            return true;
        }
    }
    EACH (s, screens) {
        if (s->index <= i || size_set_has(*paired, s->index))
            continue;
        struct expr_ref_expr_ref_pair_option complementary = screens_app_complementary(self, cond, s->cond);
        if (!complementary.some)
            continue;
        struct expr_ref_ast_node_list_pair_list pair = {};
        PUSH(&pair, {complementary.value.first, body});
        PUSH(&pair, {complementary.value.second, s->body});
        if (screens_app_swaps(self, pair) && size_set_add(paired, s->index))
            return true;
    }
    return false;
}

// screens.rs:193-290
void screens_app_walk(const struct screens_app *self, struct ast_node_list nodes, bool routed,
                      struct lower_error_list *out) {
    struct screens_page_list pages = {};
    struct screens_screen_list screens = {};
    for (uint32_t i = 0; i < nodes.count; i++) {
        struct expr_ref_ast_node_list_pair_option when = screens_single_when(&nodes.at[i]);
        if (!when.some)
            continue;
        const struct expr *cond = when.value.first;
        struct ast_node_list body = when.value.second;
        struct slice_slice_expr_ref_triple_option test = screens_app_page_test(self, cond);
        if (test.some)
            PUSH(&pages, {i, test.value.first, test.value.second, test.value.third, body});
        struct screens_seen seen = {};
        screens_look(body, &seen);
        if (seen.heading && seen.controls >= 2)
            PUSH(&screens, {i, cond, body});
    }
    struct size_set paired = {};
    for (uint32_t i = 0; i < nodes.count; i++) {
        if (size_set_has(paired, i))
            continue;
        const struct ast_node *node = &nodes.at[i];
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct ast_attr_list attrs = node->element.attrs;
            bool closed = slice_list_has(SCREENS_CONTROLS, node->element.tag)
                          || warnings_has(attrs, TEXT("press")) || slice_is(node->element.tag, "dialog")
                          || warnings_has(attrs, TEXT("popover"))
                          || (!routed && screens_literal_is(attrs, TEXT("role"), TEXT("tabpanel")))
                          || screens_literal_is(attrs, TEXT("display"), TEXT("none"))
                          || warnings_computed(attrs, TEXT("role"));
            if (!closed)
                EACH (l, ast_node_child_lists(node))
                    screens_app_walk(self, *l, routed, out);
            break;
        }
        case AST_NODE_WHEN:
        case AST_NODE_MATCH: {
            struct expr_ref_ast_node_list_pair_list arms = screens_choice(node);
            bool grouped = screens_grouped(self, node, i, pages, screens, &paired);
            if (grouped
                || (screens_app_swaps(self, arms) && !screens_app_wraps_slot(self, ast_node_span(node)))) {
                struct slice what = node->kind == AST_NODE_MATCH ? TEXT("match") : TEXT("if");
                PUSH(out,
                     {TEXT("lower-screen-by-state"),
                      format(
                          "this `{}` swaps the page between screens by state: on the web the browser's Back "
                          "leaves the app, a reload loses the place and no screen can be linked, and on iOS "
                          "no "
                          "screen gets a Back button or the edge swipe. Make each screen a route: `routes` "
                          "with a path for each, `push` to open one (a list's row pushes its detail) and "
                          "`back` "
                          "to return; a wide window then shows the list beside its detail (`contract vocab "
                          "screen`, docs/recipes/navigation-stack.md). Top-level sections are tabs, each a "
                          "route (docs/recipes/tabs.md)",
                          what),
                      ast_node_span(node)});
                break;
            }
            EACH (arm, arms)
                screens_app_walk(self, arm->second, routed, out);
            break;
        }
        // A route's screens are walked; a row's swap is the row's.
        case AST_NODE_EACH:
            if (screens_route_stack(&node->each.list))
                screens_app_walk(self, node->each.body, true, out);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms)
                screens_app_walk(self, arm->body, routed, out);
            break;
        case AST_NODE_USE:
            screens_app_walk(self, node->use.children, routed, out);
            break;
        case AST_NODE_LET:
            screens_app_walk(self, node->let.body, routed, out);
            break;
        case AST_NODE_WITH_STYLE:
            screens_app_walk(self, node->with_style.body, routed, out);
            break;
        case AST_NODE_SECTION:
            screens_app_walk(self, node->section.body, routed, out);
            break;
        }
    }
}

// screens.rs:295-311
// Whether the authored choice at `span` only wraps its component's slot: every arm places
// `children`, and no arm has a heading or two controls of its own.
static bool screens_app_wraps_slot(const struct screens_app *self, struct syntax_span span) {
    const struct ast_node *node = nullptr;
    EACH (c, self->file->components) {
        node = screens_authored(c->view, span);
        if (node)
            break;
    }
    if (!node)
        return false;
    struct expr_ref_ast_node_list_pair_list arms = screens_choice(node);
    if (arms.count < 2)
        return false;
    EACH (arm, arms) {
        struct screens_seen seen = {};
        screens_look(arm->second, &seen);
        if (!screens_places_children(arm->second) || seen.heading || seen.controls >= 2)
            return false;
    }
    return true;
}

// screens.rs:316-332
struct slice_slice_expr_ref_triple_option screens_app_page_test(const struct screens_app *self,
                                                                const struct expr *e) {
    if (e->kind == EXPR_BINARY && e->binary.op == BIN_OP_EQ) {
        const struct expr *a = e->binary.left, *b = e->binary.right;
        if (a->kind == EXPR_IDENT && b->kind == EXPR_STR && slice_set_has(self->states, a->ident.name))
            return (struct slice_slice_expr_ref_triple_option){true, {a->ident.name, b->str.text, e}};
        if (a->kind == EXPR_STR && b->kind == EXPR_IDENT && slice_set_has(self->states, b->ident.name))
            return (struct slice_slice_expr_ref_triple_option){true, {b->ident.name, a->str.text, e}};
        return (struct slice_slice_expr_ref_triple_option){};
    }
    if (e->kind == EXPR_BINARY && (e->binary.op == BIN_OP_AND || e->binary.op == BIN_OP_OR)) {
        struct slice_slice_expr_ref_triple_option found = screens_app_page_test(self, e->binary.left);
        return found.some ? found : screens_app_page_test(self, e->binary.right);
    }
    return (struct slice_slice_expr_ref_triple_option){};
}
