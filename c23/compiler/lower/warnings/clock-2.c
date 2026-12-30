// contract/lower/src/warnings/clock.rs
#include "../lower.h"

enum : uint8_t { TIME = 1 };

LIST(clock_kinds_list, struct u8_list);

static void clock_collect_action_call_args(struct ast_node_list nodes,
                                           struct slice_ast_node_ref_pair_list *scope,
                                           struct slice_clock_call_list_map *out);
static void clock_visit_clock_entries(
    const struct clock *clock, struct ast_action_ref_clock_call_list_pair_list entries,
    void (*visit)(void *context, const struct stmt *, struct slice_u8_pair_list), void *context);
static void clock_visit_send_argument(const struct ast_file *file, const struct expr *arg,
                                      void (*visit)(void *context, const struct expr *), void *context);

// Whether `kinds` is new to `seen`, which then holds it.
static bool clock_kinds_add(struct clock_kinds_list *seen, struct u8_list kinds) {
    EACH (old, *seen) {
        if (u8_list_equal(*old, kinds))
            return false;
    }
    PUSH(seen, kinds);
    return true;
}

// clock.rs:270-304
static void clock_collect_action_call_args(struct ast_node_list nodes,
                                           struct slice_ast_node_ref_pair_list *scope,
                                           struct slice_clock_call_list_map *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            EACH (attr, node->element.attrs) {
                if (!payload_is_handler(attr->name, &attr->value))
                    continue;
                const struct expr *action = syntax_switched_handler(attr->name, &attr->value).first;
                struct slice name = {};
                struct expr_list args = {};
                if (action->kind == EXPR_IDENT) {
                    name = action->ident.name;
                } else if (action->kind == EXPR_CALL) {
                    name = action->call.name;
                    args = action->call.args;
                } else {
                    continue;
                }
                struct slice_ast_node_ref_pair_list call_scope = {};
                if (args.count)
                    call_scope = slice_ast_node_ref_pair_list_clone(*scope);
                struct clock_call_list *calls = slice_clock_call_list_map_entry(out, name, nullptr);
                PUSH(calls, ((struct clock_call){args, call_scope}));
            }
        }
        EACH (child, ast_node_scoped_child_lists(node)) {
            uint32_t parent = scope->count;
            EACH (name, child->second.names)
                PUSH(scope, ((struct slice_ast_node_ref_pair){*name, node}));
            if (child->second.index.some)
                PUSH(scope, ((struct slice_ast_node_ref_pair){child->second.index.value, node}));
            clock_collect_action_call_args(child->first, scope, out);
            scope->count = parent;
        }
    }
}

// clock.rs:306-327
static void clock_visit_clock_entries(
    const struct clock *clock, struct ast_action_ref_clock_call_list_pair_list entries,
    void (*visit)(void *context, const struct stmt *, struct slice_u8_pair_list), void *context) {
    EACH (entry, entries) {
        const struct ast_action *action = entry->first;
        struct clock_kinds_list seen = {};
        EACH (binding, entry->second) {
            struct u8_list kinds = clock_call_argument_kinds(binding, clock, action->params.count);
            if (entry->second.count > 1 && !clock_kinds_add(&seen, u8_list_clone(kinds)))
                continue;
            struct slice_u8_pair_list locals = {};
            for (uint32_t i = 0; i < action->params.count && i < kinds.count; i++)
                PUSH(&locals, ((struct slice_u8_pair){action->params.at[i].name, kinds.at[i]}));
            clock_visit_clock_statements(clock, action->body, &locals, visit, context);
        }
    }
}

// clock.rs:329-346
static void clock_visit_send_argument(const struct ast_file *file, const struct expr *arg,
                                      void (*visit)(void *context, const struct expr *), void *context) {
    const struct expr *inner = arg->kind == EXPR_SOME ? arg->some.value : arg;
    if (inner->kind == EXPR_CALL && shape_types_is_module_call(file, inner->call.name)) {
        EACH (field, inner->call.args) {
            const struct expr *value = field->kind == EXPR_NAMED_ARG ? field->named_arg.value : field;
            clock_visit_send_argument(file, value, visit, context);
        }
        return;
    }
    visit(context, arg);
}

// The sets that `clock_performance_now` collects over the bodies of the actions.
struct performance_now_sets {
    struct slice_set targets;
    struct slice_set selfish;
    struct slice_set inlined;
};

// The names that one round grows, and the clock that reads them.
struct performance_now_round {
    struct slice_u8_map *names;
    const struct clock *clock;
};

// The `send` arguments found so far, with the source each goes to.
struct performance_now_scan {
    const struct clock *clock;
    const struct ast_file *file;
    struct syntax_span_slice_pair_list hits;
};

// One argument of a `send`, with the locals in scope where it is sent.
struct performance_now_argument {
    struct performance_now_scan *scan;
    struct slice source;
    struct slice_u8_pair_list locals;
};

static void performance_now_collect(void *context, const struct stmt *stmt, struct slice_u8_pair_list) {
    struct performance_now_sets *sets = context;
    if (stmt->kind == STMT_ASSIGN) {
        slice_set_add(&sets->targets, stmt->assign.target);
        struct slice_list read = {};
        screens_idents(&stmt->assign.expr, &read);
        if (slice_list_has(read, stmt->assign.target))
            slice_set_add(&sets->selfish, stmt->assign.target);
    } else if (stmt->kind == STMT_CALL) {
        slice_set_add(&sets->inlined, stmt->call.action);
    }
}

static void performance_now_assign(void *context, const struct stmt *stmt, struct slice_u8_pair_list locals) {
    const struct performance_now_round *round = context;
    if (stmt->kind == STMT_ASSIGN) {
        uint8_t kinds = clock_kinds(round->clock, &stmt->assign.expr, locals, 4);
        *slice_u8_map_entry(round->names, stmt->assign.target, nullptr) |= kinds;
    }
}

static void performance_now_mark(void *context, const struct expr *value) {
    struct performance_now_argument *argument = context;
    if (clock_mark(argument->scan->clock, value, argument->locals, 4))
        PUSH(&argument->scan->hits, ((struct syntax_span_slice_pair){expr_span(value), argument->source}));
}

static void performance_now_send(void *context, const struct stmt *stmt, struct slice_u8_pair_list locals) {
    struct performance_now_scan *scan = context;
    if (stmt->kind != STMT_SEND)
        return;
    EACH (arg, stmt->send.args) {
        struct performance_now_argument argument = {scan, stmt->send.source, locals};
        clock_visit_send_argument(scan->file, arg, performance_now_mark, &argument);
    }
}

// A handler of the host calls its action with no arguments.
static void clock_add_site(struct slice_clock_call_list_map *sites, struct slice name) {
    struct clock_call_list *calls = slice_clock_call_list_map_entry(sites, name, nullptr);
    PUSH(calls, ((struct clock_call){}));
}

// clock.rs:356-503
void clock_performance_now(const struct ast_component *root, const struct ast_file *file,
                           struct lower_error_list *out) {
    if (!root->persist.count && !root->mutations.count)
        return;
    const struct slice id = TEXT("type-performance-now-persisted");
    // Stable ranking keeps earlier findings at the same priority. Later passes
    // can only reduce the room available for a clock warning.
    if (out->count >= WARNINGS_MAX_WARNINGS) {
        uint8_t rank = warning_rank_rank(id, TEXT(""));
        uint32_t ranked = 0;
        EACH (w, *out) {
            if (warning_rank_rank(w->id, w->message) <= rank && ++ranked == WARNINGS_MAX_WARNINGS)
                return;
        }
    }
    // Every state and derive starts unresolved (no kinds), so what reads one
    // waits for it: a derive of the origin read before it resolves gives
    // nothing, not a guess it keeps.
    struct clock clock = {file->fns, {}};
    EACH (b, root->states)
        slice_u8_map_put(&clock.names, b->name, 0);
    EACH (b, root->derives)
        slice_u8_map_put(&clock.names, b->name, 0);
    // What each grows to, round by round, from what is assigned to it, until
    // nothing more is added: every step is monotone (`arith`), so the rounds
    // end, at most five kinds a name. An assigned state's initial number is
    // its placeholder (`state start = 0`), only a reading there counting,
    // unless an assignment computes the state from itself, whose first run
    // reads that number; one never assigned is its initial value.
    struct performance_now_sets sets = {};
    EACH (action, root->actions) {
        struct slice_u8_pair_list no_locals = {};
        clock_visit_clock_statements(&clock, action->body, &no_locals, performance_now_collect, &sets);
    }

    struct slice_clock_call_list_map sites = {};
    struct slice_ast_node_ref_pair_list view_scope = {};
    clock_collect_action_call_args(root->view, &view_scope, &sites);
    EACH (tool, root->tools)
        clock_add_site(&sites, tool->action.first);
    EACH (module, file->modules) {
        if (module->handler.some)
            clock_add_site(&sites, module->handler.value);
    }
    // A statement call already contains its callee's body and parameter bindings.
    // Check a separate body for each external binding, keeping its arguments together.
    struct clock_call unbound_call = {};
    struct clock_call_list unbound = {&unbound_call, 1, 1};
    struct ast_action_ref_clock_call_list_pair_list entries = {};
    EACH (action, root->actions) {
        struct clock_call_list bindings = unbound;
        if (action->params.count) {
            const struct clock_call_list *sited = slice_clock_call_list_map_get(sites, action->name);
            if (sited)
                bindings = *sited;
            else if (slice_set_has(sets.inlined, action->name))
                continue;
        }
        PUSH(&entries, ((struct ast_action_ref_clock_call_list_pair){action, bindings}));
    }

    size_t rounds = (clock.names.count + 1) * CLOCK_ALL.count;
    for (size_t pass = 0; pass < rounds; pass++) {
        struct slice_u8_map names = slice_u8_map_clone(clock.names);
        EACH (s, root->states) {
            bool placeholder = slice_set_has(sets.targets, s->name) && !slice_set_has(sets.selfish, s->name);
            uint8_t kept = placeholder ? TIME : (uint8_t)~0;
            uint8_t kinds = clock_kinds(&clock, &s->expr, (struct slice_u8_pair_list){}, 4);
            *slice_u8_map_entry(&names, s->name, nullptr) |= kinds & kept;
        }
        EACH (d, root->derives) {
            uint8_t kinds = clock_kinds(&clock, &d->expr, (struct slice_u8_pair_list){}, 4);
            *slice_u8_map_entry(&names, d->name, nullptr) |= kinds;
        }
        struct performance_now_round round = {&names, &clock};
        clock_visit_clock_entries(&clock, entries, performance_now_assign, &round);
        if (slice_u8_map_equal(names, clock.names))
            break;
        clock.names = names;
    }

    struct performance_now_scan scan = {&clock, file, {}};
    clock_visit_clock_entries(&clock, entries, performance_now_send, &scan);
    // A persisted state outlives the launch as a source's copy does (D5).
    EACH (s, root->states) {
        if (!ast_component_persists(root, s->name))
            continue;
        const uint8_t *kinds = slice_u8_map_get(clock.names, s->name);
        if (kinds && (*kinds & TIME)) {
            PUSH(out,
                 ((struct lower_error){
                     id,
                     format("the persisted state `{}` holds a time computed from `performanceNow()`, the "
                            "milliseconds since this launch, which start again at 0 on every launch, so the "
                            "kept value is wrong after a relaunch. Keep the wall-clock time, "
                            "`time.epochAtZero + performanceNow()` (with `resource time = exactTime() as "
                            "shape T` "
                            "and `epochAtZero: number` in `T`), or a duration, `performanceNow() - start` "
                            "(docs/recipes/timer-that-survives-relaunch.md)",
                            dials_shown_state(s->name)),
                     s->span,
                 }));
        }
    }
    // An action called from another is in both bodies: once per argument.
    struct syntax_span_set seen = {};
    EACH (hit, scan.hits) {
        if (!syntax_span_set_add(&seen, hit->first))
            continue;
        PUSH(
            out,
            ((struct lower_error){
                id,
                format(
                    "this argument to `{}` is computed from `performanceNow()`, the milliseconds since this "
                    "launch, which start again at 0 on every launch, so a time the source keeps is wrong "
                    "after a relaunch. Send the wall-clock time, `time.epochAtZero + performanceNow()` (with "
                    "`resource time = exactTime() as shape T` and `epochAtZero: number` in `T`), or a "
                    "duration, `performanceNow() - start` (docs/contract-grammar.md, `performanceNow()`)",
                    hit->second),
                hit->first,
            }));
    }
}
