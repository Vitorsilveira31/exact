// contract/lower/src/stmts.rs
#include "lower.h"

LIST(share_stack, const struct ast_node *);

static void push_nodes(struct share_stack *stack, struct ast_node_list nodes) {
    EACH (node, nodes)
        PUSH(stack, node);
}

// stmts.rs:830-842
// The literal file paths in `files`.
struct syntax_span_list stmts_share_paths(const struct expr *files) {
    struct syntax_span_list out = {};
    if (files->kind != EXPR_LIST)
        return out;
    EACH (file, files->list.items) {
        bool shared = false;
        if (file->kind == EXPR_STR)
            shared = slice_starts(file->str.text, TEXT("app:/"));
        else if (file->kind == EXPR_TEMPLATE)
            shared = file->template.parts.count == 1 && file->template.parts.at[0].kind == TEMPLATE_PART_TEXT
                     && slice_starts(file->template.parts.at[0].text, TEXT("app:/"));
        if (shared)
            PUSH(&out, expr_span(file));
    }
    return out;
}

// stmts.rs:846-907
// Check literal picture ids only when the expanded view has a closed set
// of ids. Even then, only the host can tell which pictures are mounted.
bool stmts_share_pictures(struct ast_node_list view, struct expr_list files, struct lower_error *error) {
    bool wanted = false;
    EACH (file, files)
        wanted = wanted || (file->kind == EXPR_STR && slice_starts(file->str.text, TEXT("#")));
    if (!wanted)
        return true;
    struct slice_set ids = {};
    struct share_stack stack = {};
    push_nodes(&stack, view);
    while (stack.count) {
        const struct ast_node *node = *POP(&stack);
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            if (slice_is(node->element.tag, "markdown"))
                return true;
            const struct ast_attr *id = nullptr;
            EACH_BACK (attr, node->element.attrs) {
                if (slice_is(attr->name, "id")) {
                    id = attr;
                    break;
                }
            }
            if (id) {
                if (id->value.kind != EXPR_STR)
                    return true;
                slice_set_add(&ids, id->value.str.text);
            }
            push_nodes(&stack, node->element.children);
            break;
        }
        case AST_NODE_USE:
        case AST_NODE_CHILDREN:
            return true;
        case AST_NODE_WHEN:
            push_nodes(&stack, node->when.then);
            push_nodes(&stack, node->when.otherwise);
            break;
        case AST_NODE_EACH:
            push_nodes(&stack, node->each.body);
            break;
        case AST_NODE_MATCH:
            push_nodes(&stack, node->match.some.second);
            push_nodes(&stack, node->match.none);
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, node->match_arms.arms)
                push_nodes(&stack, arm->body);
            break;
        case AST_NODE_LET:
            push_nodes(&stack, node->let.body);
            break;
        case AST_NODE_WITH_STYLE:
            push_nodes(&stack, node->with_style.body);
            break;
        case AST_NODE_SECTION:
            push_nodes(&stack, node->section.body);
            break;
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
    EACH (file, files) {
        if (file->kind != EXPR_STR || !slice_starts(file->str.text, TEXT("#")))
            continue;
        struct slice id = slice_from(file->str.text, 1);
        if (!slice_set_has(ids, id))
            return error_err(
                TEXT("lower-share-picture"),
                format("`files=[\"#{}\"]` names no element: nothing in the view has `id=\"{}\"`, so "
                       "there is no element to draw. Give the element to share `id=\"{}\"`",
                       id, id, id),
                file->str.span, error);
    }
    return true;
}

// stmts.rs:909-924
struct slice_set stmts_canvas_targets(struct ast_node_list nodes) {
    struct slice_set out = {};
    struct ast_node_ref_list walk = ast_node_walk(nodes);
    EACH (ref, walk) {
        const struct ast_node *node = *ref;
        if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "canvas"))
            continue;
        EACH (attr, node->element.attrs) {
            if (!slice_is(attr->name, "surface"))
                continue;
            if (attr->value.kind == EXPR_IDENT)
                slice_set_add(&out, attr->value.ident.name);
            else if (attr->value.kind == EXPR_CALL)
                slice_set_add(&out, attr->value.call.name);
        }
    }
    return out;
}

static bool write_id_in_expr(const struct expr *expr, struct syntax_span site,
                             const struct types_shapes *shapes) {
    struct expr_ref_list nodes = expr_walk(expr);
    EACH (node, nodes) {
        struct syntax_span_option id = types_shapes_write_id_site(shapes, *node);
        if (id.some && syntax_span_equal(id.value, site))
            return true;
    }
    return false;
}

static bool write_id_in_exprs(struct expr_list args, struct syntax_span site,
                              const struct types_shapes *shapes) {
    EACH (arg, args)
        if (write_id_in_expr(arg, site, shapes))
            return true;
    return false;
}

static bool write_id_in_stmt(const struct stmt *stmt, struct syntax_span site,
                             const struct types_shapes *shapes) {
    switch (stmt->kind) {
    case STMT_LET:
        return write_id_in_expr(&stmt->let.expr, site, shapes);
    case STMT_ASSIGN:
        return write_id_in_expr(&stmt->assign.expr, site, shapes);
    case STMT_COMMAND:
    case STMT_SEND: {
        const struct expr *key = stmt_send_key(stmt);
        struct expr_list args = stmt->kind == STMT_SEND ? stmt->send.args : stmt->command.args;
        return write_id_in_exprs(args, site, shapes) || (key && write_id_in_expr(key, site, shapes));
    }
    case STMT_REFRESH:
    case STMT_MORE:
    case STMT_RETRY:
        return false;
    case STMT_CALL:
        return write_id_in_exprs(stmt->call.args, site, shapes)
               || stmts_uses_write_id(stmt->call.body, site, shapes);
    case STMT_IF:
        return write_id_in_expr(&stmt->if_.cond, site, shapes)
               || stmts_uses_write_id(stmt->if_.then, site, shapes)
               || stmts_uses_write_id(stmt->if_.otherwise, site, shapes);
    case STMT_MATCH:
        return write_id_in_expr(&stmt->match.subject, site, shapes)
               || stmts_uses_write_id(stmt->match.some.second, site, shapes)
               || stmts_uses_write_id(stmt->match.none, site, shapes);
    case STMT_MATCH_ARMS: {
        if (write_id_in_expr(&stmt->match_arms.subject, site, shapes))
            return true;
        const struct outcome_subject *outcome = stmt->match_arms.outcome;
        if (outcome && outcome->gate && write_id_in_expr(outcome->gate, site, shapes))
            return true;
        EACH (arm, stmt->match_arms.arms)
            if (stmts_uses_write_id(arm->body, site, shapes))
                return true;
        return false;
    }
    }
    return false;
}

// stmts.rs:928-978
// Whether `stmts` reads the id of this write, including inside
// nested branches and inlined action calls.
bool stmts_uses_write_id(struct stmt_list stmts, struct syntax_span site, const struct types_shapes *shapes) {
    EACH (stmt, stmts)
        if (write_id_in_stmt(stmt, site, shapes))
            return true;
    return false;
}

// stmts.rs:981-985
// A send's or command's argument count as its operand, refused at `span`.
struct stmts_arguments_what {
    size_t count;
};

static struct slice stmts_arguments_text(void *context, uint64_t most) {
    struct stmts_arguments_what *what = context;
    return format(
        "this passes {} arguments, past the {} one instruction carries: pass a record or a list instead",
        what->count, most);
}

bool stmts_arguments(size_t count, struct syntax_span span, uint16_t *out, struct lower_error *error) {
    struct stmts_arguments_what what = {count};
    TRY(error_operand(count, span, stmts_arguments_text, &what, error));
    *out = count;
    return true;
}
