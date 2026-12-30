// contract/analyze/src/gates.rs
#include "analyze.h"

static struct slice_option gates_clock_path(const struct expr *e, const struct ast_component *c,
                                            struct fn_decl_list fns);
static void gates_check_task(const struct task *t, const struct ast_component *c, struct fn_decl_list fns,
                             struct analyze_error_list *errors);
static void gates_check_play(const struct sequence *q, struct slice what, const struct expr *e,
                             const struct ast_component *c, struct fn_decl_list fns,
                             struct analyze_error_list *errors);
static const struct fn_decl *gates_find_fn(struct fn_decl_list fns, struct slice name);

// gates.rs:13-83
struct analyze_error_list gates_check(const struct expanded *expanded, struct fn_decl_list fns) {
    const struct ast_component *c = &expanded->root;
    struct analyze_error_list errors = gates_reactive_cycles(c, expanded->framed_tasks, fns);
    EACH (t, c->tasks)
        gates_check_task(t, c, fns, &errors);
    EACH (t, expanded->framed_tasks)
        gates_check_task(t, c, fns, &errors);
    // @ref LLP 1125 D2 — a sequence's gate and key as a task's; its `play`
    // arguments are re-read after every commit, not as the clock moves, so
    // one that reads the clock would change at commits only.
    EACH (q, c->sequences) {
        gates_check_play(q, TEXT("gate"), q->gate.some ? &q->gate.value : nullptr, c, fns, &errors);
        gates_check_play(q, TEXT("key"), q->key.some ? &q->key.value : nullptr, c, fns, &errors);
        gates_check_play(q, TEXT("tracks"), &q->tracks, c, fns, &errors);
        EACH (option, q->options)
            gates_check_play(q, option->first, &option->second, c, fns, &errors);
    }
    return errors;
}

static void gates_check_task(const struct task *t, const struct ast_component *c, struct fn_decl_list fns,
                             struct analyze_error_list *errors) {
    bool every = t->kind == TASK_KIND_EVERY;
    struct slice word = every ? TEXT("every") : TEXT("after");
    bool timed = t->kind == TASK_KIND_AFTER || every;
    const struct expr *parts[] = {
        t->gate.some ? &t->gate.value : nullptr,
        t->key.some ? &t->key.value : nullptr,
        timed ? &t->timer.first : nullptr,
    };
    for (uint32_t i = 0; i < 3; i++) {
        const struct expr *e = parts[i];
        if (!e)
            continue;
        struct slice_option through = gates_clock_path(e, c, fns);
        if (!through.some)
            continue;
        if (i == 2) {
            struct slice example = every ? TEXT("intervalMs") : TEXT("backoffMs");
            PUSH(errors,
                 {TEXT("analyze-task-delay-clock"),
                  format(
                      "`task {}`'s computed `{}` delay reads `performanceNow()`{}. Use a duration from state "
                      "such as `{}({}, …)`. The timer measures from the commit that arms it.",
                      t->name, word, through.value, word, example),
                  expr_span(e),
                  {}});
        } else {
            const char *what = i == 0 ? "gate" : "key";
            PUSH(
                errors,
                {TEXT("analyze-task-gate-clock"),
                 format("`task {}`'s {} reads `performanceNow()`{}. A gate is read at commits, not as the "
                        "clock moves, so an `after` gated on `performanceNow()` cannot be dropped before it "
                        "fires, and an `every` stops up to an interval late. Gate on state (`toast != \"\"`) "
                        "and let `after(5000, …)` measure the time",
                        t->name, what, through.value),
                 expr_span(e),
                 {}});
        }
    }
}

static void gates_check_play(const struct sequence *q, struct slice what, const struct expr *e,
                             const struct ast_component *c, struct fn_decl_list fns,
                             struct analyze_error_list *errors) {
    if (!e)
        return;
    struct slice_option through = gates_clock_path(e, c, fns);
    if (!through.some)
        return;
    if (slice_in(what, "gate", "key")) {
        PUSH(errors,
             {TEXT("analyze-task-gate-clock"),
              format("`sequence {}`'s {} reads `performanceNow()`{}. A gate is read at commits, not as the "
                     "clock moves; gate on state (`playing`)",
                     q->name, what, through.value),
              expr_span(e),
              {}});
    } else {
        PUSH(
            errors,
            {TEXT("analyze-sequence-clock"),
             format("`sequence {}`'s `{}` reads `performanceNow()`{}. `play`'s arguments are re-read at "
                    "commits, not as the clock moves; the runner times each step from the beat, so say where "
                    "in the pattern a step falls (`beat=`), not when",
                    q->name, what, through.value),
             expr_span(e),
             {}});
    }
}

// gates.rs:85-93
static struct slice_option gates_clock_path(const struct expr *e, const struct ast_component *c,
                                            struct fn_decl_list fns) {
    struct slice_slice_pair_set seen = {};
    struct through_option through = gates_clock(e, c, fns, &seen, (struct slice_set){});
    if (!through.some)
        return (struct slice_option){};
    if (through.value.kind == THROUGH_DERIVE)
        return (struct slice_option){true, format(" through `{}`", through.value.derive)};
    if (through.value.kind == THROUGH_FN)
        return (struct slice_option){true, format(" through `fn {}`", through.value.fn)};
    return (struct slice_option){true, TEXT("")};
}

static const struct fn_decl *gates_find_fn(struct fn_decl_list fns, struct slice name) {
    EACH (f, fns)
        if (slice_equal(f->name, name))
            return f;
    return nullptr;
}

// gates.rs:103-148
struct through_option gates_clock(const struct expr *e, const struct ast_component *c,
                                  struct fn_decl_list fns, struct slice_slice_pair_set *seen,
                                  struct slice_set bound) {
    if (e->kind == EXPR_CALL) {
        if (slice_is(e->call.name, "performanceNow") && e->call.args.count == 0
            && !gates_find_fn(fns, TEXT("performanceNow")))
            return (struct through_option){true, {.kind = THROUGH_DIRECT}};
        const struct fn_decl *f = gates_find_fn(fns, e->call.name);
        if (f && slice_slice_pair_set_add(seen, (struct slice_slice_pair){TEXT("fn"), f->name})) {
            struct slice_set locals = {};
            EACH (p, f->params)
                slice_set_add(&locals, p->name);
            if (gates_clock(&f->body, c, fns, seen, locals).some)
                return (struct through_option){true, {.kind = THROUGH_FN, .fn = gates_shown(e->call.name)}};
        }
        EACH (a, e->call.args) {
            struct through_option found = gates_clock(a, c, fns, seen, bound);
            if (found.some)
                return found;
        }
        return (struct through_option){};
    }
    if (e->kind == EXPR_IDENT && !slice_set_has(bound, e->ident.name)) {
        if (slice_slice_pair_set_add(seen, (struct slice_slice_pair){TEXT("derive"), e->ident.name})) {
            EACH (d, c->derives) {
                if (!slice_equal(d->name, e->ident.name))
                    continue;
                // A derive's inputs belong to its declaration, not the caller's locals.
                if (gates_clock(&d->expr, c, fns, seen, (struct slice_set){}).some)
                    return (struct through_option){
                        true, {.kind = THROUGH_DERIVE, .derive = gates_shown(e->ident.name)}};
                break;
            }
        }
        return (struct through_option){};
    }
    EACH (op, expr_scoped_operands(e)) {
        struct through_option found;
        if (op->second.names.count == 0 && !op->second.index.some) {
            found = gates_clock(op->first, c, fns, seen, bound);
        } else {
            struct slice_set locals = slice_set_clone(bound);
            EACH (name, op->second.names)
                slice_set_add(&locals, *name);
            if (op->second.index.some)
                slice_set_add(&locals, op->second.index.value);
            found = gates_clock(op->first, c, fns, seen, locals);
        }
        if (found.some)
            return found;
    }
    return (struct through_option){};
}

// gates.rs:151-153
struct slice gates_shown(struct slice name) {
    return calls_shown(name);
}
