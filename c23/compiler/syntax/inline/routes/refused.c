// contract/syntax/src/inline/routes/refused.rs
#include "../../syntax.h"

static void refused_ask_visit(struct expr *expr, struct slice router, struct slice visit);
static bool refused_always_answers(const struct expr *expr);
static bool refused_view_can_ask(const struct ast_file *file, struct slice router,
                                 const struct expr *condition);

// refused.rs:8-29
struct slice_set refused_names_read(const struct ast_file *file, const struct expr *expr) {
    struct ast_binding_list derives =
        file->components.count ? file->components.at[0].derives : (struct ast_binding_list){};
    struct slice_set names = {};
    struct expr_ref_list work = {};
    PUSH(&work, expr);
    while (work.count) {
        const struct expr *current = *POP(&work);
        struct slice_set idents = {};
        struct slice_set bound = {};
        routes_collect_expr_idents(current, &bound, &idents);
        EACH (ident, idents) {
            EACH (d, derives)
                if (slice_equal(d->name, *ident) && !slice_set_has(names, *ident))
                    PUSH(&work, &d->expr);
            slice_set_add(&names, *ident);
        }
    }
    return names;
}

// refused.rs:32-38
struct route_guard_decl_ref_list refused_guards_around(const struct routes_decl *routes,
                                                       const struct route_decl *row) {
    struct route_guard_decl_ref_list out = {};
    for (const struct route_decl *r = row; r;
         r = r->parent.some ? &routes->rows.at[r->parent.value] : nullptr)
        if (r->guard.some)
            PUSH(&out, &r->guard.value);
    return out;
}

// Both operands of a binary operator, boxed.
static struct expr refused_binary(enum bin_op op, struct expr a, struct expr b, struct syntax_span span) {
    return (struct expr){EXPR_BINARY, .binary = {op, BOX(a), BOX(b), span}};
}

// `id` of a visit, `visit.id`.
static struct expr refused_visit_id(struct expr visit, struct syntax_span span) {
    return (struct expr){EXPR_MEMBER, .member = {BOX(visit), TEXT("id"), span}};
}

// refused.rs:41-53
// Puts the visit called `visit` where `expr` reads the open one.
static void refused_ask_visit(struct expr *expr, struct slice router, struct slice visit) {
    if (expr->kind == EXPR_CALL && slice_is(expr->call.name, "top") && expr->call.args.count == 1
        && expr->call.args.at[0].kind == EXPR_IDENT
        && slice_equal(expr->call.args.at[0].ident.name, router)) {
        struct syntax_span span = expr->call.span;
        *expr = (struct expr){EXPR_IDENT, .ident = {visit, span}};
        return;
    }
    EACH (part, expr_operands_mut(expr))
        refused_ask_visit(*part, router, visit);
}

// refused.rs:57-69
// Whether evaluating `expr` always gives a value. A guard whose condition fails refuses its page,
// but the same condition would fail the view.
static bool refused_always_answers(const struct expr *expr) {
    bool known = false;
    switch (expr->kind) {
    case EXPR_BINARY: {
        enum bin_op op = expr->binary.op;
        known = !(op == BIN_OP_ADD || op == BIN_OP_SUB || op == BIN_OP_MUL || op == BIN_OP_DIV
                  || op == BIN_OP_REM);
        break;
    }
    case EXPR_UNARY:
        known = expr->unary.op == UN_OP_NOT;
        break;
    case EXPR_IDENT:
    case EXPR_MEMBER:
    case EXPR_TERNARY:
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
        known = true;
        break;
    default:
        break;
    }
    if (!known)
        return false;
    EACH (operand, expr_operands(expr))
        if (!refused_always_answers(*operand))
            return false;
    return true;
}

// Whether a node of the view binds one of `names` over one of its child lists.
static bool refused_binds(const struct ast_node *node, struct slice_set names) {
    EACH (lists, ast_node_scoped_child_lists(node))
        EACH (name, binds_iter(lists->second))
            if (slice_set_has(names, *name))
                return true;
    return false;
}

// refused.rs:74-94
// Whether the view can ask a guard's condition and get the guard's answer. A name that the view
// binds can stand for something else at the `outlet`, and so can a parameter of an action that
// reads the page's answers. The app's own `top` does not give a visit.
static bool refused_view_can_ask(const struct ast_file *file, struct slice router,
                                 const struct expr *condition) {
    if (!file->components.count)
        return false;
    const struct ast_component *root = &file->components.at[0];
    struct slice_set names = refused_names_read(file, condition);
    if (slice_set_has(names, router) || !refused_always_answers(condition))
        return false;
    EACH (d, root->derives)
        if (slice_set_has(names, d->name) && !refused_always_answers(&d->expr))
            return false;
    EACH (node, ast_node_walk(root->view))
        if (refused_binds(*node, names))
            return false;
    for (uint32_t i = 1; i < file->components.count; i++) {
        EACH (action, file->components.at[i].actions)
            EACH (param, action->params)
                if (slice_set_has(names, param->name))
                    return false;
    }
    EACH (f, file->fns)
        if (slice_is(f->name, "top"))
            return false;
    return true;
}

// refused.rs:99-119
struct expr_option refused_not_refused(const struct ast_file *file, const struct routes_decl *routes,
                                       const struct route_decl *row, struct slice visit) {
    // An error in the condition names the line of a guard.
    struct route_guard_decl_ref_list guards = refused_guards_around(routes, row);
    if (!guards.count)
        return (struct expr_option){};
    struct syntax_span span = guards.at[0]->span;
    struct expr_option allows = {};
    EACH (guard, guards) {
        struct expr condition = expr_clone(&(*guard)->condition);
        refused_ask_visit(&condition, routes->slot, visit);
        if (!refused_view_can_ask(file, routes->slot, &condition))
            continue;
        allows = (struct expr_option){
            true, allows.some ? refused_binary(BIN_OP_AND, allows.value, condition, span) : condition};
    }
    if (!allows.some)
        return (struct expr_option){};
    struct expr slot = {EXPR_IDENT, .ident = {routes->slot, span}};
    struct expr_list args = LIST_OF(struct expr_list, slot);
    struct expr top = refused_visit_id((struct expr){EXPR_CALL, .call = {TEXT("top"), args, span}}, span);
    struct expr ident = {EXPR_IDENT, .ident = {visit, span}};
    struct expr open = refused_binary(BIN_OP_EQ, refused_visit_id(ident, span), top, span);
    return (struct expr_option){true, refused_binary(BIN_OP_OR, open, allows.value, span)};
}

// refused.rs:122-135
bool refused_asks_guards(struct ast_node_list nodes) {
    if (nodes.count != 1 || nodes.at[0].kind != AST_NODE_WHEN)
        return false;
    const struct expr *cond = &nodes.at[0].when.cond;
    if (cond->kind != EXPR_BINARY || cond->binary.op != BIN_OP_OR)
        return false;
    const struct expr *open = cond->binary.left;
    if (open->kind != EXPR_BINARY || open->binary.op != BIN_OP_EQ)
        return false;
    const struct expr *id = open->binary.left;
    return id->kind == EXPR_MEMBER && slice_is(id->member.field, "id") && id->member.base->kind == EXPR_IDENT
           && routes_is_outlet_entry(id->member.base->ident.name);
}
