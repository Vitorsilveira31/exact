// contract/lower/src/warnings/unheard_failure.rs
#include "../lower.h"

LIST(unheard_mutation_list, const struct mutation_decl *);

struct unheard_sends {
    const struct types_checked *checked;
    struct slice_list *next;
    struct slice_set *sent;
};

struct unheard_probe {
    struct slice name;
    bool heard;
};

static void unheard_no_locals(void *, const struct stmt *, struct slice_list) {}

static bool unheard_is_name(const struct expr *e, struct slice name) {
    return e->kind == EXPR_IDENT && slice_equal(e->ident.name, name);
}

// Whether `e` is `!pending(name)` with `name` among its arguments.
static bool unheard_is_over(const struct expr *e, struct slice name) {
    if (e->kind != EXPR_UNARY || e->unary.op != UN_OP_NOT)
        return false;
    const struct expr *call = e->unary.operand;
    if (call->kind != EXPR_CALL || !slice_is(call->call.name, "pending"))
        return false;
    EACH (arg, call->call.args)
        if (unheard_is_name(arg, name))
            return true;
    return false;
}

// Whether `e` or an expression under it reads that `name` failed.
static bool unheard_reads_failure(const struct expr *e, struct slice name) {
    EACH (part, expr_walk(e)) {
        const struct expr *x = *part;
        if (x->kind == EXPR_CALL && (slice_is(x->call.name, "failed") || slice_is(x->call.name, "failure"))) {
            EACH (arg, x->call.args)
                if (unheard_is_name(arg, name))
                    return true;
        } else if (x->kind == EXPR_ENUM_MATCH && x->enum_match.outcome
                   && slice_equal(x->enum_match.outcome->name, name)) {
            return true;
        }
    }
    return false;
}

static void unheard_probe_expr(void *context, const struct expr *e) {
    struct unheard_probe *probe = context;
    probe->heard |= unheard_reads_failure(e, probe->name);
}

// The last action of this name, as a map of the actions keeps it.
static const struct ast_action *unheard_action(const struct ast_component *root, struct slice name) {
    for (uint32_t i = root->actions.count; i-- > 0;)
        if (slice_equal(root->actions.at[i].name, name))
            return &root->actions.at[i];
    return nullptr;
}

static bool unheard_has_source(const struct ast_file *file, struct slice name) {
    EACH (source, file->sources)
        if (slice_equal(source->name, name))
            return true;
    return false;
}

// A `send` of a declared source answers its mutation, and queues the `then` of each mutation it fills.
static void unheard_send(void *context, const struct stmt *s, struct slice_list locals) {
    struct unheard_sends *sends = context;
    (void)locals;
    if (s->kind != STMT_SEND)
        return;
    if (unheard_has_source(sends->checked->file, s->send.source))
        slice_set_add(sends->sent, s->send.target);
    const struct ast_component *root = &sends->checked->expanded.root;
    EACH (m, root->mutations)
        if (slice_equal(m->name, s->send.target) && m->then.some)
            PUSH(sends->next, m->then.value.first);
}

// unheard_failure.rs:15-39
void unheard_failure_check(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_component *root = &checked->expanded.root;
    struct unheard_mutation_list unheard = {};
    EACH (m, root->mutations)
        if (m->then.some && !m->failed.some)
            PUSH(&unheard, m);
    RETAIN(m, &unheard, !unheard_failure_heard(root, (*m)->name));
    if (!unheard.count)
        return;
    struct slice_set sent = unheard_failure_by_hand(checked);
    RETAIN(m, &unheard, slice_set_has(sent, (*m)->name));
    if (!unheard.count)
        return;
    struct slice_list names = {};
    EACH (m, unheard) {
        struct slice name = launch_authored((*m)->name);
        if (!slice_list_has(names, name))
            PUSH(&names, name);
    }
    struct slice one = names.at[0];
    struct slice all = slice_join(names, TEXT("`, `"));
    PUSH(
        out,
        ((struct lower_error){
            TEXT("lower-unheard-failure"),
            format("nothing reads the failure of `{}`. `then` runs only after a good answer, so after a lost "
                   "connection the person who pressed hears nothing, and any state set for the request stays "
                   "set. Add `on failed(e):` that says what happened and sets the state back, or show "
                   "`failed({})`",
                   all, one),
            unheard.at[0]->span,
        }));
}

// The mutations whose request to a declared source a press or a submit starts.
// unheard_failure.rs:42-74
struct slice_set unheard_failure_by_hand(const struct types_checked *checked) {
    const struct ast_component *root = &checked->expanded.root;
    struct slice_list next = {};
    EACH (node, ast_node_walk(root->view)) {
        const struct ast_node *n = *node;
        if (n->kind != AST_NODE_ELEMENT)
            continue;
        EACH (attr, n->element.attrs) {
            if (!slice_is(attr->name, "press") && !slice_is(attr->name, "submit"))
                continue;
            EACH (part, expr_walk(&attr->value)) {
                const struct expr *e = *part;
                if (e->kind == EXPR_IDENT)
                    PUSH(&next, e->ident.name);
                else if (e->kind == EXPR_CALL)
                    PUSH(&next, e->call.name);
            }
        }
    }
    struct slice_set sent = {};
    struct slice_set ran = {};
    struct unheard_sends sends = {checked, &next, &sent};
    while (next.count) {
        struct slice name = *POP(&next);
        const struct ast_action *action = unheard_action(root, name);
        if (!action || !slice_set_add(&ran, name))
            continue;
        struct slice_list locals = {};
        clock_visit_statements_unit(action->body, &locals, unheard_no_locals, nullptr, unheard_send, &sends);
    }
    return sent;
}

// Whether anything reads that `name` failed. A view does so too with `!pending(name) && held`:
// the wait is over and the answer did not clear `held`.
// unheard_failure.rs:78-106
bool unheard_failure_heard(const struct ast_component *root, struct slice name) {
    EACH (node, ast_node_walk(root->view)) {
        const struct ast_node *n = *node;
        if (n->kind == AST_NODE_MATCH_ARMS && n->match_arms.outcome
            && slice_equal(n->match_arms.outcome->name, name))
            return true;
        if (n->kind == AST_NODE_WHEN && n->when.cond.kind == EXPR_BINARY
            && n->when.cond.binary.op == BIN_OP_AND) {
            EACH (part, expr_walk(&n->when.cond))
                if (unheard_is_over(*part, name))
                    return true;
        }
    }
    struct unheard_probe probe = {name, false};
    first_page_exprs(root, unheard_probe_expr, &probe);
    return probe.heard;
}
