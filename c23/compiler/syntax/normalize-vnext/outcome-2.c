// contract/syntax/src/normalize_vnext/outcome.rs
#include "../syntax.h"

static struct expr outcome_bool(bool value, struct syntax_span sp) {
    return (struct expr){EXPR_BOOL, .bool_ = {value, sp}};
}

static struct expr outcome_not(struct expr operand, struct syntax_span sp) {
    return (struct expr){EXPR_UNARY, .unary = {UN_OP_NOT, BOX(operand), sp}};
}

static struct expr outcome_and(struct expr left, struct expr right, struct syntax_span sp) {
    return (struct expr){EXPR_BINARY, .binary = {BIN_OP_AND, BOX(left), BOX(right), sp}};
}

// `pending(name)` or `failed(name)`.
static struct expr outcome_state(struct slice fn, struct slice name, struct syntax_span nspan,
                                 struct syntax_span sp) {
    struct expr arg = {EXPR_IDENT, .ident = {name, nspan}};
    return (struct expr){EXPR_CALL, .call = {fn, LIST_OF(struct expr_list, arg), sp}};
}

// outcome.rs:372-414
static struct expr outcome_mutation_settled(struct slice name, struct syntax_span nspan,
                                            struct syntax_span sp) {
    return outcome_and(outcome_not(outcome_state(TEXT("pending"), name, nspan, sp), sp),
                       outcome_not(outcome_state(TEXT("failed"), name, nspan, sp), sp), sp);
}

// `match name { case some(_) => true, case none => false }`.
static struct expr outcome_mutation_is_some(struct slice name, struct syntax_span nspan,
                                            struct syntax_span sp) {
    struct expr subject = {EXPR_IDENT, .ident = {name, nspan}};
    struct expr some = outcome_bool(true, sp);
    struct expr none = outcome_bool(false, sp);
    return (struct expr){EXPR_MATCH, .match = {BOX(subject), TEXT("__v"), BOX(some), BOX(none), sp}};
}

// outcome.rs:350-370
struct expr outcome_lower_resource_outcome_is(struct slice name, const struct expr *gate,
                                              enum outcome_variant variant, struct syntax_span nspan,
                                              struct syntax_span sp) {
    switch (variant) {
    case OUTCOME_VARIANT_PENDING:
        return outcome_state(TEXT("pending"), name, nspan, sp);
    case OUTCOME_VARIANT_FAILED:
        return outcome_state(TEXT("failed"), name, nspan, sp);
    case OUTCOME_VARIANT_OK:
        return outcome_resource_ok_cond(name, gate, sp);
    case OUTCOME_VARIANT_IDLE:
        if (!gate)
            return outcome_bool(false, sp);
        return outcome_not(expr_clone(gate), sp);
    }
    UNREACHABLE("outcome variant");
}

// outcome.rs:372-414
struct expr outcome_lower_mutation_outcome_is(struct slice name, enum outcome_variant variant,
                                              struct syntax_span nspan, struct syntax_span sp) {
    switch (variant) {
    case OUTCOME_VARIANT_PENDING:
        return outcome_state(TEXT("pending"), name, nspan, sp);
    case OUTCOME_VARIANT_FAILED:
        return outcome_state(TEXT("failed"), name, nspan, sp);
    case OUTCOME_VARIANT_OK:
        return outcome_and(outcome_mutation_settled(name, nspan, sp),
                           outcome_mutation_is_some(name, nspan, sp), sp);
    case OUTCOME_VARIANT_IDLE:
        return outcome_and(outcome_mutation_settled(name, nspan, sp),
                           outcome_not(outcome_mutation_is_some(name, nspan, sp), sp), sp);
    }
    UNREACHABLE("outcome variant");
}

// outcome.rs:416-440
struct expr outcome_resource_ok_cond(struct slice name, const struct expr *gate, struct syntax_span sp) {
    struct expr ready = outcome_and(outcome_not(outcome_state(TEXT("pending"), name, sp, sp), sp),
                                    outcome_not(outcome_state(TEXT("failed"), name, sp, sp), sp), sp);
    if (!gate)
        return ready;
    return outcome_and(expr_clone(gate), ready, sp);
}

// The names an arm's pattern binds that were not shadowed before; `_` binds nothing.
static struct slice_list outcome_shadow_bindings(struct outcome_ctx *ctx,
                                                 const struct match_pattern *pattern) {
    struct slice_list added = {};
    EACH (b, match_pattern_bindings(pattern))
        if (!slice_is(*b, "_") && slice_set_add(&ctx->shadowed, *b))
            PUSH(&added, *b);
    return added;
}

static void outcome_unshadow(struct outcome_ctx *ctx, struct slice_list names) {
    EACH (name, names)
        slice_set_remove(&ctx->shadowed, *name);
}

// outcome.rs:442-522
void outcome_rewrite_outcome_stmts(struct stmt_list *stmts, struct outcome_ctx *ctx) {
    struct slice_list block_added = {};
    EACH (s, *stmts) {
        if (s->kind == STMT_SEND && s->send.key.some)
            outcome_rewrite_outcome_expr(&s->send.key.value, ctx);
        switch (s->kind) {
        case STMT_LET:
            outcome_rewrite_outcome_expr(&s->let.expr, ctx);
            if (slice_set_add(&ctx->shadowed, s->let.name))
                PUSH(&block_added, s->let.name);
            break;
        case STMT_ASSIGN:
            outcome_rewrite_outcome_expr(&s->assign.expr, ctx);
            break;
        case STMT_COMMAND:
            EACH (a, s->command.args)
                outcome_rewrite_outcome_expr(a, ctx);
            break;
        case STMT_SEND:
            EACH (a, s->send.args)
                outcome_rewrite_outcome_expr(a, ctx);
            break;
        case STMT_IF:
            outcome_rewrite_outcome_expr(&s->if_.cond, ctx);
            outcome_rewrite_outcome_stmts(&s->if_.then, ctx);
            outcome_rewrite_outcome_stmts(&s->if_.otherwise, ctx);
            break;
        case STMT_MATCH: {
            outcome_rewrite_outcome_expr(&s->match.subject, ctx);
            bool inserted = slice_set_add(&ctx->shadowed, s->match.some.first);
            outcome_rewrite_outcome_stmts(&s->match.some.second, ctx);
            if (inserted)
                slice_set_remove(&ctx->shadowed, s->match.some.first);
            outcome_rewrite_outcome_stmts(&s->match.none, ctx);
            break;
        }
        case STMT_MATCH_ARMS:
            if (!s->match_arms.outcome)
                s->match_arms.outcome = outcome_subject_for(&s->match_arms.subject, ctx);
            outcome_rewrite_outcome_expr(&s->match_arms.subject, ctx);
            EACH (arm, s->match_arms.arms) {
                struct slice_list added = outcome_shadow_bindings(ctx, &arm->pattern);
                outcome_rewrite_outcome_stmts(&arm->body, ctx);
                outcome_unshadow(ctx, added);
            }
            break;
        case STMT_CALL:
            EACH (a, s->call.args)
                outcome_rewrite_outcome_expr(a, ctx);
            outcome_rewrite_outcome_stmts(&s->call.body, ctx);
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
    outcome_unshadow(ctx, block_added);
}

// outcome.rs:524-648
void outcome_rewrite_outcome_nodes(struct ast_node_list *nodes, struct outcome_ctx *ctx) {
    EACH (n, *nodes) {
        switch (n->kind) {
        case AST_NODE_ELEMENT:
            EACH (p, n->element.positional)
                outcome_rewrite_outcome_expr(p, ctx);
            EACH (a, n->element.attrs)
                outcome_rewrite_outcome_expr(&a->value, ctx);
            outcome_rewrite_outcome_nodes(&n->element.children, ctx);
            break;
        case AST_NODE_USE:
            EACH (a, n->use.args)
                outcome_rewrite_outcome_expr(&a->value, ctx);
            outcome_rewrite_outcome_nodes(&n->use.children, ctx);
            break;
        case AST_NODE_WHEN:
            outcome_rewrite_outcome_expr(&n->when.cond, ctx);
            outcome_rewrite_outcome_nodes(&n->when.then, ctx);
            outcome_rewrite_outcome_nodes(&n->when.otherwise, ctx);
            break;
        case AST_NODE_EACH: {
            outcome_rewrite_outcome_expr(&n->each.list, ctx);
            struct slice_list added = {};
            if (slice_set_add(&ctx->shadowed, n->each.var))
                PUSH(&added, n->each.var);
            if (n->each.index.some && slice_set_add(&ctx->shadowed, n->each.index.value))
                PUSH(&added, n->each.index.value);
            outcome_rewrite_outcome_expr(&n->each.key, ctx);
            outcome_rewrite_outcome_nodes(&n->each.body, ctx);
            outcome_unshadow(ctx, added);
            break;
        }
        case AST_NODE_MATCH: {
            outcome_rewrite_outcome_expr(&n->match.subject, ctx);
            bool inserted = slice_set_add(&ctx->shadowed, n->match.some.first);
            outcome_rewrite_outcome_nodes(&n->match.some.second, ctx);
            if (inserted)
                slice_set_remove(&ctx->shadowed, n->match.some.first);
            outcome_rewrite_outcome_nodes(&n->match.none, ctx);
            break;
        }
        case AST_NODE_MATCH_ARMS:
            if (!n->match_arms.outcome)
                n->match_arms.outcome = outcome_subject_for(&n->match_arms.subject, ctx);
            outcome_rewrite_outcome_expr(&n->match_arms.subject, ctx);
            EACH (arm, n->match_arms.arms) {
                struct slice_list added = outcome_shadow_bindings(ctx, &arm->pattern);
                outcome_rewrite_outcome_nodes(&arm->body, ctx);
                outcome_unshadow(ctx, added);
            }
            break;
        case AST_NODE_LET: {
            outcome_rewrite_outcome_expr(&n->let.value, ctx);
            bool inserted = slice_set_add(&ctx->shadowed, n->let.name);
            outcome_rewrite_outcome_nodes(&n->let.body, ctx);
            if (inserted)
                slice_set_remove(&ctx->shadowed, n->let.name);
            break;
        }
        case AST_NODE_WITH_STYLE:
            EACH (a, n->with_style.attrs)
                outcome_rewrite_outcome_expr(&a->value, ctx);
            outcome_rewrite_outcome_nodes(&n->with_style.body, ctx);
            break;
        case AST_NODE_SECTION:
            EACH (a, n->section.attrs)
                outcome_rewrite_outcome_expr(&a->value, ctx);
            if (n->section.when.some)
                outcome_rewrite_outcome_expr(&n->section.when.value, ctx);
            outcome_rewrite_outcome_nodes(&n->section.body, ctx);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}
