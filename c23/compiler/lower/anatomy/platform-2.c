// contract/lower/src/anatomy/platform.rs
#include "../lower.h"

// platform.rs:358-385
bool scan_viewport(const struct scan *self, const struct expr *e, struct slice_list held) {
    switch (e->kind) {
    case EXPR_IDENT:
        return slice_list_has(held, e->ident.name);
    case EXPR_TERNARY:
        return scan_viewport(self, e->ternary.yes, held) || scan_viewport(self, e->ternary.no, held);
    case EXPR_SOME:
        return scan_viewport(self, e->some.value, held);
    case EXPR_MATCH: {
        bool yes = scan_viewport(self, e->match.subject, held);
        struct slice_list inner = platform_bound(held, e->match.var, yes);
        return scan_viewport(self, e->match.some, inner) || scan_viewport(self, e->match.none, held);
    }
    case EXPR_LET: {
        bool yes = scan_viewport(self, e->let.value, held);
        return scan_viewport(self, e->let.body, platform_bound(held, e->let.name, yes));
    }
    case EXPR_TYPED:
        return scan_viewport(self, e->typed.value, held);
    case EXPR_CALL:
        EACH (s, self->fns) {
            if (!slice_equal(s->name, e->call.name))
                continue;
            EACH (i, s->returns)
                if (*i < e->call.args.count && scan_viewport(self, &e->call.args.at[*i], held))
                    return true;
        }
        return false;
    default:
        return false;
    }
}

// platform.rs:388-395
// `held` with `name` holding the viewport (`yes`) or shadowed.
struct slice_list platform_bound(struct slice_list held, struct slice name, bool yes) {
    struct slice_list out = platform_without(held, name);
    if (yes)
        PUSH(&out, name);
    return out;
}

// platform.rs:397-399
struct slice_list platform_without(struct slice_list held, struct slice name) {
    struct slice_list out = {};
    EACH (h, held)
        if (!slice_equal(*h, name))
            PUSH(&out, *h);
    return out;
}

// platform.rs:409-516
void platform_cx_nodes(struct platform_cx *self, struct ast_node_list nodes, struct slice_list held) {
    EACH (n, nodes) {
        switch (n->kind) {
        case AST_NODE_ELEMENT:
            EACH (e, n->element.positional)
                platform_cx_expr(self, e, held);
            EACH (a, n->element.attrs)
                platform_cx_expr(self, &a->value, held);
            platform_cx_nodes(self, n->element.children, held);
            break;
        case AST_NODE_USE:
            EACH (a, n->use.args)
                platform_cx_expr(self, &a->value, held);
            platform_cx_nodes(self, n->use.children, held);
            break;
        case AST_NODE_EACH: {
            platform_cx_expr(self, &n->each.list, held);
            struct slice_list inner = platform_without(held, n->each.var);
            if (n->each.index.some)
                RETAIN(h, &inner, !slice_equal(*h, n->each.index.value));
            platform_cx_expr(self, &n->each.key, inner);
            platform_cx_nodes(self, n->each.body, inner);
            break;
        }
        case AST_NODE_WHEN:
            platform_cx_expr(self, &n->when.cond, held);
            platform_cx_nodes(self, n->when.then, held);
            platform_cx_nodes(self, n->when.otherwise, held);
            break;
        case AST_NODE_MATCH: {
            platform_cx_expr(self, &n->match.subject, held);
            bool yes = scan_viewport(self->scan, &n->match.subject, held);
            platform_cx_nodes(self, n->match.some.second, platform_bound(held, n->match.some.first, yes));
            platform_cx_nodes(self, n->match.none, held);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            platform_cx_expr(self, &n->match_arms.subject, held);
            if (n->match_arms.outcome && n->match_arms.outcome->gate)
                platform_cx_expr(self, n->match_arms.outcome->gate, held);
            bool yes = scan_viewport(self->scan, &n->match_arms.subject, held);
            EACH (arm, n->match_arms.arms) {
                struct slice_list inner = held;
                struct slice_list names = match_pattern_bindings(&arm->pattern);
                EACH (b, names)
                    if (!slice_is(*b, "_"))
                        inner = platform_bound(inner, *b, yes);
                platform_cx_nodes(self, arm->body, inner);
            }
            break;
        }
        case AST_NODE_LET: {
            platform_cx_expr(self, &n->let.value, held);
            bool yes = scan_viewport(self->scan, &n->let.value, held);
            platform_cx_nodes(self, n->let.body, platform_bound(held, n->let.name, yes));
            break;
        }
        case AST_NODE_WITH_STYLE:
            EACH (a, n->with_style.attrs)
                platform_cx_expr(self, &a->value, held);
            platform_cx_nodes(self, n->with_style.body, held);
            break;
        case AST_NODE_SECTION:
            EACH (a, n->section.attrs)
                platform_cx_expr(self, &a->value, held);
            if (n->section.when.some)
                platform_cx_expr(self, &n->section.when.value, held);
            platform_cx_nodes(self, n->section.body, held);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// platform.rs:519-577
void platform_cx_expr(struct platform_cx *self, const struct expr *e, struct slice_list held) {
    switch (e->kind) {
    case EXPR_MEMBER:
        if (slice_is(e->member.field, "displayMode") && scan_viewport(self->scan, e->member.base, held))
            PUSH(&self->found->reads, e->member.span);
        platform_cx_expr(self, e->member.base, held);
        break;
    case EXPR_CALL: {
        EACH (a, e->call.args)
            platform_cx_expr(self, a, held);
        const struct platform_summary *callee = nullptr;
        EACH (s, self->scan->fns) {
            if (slice_equal(s->name, e->call.name)) {
                callee = s;
                break;
            }
        }
        if (callee) {
            EACH (i, callee->reads) {
                if (*i < e->call.args.count && scan_viewport(self->scan, &e->call.args.at[*i], held)) {
                    PUSH(&self->found->reads, e->call.span);
                    break;
                }
            }
        }
        if (slice_list_has(self->actions, e->call.name))
            for (uint32_t i = 0; i < e->call.args.count; i++)
                if (scan_viewport(self->scan, &e->call.args.at[i], held))
                    PUSH(&self->found->params, {e->call.name, i});
        break;
    }
    case EXPR_MATCH: {
        platform_cx_expr(self, e->match.subject, held);
        bool yes = scan_viewport(self->scan, e->match.subject, held);
        platform_cx_expr(self, e->match.some, platform_bound(held, e->match.var, yes));
        platform_cx_expr(self, e->match.none, held);
        break;
    }
    case EXPR_LET: {
        platform_cx_expr(self, e->let.value, held);
        bool yes = scan_viewport(self->scan, e->let.value, held);
        platform_cx_expr(self, e->let.body, platform_bound(held, e->let.name, yes));
        break;
    }
    case EXPR_ARROW: {
        struct slice_list inner = {};
        EACH (h, held)
            if (!slice_list_has(e->arrow.params, *h))
                PUSH(&inner, *h);
        platform_cx_expr(self, e->arrow.body, inner);
        break;
    }
    default:
        EACH (x, expr_operands(e))
            platform_cx_expr(self, *x, held);
        break;
    }
}

// platform.rs:582-662
void platform_cx_stmts(struct platform_cx *self, struct stmt_list body, struct slice_list held) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_LET: {
            platform_cx_expr(self, &s->let.expr, held);
            bool yes = scan_viewport(self->scan, &s->let.expr, held);
            held = platform_bound(held, s->let.name, yes);
            break;
        }
        case STMT_ASSIGN:
            platform_cx_expr(self, &s->assign.expr, held);
            if (scan_viewport(self->scan, &s->assign.expr, held))
                PUSH(&self->found->states, s->assign.target);
            break;
        case STMT_COMMAND: {
            // A call of another action, unexpanded (the lint's).
            struct expr call = {EXPR_CALL, .call = {s->command.name, s->command.args, s->command.span}};
            platform_cx_expr(self, &call, held);
            break;
        }
        case STMT_SEND:
            EACH (a, s->send.args)
                platform_cx_expr(self, a, held);
            if (s->send.key.some)
                platform_cx_expr(self, &s->send.key.value, held);
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_IF:
            platform_cx_expr(self, &s->if_.cond, held);
            platform_cx_stmts(self, s->if_.then, held);
            platform_cx_stmts(self, s->if_.otherwise, held);
            break;
        case STMT_MATCH: {
            platform_cx_expr(self, &s->match.subject, held);
            bool yes = scan_viewport(self->scan, &s->match.subject, held);
            platform_cx_stmts(self, s->match.some.second, platform_bound(held, s->match.some.first, yes));
            platform_cx_stmts(self, s->match.none, held);
            break;
        }
        case STMT_MATCH_ARMS: {
            platform_cx_expr(self, &s->match_arms.subject, held);
            if (s->match_arms.outcome && s->match_arms.outcome->gate)
                platform_cx_expr(self, s->match_arms.outcome->gate, held);
            bool yes = scan_viewport(self->scan, &s->match_arms.subject, held);
            EACH (arm, s->match_arms.arms) {
                struct slice_list inner = held;
                struct slice_list names = match_pattern_bindings(&arm->pattern);
                EACH (b, names)
                    if (!slice_is(*b, "_"))
                        inner = platform_bound(inner, *b, yes);
                platform_cx_stmts(self, arm->body, inner);
            }
            break;
        }
        case STMT_CALL:
            EACH (a, s->call.args)
                platform_cx_expr(self, a, held);
            if (!s->call.binding.some)
                platform_cx_stmts(self, s->call.body, held);
            break;
        }
    }
}
