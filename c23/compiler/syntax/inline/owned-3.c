// contract/syntax/src/inline/owned.rs
#include "../syntax.h"

static struct slice_option owned_framed_read(struct ctx *ctx, struct expr_ref_list exprs);

// The name before the `#` that a lifted name carries.
static struct slice owned_shown_name(struct slice name) {
    for (uint32_t i = 0; i < name.length; i++)
        if (name.at[i] == '#')
            return (struct slice){name.at, i};
    return name;
}

// owned.rs:650-688
struct slice owned_callback(struct slice action, struct syntax_span at, struct slice_expr_map subst,
                            struct slice (*wrapper)(void *context), void *context,
                            struct syntax_ast_param_list params, struct ast_action_list *wrappers) {
    const struct expr *value = slice_expr_map_get(subst, action);
    if (!value || value->kind != EXPR_CALL)
        return action;
    struct slice f = value->call.name;
    if (!value->call.args.count)
        return f;
    struct slice name = wrapper(context);
    struct expr_list args = expr_list_clone(value->call.args);
    params = syntax_ast_param_list_clone(params);
    static const struct slice NAMES[] = {TEXT("@outcome"), TEXT("@key")};
    for (uint32_t i = 0; i < params.count && i < 2; i++) {
        params.at[i].name = NAMES[i];
        struct expr ident = {.kind = EXPR_IDENT, .ident = {NAMES[i], at}};
        PUSH(&args, ident);
    }
    size_t authored = params.count;
    struct stmt_list body = {};
    PUSH(&body, ((struct stmt){.kind = STMT_CALL,
                               .call = {
                                   .action = format("{}{}", CALLS_MARK, f),
                                   .args = args,
                                   .authored = authored,
                                   .span = at,
                               }}));
    PUSH(wrappers, ((struct ast_action){.name = name, .params = params, .body = body, .span = at}));
    return name;
}

// owned.rs:693-699
bool ast_component_supports_frame_tasks(const struct ast_component *self, bool kept) {
    if (!self->states.count)
        return false;
    EACH (t, self->tasks)
        if (t->options.count || (!kept && t->kind == TASK_KIND_CHANGE))
            return false;
    return true;
}

// The task's lifted action, named `@task:<task>` at use `n`.
struct task_wrapper {
    struct slice name;
    uint32_t n;
};

static struct slice owned_task_wrapper(void *context) {
    const struct task_wrapper *w = context;
    return inline_lifted(format("@task:{}", w->name), w->n);
}

// owned.rs:702-762
struct ast_action_list_option owned_lift_tasks(const struct ast_component *c, uint32_t n,
                                               struct subst_expr *child, struct syntax_span span, bool routed,
                                               struct ctx *ctx) {
    struct expr_option_option placed = owned_placement(ctx, span);
    if (!placed.some || routed) {
        struct slice name = ast_component_declared_name(c);
        struct slice task = c->tasks.at[0].name;
        ctx_refuse(ctx, TEXT("syntax-child-request-place"),
                   format("`{}` owns task `{}`. A root timer cannot reach state in a `for` row, an optional "
                          "`match` arm, a tab panel "
                          "or a route screen. Declare the task and the state that it uses in the root, and "
                          "pass them to `{}` as props. "
                          "A route screen takes them with `inject` (`contract vocab task`).",
                          name, task, name),
                   span);
        return (struct ast_action_list_option){};
    }
    struct expr_option shown = placed.value;
    struct ast_action_list wrappers = {};
    EACH (t, c->tasks) {
        struct expr_option own = {};
        if (t->gate.some)
            own = (struct expr_option){true, subst_expr_expr(&t->gate.value, child)};
        struct expr_option gate = owned_gated(shown, own, t->span);
        struct expr_option key = {};
        if (t->key.some)
            key = (struct expr_option){true, subst_expr_expr(&t->key.value, child)};
        struct expr delay = subst_expr_expr(&t->timer.first, child);
        // The action's substitution is a call with its captured props.
        struct expr_ref_list exprs = {};
        if (gate.some)
            PUSH(&exprs, &gate.value);
        if (key.some)
            PUSH(&exprs, &key.value);
        PUSH(&exprs, &delay);
        const struct expr *action_value = slice_expr_map_get(subst_expr_map(child), t->timer.second);
        if (action_value)
            PUSH(&exprs, action_value);
        struct slice_option read_name = owned_framed_read(ctx, exprs);
        if (read_name.some) {
            struct slice name = ast_component_declared_name(c);
            ctx_refuse(ctx, TEXT("syntax-child-request-state"),
                       format("Task `{}` in `{}` reads `{}`, which belongs to an enclosing arm. "
                              "Pass a value from outside the arm so the root timer can read it.",
                              t->name, name, read_name.value),
                       t->span);
            continue;
        }
        struct task_wrapper wrap = {t->name, n};
        struct slice action =
            owned_callback(t->timer.second, t->timer.third, subst_expr_map(child), owned_task_wrapper, &wrap,
                           (struct syntax_ast_param_list){}, &wrappers);
        PUSH(&ctx->extra_tasks,
             ((struct task){
                 .name = inline_lifted(t->name, n),
                 .kind = t->kind,
                 .gate = gate,
                 .key = key,
                 .timer = {delay, action, t->timer.third},
                 // Scheduling options are literals. A prop named `idle` cannot bind `wait=idle`.
                 .options = slice_expr_syntax_span_triple_list_clone(t->options),
                 .span = t->span,
             }));
    }
    return (struct ast_action_list_option){true, wrappers};
}

// owned.rs:764-772
struct slice_list owned_arm_mutations(struct mutation_decl_list mutations,
                                      struct slice_inline_owner_u32_pair_map requests) {
    struct slice_list names = {};
    EACH (m, mutations) {
        const struct inline_owner_u32_pair *request = slice_inline_owner_u32_pair_map_get(requests, m->name);
        if (request && request->first.kind == INLINE_OWNER_ARM)
            PUSH(&names, m->name);
    }
    return names;
}

// owned.rs:776-792
// The first name in `exprs` that an arm instance owns or a `match` arm binds, which a root timer
// cannot read, as its author wrote it.
static struct slice_option owned_framed_read(struct ctx *ctx, struct expr_ref_list exprs) {
    if (!ctx->gates.count)
        return (struct slice_option){};
    struct slice_set reads = {};
    EACH (e, exprs) {
        struct slice_set bound = {};
        routes_collect_expr_idents(*e, &bound, &reads);
    }
    struct slice_list arms = owned_arm_mutations(ctx->extra_mutations, ctx->requests);
    EACH (id, reads) {
        bool framed = slice_list_has(ctx->binders, *id) || slice_list_has(arms, *id);
        EACH (state, ctx->extra_states)
            framed |= state->second.kind == INLINE_OWNER_ARM && slice_equal(state->first.name, *id);
        if (framed)
            return (struct slice_option){true, owned_shown_name(*id)};
    }
    return (struct slice_option){};
}

// owned.rs:796-808
void owned_refuse_framed_state(const struct ast_component *c, const struct expr *expr,
                               const struct ast_binding *st, struct ctx *ctx) {
    struct expr_ref_list exprs = {};
    PUSH(&exprs, expr);
    struct slice_option read_name = owned_framed_read(ctx, exprs);
    if (!read_name.some)
        return;
    struct slice name = ast_component_declared_name(c);
    ctx_refuse(ctx, TEXT("syntax-child-request-state"),
               format("State `{}` in `{}` starts from `{}`, which belongs to an enclosing arm. "
                      "A child with a task initializes its state at launch. Pass the initial value from "
                      "outside the arm.",
                      st->name, name, read_name.value),
               st->span);
}

// owned.rs:812-852
void owned_check_task_actions(const struct ast_component *root, struct inline_owner_list owners,
                              struct slice_inline_owner_u32_pair_map requests,
                              struct syntax_error_list *errors) {
    if (!root->tasks.count)
        return;
    struct slice_set framed = {};
    for (uint32_t i = 0; i < root->states.count && i < owners.count; i++)
        if (owners.at[i].kind == INLINE_OWNER_ARM)
            slice_set_add(&framed, root->states.at[i].name);
    struct slice_list arms = owned_arm_mutations(root->mutations, requests);
    EACH (name, arms)
        slice_set_add(&framed, *name);
    if (!framed.count)
        return;
    EACH (task, root->tasks) {
        // The last action of that name wins, as it does in a map built from the list.
        const struct ast_action *action = nullptr;
        EACH (a, root->actions)
            if (slice_equal(a->name, task->timer.second))
                action = a;
        if (!action)
            continue;
        struct slice_set names = {};
        derives_stmt_reads(action->body, &names);
        struct effect_list effects = ast_action_effects(action);
        EACH (effect, effects)
            slice_set_add(&names, effect->target);
        const struct slice *state = nullptr;
        EACH (name, names)
            if (!state && slice_set_has(framed, *name))
                state = name;
        if (!state)
            continue;
        struct slice state_name = owned_shown_name(*state);
        struct slice task_name = owned_shown_name(task->name);
        struct syntax_error error = {
            .id = TEXT("syntax-child-request-state"),
            .message = format("The action for task `{}` uses `{}` from an enclosing arm. "
                              "Move `{}` and the action outside the arm so the timer can reach them.",
                              task_name, state_name, state_name),
            .span = task->span,
        };
        PUSH(errors, error);
    }
}

// owned.rs:856-882
struct slice_set resource_decl_request_reads(const struct resource_decl *self) {
    struct slice_set free = {};
    struct slice_set bound = {};
    if (self->each.some) {
        routes_collect_expr_idents(&self->each.value.list, &bound, &free);
        slice_set_add(&bound, self->each.value.item);
        if (self->each.value.key.some)
            routes_collect_expr_idents(&self->each.value.key.value, &bound, &free);
    }
    // A gate sees the row item, while a page cursor binds only in the call.
    if (self->gate.some)
        routes_collect_expr_idents(&self->gate.value, &bound, &free);
    if (self->pages.some) {
        slice_set_add(&bound, self->pages.value.page);
        if (self->pages.value.prev.some)
            slice_set_add(&bound, self->pages.value.prev.value);
        routes_collect_expr_idents(&self->pages.value.next, &bound, &free);
        bound.count = 0;
        slice_set_add(&bound, self->pages.value.cursor);
    }
    EACH (arg, self->args)
        routes_collect_expr_idents(arg, &bound, &free);
    return free;
}

// owned.rs:891-950
struct size_set owned_early_states(const struct ast_component *root, struct inline_owner_list owners,
                                   struct owned_row_list owned, struct syntax_error_list *errors) {
    struct size_set early = {};
    if (!owned.count)
        return early;
    struct slice_size_map state_index = {};
    for (uint32_t i = 0; i < root->states.count; i++)
        slice_size_map_put(&state_index, root->states.at[i].name, i);
    struct slice_set settled = {};
    EACH (r, root->resources)
        slice_set_add(&settled, r->name);
    EACH (d, root->derives)
        slice_set_add(&settled, d->name);
    EACH (m, root->mutations)
        slice_set_add(&settled, m->name);
    struct size_slice_pair_list work = {};
    EACH (row, owned) {
        const struct resource_decl *resource = nullptr;
        EACH (candidate, root->resources)
            if (slice_equal(candidate->name, row->name)) {
                resource = candidate;
                break;
            }
        if (!resource)
            continue;
        struct slice_set ids = resource_decl_request_reads(resource);
        EACH (id, ids) {
            const size_t *i = slice_size_map_get(state_index, *id);
            if (i)
                PUSH(&work, ((struct size_slice_pair){*i, row->name}));
        }
    }
    while (work.count) {
        struct size_slice_pair item = *POP(&work);
        size_t i = item.first;
        struct slice resource = item.second;
        if (i >= owners.count || owners.at[i].kind != INLINE_OWNER_INSTANCE || !size_set_add(&early, i))
            continue;
        const struct ast_binding *state = &root->states.at[i];
        struct slice_set ids = {};
        struct slice_set bound = {};
        routes_collect_expr_idents(&state->expr, &bound, &ids);
        EACH (id, ids) {
            if (slice_set_has(settled, *id)) {
                struct slice shown_resource = owned_shown_name(resource);
                struct slice st = owned_shown_name(state->name);
                struct slice read_name = owned_shown_name(*id);
                bool reported = false;
                EACH (e, *errors)
                    reported |= syntax_span_equal(e->span, state->span);
                if (!reported) {
                    struct syntax_error error = {
                        .id = TEXT("syntax-child-request-state"),
                        .message = format("resource `{}` reads state `{}` when its component mounts, before "
                                          "anything settles, "
                                          "and `{}` starts from `{}`, which has no value until then: start "
                                          "`{}` from a prop "
                                          "or a value that reads no resource, derive or mutation, or pass "
                                          "`{}`'s argument as a prop",
                                          shown_resource, st, st, read_name, st, shown_resource),
                        .span = state->span,
                    };
                    PUSH(errors, error);
                }
            } else {
                const size_t *j = slice_size_map_get(state_index, *id);
                if (j)
                    PUSH(&work, ((struct size_slice_pair){*j, resource}));
            }
        }
    }
    return early;
}
