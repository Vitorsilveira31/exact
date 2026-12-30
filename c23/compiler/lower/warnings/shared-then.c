// contract/lower/src/warnings/shared_then.rs
#include "../lower.h"

// The two mutations that an `if` tells apart, and the router's slot, as the predicates over the
// statements of an action read them.
struct shared_then_names {
    struct slice first, second;
    struct slice_option router;
};

static bool shared_then_asks(void *context, const struct stmt *s) {
    const struct shared_then_names *names = context;
    return s->kind == STMT_SEND
           && (slice_equal(s->send.target, names->first) || slice_equal(s->send.target, names->second));
}

static bool shared_then_clears(void *context, const struct stmt *s) {
    const struct shared_then_names *names = context;
    return s->kind == STMT_ASSIGN && slice_equal(s->assign.target, names->first);
}

static bool shared_then_leaves(void *context, const struct stmt *s) {
    const struct shared_then_names *names = context;
    if (s->kind != STMT_ASSIGN)
        return false;
    bool router = names->router.some && slice_equal(s->assign.target, names->router.value);
    return router || !slice_equal(shared_then_instance(s->assign.target), shared_then_instance(names->first));
}

// shared_then.rs:17-66
void shared_then_check(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_component *root = &checked->expanded.root;
    struct slice_option router = {};
    if (checked->file->routes.some)
        router = (struct slice_option){true, checked->file->routes.value.slot};
    struct u32_u32_u32_u32_tuple_set said = {};
    EACH (action, root->actions) {
        struct slice_set shared = {};
        EACH (m, root->mutations) {
            if (m->then.some && slice_equal(m->then.value.first, action->name))
                slice_set_add(&shared, m->name);
        }
        if (shared.count < 2)
            continue;
        EACH (branch, shared_then_branches(action->body)) {
            const struct expr *cond = branch->first;
            struct slice_option answered = shared_then_answer(root, cond);
            if (!answered.some || !slice_set_has(shared, answered.value))
                continue;
            struct slice first = answered.value, second = {};
            bool found = false;
            EACH (other, shared_then_branches(branch->third)) {
                struct slice_option later = shared_then_answer(root, other->first);
                if (later.some && !slice_equal(later.value, first) && slice_set_has(shared, later.value)) {
                    second = later.value;
                    found = true;
                    break;
                }
            }
            if (!found)
                continue;
            struct shared_then_names names = {first, second, router};
            bool skip = shared_then_any(action->body, shared_then_asks, &names);
            EACH (other, root->actions)
                skip = skip || shared_then_any(other->body, shared_then_clears, &names);
            skip = skip || shared_then_any(branch->second, shared_then_leaves, &names);
            struct syntax_span span = expr_span(cond);
            if (skip
                || !u32_u32_u32_u32_tuple_set_add(
                    &said, (struct u32_u32_u32_u32_tuple){span.source_id, span.line, span.col, span.end_col}))
                continue;
            struct slice name = launch_authored(action->name);
            struct slice shown_first = launch_authored(first), shown_second = launch_authored(second);
            PUSH(out, ((struct lower_error){
                          .id = TEXT("lower-shared-then"),
                          .message = format(
                              "`{}` runs after an answer to `{}` and after one to `{}`, and each keeps its "
                              "last answer. Once this is true for `{}`, a later answer to `{}` takes this "
                              "branch too. Write an action for each after `then`, and put what they share "
                              "in a third action that both call",
                              name, shown_first, shown_second, shown_first, shown_second),
                          .span = span,
                      }));
        }
    }
}

// Each `if` that every run of `body` reaches with the ones in its `elif`s, and what follows
// when the condition is false.
// shared_then.rs:70-90
struct expr_ref_stmt_list_stmt_list_triple_list shared_then_branches(struct stmt_list body) {
    struct expr_ref_stmt_list_stmt_list_triple_list found = {};
    EACH (s, body) {
        if (s->kind == STMT_CALL) {
            EXTEND(&found, shared_then_branches(s->call.body));
        } else if (s->kind == STMT_IF) {
            PUSH(&found, {&s->if_.cond, s->if_.then, s->if_.otherwise});
            if (s->if_.otherwise.count == 1 && s->if_.otherwise.at[0].kind == STMT_IF)
                EXTEND(&found, shared_then_branches(s->if_.otherwise));
        }
    }
    return found;
}

// The one mutation whose answer decides `cond`, also through derives. `pending(m)` and
// `failed(m)` change with each send.
// shared_then.rs:94-115
struct slice_option shared_then_answer(const struct ast_component *root, const struct expr *cond) {
    struct expr_ref_list reach = {};
    PUSH(&reach, cond);
    struct slice_set read = {};
    while (reach.count) {
        const struct expr *e = *POP(&reach);
        struct expr_ref_list walked = expr_walk(e);
        EACH (w, walked) {
            if ((*w)->kind == EXPR_CALL
                && slice_in((*w)->call.name, "pending", "failed", "failure", "current", "performanceNow"))
                return (struct slice_option){};
        }
        struct slice_set bound = {}, idents = {};
        routes_collect_expr_idents(e, &bound, &idents);
        EACH (name, idents) {
            const struct ast_binding *derive = nullptr;
            EACH (d, root->derives) {
                if (slice_equal(d->name, *name)) {
                    derive = d;
                    break;
                }
            }
            if (derive)
                PUSH(&reach, &derive->expr);
            else
                slice_set_add(&read, *name);
        }
    }
    if (read.count != 1)
        return (struct slice_option){};
    EACH (decl, root->mutations) {
        if (slice_equal(decl->name, read.at[0]))
            return (struct slice_option){true, decl->name};
    }
    return (struct slice_option){};
}

// What expansion adds to the names of one use of a component.
// shared_then.rs:118-120
struct slice shared_then_instance(struct slice name) {
    uint32_t at = slice_find(name, TEXT("#"), 0);
    return at == NONE ? (struct slice){} : slice_from(name, at);
}

// The statements visited by `shared_then_any`, and whether one of them is `is`.
struct shared_then_scan {
    bool (*is)(void *context, const struct stmt *);
    void *context;
    bool found;
};

static void shared_then_scan_one(void *context, const struct stmt *s, struct slice_list) {
    struct shared_then_scan *scan = context;
    scan->found = scan->found || scan->is(scan->context, s);
}

static void shared_then_no_locals(void *, const struct stmt *, struct slice_list) {}

// shared_then.rs:122-132
bool shared_then_any(struct stmt_list body, bool (*is)(void *context, const struct stmt *), void *context) {
    struct shared_then_scan scan = {is, context, false};
    struct slice_list locals = {};
    clock_visit_statements_unit(body, &locals, shared_then_no_locals, nullptr, shared_then_scan_one, &scan);
    return scan.found;
}
