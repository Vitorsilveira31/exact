// contract/syntax/src/inline/calls.rs
#include "../syntax.h"

struct calls_block {
    struct stmt_list stmts;
    bool nested;
};
LIST(calls_block_list, struct calls_block);

enum calls_visit {
    CALLS_VISIT_NEW,
    CALLS_VISIT_ACTIVE,
    CALLS_VISIT_DONE,
};
LIST(calls_visit_list, enum calls_visit);

struct calls_charge {
    struct calls_cx *cx;
    struct calls_budget *budget;
    const struct collection_syntax *collections;
};

static bool calls_cx_check_sizes(struct calls_cx *self, struct syntax_error *error);
static void calls_apply(struct expr *e, struct slice_slice_map env, struct subst_slice *subst);
static void calls_bind(struct slice *name, uint32_t tag, uint32_t *fresh, struct slice_slice_map *env);
static void calls_rename_target(struct slice *target, struct slice_slice_map env);
static void calls_charge(void *context, const struct stmt *stmt);
static size_t calls_saturating_add(size_t a, size_t b);

// calls.rs:411-438
void calls_hygiene(struct ast_action_list *actions, struct slice_set records) {
    uint32_t fresh = 0;
    EACH (action, *actions) {
        struct u32_u32_pair counts = calls_name_counts(action->body);
        if (counts.second == 0)
            continue;
        fresh += 1;
        uint32_t k = fresh;
        struct slice_expr_map map = {};
        EACH (p, action->params) {
            if (slice_contains(p->name, TEXT("@")))
                continue;
            struct slice renamed = format("{}@c{}", p->name, k);
            slice_expr_map_put(&map, p->name, (struct expr){EXPR_IDENT, .ident = {renamed, p->span}});
            p->name = renamed;
        }
        if (map.count) {
            struct subst_expr s = subst_expr_values(map, records);
            action->body = subst_stmts(action->body, &s, (struct slice_slice_map){});
        }
        if (counts.first != 0)
            calls_apart(&action->body, 'b', records, &fresh, (struct slice_slice_map){});
        fresh += counts.second;
    }
}

// calls.rs:442-479
struct u32_u32_pair calls_name_counts(struct stmt_list body) {
    uint32_t locals = 0, calls = 0;
    struct calls_block_list stack = {};
    struct calls_block block = {body, false};
    for (;;) {
        for (uint32_t s = 0; s < block.stmts.count; s++) {
            const struct stmt *stmt = &block.stmts.at[s];
            uint32_t *names = block.nested ? &calls : &locals;
            switch (stmt->kind) {
            case STMT_LET:
                *names += 1;
                break;
            case STMT_IF:
                PUSH(&stack, ((struct calls_block){stmt->if_.then, block.nested}));
                PUSH(&stack, ((struct calls_block){stmt->if_.otherwise, block.nested}));
                break;
            case STMT_MATCH:
                *names += 1;
                PUSH(&stack, ((struct calls_block){stmt->match.some.second, block.nested}));
                PUSH(&stack, ((struct calls_block){stmt->match.none, block.nested}));
                break;
            case STMT_MATCH_ARMS:
                EACH (arm, stmt->match_arms.arms) {
                    *names += match_pattern_bindings(&arm->pattern).count;
                    PUSH(&stack, ((struct calls_block){arm->body, block.nested}));
                }
                break;
            case STMT_CALL: {
                // One name for the call's parameters. Skip their leading `let`s.
                uint32_t leading = stmt->call.args.count < stmt->call.body.count ? stmt->call.args.count
                                                                                 : stmt->call.body.count;
                calls += 1;
                PUSH(&stack,
                     ((struct calls_block){SUBLIST(stmt->call.body, leading, stmt->call.body.count), true}));
                break;
            }
            default:
                break;
            }
        }
        struct calls_block *top = POP(&stack);
        if (!top)
            break;
        block = *top;
    }
    return (struct u32_u32_pair){locals, calls};
}

// calls.rs:484-578
void calls_apart(struct stmt_list *body, uint32_t tag, struct slice_set records, uint32_t *fresh,
                 struct slice_slice_map env) {
    EACH (stmt, *body) {
        struct subst_slice subst = subst_slice_values(env, records);
        switch (stmt->kind) {
        case STMT_LET:
            calls_apply(&stmt->let.expr, env, &subst);
            calls_bind(&stmt->let.name, tag, fresh, &env);
            break;
        case STMT_ASSIGN:
            calls_apply(&stmt->assign.expr, env, &subst);
            break;
        case STMT_COMMAND:
            if (env.count)
                EACH (arg, stmt->command.args)
                    *arg = subst_command_arg_slice(arg, &subst, (struct slice_slice_map){});
            break;
        case STMT_SEND:
            EACH (arg, stmt->send.args)
                calls_apply(arg, env, &subst);
            if (stmt->send.key.some)
                calls_apply(&stmt->send.key.value, env, &subst);
            break;
        case STMT_REFRESH:
            calls_rename_target(&stmt->refresh.target, env);
            break;
        case STMT_MORE:
            calls_rename_target(&stmt->more.target, env);
            break;
        case STMT_RETRY:
            calls_rename_target(&stmt->retry.target, env);
            break;
        case STMT_IF:
            calls_apply(&stmt->if_.cond, env, &subst);
            calls_apart(&stmt->if_.then, tag, records, fresh, slice_slice_map_clone(env));
            calls_apart(&stmt->if_.otherwise, tag, records, fresh, slice_slice_map_clone(env));
            break;
        case STMT_MATCH: {
            calls_apply(&stmt->match.subject, env, &subst);
            struct slice_slice_map some_env = slice_slice_map_clone(env);
            calls_bind(&stmt->match.some.first, tag, fresh, &some_env);
            calls_apart(&stmt->match.some.second, tag, records, fresh, some_env);
            calls_apart(&stmt->match.none, tag, records, fresh, slice_slice_map_clone(env));
            break;
        }
        case STMT_MATCH_ARMS:
            calls_apply(&stmt->match_arms.subject, env, &subst);
            if (env.count && stmt->match_arms.outcome)
                stmt->match_arms.outcome = subst_outcome_subject_slice(stmt->match_arms.outcome, &subst);
            EACH (arm, stmt->match_arms.arms) {
                struct slice_slice_map arm_env = slice_slice_map_clone(env);
                if (arm->pattern.kind == MATCH_PATTERN_VARIANT)
                    EACH (name, arm->pattern.variant.bindings)
                        if (!slice_is(*name, "_"))
                            calls_bind(name, tag, fresh, &arm_env);
                calls_apart(&arm->body, tag, records, fresh, arm_env);
            }
            break;
        case STMT_CALL:
            for (uint32_t i = 0; i < stmt->call.args.count && i < stmt->call.body.count; i++)
                if (stmt->call.body.at[i].kind == STMT_LET)
                    calls_apply(&stmt->call.body.at[i].let.expr, env, &subst);
            EACH (arg, stmt->call.args)
                calls_apply(arg, env, &subst);
            break;
        }
    }
}

// calls.rs:581-584: one refusal per source site, the first kept.
void calls_dedup(struct syntax_error_list *errors) {
    uint32_t kept = 0;
    for (uint32_t i = 0; i < errors->count; i++) {
        bool seen = false;
        for (uint32_t j = 0; j < kept && !seen; j++)
            seen = syntax_error_equal(&errors->at[j], &errors->at[i]);
        if (!seen)
            errors->at[kept++] = errors->at[i];
    }
    errors->count = kept;
}

// calls.rs:608-654
bool calls_cx_checked(struct ast_action_list actions, bool local, const struct ast_file *file,
                      struct slice_set records, struct calls_cx *out, struct syntax_error *error) {
    struct calls_cx cx = {
        .actions = actions,
        .local = local,
        .records = records,
        .tags = local ? (struct scalar_scalar_pair){'s', 'v'} : (struct scalar_scalar_pair){'t', 'u'},
    };
    for (uint32_t i = 0; i < actions.count; i++) {
        // As in name lookup, keep the first declaration on a duplicate.
        bool added;
        size_t *index = slice_size_map_entry(&cx.named, actions.at[i].name, &added);
        if (added)
            *index = i;
    }
    const struct collection_syntax *collections = file->names.collections;
    EACH (action, actions) {
        struct calls_budget budget = {};
        struct calls_charge charge = {&cx, &budget, collections};
        cost_charge(&budget.cost, action->body, calls_charge, &charge);
        PUSH(&cx.budgets, budget);
    }
    if (!calls_cx_check_sizes(&cx, error))
        return false;
    *out = cx;
    return true;
}

// The visitor of calls_cx_checked: a collection write, then a call to a local action.
static void calls_charge(void *context, const struct stmt *stmt) {
    struct calls_charge *charge = context;
    if (stmt->kind == STMT_COMMAND && charge->collections
        && syntax_span_collection_write_map_has(charge->collections->writes, stmt->command.span)
        && !charge->budget->write.some)
        charge->budget->write = (struct syntax_span_option){true, stmt->command.span};
    struct slice_size_pair_option target = calls_cx_target(charge->cx, stmt);
    if (!target.some)
        return;
    charge->budget->expand = true;
    // The type pass refuses bad arity. It contributes no body.
    const size_t *i = slice_size_map_get(charge->cx->named, target.value.first);
    if (i && charge->cx->actions.at[*i].params.count == target.value.second)
        PUSH(&charge->budget->calls, ((struct size_syntax_span_pair){*i, stmt_span(stmt)}));
}

// calls.rs:656-662
struct slice_size_pair_option calls_cx_target(const struct calls_cx *self, const struct stmt *stmt) {
    switch (stmt->kind) {
    case STMT_COMMAND:
        if (calls_cx_calls_local(self, stmt->command.name))
            return (struct slice_size_pair_option){true, {stmt->command.name, stmt->command.args.count}};
        return (struct slice_size_pair_option){};
    case STMT_CALL: {
        struct slice rest;
        if (!slice_strip_prefix(stmt->call.action, CALLS_MARK, &rest))
            return (struct slice_size_pair_option){};
        return (struct slice_size_pair_option){true, {rest, stmt->call.args.count}};
    }
    default:
        return (struct slice_size_pair_option){};
    }
}

// calls.rs:664-666
bool calls_cx_calls_local(const struct calls_cx *self, struct slice name) {
    return self->local && !slice_list_has(HOST_COMMANDS, name) && slice_size_map_has(self->named, name);
}

// calls.rs:670-719
// Finish each callee once, then add its full cost at every site. An unchecked chain can be much
// deeper than the compiler's stack.
static bool calls_cx_check_sizes(struct calls_cx *self, struct syntax_error *error) {
    struct calls_visit_list visits = {};
    for (uint32_t i = 0; i < self->actions.count; i++)
        PUSH(&visits, CALLS_VISIT_NEW);
    struct size_size_pair_list stack = {};
    for (size_t root = 0; root < self->actions.count; root++) {
        if (visits.at[root] == CALLS_VISIT_DONE)
            continue;
        bool over = false, over_statements = false;
        struct syntax_span over_span = {};
        PUSH(&stack, ((struct size_size_pair){root, 0}));
        while (stack.count) {
            size_t i = LAST(stack)->first;
            visits.at[i] = CALLS_VISIT_ACTIVE;
            struct calls_budget *budget = &self->budgets.at[i];
            size_t next = LAST(stack)->second;
            if (next >= budget->calls.count) {
                visits.at[i] = CALLS_VISIT_DONE;
                POP(&stack);
                continue;
            }
            struct size_syntax_span_pair call = budget->calls.at[next];
            size_t j = call.first;
            if (visits.at[j] == CALLS_VISIT_NEW) {
                PUSH(&stack, ((struct size_size_pair){j, 0}));
                continue;
            }
            if (visits.at[j] == CALLS_VISIT_ACTIVE) {
                *error = calls_cx_cycle(self, stack, j, call.second);
                return false;
            }
            LAST(stack)->second += 1;
            struct cost child = self->budgets.at[j].cost;
            struct cost *cost = &self->budgets.at[i].cost;
            cost->statements = calls_saturating_add(cost->statements, child.statements);
            cost->bindings = calls_saturating_add(calls_saturating_add(cost->bindings, child.bindings),
                                                  self->actions.at[j].params.count);
            if (i == root && (cost->statements > CALLS_LIMIT || cost->bindings > CALLS_LIMIT) && !over) {
                over = true;
                over_span = call.second;
                over_statements = cost->statements > CALLS_LIMIT;
            }
        }
        // Report in declaration order, independent of traversal order.
        if (over) {
            *error = calls_cx_size_error(self, root, over_span, over_statements);
            return false;
        }
    }
    return true;
}

// calls.rs:721-750
struct syntax_error calls_cx_cycle(const struct calls_cx *self, struct size_size_pair_list stack,
                                   size_t target, struct syntax_span span) {
    struct size_list pending = {};
    struct size_set seen = {};
    PUSH(&pending, target);
    while (pending.count) {
        size_t i = *POP(&pending);
        if (size_set_add(&seen, i)) {
            if (self->budgets.at[i].write.some)
                return (struct syntax_error){
                    TEXT("syntax-collection-write-cycle"),
                    TEXT("a recursive call reaches this write; move the write to a bounded action"),
                    self->budgets.at[i].write.value,
                };
            EACH (call, self->budgets.at[i].calls)
                PUSH(&pending, call->first);
        }
    }
    struct slice name = calls_shown(self->actions.at[target].name);
    struct slice_list way = {};
    for (uint32_t k = 0; k < stack.count; k++)
        PUSH(&way, calls_shown(self->actions.at[stack.at[k].first].name));
    PUSH(&way, name);
    return (struct syntax_error){
        TEXT("syntax-call-cycle"),
        format("calling `{}` comes back to an action already on the way: {}; an action never calls itself, "
               "directly or through others",
               name, slice_join(way, TEXT(" → "))),
        span,
    };
}

static void calls_apply(struct expr *e, struct slice_slice_map env, struct subst_slice *subst) {
    if (env.count)
        *e = subst_expr_slice(e, subst);
}

// calls.rs:491-496: rename a binder apart and remember the rename for the rest of its scope.
static void calls_bind(struct slice *name, uint32_t tag, uint32_t *fresh, struct slice_slice_map *env) {
    *fresh += 1;
    struct slice renamed = format("{}@{}{}", *name, CHAR(tag), *fresh);
    struct slice original = *name;
    *name = renamed;
    slice_slice_map_put(env, original, renamed);
}

static void calls_rename_target(struct slice *target, struct slice_slice_map env) {
    const struct slice *renamed = slice_slice_map_get(env, *target);
    if (renamed)
        *target = *renamed;
}

static size_t calls_saturating_add(size_t a, size_t b) {
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}
