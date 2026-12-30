// contract/lower/src/warnings/counts.rs
#include "../lower.h"

struct counts_nodes_branch {
    struct ast_node_list nodes;
    const struct types_scope *scope;
    bool chosen;
};

struct counts_stmts_branch {
    struct stmt_list body;
    const struct types_scope *scope;
    bool chosen;
};

static void counts_visit_nodes(void *context, struct counts *self);
static void counts_visit_stmts(void *context, struct counts *self);

// The type that `infer` gives an expression, `Unknown` when it refuses it.
static struct types_ty counts_type_of(const struct expr *e, const struct types_scope *scope,
                                      const struct types_shapes *shapes) {
    struct types_ty out = {};
    struct type_error error = {};
    if (inference_infer(e, scope, shapes, &out, &error))
        return out;
    return (struct types_ty){TYPES_TY_UNKNOWN};
}

// counts.rs:315-438
void counts_nodes(struct counts *self, struct ast_node_list nodes, const struct types_scope *scope,
                  bool chosen) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            EACH (e, node->element.positional)
                counts_expr(self, e, scope, chosen);
            EACH (a, node->element.attrs)
                counts_expr(self, &a->value, scope, chosen);
            counts_nodes(self, node->element.children, scope, chosen);
            break;
        }
        case AST_NODE_WHEN: {
            counts_expr(self, &node->when.cond, scope, chosen);
            bool branch_chosen = chosen || counts_on_one(&node->when.cond);
            struct counts_nodes_branch then = {node->when.then, scope, branch_chosen};
            struct counts_nodes_branch otherwise = {node->when.otherwise, scope, branch_chosen};
            counts_under(self, &node->when.cond, true, counts_visit_nodes, &then);
            counts_under(self, &node->when.cond, false, counts_visit_nodes, &otherwise);
            break;
        }
        case AST_NODE_EACH: {
            counts_expr(self, &node->each.list, scope, chosen);
            struct types_ty list = counts_type_of(&node->each.list, scope, self->shapes);
            struct types_ty item = {TYPES_TY_UNKNOWN};
            if (list.kind == TYPES_TY_LIST)
                item = *list.list;
            else if (list.kind == TYPES_TY_BOUNDED_LIST)
                item = *list.bounded_list.item;
            struct types_scope inner = types_scope_clone(scope);
            types_scope_push_each(&inner, node->each.var, node->each.index, item);
            counts_nodes(self, node->each.body, &inner, chosen);
            break;
        }
        case AST_NODE_MATCH: {
            counts_expr(self, &node->match.subject, scope, chosen);
            struct types_ty subject = counts_type_of(&node->match.subject, scope, self->shapes);
            struct types_ty bound = {TYPES_TY_UNKNOWN};
            if (subject.kind == TYPES_TY_OPTION)
                bound = *subject.option;
            struct types_scope inner = types_scope_clone(scope);
            struct slice_ref_types_ty_triple_option some = {
                true, {node->match.some.first, {REF_BOUND, .bound = 0}, bound}};
            types_scope_push_region(&inner, some);
            counts_nodes(self, node->match.some.second, &inner, chosen);
            struct types_scope none_scope = types_scope_clone(scope);
            types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
            counts_nodes(self, node->match.none, &none_scope, chosen);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            counts_expr(self, &node->match_arms.subject, scope, chosen);
            struct outcome_subject *outcome = node->match_arms.outcome;
            if (outcome && outcome->gate)
                counts_expr(self, outcome->gate, scope, chosen);
            EACH (arm, node->match_arms.arms) {
                struct types_scope inner = types_scope_clone(scope);
                types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){});
                struct slice_ref_types_ty_triple_list binds = {};
                uint32_t index = 0;
                EACH (name, match_pattern_bindings(&arm->pattern)) {
                    if (slice_is(*name, "_"))
                        continue;
                    PUSH(&binds, {*name, {REF_LOCAL, .local = index}, {TYPES_TY_UNKNOWN}});
                    index++;
                }
                if (binds.count)
                    types_scope_push(&inner, binds);
                counts_nodes(self, arm->body, &inner, true);
            }
            break;
        }
        case AST_NODE_LET: {
            counts_expr(self, &node->let.value, scope, chosen);
            struct types_ty ty = counts_type_of(&node->let.value, scope, self->shapes);
            struct types_scope inner = types_scope_clone(scope);
            struct slice_ref_types_ty_triple_list binds = {};
            PUSH(&binds, {node->let.name, {REF_LOCAL, .local = 0}, ty});
            types_scope_push(&inner, binds);
            counts_nodes(self, node->let.body, &inner, chosen);
            break;
        }
        case AST_NODE_WITH_STYLE:
            EACH (a, node->with_style.attrs)
                counts_expr(self, &a->value, scope, chosen);
            counts_nodes(self, node->with_style.body, scope, chosen);
            break;
        case AST_NODE_SECTION:
            EACH (a, node->section.attrs)
                counts_expr(self, &a->value, scope, chosen);
            if (node->section.when.some)
                counts_expr(self, &node->section.when.value, scope, chosen);
            counts_nodes(self, node->section.body, scope, chosen);
            break;
        case AST_NODE_USE:
            EACH (a, node->use.args)
                counts_expr(self, &a->value, scope, chosen);
            counts_nodes(self, node->use.children, scope, chosen);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// counts.rs:440-521
void counts_stmts(struct counts *self, struct stmt_list body, const struct types_scope *scope, bool chosen) {
    struct types_scope local = types_scope_clone(scope);
    EACH (s, body) {
        switch (s->kind) {
        case STMT_LET: {
            counts_expr(self, &s->let.expr, &local, chosen);
            struct types_ty ty = counts_type_of(&s->let.expr, &local, self->shapes);
            struct slice_ref_types_ty_triple_list binds = {};
            PUSH(&binds, {s->let.name, {REF_BOUND, .bound = 0}, ty});
            types_scope_push(&local, binds);
            break;
        }
        case STMT_ASSIGN:
            counts_expr(self, &s->assign.expr, &local, chosen);
            break;
        case STMT_COMMAND:
        case STMT_SEND: {
            struct expr_list args = s->kind == STMT_SEND ? s->send.args : s->command.args;
            EACH (a, args)
                counts_expr(self, a, &local, chosen);
            const struct expr *key = stmt_send_key(s);
            if (key)
                counts_expr(self, key, &local, chosen);
            break;
        }
        case STMT_IF: {
            counts_expr(self, &s->if_.cond, &local, chosen);
            bool branch_chosen = chosen || counts_on_one(&s->if_.cond);
            struct counts_stmts_branch then = {s->if_.then, &local, branch_chosen};
            struct counts_stmts_branch otherwise = {s->if_.otherwise, &local, branch_chosen};
            counts_under(self, &s->if_.cond, true, counts_visit_stmts, &then);
            counts_under(self, &s->if_.cond, false, counts_visit_stmts, &otherwise);
            break;
        }
        case STMT_MATCH: {
            counts_expr(self, &s->match.subject, &local, chosen);
            struct types_ty subject = counts_type_of(&s->match.subject, &local, self->shapes);
            struct types_ty bound = {TYPES_TY_UNKNOWN};
            if (subject.kind == TYPES_TY_OPTION)
                bound = *subject.option;
            struct types_scope inner = types_scope_clone(&local);
            struct slice_ref_types_ty_triple_option some = {
                true, {s->match.some.first, {REF_BOUND, .bound = 0}, bound}};
            types_scope_push_region(&inner, some);
            counts_stmts(self, s->match.some.second, &inner, chosen);
            counts_stmts(self, s->match.none, &local, chosen);
            break;
        }
        case STMT_MATCH_ARMS: {
            counts_expr(self, &s->match_arms.subject, &local, chosen);
            struct outcome_subject *outcome = s->match_arms.outcome;
            if (outcome && outcome->gate)
                counts_expr(self, outcome->gate, &local, chosen);
            EACH (arm, s->match_arms.arms) {
                struct types_scope inner = types_scope_clone(&local);
                struct slice_ref_types_ty_triple_list binds = {};
                uint32_t index = 0;
                EACH (name, match_pattern_bindings(&arm->pattern)) {
                    if (slice_is(*name, "_"))
                        continue;
                    PUSH(&binds, {*name, {REF_LOCAL, .local = index}, {TYPES_TY_UNKNOWN}});
                    index++;
                }
                if (binds.count)
                    types_scope_push(&inner, binds);
                counts_stmts(self, arm->body, &inner, true);
            }
            break;
        }
        case STMT_CALL:
            EACH (a, s->call.args)
                counts_expr(self, a, &local, chosen);
            counts_stmts(self, s->call.body, &local, chosen);
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// The order of the spans of the findings: by source, line and column, the sort being stable.
static int counts_by_span(const void *a, const void *b) {
    const struct lower_error *x = a, *y = b;
    if (x->span.source_id != y->span.source_id)
        return x->span.source_id < y->span.source_id ? -1 : 1;
    if (x->span.line != y->span.line)
        return x->span.line < y->span.line ? -1 : 1;
    if (x->span.col != y->span.col)
        return x->span.col < y->span.col ? -1 : 1;
    return 0;
}

// counts.rs:526-581
// `lower-count-plural`'s sites in the expanded root: its view, derives, states and actions, and the
// file's `fn`s.
struct lower_error_list counts_count_plural(const struct types_checked *checked) {
    const struct ast_component *root = &checked->expanded.root;
    if (!checked->types.components.count)
        return (struct lower_error_list){};
    const struct component_types *types = &checked->types.components.at[0];
    const struct types_shapes *shapes = &checked->types.shapes;
    struct counts counts = {.shapes = shapes};
    struct types_scope scope = types_component_scope(&checked->types, root, types);
    EACH (f, checked->file->fns) {
        const struct types_ty_list_types_ty_pair *sig =
            slice_types_ty_list_types_ty_pair_map_get(shapes->fns, f->name);
        struct types_ty_list params = sig ? sig->first : (struct types_ty_list){};
        struct types_scope inner = types_scope_default();
        struct slice_ref_types_ty_triple_list binds = {};
        for (uint32_t i = 0; i < f->params.count; i++) {
            struct types_ty ty = {TYPES_TY_UNKNOWN};
            if (i < params.count)
                ty = types_ty_clone(&params.at[i]);
            PUSH(&binds, {f->params.at[i].name, {REF_PARAM, .param = i}, ty});
        }
        types_scope_push(&inner, binds);
        counts_expr(&counts, &f->body, &inner, false);
    }
    EACH (b, root->states)
        counts_expr(&counts, &b->expr, &scope, false);
    EACH (b, root->derives)
        counts_expr(&counts, &b->expr, &scope, false);
    for (uint32_t i = 0; i < root->actions.count; i++) {
        const struct ast_action *a = &root->actions.at[i];
        struct types_ty_list params =
            i < types->actions.count ? types->actions.at[i] : (struct types_ty_list){};
        struct types_scope inner = types_scope_clone(&scope);
        types_scope_enter_action(&inner);
        struct slice_ref_types_ty_triple_list binds = {};
        for (uint32_t j = 0; j < a->params.count; j++) {
            struct types_ty ty = {TYPES_TY_UNKNOWN};
            if (j < params.count)
                ty = types_ty_clone(&params.at[j]);
            PUSH(&binds, {a->params.at[j].name, {REF_PARAM, .param = j}, ty});
        }
        types_scope_push(&inner, binds);
        counts_stmts(&counts, a->body, &inner, false);
    }
    counts_nodes(&counts, root->view, &scope, false);
    struct lower_error_list out = counts.out;
    SORT(&out, counts_by_span);
    return out;
}

static void counts_visit_nodes(void *context, struct counts *self) {
    const struct counts_nodes_branch *branch = context;
    counts_nodes(self, branch->nodes, branch->scope, branch->chosen);
}

static void counts_visit_stmts(void *context, struct counts *self) {
    const struct counts_stmts_branch *branch = context;
    counts_stmts(self, branch->body, branch->scope, branch->chosen);
}
