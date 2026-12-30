// contract/syntax/src/inline/arms.rs
#include "../syntax.h"

struct arm_inline {
    struct ast_node_list nodes;
    struct subst_expr *subst;
};

static bool arms_open_when(const struct expr *written, struct ast_node_list then,
                           struct ast_node_list otherwise, struct subst_expr *subst, struct ctx *ctx,
                           struct opened *out, struct ast_node_list *error);
static void arms_push_when(uint32_t tag, struct expr cond, struct ast_node_list then,
                           struct ast_node_list otherwise, struct syntax_span span,
                           struct ast_node_list *out);

// arms.rs:23-25
bool arms_expansion_owning(struct arms_expansion self) {
    return !((self.kind == ARMS_EXPANSION_PRUNED && !self.pruned.owning)
             || self.kind == ARMS_EXPANSION_FOLDED);
}

// arms.rs:27-29
bool arms_expansion_prunes(struct arms_expansion self) {
    return self.kind == ARMS_EXPANSION_PRUNED;
}

// arms.rs:34-49
struct bool_option arms_settled(const struct expr *cond) {
    const struct expr *e = arms_untyped(cond);
    switch (e->kind) {
    case EXPR_BOOL:
        return (struct bool_option){true, e->bool_.value};
    case EXPR_UNARY: {
        if (e->unary.op != UN_OP_NOT)
            return (struct bool_option){};
        struct bool_option inner = arms_settled(e->unary.operand);
        if (inner.some)
            inner.value = !inner.value;
        return inner;
    }
    case EXPR_BINARY: {
        enum bin_op op = e->binary.op;
        if (op != BIN_OP_EQ && op != BIN_OP_NE)
            return (struct bool_option){};
        const struct expr *l = arms_untyped(e->binary.left);
        const struct expr *r = arms_untyped(e->binary.right);
        bool same;
        if (l->kind == EXPR_STR && r->kind == EXPR_STR)
            same = slice_equal(l->str.text, r->str.text);
        else if (l->kind == EXPR_BOOL && r->kind == EXPR_BOOL)
            same = l->bool_.value == r->bool_.value;
        else
            return (struct bool_option){};
        return (struct bool_option){true, same == (op == BIN_OP_EQ)};
    }
    default:
        return (struct bool_option){};
    }
}

// arms.rs:51-56
const struct expr *arms_untyped(const struct expr *e) {
    while (e->kind == EXPR_TYPED)
        e = e->typed.value;
    return e;
}

// arms.rs:59-72
struct slice_set arms_reaching(const struct ast_file *file,
                               bool (*own)(void *context, const struct ast_component *), void *context) {
    struct slice_set names = {};
    for (;;) {
        uint32_t before = names.count;
        EACH (c, file->components)
            if (own(context, c) || arms_uses(c->view, names))
                slice_set_add(&names, c->name);
        if (names.count == before)
            return names;
    }
}

// arms.rs:74-77
bool arms_uses(struct ast_node_list nodes, struct slice_set names) {
    struct ast_node_ref_list refs = ast_node_walk(nodes);
    EACH (node, refs)
        if ((*node)->kind == AST_NODE_USE && slice_set_has(names, (*node)->use.name))
            return true;
    return false;
}

static bool arms_asks(const struct ast_component *c) {
    return c->resources.count || c->mutations.count;
}

static bool arms_has_state_or_derive(void *context, const struct ast_component *c) {
    (void)context;
    return c->states.count || c->derives.count;
}

static bool arms_starts(const struct ast_binding *s) {
    struct expr_ref_list refs = expr_walk(&s->expr);
    EACH (e, refs)
        if ((*e)->kind == EXPR_IDENT)
            return true;
    return false;
}

static bool arms_busy(void *context, const struct ast_component *c) {
    bool requests = *(const bool *)context;
    if (arms_asks(c) || c->tasks.count)
        return true;
    if (!requests)
        return false;
    EACH (s, c->states)
        if (arms_starts(s))
            return true;
    return false;
}

// arms.rs:89-99
struct arms_reach arms_reach_new(const struct ast_file *file) {
    bool requests = false;
    EACH (c, file->components)
        requests |= arms_asks(c);
    struct arms_reach reach = {};
    reach.owning = arms_reaching(file, arms_has_state_or_derive, nullptr);
    reach.busy = arms_reaching(file, arms_busy, &requests);
    return reach;
}

static bool arms_fills(struct ast_node_list nodes) {
    struct ast_node_ref_list refs = ast_node_walk(nodes);
    EACH (node, refs)
        if ((*node)->kind == AST_NODE_CHILDREN || (*node)->kind == AST_NODE_SLOT)
            return true;
    return false;
}

// arms.rs:107-115
bool ctx_folds(struct ctx *self, struct ast_node_list_x2 arms) {
    if (!self->in_element || self->tabs)
        return false;
    if (!self->reach.some)
        self->reach = (struct arms_reach_option){true, arms_reach_new(self->file)};
    const struct arms_reach *reach = &self->reach.value;
    bool owning = arms_uses(arms.at[0], reach->owning) || arms_uses(arms.at[1], reach->owning);
    bool busy = arms_uses(arms.at[0], reach->busy) || arms_uses(arms.at[1], reach->busy)
                || arms_fills(arms.at[0]) || arms_fills(arms.at[1]);
    return owning && !busy;
}

static bool arms_inline_arm(void *context, struct ctx *ctx, struct ast_node_list *out,
                            struct syntax_error *error) {
    const struct arm_inline *arm = context;
    return inline_nodes(arm->nodes, arm->subst, ctx, out, error);
}

// arms.rs:131-159
bool arms_inline_when(const struct expr *cond, struct ast_node_list then, struct ast_node_list otherwise,
                      struct syntax_span span, struct subst_expr *subst, struct ctx *ctx,
                      struct ast_node_list *out, struct syntax_error *error) {
    struct opened opened = {};
    struct ast_node_list arm = {};
    if (!arms_open_when(cond, then, otherwise, subst, ctx, &opened, &arm)) {
        struct ast_node_list nodes = {};
        TRY(inline_nodes(arm, subst, ctx, &nodes, error));
        EXTEND(out, nodes);
        return true;
    }
    uint32_t tag = opened.tag;
    struct arm_inline then_arm = {opened.then, subst};
    struct gate gate = arms_shown(&opened.cond, (struct syntax_span_option){});
    struct ast_node_list then_nodes = {};
    struct syntax_error then_error = {};
    bool then_ok = ctx_in_arm(ctx, tag, 0, gate, arms_inline_arm, &then_arm, &then_nodes, &then_error);
    if (opened.prev_route.some)
        ctx->route_entry = opened.prev_route.value;
    gate = arms_shown(&opened.cond, (struct syntax_span_option){true, span});
    struct arm_inline otherwise_arm = {opened.otherwise, subst};
    struct ast_node_list otherwise_nodes = {};
    struct syntax_error otherwise_error = {};
    bool otherwise_ok =
        ctx_in_arm(ctx, tag, 1, gate, arms_inline_arm, &otherwise_arm, &otherwise_nodes, &otherwise_error);
    if (!then_ok) {
        *error = then_error;
        return false;
    }
    if (!otherwise_ok) {
        *error = otherwise_error;
        return false;
    }
    arms_push_when(tag, opened.cond, then_nodes, otherwise_nodes, span, out);
    return true;
}

// arms.rs:163-202
// Decides what an `if` expands to: both arms, or one arm (`Err`) in its place.
static bool arms_open_when(const struct expr *written, struct ast_node_list then,
                           struct ast_node_list otherwise, struct subst_expr *subst, struct ctx *ctx,
                           struct opened *out, struct ast_node_list *error) {
    struct expr cond = subst_expr_expr(written, subst);
    // Later tags stay those of the full expansion, which names their call sites.
    uint32_t tag = ctx_tag(ctx);
    bool prunes = arms_expansion_prunes(ctx->mode);
    struct bool_option settled = arms_settled(&cond);
    if (settled.some && ctx_folds(ctx, (struct ast_node_list_x2){{then, otherwise}})) {
        if (!arms_expansion_owning(ctx->mode)) {
            *error = settled.value ? then : otherwise;
            return false;
        }
        ctx->folded_arms |= !prunes;
    }
    struct route_visit_option_option prev_route = {};
    struct slice_slice_pair_option route = inline_routes_route_arm_match(written);
    if (route.some) {
        prev_route.some = true;
        prev_route.value = ctx->route_entry;
        size_t depth = ctx->gates.count + 1 + (refused_asks_guards(then) ? 1 : 0);
        ctx->route_entry =
            (struct route_visit_option){true, {route.value.first, route.value.second, ctx->instance, depth}};
    }
    struct bool_option decided = use_node_decided_arm(written, &cond, then, otherwise);
    ctx->decided_arms |= !prunes && decided.some;
    if (decided.some && prunes) {
        if (decided.value)
            otherwise = (struct ast_node_list){};
        else
            then = (struct ast_node_list){};
    }
    *out = (struct opened){tag, cond, then, otherwise, prev_route};
    return true;
}

// arms.rs:206-212
struct gate arms_shown(const struct expr *cond, struct syntax_span_option hidden) {
    struct expr shown = expr_clone(cond);
    if (hidden.some)
        shown = (struct expr){EXPR_UNARY, .unary = {UN_OP_NOT, BOX(shown), hidden.value}};
    return (struct gate){GATE_SHOWN, .shown = shown};
}

// arms.rs:215-230
static void arms_push_when(uint32_t tag, struct expr cond, struct ast_node_list then,
                           struct ast_node_list otherwise, struct syntax_span span,
                           struct ast_node_list *out) {
    PUSH(out, ((struct ast_node){AST_NODE_WHEN, .when = {tag, cond, then, otherwise, span}}));
}
