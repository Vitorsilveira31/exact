// contract/syntax/src/scope/summary.rs
#include "../syntax.h"

static void summary_collect_style_list(const struct expr *value, struct slice_set *bound,
                                       struct slice_set *called);

// The names a match pattern binds, in source order.
static void summary_add_pattern(const struct match_pattern *pattern, struct slice_set *bound) {
    struct slice_list names = match_pattern_bindings(pattern);
    EACH (name, names)
        slice_set_add(bound, *name);
}

// summary.rs:245-319
void summary_collect_stmts(struct stmt_list stmts, struct slice_set *bound, struct slice_set *called,
                           struct slice_set *sources) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_LET:
            summary_collect_expr(&stmt->let.expr, bound, called);
            slice_set_add(bound, stmt->let.name);
            break;
        case STMT_ASSIGN:
            summary_collect_expr(&stmt->assign.expr, bound, called);
            break;
        case STMT_COMMAND:
            slice_set_add(sources, stmt->command.name);
            EACH (arg, stmt->command.args)
                summary_collect_expr(arg, bound, called);
            break;
        case STMT_SEND:
            slice_set_add(sources, stmt->send.source);
            EACH (arg, stmt->send.args)
                summary_collect_expr(arg, bound, called);
            if (stmt->send.key.some)
                summary_collect_expr(&stmt->send.key.value, bound, called);
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_IF:
            summary_collect_expr(&stmt->if_.cond, bound, called);
            summary_collect_stmts(stmt->if_.then, bound, called, sources);
            summary_collect_stmts(stmt->if_.otherwise, bound, called, sources);
            break;
        case STMT_MATCH:
            summary_collect_expr(&stmt->match.subject, bound, called);
            slice_set_add(bound, stmt->match.some.first);
            summary_collect_stmts(stmt->match.some.second, bound, called, sources);
            summary_collect_stmts(stmt->match.none, bound, called, sources);
            break;
        case STMT_MATCH_ARMS:
            summary_collect_expr(&stmt->match_arms.subject, bound, called);
            if (stmt->match_arms.outcome && stmt->match_arms.outcome->gate)
                summary_collect_expr(stmt->match_arms.outcome->gate, bound, called);
            EACH (arm, stmt->match_arms.arms) {
                summary_add_pattern(&arm->pattern, bound);
                summary_collect_stmts(arm->body, bound, called, sources);
            }
            break;
        case STMT_CALL:
            EACH (arg, stmt->call.args)
                summary_collect_expr(arg, bound, called);
            summary_collect_stmts(stmt->call.body, bound, called, sources);
            break;
        }
    }
}

// summary.rs:321-420
void summary_collect_nodes(struct ast_node_list nodes, struct slice_set *bound, struct slice_set *called) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            EACH (e, node->element.positional)
                summary_collect_expr(e, bound, called);
            summary_collect_attrs(node->element.attrs, slice_is(node->element.tag, "canvas"), bound, called);
            summary_collect_nodes(node->element.children, bound, called);
            break;
        case AST_NODE_USE:
            EACH (arg, node->use.args)
                summary_collect_expr(&arg->value, bound, called);
            summary_collect_nodes(node->use.children, bound, called);
            break;
        case AST_NODE_WHEN:
            summary_collect_expr(&node->when.cond, bound, called);
            summary_collect_nodes(node->when.then, bound, called);
            summary_collect_nodes(node->when.otherwise, bound, called);
            break;
        case AST_NODE_EACH:
            summary_collect_expr(&node->each.list, bound, called);
            slice_set_add(bound, node->each.var);
            if (node->each.index.some)
                slice_set_add(bound, node->each.index.value);
            summary_collect_expr(&node->each.key, bound, called);
            summary_collect_nodes(node->each.body, bound, called);
            break;
        case AST_NODE_MATCH:
            summary_collect_expr(&node->match.subject, bound, called);
            slice_set_add(bound, node->match.some.first);
            summary_collect_nodes(node->match.some.second, bound, called);
            summary_collect_nodes(node->match.none, bound, called);
            break;
        case AST_NODE_MATCH_ARMS:
            summary_collect_expr(&node->match_arms.subject, bound, called);
            if (node->match_arms.outcome && node->match_arms.outcome->gate)
                summary_collect_expr(node->match_arms.outcome->gate, bound, called);
            EACH (arm, node->match_arms.arms) {
                summary_add_pattern(&arm->pattern, bound);
                summary_collect_nodes(arm->body, bound, called);
            }
            break;
        case AST_NODE_LET:
            summary_collect_expr(&node->let.value, bound, called);
            slice_set_add(bound, node->let.name);
            summary_collect_nodes(node->let.body, bound, called);
            break;
        case AST_NODE_WITH_STYLE:
            summary_collect_attrs(node->with_style.attrs, false, bound, called);
            summary_collect_nodes(node->with_style.body, bound, called);
            break;
        case AST_NODE_SECTION:
            summary_collect_attrs(node->section.attrs, false, bound, called);
            if (node->section.when.some)
                summary_collect_expr(&node->section.when.value, bound, called);
            summary_collect_nodes(node->section.body, bound, called);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// summary.rs:422-443
void summary_collect_attrs(struct ast_attr_list attrs, bool canvas, struct slice_set *bound,
                           struct slice_set *called) {
    EACH (a, attrs) {
        if (slice_equal(a->name, STYLE_LIST_ATTR)) {
            summary_collect_style_list(&a->value, bound, called);
            continue;
        }
        if (canvas && slice_is(a->name, "surface") && a->value.kind == EXPR_CALL) {
            EACH (arg, a->value.call.args)
                summary_collect_expr(arg, bound, called);
            continue;
        }
        summary_collect_expr(&a->value, bound, called);
    }
}

// summary.rs:445-465
static void summary_collect_style_list(const struct expr *value, struct slice_set *bound,
                                       struct slice_set *called) {
    switch (value->kind) {
    case EXPR_LIST:
        EACH (item, value->list.items)
            summary_collect_style_list(item, bound, called);
        break;
    case EXPR_IDENT:
    case EXPR_NONE:
        break;
    case EXPR_CALL:
        EACH (arg, value->call.args)
            summary_collect_expr(arg, bound, called);
        break;
    case EXPR_TERNARY:
        summary_collect_expr(value->ternary.condition, bound, called);
        summary_collect_style_list(value->ternary.yes, bound, called);
        summary_collect_style_list(value->ternary.no, bound, called);
        break;
    default:
        summary_collect_expr(value, bound, called);
        break;
    }
}

// summary.rs:467-499
void summary_collect_expr(const struct expr *e, struct slice_set *bound, struct slice_set *called) {
    switch (e->kind) {
    case EXPR_CALL:
        slice_set_add(called, e->call.name);
        EACH (arg, e->call.args)
            summary_collect_expr(arg, bound, called);
        break;
    case EXPR_ENUM_MATCH:
        summary_collect_expr(e->enum_match.subject, bound, called);
        if (e->enum_match.outcome && e->enum_match.outcome->gate)
            summary_collect_expr(e->enum_match.outcome->gate, bound, called);
        EACH (arm, e->enum_match.arms) {
            summary_add_pattern(&arm->pattern, bound);
            summary_collect_expr(&arm->body, bound, called);
        }
        break;
    default: {
        struct expr_ref_binds_pair_list operands = expr_scoped_operands(e);
        EACH (operand, operands) {
            EACH (name, operand->second.names)
                slice_set_add(bound, *name);
            if (operand->second.index.some)
                slice_set_add(bound, operand->second.index.value);
            summary_collect_expr(operand->first, bound, called);
        }
        break;
    }
    }
}
