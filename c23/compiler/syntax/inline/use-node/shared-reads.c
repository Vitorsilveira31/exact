// contract/syntax/src/inline/use_node/shared_reads.rs
#include "../../syntax.h"

static bool shared_reads_share_view_props(struct ast_node_list *nodes,
                                          bool (*place)(void *context, const struct expr *, struct expr *out,
                                                        struct syntax_error *error),
                                          void *context, struct slice_set actions, struct ctx *ctx,
                                          struct syntax_error *error);

// The place that shares the reads of one node, with the first error it refuses.
struct shared_reads_share {
    bool (*place)(void *context, const struct expr *, struct expr *out, struct syntax_error *error);
    void *context;
    bool refused;
    struct syntax_error error;
};

static struct expr shared_reads_share_expr(void *context, const struct expr *e) {
    struct shared_reads_share *state = context;
    struct expr out = {};
    struct syntax_error error = {};
    if (state->place(state->context, e, &out, &error))
        return out;
    if (!state->refused) {
        state->refused = true;
        state->error = error;
    }
    return expr_clone(e);
}

static bool shared_reads_is_action(const struct syntax_ast_param *p) {
    return p->ty.some && inline_is_action(&p->ty.value);
}

// Whether `callee` has a prop `name` that takes a value, not an action.
static bool shared_reads_takes_value(const struct ast_component *callee, struct slice name) {
    if (!callee)
        return false;
    EACH (p, callee->props)
        if (slice_equal(p->name, name) && !shared_reads_is_action(p))
            return true;
    return false;
}

// Whether `e` names an action of `actions`, as a reference or as a call.
static bool shared_reads_names_action(const struct expr *e, struct slice_set actions) {
    return (e->kind == EXPR_IDENT && slice_set_has(actions, e->ident.name))
           || (e->kind == EXPR_CALL && slice_set_has(actions, e->call.name));
}

static bool shared_reads_has_arrow(const struct expr *e) {
    EACH (v, expr_walk(e))
        if ((*v)->kind == EXPR_ARROW)
            return true;
    return false;
}

static bool shared_reads_binds_any(const struct expr *e, struct slice_set names) {
    EACH (v, expr_walk(e))
        if ((*v)->kind == EXPR_LET && slice_set_has(names, (*v)->let.name))
            return true;
    return false;
}

static struct shared_reads_reader shared_reads_call(struct slice name) {
    return (struct shared_reads_reader){SHARED_READS_READER_CALL, .call = name};
}

static struct shared_reads_reader shared_reads_derive(struct slice name) {
    return (struct shared_reads_reader){SHARED_READS_READER_DERIVE, .derive = name};
}

// Whether the expression reads one of `readers`.
static bool shared_reads_reads_any(const struct expr *e, struct shared_reads_reader_set readers) {
    EACH (r, shared_reads_reads(e))
        if (shared_reads_reader_set_has(readers, *r))
            return true;
    return false;
}

// Whether `fns[i]` is the first declaration of its name: only that one counts as a reader.
static bool shared_reads_first_fn(const struct ast_file *file, uint32_t i) {
    for (uint32_t j = 0; j < i; j++)
        if (slice_equal(file->fns.at[j].name, file->fns.at[i].name))
            return false;
    return true;
}

static bool shared_reads_first_derive(const struct ast_binding_list *derives, uint32_t i) {
    for (uint32_t j = 0; j < i; j++)
        if (slice_equal(derives->at[j].name, derives->at[i].name))
            return false;
    return true;
}

// Adds the prop or inject `p` to `out` when one evaluation can share its reads.
static void shared_reads_add_shared_prop(struct slice_set *out, const struct syntax_ast_param *p,
                                         struct slice_expr_map child_subst, struct ctx *ctx) {
    if (shared_reads_is_action(p))
        return;
    const struct expr *e = slice_expr_map_get(child_subst, p->name);
    if (!shared_reads_computed(e))
        return;
    if (!ctx->clock_readers.some)
        ctx->clock_readers =
            (struct shared_reads_reader_set_option){true, shared_reads_clock_readers(ctx->file)};
    EACH (r, shared_reads_reads(e))
        if (shared_reads_reader_set_has(ctx->clock_readers.value, *r))
            return;
    slice_set_add(out, p->name);
}

// The computed props and injects whose reads one evaluation can share. A prop that
// reads the clock is left to each read.
struct slice_set shared_reads_shared_props(const struct ast_component *c, struct slice_expr_map child_subst,
                                           struct ctx *ctx) {
    struct slice_set out = {};
    EACH (p, c->props)
        shared_reads_add_shared_prop(&out, p, child_subst, ctx);
    EACH (p, c->injects)
        shared_reads_add_shared_prop(&out, p, child_subst, ctx);
    return out;
}

// The state of the place that shares the reads of one instance's view.
struct shared_reads_place {
    const struct ast_component *c;
    struct slice_expr_map derive_map;
    struct slice_set charged;
    struct slice_set readers;
    struct slice_set shared;
    struct ast_binding_ref_expr_pair_list derives;
};

static bool shared_reads_place_expr(void *context, const struct expr *e, struct expr *out,
                                    struct syntax_error *error) {
    const struct shared_reads_place *p = context;
    struct expr expanded = subst_values(e, p->derive_map);
    if (!derives_expr_mentions_free(&expanded, p->shared)) {
        *out = expr_clone(e);
        return true;
    }
    // Check the whole binding, including reads through derives. A callback can
    // repeat a load, and two readers can spend the same prop's list steps.
    // Keep the enclosing let in those cases. Otherwise leave the derive by name.
    struct expr bound = {};
    if (!derives_share_props(&expanded, p->shared, p->c->name, &bound, error))
        return false;
    uint32_t uses = 0;
    EACH (v, expr_walk(e))
        uses += (*v)->kind == EXPR_IDENT && slice_set_has(p->readers, (*v)->ident.name);
    if (!p->derives.count || (uses > 1 && shared_reads_binds_any(&bound, p->charged))
        || shared_reads_has_arrow(e)) {
        *out = bound;
        return true;
    }
    if (derives_expr_mentions_free(e, p->shared))
        return derives_share_props(e, p->shared, p->c->name, out, error);
    *out = expr_clone(e);
    return true;
}

// Shares the instance's repeated computed prop and inject reads in its renamed view.
bool shared_reads_share_instance_props(const struct ast_component *c, struct ast_node_list *view,
                                       struct slice_set charged,
                                       struct ast_binding_ref_expr_pair_list derives, struct slice_set shared,
                                       struct ctx *ctx, struct syntax_error *error) {
    if (!shared.count)
        return true;
    struct shared_reads_place place = {c, {}, charged, {}, shared, derives};
    EACH (d, derives) {
        slice_expr_map_put(&place.derive_map, d->first->name, expr_clone(&d->second));
        if (derives_expr_mentions_free(&d->second, charged))
            slice_set_add(&place.readers, d->first->name);
    }
    EACH (name, charged)
        slice_set_add(&place.readers, *name);
    struct slice_set actions = {};
    EACH (a, c->actions)
        slice_set_add(&actions, a->name);
    EACH (p, c->props)
        if (shared_reads_is_action(p))
            slice_set_add(&actions, p->name);
    EACH (p, c->injects)
        if (shared_reads_is_action(p))
            slice_set_add(&actions, p->name);
    *view = ast_node_list_clone(*view);
    return shared_reads_share_view_props(view, shared_reads_place_expr, &place, actions, ctx, error);
}

bool shared_reads_computed(const struct expr *e) {
    while (e->kind == EXPR_TYPED)
        e = e->typed.value;
    return !(e->kind == EXPR_IDENT || e->kind == EXPR_NUMBER || e->kind == EXPR_STR || e->kind == EXPR_BOOL
             || e->kind == EXPR_NONE);
}

// The calls and derive names that `e` reads, in walk order.
struct shared_reads_reader_list shared_reads_reads(const struct expr *e) {
    struct shared_reads_reader_list out = {};
    EACH (x, expr_walk(e)) {
        if ((*x)->kind == EXPR_CALL)
            PUSH(&out, shared_reads_call((*x)->call.name));
        else if ((*x)->kind == EXPR_IDENT)
            PUSH(&out, shared_reads_derive((*x)->ident.name));
    }
    return out;
}

// The readers of the clock: `performanceNow`, and every function or derive that reads one,
// directly or through another. A name counts at its first declaration; functions come before derives.
struct shared_reads_reader_set shared_reads_clock_readers(const struct ast_file *file) {
    struct shared_reads_reader_set readers = {};
    shared_reads_reader_set_add(&readers, shared_reads_call(TEXT("performanceNow")));
    const struct ast_binding_list *derives = &file->components.at[0].derives;
    for (bool grew = true; grew;) {
        grew = false;
        for (uint32_t i = 0; i < file->fns.count; i++) {
            const struct fn_decl *f = &file->fns.at[i];
            struct shared_reads_reader reader = shared_reads_call(f->name);
            if (!shared_reads_reader_set_has(readers, reader) && shared_reads_first_fn(file, i)
                && shared_reads_reads_any(&f->body, readers)) {
                shared_reads_reader_set_add(&readers, reader);
                grew = true;
            }
        }
        for (uint32_t i = 0; i < derives->count; i++) {
            const struct ast_binding *d = &derives->at[i];
            struct shared_reads_reader reader = shared_reads_derive(d->name);
            if (!shared_reads_reader_set_has(readers, reader) && shared_reads_first_derive(derives, i)
                && shared_reads_reads_any(&d->expr, readers)) {
                shared_reads_reader_set_add(&readers, reader);
                grew = true;
            }
        }
    }
    return readers;
}

// A forwarded argument keeps its local bindings. Handlers retain their event-time
// reads, and an action reference keeps the shape its callee calls.
static bool shared_reads_share_view_props(struct ast_node_list *nodes,
                                          bool (*place)(void *context, const struct expr *, struct expr *out,
                                                        struct syntax_error *error),
                                          void *context, struct slice_set actions, struct ctx *ctx,
                                          struct syntax_error *error) {
    EACH (node, *nodes) {
        struct shared_reads_share state = {place, context, false, {}};
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            EACH (e, node->element.positional)
                *e = rename_map_positional(node->element.tag, e, shared_reads_share_expr, &state);
            EACH (attr, node->element.attrs) {
                if (!shared_reads_names_action(&attr->value, actions))
                    attr->value = rename_map_attr_value(attr, shared_reads_share_expr, &state);
            }
            break;
        case AST_NODE_WHEN:
            node->when.cond = shared_reads_share_expr(&state, &node->when.cond);
            break;
        case AST_NODE_EACH:
            node->each.list = shared_reads_share_expr(&state, &node->each.list);
            node->each.key = shared_reads_share_expr(&state, &node->each.key);
            break;
        case AST_NODE_MATCH:
            node->match.subject = shared_reads_share_expr(&state, &node->match.subject);
            break;
        case AST_NODE_MATCH_ARMS:
            node->match_arms.subject = shared_reads_share_expr(&state, &node->match_arms.subject);
            if (node->match_arms.outcome && node->match_arms.outcome->gate)
                *node->match_arms.outcome->gate =
                    shared_reads_share_expr(&state, node->match_arms.outcome->gate);
            break;
        case AST_NODE_LET:
            node->let.value = shared_reads_share_expr(&state, &node->let.value);
            break;
        case AST_NODE_WITH_STYLE:
            EACH (attr, node->with_style.attrs)
                attr->value = rename_map_attr_value(attr, shared_reads_share_expr, &state);
            break;
        case AST_NODE_SECTION:
            EACH (attr, node->section.attrs)
                attr->value = shared_reads_share_expr(&state, &attr->value);
            if (node->section.when.some)
                node->section.when.value = shared_reads_share_expr(&state, &node->section.when.value);
            break;
        case AST_NODE_USE: {
            const struct ast_component *callee = nullptr;
            const size_t *at = slice_size_map_get(ctx->component_index, node->use.name);
            if (at)
                callee = &ctx->file->components.at[*at];
            EACH (arg, node->use.args) {
                if (shared_reads_takes_value(callee, arg->name)
                    && !shared_reads_names_action(&arg->value, actions))
                    arg->value = shared_reads_share_expr(&state, &arg->value);
            }
            break;
        }
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
        if (state.refused) {
            *error = state.error;
            return false;
        }
        EACH (children, ast_node_child_lists_mut(node))
            if (!shared_reads_share_view_props(*children, place, context, actions, ctx, error))
                return false;
    }
    return true;
}
