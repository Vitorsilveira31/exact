// contract/types/src/refinements/mod.rs
#include "types.h"

static void refinements_checker_reset_component_state_facts(const struct refinements_checker *self,
                                                            struct slice_var_fact_map *env,
                                                            const struct ast_component *c,
                                                            struct slice_set locals);
static void refinements_checker_join_envs_into(const struct refinements_checker *self,
                                               struct slice_var_fact_map *dst,
                                               struct slice_var_fact_map_list branches);

// The type at `i`, or unit when the list is shorter: `get(i).cloned().unwrap_or(Ty::Unit)`.
static struct types_ty types_at_or_unit(struct types_ty_list list, uint32_t i) {
    return i < list.count ? types_ty_clone(&list.at[i]) : (struct types_ty){.kind = TYPES_TY_UNIT};
}

// The fact of a declaration with a refinement, else the fact of its type.
static struct var_fact refinements_seed(const struct refinements_checker *self,
                                        struct refinement_target target, const struct types_ty *ty) {
    const struct scalar_refinement **found =
        refinement_target_scalar_refinement_ref_map_get(self->by_target, target);
    return found ? var_fact_from_kind(&(*found)->kind) : var_fact_from_ty(ty);
}

// Forget the facts of the derives that no local shadows.
static void refinements_forget_derives(struct slice_var_fact_map *env, const struct ast_component *c,
                                       struct slice_set locals) {
    EACH (d, c->derives) {
        if (!slice_set_has(locals, d->name))
            slice_var_fact_map_put(env, d->name, var_fact_default());
    }
}

// mod.rs:380-405
struct slice_var_fact_map_types_scope_pair refinements_checker_fn_param_env(
    const struct refinements_checker *self, const struct fn_decl *f) {
    struct slice_var_fact_map env = {};
    struct types_scope scope = types_scope_default();
    const struct types_ty_list_types_ty_pair *sig =
        slice_types_ty_list_types_ty_pair_map_get(self->types->shapes.fns, f->name);
    struct types_ty_list param_tys = sig ? sig->first : (struct types_ty_list){};
    for (uint32_t i = 0; i < f->params.count; i++) {
        const struct syntax_ast_param *p = &f->params.at[i];
        struct types_ty ty = types_at_or_unit(param_tys, i);
        struct refinement_target target = {.kind = REFINEMENT_TARGET_FN_PARAM,
                                           .fn_param = {f->name, p->name}};
        slice_var_fact_map_put(&env, p->name, refinements_seed(self, target, &ty));
        scope = eval_scope_with(&scope, p->name, ty);
    }
    return (struct slice_var_fact_map_types_scope_pair){env, scope};
}

// mod.rs:407-502
void refinements_checker_check_component(struct refinements_checker *self, size_t ci,
                                         const struct ast_component *c, const struct types_scope *scope) {
    const struct component_types *ct = &self->types->components.at[ci];
    struct slice_var_fact_map env = {};

    // Seed props and injects.
    for (uint32_t i = 0; i < c->props.count; i++) {
        const struct syntax_ast_param *p = &c->props.at[i];
        struct types_ty ty = types_at_or_unit(ct->props, i);
        struct refinement_target target = {.kind = REFINEMENT_TARGET_PROP, .prop = {c->name, p->name}};
        slice_var_fact_map_put(&env, p->name, refinements_seed(self, target, &ty));
    }
    for (uint32_t j = 0; j < c->injects.count; j++) {
        const struct syntax_ast_param *p = &c->injects.at[j];
        struct types_ty ty = types_at_or_unit(ct->props, c->props.count + j);
        slice_var_fact_map_put(&env, p->name, var_fact_from_ty(&ty));
    }

    // Check state initializers (using props + previously declared states) and seed states.
    for (uint32_t i = 0; i < c->states.count; i++) {
        const struct ast_binding *st = &c->states.at[i];
        refinements_checker_check_expr(self, &st->expr, env, scope, c);
        struct refinement_target target = {.kind = REFINEMENT_TARGET_STATE, .state = {c->name, st->name}};
        const struct scalar_refinement **found =
            refinement_target_scalar_refinement_ref_map_get(self->by_target, target);
        struct var_fact base = {};
        if (found) {
            refinements_checker_verify_expr(self, &st->expr, *found, env, scope);
            base = var_fact_from_kind(&(*found)->kind);
        } else {
            struct types_ty slot = types_at_or_unit(ct->slots, i);
            base = var_fact_from_ty(&slot);
        }
        slice_var_fact_map_remove(&env, st->name, nullptr);
        slice_var_fact_map_put(&self->states, st->name, base);
    }

    // Seed derives to fixed point (bounded by `derives.len()`, max 64) so arbitrary-depth
    // out-of-order topological derive chains converge before checking derive bodies.
    uint32_t max_derive_passes = c->derives.count > 64 ? 64 : c->derives.count;
    if (max_derive_passes < 1)
        max_derive_passes = 1;
    for (uint32_t pass = 0; pass < max_derive_passes; pass++) {
        bool changed = false;
        EACH (d, c->derives) {
            struct var_fact fact = refinements_checker_eval_fact(self, &d->expr, env, scope);
            const struct var_fact *old = slice_var_fact_map_get(env, d->name);
            if (!old || !var_fact_equal(*old, fact)) {
                slice_var_fact_map_put(&env, d->name, fact);
                changed = true;
            }
        }
        if (!changed)
            break;
    }
    EACH (d, c->derives)
        refinements_checker_check_expr(self, &d->expr, env, scope, c);

    // Check actions with action parameter refinement seeds.
    // Note: `Action.requires` is erased from the shipped Plan (`0 B`) and checked only in
    // build-time `assert` scenarios, so we validate `req.expr` without trusting it to narrow
    // `aenv` — refinement proofs inside an action must come from call-site-checked `where`
    // parameter types or runtime `if` guards (`LLP 1223.002` D3).
    for (uint32_t ai = 0; ai < c->actions.count; ai++) {
        const struct ast_action *a = &c->actions.at[ai];
        struct slice_var_fact_map aenv = slice_var_fact_map_clone(env);
        struct types_scope ascope = types_scope_clone(scope);
        struct types_ty_list param_tys =
            ai < ct->actions.count ? ct->actions.at[ai] : (struct types_ty_list){};
        struct slice_set locals = {};
        for (uint32_t pi = 0; pi < a->params.count; pi++) {
            const struct syntax_ast_param *p = &a->params.at[pi];
            struct types_ty ty = types_at_or_unit(param_tys, pi);
            struct refinement_target target = {
                .kind = REFINEMENT_TARGET_ACTION_PARAM,
                .action_param = {c->name, a->name, p->name},
            };
            slice_var_fact_map_put(&aenv, p->name, refinements_seed(self, target, &ty));
            slice_set_add(&locals, p->name);
            ascope = eval_scope_with(&ascope, p->name, ty);
        }
        EACH (req, a->requires)
            refinements_checker_check_expr(self, &req->expr, aenv, &ascope, c);
        refinements_checker_check_stmts(self, a->body, &aenv, &ascope, c, locals);
    }

    // Check view tree.
    refinements_checker_check_nodes(self, c->view, env, scope, c);
    self->states.count = 0;
}

// mod.rs:506-522
// Reset unshadowed component states back to their declared base invariants (and unshadowed
// derives to `top`) whenever a called helper action may have mutated component state.
static void refinements_checker_reset_component_state_facts(const struct refinements_checker *self,
                                                            struct slice_var_fact_map *env,
                                                            const struct ast_component *c,
                                                            struct slice_set locals) {
    EACH (e, *env) {
        const struct var_fact *base = slice_var_fact_map_get(self->states, e->key);
        if (base && !slice_set_has(locals, e->key))
            e->value = *base;
    }
    refinements_forget_derives(env, c, locals);
}

// mod.rs:524-526
struct var_fact_option refinements_checker_fact(const struct refinements_checker *self,
                                                struct slice_var_fact_map env, struct slice name) {
    const struct var_fact *found = slice_var_fact_map_get(env, name);
    if (!found)
        found = slice_var_fact_map_get(self->states, name);
    return found ? (struct var_fact_option){true, *found} : (struct var_fact_option){};
}

// mod.rs:529-539
// Join visible names touched in a branch. Untouched states keep their invariant.
static void refinements_checker_join_envs_into(const struct refinements_checker *self,
                                               struct slice_var_fact_map *dst,
                                               struct slice_var_fact_map_list branches) {
    struct slice_set keys = {};
    EACH (branch, branches) {
        EACH (e, *branch)
            slice_set_add(&keys, e->key);
    }
    EACH (name, keys) {
        if (refinements_checker_fact(self, *dst, *name).some) {
            struct var_fact joined = {};
            for (uint32_t i = 0; i < branches.count; i++) {
                struct var_fact_option found = refinements_checker_fact(self, branches.at[i], *name);
                struct var_fact fact = found.some ? found.value : var_fact_default();
                joined = i ? var_fact_join(joined, fact) : fact;
            }
            slice_var_fact_map_put(dst, *name, joined);
        }
    }
}

// mod.rs:541-673
void refinements_checker_check_stmts(struct refinements_checker *self, struct stmt_list stmts,
                                     struct slice_var_fact_map *env, const struct types_scope *scope,
                                     const struct ast_component *c, struct slice_set outer_locals) {
    struct types_scope local_scope = types_scope_clone(scope);
    struct slice_set locals = slice_set_clone(outer_locals);
    EACH (s, stmts) {
        switch (s->kind) {
        case STMT_ASSIGN: {
            refinements_checker_check_expr(self, &s->assign.expr, *env, &local_scope, c);
            struct refinement_target key = {.kind = REFINEMENT_TARGET_STATE,
                                            .state = {c->name, s->assign.target}};
            const struct scalar_refinement **found =
                refinement_target_scalar_refinement_ref_map_get(self->by_target, key);
            if (found)
                refinements_checker_verify_expr(self, &s->assign.expr, *found, *env, &local_scope);
            // Flow-sensitive update: replace any pre-assignment narrowed fact on `target`
            // with the RHS's sound post-assignment fact, and invalidate unshadowed derives
            // that may depend on `target`.
            struct var_fact rhs_fact =
                refinements_checker_eval_fact(self, &s->assign.expr, *env, &local_scope);
            slice_var_fact_map_put(env, s->assign.target, rhs_fact);
            refinements_forget_derives(env, c, locals);
            break;
        }
        case STMT_LET: {
            refinements_checker_check_expr(self, &s->let.expr, *env, &local_scope, c);
            struct var_fact fact = refinements_checker_eval_fact(self, &s->let.expr, *env, &local_scope);
            slice_var_fact_map_put(env, s->let.name, fact);
            slice_set_add(&locals, s->let.name);
            struct types_ty ty = {};
            struct type_error error = {};
            if (inference_infer(&s->let.expr, &local_scope, &self->types->shapes, &ty, &error))
                local_scope = eval_scope_with(&local_scope, s->let.name, ty);
            break;
        }
        case STMT_CALL: {
            EACH (arg, s->call.args)
                refinements_checker_check_expr(self, arg, *env, &local_scope, c);
            refinements_checker_check_action_call_args(self, s->call.action, s->call.args, *env, &local_scope,
                                                       c);
            if (s->call.body.count)
                refinements_checker_check_stmts(self, s->call.body, env, &local_scope, c, locals);
            // Conservatively drop branch-narrowed state facts across helper calls.
            refinements_checker_reset_component_state_facts(self, env, c, locals);
            break;
        }
        case STMT_COMMAND: {
            EACH (arg, s->command.args)
                refinements_checker_check_expr(self, arg, *env, &local_scope, c);
            refinements_checker_check_action_call_args(self, s->command.name, s->command.args, *env,
                                                       &local_scope, c);
            bool is_action = false;
            EACH (a, c->actions)
                is_action |= slice_equal(a->name, s->command.name);
            if (is_action)
                refinements_checker_reset_component_state_facts(self, env, c, locals);
            break;
        }
        case STMT_SEND: {
            EACH (arg, s->send.args)
                refinements_checker_check_expr(self, arg, *env, &local_scope, c);
            if (s->send.key.some)
                refinements_checker_check_expr(self, &s->send.key.value, *env, &local_scope, c);
            break;
        }
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_IF: {
            refinements_checker_check_expr(self, &s->if_.cond, *env, &local_scope, c);
            struct slice_var_fact_map then_env =
                refinements_checker_narrow_true(self, &s->if_.cond, *env, &local_scope);
            refinements_checker_check_stmts(self, s->if_.then, &then_env, &local_scope, c, locals);
            struct slice_var_fact_map else_env =
                refinements_checker_narrow_false(self, &s->if_.cond, *env, &local_scope);
            if (s->if_.otherwise.count)
                refinements_checker_check_stmts(self, s->if_.otherwise, &else_env, &local_scope, c, locals);
            refinements_checker_join_envs_into(self, env,
                                               LIST_OF(struct slice_var_fact_map_list, then_env, else_env));
            break;
        }
        case STMT_MATCH: {
            refinements_checker_check_expr(self, &s->match.subject, *env, &local_scope, c);
            struct slice_var_fact_map some_env = slice_var_fact_map_clone(*env);
            struct types_scope some_scope = types_scope_clone(&local_scope);
            struct slice_set some_locals = slice_set_clone(locals);
            slice_set_add(&some_locals, s->match.some.first);
            struct types_ty subject_ty = {};
            struct type_error error = {};
            if (inference_infer(&s->match.subject, &local_scope, &self->types->shapes, &subject_ty, &error)
                && subject_ty.kind == TYPES_TY_OPTION) {
                struct var_fact inner = var_fact_from_ty(subject_ty.option);
                slice_var_fact_map_put(&some_env, s->match.some.first, inner);
                some_scope = eval_scope_with(&some_scope, s->match.some.first, *subject_ty.option);
            } else {
                slice_var_fact_map_put(&some_env, s->match.some.first, var_fact_default());
            }
            refinements_checker_check_stmts(self, s->match.some.second, &some_env, &some_scope, c,
                                            some_locals);
            struct slice_var_fact_map none_env = slice_var_fact_map_clone(*env);
            if (s->match.none.count)
                refinements_checker_check_stmts(self, s->match.none, &none_env, &local_scope, c, locals);
            refinements_checker_join_envs_into(self, env,
                                               LIST_OF(struct slice_var_fact_map_list, some_env, none_env));
            break;
        }
        case STMT_MATCH_ARMS: {
            refinements_checker_check_expr(self, &s->match_arms.subject, *env, &local_scope, c);
            struct slice_var_fact_map_list post_arms = {};
            EACH (arm, s->match_arms.arms) {
                struct slice_var_fact_map arm_env = slice_var_fact_map_clone(*env);
                struct types_scope arm_scope = types_scope_clone(&local_scope);
                struct slice_set arm_locals = slice_set_clone(locals);
                EACH (b, match_pattern_bindings(&arm->pattern)) {
                    if (!slice_is(*b, "_")) {
                        slice_var_fact_map_put(&arm_env, *b, var_fact_default());
                        arm_scope =
                            eval_scope_with(&arm_scope, *b, (struct types_ty){.kind = TYPES_TY_UNKNOWN});
                        slice_set_add(&arm_locals, *b);
                    }
                }
                refinements_checker_check_stmts(self, arm->body, &arm_env, &arm_scope, c, arm_locals);
                PUSH(&post_arms, arm_env);
            }
            if (post_arms.count)
                refinements_checker_join_envs_into(self, env, post_arms);
            break;
        }
        }
    }
}
