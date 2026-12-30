// contract/analyze/src/gates.rs
#include "analyze.h"

// The names read from `roots` through the dependencies, the roots included.
static struct slice_set gates_inputs(struct slice_slice_set_map dependencies, struct slice_set roots) {
    struct slice_set pending = {};
    EXTEND(&pending, roots);
    struct slice_set read = {};
    while (pending.count) {
        struct slice name = *POP(&pending);
        if (slice_set_has(read, name))
            continue;
        struct slice_set *more = slice_slice_set_map_get(dependencies, name);
        if (more)
            EXTEND(&pending, *more);
        slice_set_add(&read, name);
    }
    return read;
}

static void gates_add_idents(const struct expr *e, struct slice_set *idents) {
    struct slice_set bound = {};
    routes_collect_expr_idents(e, &bound, idents);
}

static struct slice_set gates_trigger(const struct task *t, struct slice_slice_set_map dependencies) {
    struct slice_set idents = {};
    if (t->gate.some)
        gates_add_idents(&t->gate.value, &idents);
    if (t->key.some)
        gates_add_idents(&t->key.value, &idents);
    return gates_inputs(dependencies, idents);
}

static const struct ast_action *gates_action(const struct ast_component *c, struct slice name) {
    EACH (a, c->actions)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

static const struct mutation_decl *gates_mutation(const struct ast_component *c, struct slice name) {
    EACH (m, c->mutations)
        if (slice_equal(m->name, name))
            return m;
    return nullptr;
}

static const struct ast_binding *gates_derive(const struct ast_component *c, struct slice name) {
    EACH (d, c->derives)
        if (slice_equal(d->name, name))
            return d;
    return nullptr;
}

// Adds the names a body writes to `out`, and the mutations it sends to `sends` and `out`.
static void gates_effects(struct stmt_list body, struct slice_set *out, struct slice_set *sends) {
    struct stmt_ref_list stmts = gates_statements(body);
    EACH (s, stmts) {
        const struct stmt *st = *s;
        switch (st->kind) {
        case STMT_SEND:
            slice_set_add(sends, st->send.target);
            slice_set_add(out, st->send.target);
            break;
        case STMT_ASSIGN:
            slice_set_add(out, st->assign.target);
            break;
        case STMT_REFRESH:
            slice_set_add(out, st->refresh.target);
            break;
        case STMT_MORE:
            slice_set_add(out, st->more.target);
            break;
        case STMT_RETRY:
            slice_set_add(out, st->retry.target);
            break;
        default:
            break;
        }
    }
}

// The names a task's change action can write, with those that the mutations it sends refresh or
// continue with, followed to a fixed point.
static struct slice_set gates_written(const struct task *t, const struct ast_component *c) {
    struct slice_set out = {};
    struct slice_set sends = {};
    const struct ast_action *action = gates_action(c, t->timer.second);
    if (action)
        gates_effects(action->body, &out, &sends);
    struct slice_set seen = {};
    while (true) {
        size_t before = seen.count;
        EACH (m, c->mutations) {
            if (!slice_set_has(sends, m->name) || !slice_set_add(&seen, m->name))
                continue;
            EACH (r, m->refreshes)
                slice_set_add(&out, r->first);
            EACH (cont, mutation_decl_continuations(m)) {
                const struct ast_action *a = gates_action(c, (*cont)->first);
                if (a)
                    gates_effects(a->body, &out, &sends);
            }
        }
        if (seen.count == before)
            break;
    }
    return out;
}

static bool gates_assigns(struct stmt_ref_list body, struct slice name) {
    EACH (s, body)
        if ((*s)->kind == STMT_ASSIGN && slice_equal((*s)->assign.target, name))
            return true;
    return false;
}

static bool gates_writes_input(struct slice target, struct slice_set read, const struct ast_component *c) {
    return slice_set_has(read, target) && !gates_mutation(c, target);
}

// Whether a statement of the action writes an input of the trigger, which decides whether the
// task runs again.
static bool gates_decides(struct stmt_ref_list body, struct slice_set read, const struct ast_component *c) {
    EACH (s, body) {
        const struct stmt *st = *s;
        switch (st->kind) {
        case STMT_ASSIGN:
            if (gates_writes_input(st->assign.target, read, c))
                return true;
            break;
        case STMT_REFRESH:
            if (gates_writes_input(st->refresh.target, read, c))
                return true;
            break;
        case STMT_RETRY:
            if (gates_writes_input(st->retry.target, read, c))
                return true;
            break;
        case STMT_SEND: {
            const struct mutation_decl *m = gates_mutation(c, st->send.target);
            if (m) {
                EACH (r, m->refreshes)
                    if (slice_set_has(read, r->first))
                        return true;
            }
            break;
        }
        default:
            break;
        }
    }
    return false;
}

static const struct slice_syntax_span_pair *gates_waited(struct slice_syntax_span_pair_list refreshes,
                                                         struct slice_set waits) {
    EACH (r, refreshes)
        if (slice_set_has(waits, r->first))
            return r;
    return nullptr;
}

static bool gates_any_clock(struct expr_list exprs, const struct ast_component *c, struct fn_decl_list fns,
                            struct slice_slice_pair_set *seen, struct slice_set bound) {
    EACH (e, exprs)
        if (gates_clock(e, c, fns, seen, bound).some)
            return true;
    return false;
}

static bool gates_intersects(struct slice_set written, struct slice_set read) {
    EACH (name, written)
        if (slice_set_has(read, *name))
            return true;
    return false;
}

static bool gates_is_status(struct slice name) {
    return slice_in(name, "pending", "failed", "failure", "current") || pages_page_status(name).some;
}

// The names whose status a status call or an outcome `match` in `e` reads.
static void gates_status_reads(const struct expr *e, struct slice_set *out) {
    EACH (node, expr_walk(e)) {
        const struct expr *x = *node;
        if (x->kind == EXPR_CALL && gates_is_status(x->call.name)) {
            if (x->call.args.count && x->call.args.at[0].kind == EXPR_IDENT)
                slice_set_add(out, x->call.args.at[0].ident.name);
        } else if (x->kind == EXPR_ENUM_MATCH && x->enum_match.outcome) {
            slice_set_add(out, x->enum_match.outcome->name);
        }
    }
}

// The statements of a body and of every block and call in it, without the blocks themselves.
static void gates_collect(struct stmt_list body, struct stmt_ref_list *out) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_IF:
            gates_collect(s->if_.then, out);
            gates_collect(s->if_.otherwise, out);
            break;
        case STMT_MATCH:
            gates_collect(s->match.some.second, out);
            gates_collect(s->match.none, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms)
                gates_collect(arm->body, out);
            break;
        case STMT_CALL:
            gates_collect(s->call.body, out);
            break;
        default:
            PUSH(out, s);
            break;
        }
    }
}

// gates.rs:157-362
struct analyze_error_list gates_reactive_cycles(const struct ast_component *c, struct task_list framed,
                                                struct fn_decl_list fns) {
    struct task_list all = {};
    EXTEND(&all, c->tasks);
    EXTEND(&all, framed);
    struct task_list tasks = {};
    EACH (t, all)
        if (t->kind == TASK_KIND_CHANGE)
            PUSH(&tasks, *t);
    // Setting one of these cancels its pending send, which asks for its resources again.
    struct mutation_decl_list cancellable = {};
    EACH (m, c->mutations)
        if (m->mode == AST_MUTATION_MODE_NEWEST && m->refreshes.count)
            PUSH(&cancellable, *m);
    bool any_pages = false;
    EACH (r, c->resources)
        any_pages |= r->pages.some;
    if (!tasks.count && !cancellable.count && !any_pages)
        return (struct analyze_error_list){};

    struct slice_slice_set_map dependencies = {};
    EACH (d, c->derives) {
        struct slice_set idents = {};
        gates_add_idents(&d->expr, &idents);
        slice_slice_set_map_put(&dependencies, d->name, idents);
    }
    EACH (r, c->resources)
        slice_slice_set_map_put(&dependencies, r->name, resource_decl_request_reads(r));

    struct analyze_error_list errors = {};
    EACH (r, c->resources) {
        if (!r->pages.some)
            continue;
        const struct resource_pages *pages = &r->pages.value;
        struct slice_set own = *slice_slice_set_map_get(dependencies, r->name);
        if (slice_set_has(gates_inputs(dependencies, own), r->name))
            PUSH(&errors, ((struct analyze_error){
                              TEXT("analyze-resource-pages-cycle"),
                              format("`{}` reads its own result or status. Base the request and gate on "
                                     "independent inputs and use the reply parameter in `next`.",
                                     gates_shown(r->name)),
                              pages->span}));
        struct slice_slice_pair_set seen = {};
        struct slice_set request = {};
        slice_set_add(&request, pages->cursor);
        struct slice_set next = {};
        slice_set_add(&next, pages->page);
        if (pages->prev.some)
            slice_set_add(&next, pages->prev.value);
        if (gates_any_clock(r->args, c, fns, &seen, request)
            || (r->gate.some && gates_clock(&r->gate.value, c, fns, &seen, (struct slice_set){}).some)
            || gates_clock(&pages->next, c, fns, &seen, next).some)
            PUSH(&errors,
                 ((struct analyze_error){
                     TEXT("analyze-resource-pages-clock"),
                     format("the query for `{}` reads `performanceNow()`. Sample the clock into state "
                            "in an action so the query stays stable between pages.",
                            gates_shown(r->name)),
                     pages->span}));
    }

    struct slice_set_list reads = {};
    EACH (t, tasks)
        PUSH(&reads, gates_trigger(t, dependencies));
    struct slice_set_list writes = {};
    EACH (t, tasks)
        PUSH(&writes, gates_written(t, c));
    struct size_list_list edges = {};
    EACH (written, writes) {
        struct size_list targets = {};
        for (uint32_t i = 0; i < reads.count; i++)
            if (gates_intersects(*written, reads.at[i]))
                PUSH(&targets, i);
        PUSH(&edges, targets);
    }
    for (size_t start = 0; start < tasks.count; start++) {
        struct size_list pending = {};
        EXTEND(&pending, edges.at[start]);
        struct size_set visited = {};
        while (pending.count) {
            size_t i = *POP(&pending);
            if (i == start) {
                PUSH(&errors,
                     ((struct analyze_error){
                         TEXT("analyze-change-cycle"),
                         format("`task {}` can change its own gate or key through its action or another "
                                "change task. Use a derive for pure values; a change action must not "
                                "write or refresh an input of its trigger",
                                tasks.at[start].name),
                         tasks.at[start].span}));
                break;
            }
            if (size_set_add(&visited, i))
                EXTEND(&pending, edges.at[i]);
        }
    }
    if (!cancellable.count)
        return errors;

    struct slice_set sent = {};
    EACH (a, c->actions) {
        struct stmt_ref_list stmts = gates_statements(a->body);
        EACH (s, stmts)
            if ((*s)->kind == STMT_SEND)
                slice_set_add(&sent, (*s)->send.target);
    }
    // A task that waits for a resource and cancels a send that refreshes it would run once more when
    // the resource answers. A task that asks for the resource itself is a poll, and one that writes
    // another input of its trigger decides by that whether it runs again.
    EACH (t, all) {
        bool once = t->kind == TASK_KIND_CHANGE || t->kind == TASK_KIND_AFTER;
        const struct ast_action *action = gates_action(c, t->timer.second);
        if (!once || !action)
            continue;
        struct slice_set read = gates_trigger(t, dependencies);
        struct stmt_ref_list body = gates_statements(action->body);
        if (gates_decides(body, read, c))
            continue;
        struct slice_set waits = gates_statuses(t, read, c);
        const struct mutation_decl *hit = nullptr;
        const struct slice_syntax_span_pair *resource = nullptr;
        EACH (m, cancellable) {
            if (!slice_set_has(sent, m->name) || !gates_assigns(body, m->name))
                continue;
            struct slice_bool_pair_bool_map known = {};
            if (t->gate.some && gates_settled(&t->gate.value, true, m->name, c, &known))
                continue;
            resource = gates_waited(m->refreshes, waits);
            if (resource) {
                hit = m;
                break;
            }
        }
        if (hit) {
            struct slice mutation = gates_shown(hit->name);
            struct slice refreshed = gates_shown(resource->first);
            PUSH(&errors, ((struct analyze_error){
                              TEXT("analyze-change-cycle"),
                              format("`task {}` can start itself again: setting `{}` can ask for `{}` again, "
                                     "and its gate or key reads the status of `{}`. Read the value of `{}` "
                                     "there instead",
                                     t->name, mutation, refreshed, refreshed, refreshed),
                              t->span}));
        }
    }
    return errors;
}

// gates.rs:366-395
struct slice_set gates_statuses(const struct task *t, struct slice_set read, const struct ast_component *c) {
    struct slice_set out = {};
    if (t->gate.some)
        gates_status_reads(&t->gate.value, &out);
    if (t->key.some)
        gates_status_reads(&t->key.value, &out);
    EACH (d, c->derives)
        if (slice_set_has(read, d->name))
            gates_status_reads(&d->expr, &out);
    EACH (r, c->resources) {
        if (!slice_set_has(read, r->name))
            continue;
        EACH (arg, r->args)
            gates_status_reads(arg, &out);
        if (r->gate.some)
            gates_status_reads(&r->gate.value, &out);
        if (r->each.some) {
            gates_status_reads(&r->each.value.list, &out);
            if (r->each.value.key.some)
                gates_status_reads(&r->each.value.key.value, &out);
        }
        if (r->pages.some)
            gates_status_reads(&r->pages.value.next, &out);
    }
    return out;
}

// gates.rs:399-434
bool gates_settled(const struct expr *gate, bool open, struct slice mutation, const struct ast_component *c,
                   struct slice_bool_pair_bool_map *known) {
    switch (gate->kind) {
    case EXPR_BINARY: {
        if (gate->binary.op != BIN_OP_AND && gate->binary.op != BIN_OP_OR)
            return false;
        bool a = gates_settled(gate->binary.left, open, mutation, c, known);
        bool b = gates_settled(gate->binary.right, open, mutation, c, known);
        if ((gate->binary.op == BIN_OP_AND) == open)
            return a || b;
        return a && b;
    }
    case EXPR_UNARY:
        return gate->unary.op == UN_OP_NOT && gates_settled(gate->unary.operand, !open, mutation, c, known);
    // A new send clears the failure of the last one.
    case EXPR_CALL:
        if (!slice_is(gate->call.name, open ? "failed" : "pending"))
            return false;
        return gate->call.args.count == 1 && gate->call.args.at[0].kind == EXPR_IDENT
               && slice_equal(gate->call.args.at[0].ident.name, mutation);
    case EXPR_IDENT: {
        struct slice_bool_pair key = {gate->ident.name, open};
        bool *answered = slice_bool_pair_bool_map_get(*known, key);
        if (answered)
            return *answered;
        slice_bool_pair_bool_map_put(known, key, false);
        const struct ast_binding *derive = gates_derive(c, gate->ident.name);
        bool answer = derive && gates_settled(&derive->expr, open, mutation, c, known);
        slice_bool_pair_bool_map_put(known, key, answer);
        return answer;
    }
    default:
        return false;
    }
}

// gates.rs:437-455
struct stmt_ref_list gates_statements(struct stmt_list body) {
    struct stmt_ref_list out = {};
    gates_collect(body, &out);
    return out;
}
