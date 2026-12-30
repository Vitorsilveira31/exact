// contract/cli/src/assert_scenarios.rs
#include "driver.h"

enum : size_t { MAX_ASSERT_TURNS = 64 };

static bool assert_scenarios_check_component_purity(const struct ast_file *file,
                                                    const struct ast_component *comp, struct syntax_span span,
                                                    struct slice_set *visited, struct compile_error *error);
static bool assert_scenarios_check_do_actions_purity(const struct types_checked *checked, size_t target_idx,
                                                     const struct ast_component *target,
                                                     const struct assert_scenario_decl *sc,
                                                     struct compile_error *error);

// The closure of `lowered::or_keyed`: type-check, analyze and lower one wrapper file.
static bool eval_one_compile_wrapper(void *context, const struct ast_file *file, struct plan *out,
                                     struct compile_error_list *error) {
    struct strings_strings *strings = context;
    struct types_checked checked = {};
    struct type_error_list type_errors = {};
    if (!types_check_all(file, false, tags_style, strings, &checked, &type_errors)) {
        EACH (e, type_errors) {
            struct compile_error converted = compile_error_from_type_error(*e);
            PUSH(error, converted);
        }
        return false;
    }
    struct analysis analysis = {};
    struct analyze_error_list analyze_errors = {};
    if (!analyze_check_all(&checked, &analysis, &analyze_errors)) {
        EACH (e, analyze_errors) {
            struct compile_error converted = compile_error_from_analyze_error(*e);
            PUSH(error, converted);
        }
        return false;
    }
    struct plan_sites_option_pair lowered = {};
    struct lower_error_list lower_errors = {};
    if (!entry_lower_all(&checked, &analysis, (struct slice_option){},
                         (struct capture_sites){CAPTURE_SITES_NONE}, PROFILE_WEB, nullptr, &lowered,
                         &lower_errors)) {
        EACH (e, lower_errors) {
            struct compile_error converted = compile_error_from_lower_error(*e);
            PUSH(error, converted);
        }
        return false;
    }
    *out = lowered.first;
    return true;
}

// assert_scenarios.rs:283-509
bool assert_scenarios_eval_one(const struct types_checked *checked, const struct assert_scenario_decl *sc,
                               struct compile_error *error) {
    const struct ast_file *file = checked->file;
    size_t target_idx = 0;
    while (target_idx < file->components.count
           && !slice_equal(file->components.at[target_idx].name, sc->component))
        target_idx++;
    if (target_idx == file->components.count) {
        *error =
            vnext_assert_err(TEXT("assert-component-impure"),
                             format("unknown component `{}` in `assert` scenario", sc->component), sc->span);
        return false;
    }
    const struct ast_component *target = &file->components.at[target_idx];

    // 1. Strict purity gate (no network/task/inject/routes or effectful `do` actions).
    struct slice_set visited = {};
    if (!assert_scenarios_check_component_purity(file, target, sc->span, &visited, error))
        return false;
    if (!assert_scenarios_check_do_actions_purity(checked, target_idx, target, sc, error))
        return false;

    // 2. Synthesize canonical 1-use throwaway wrapper root and compile via canonical pipeline.
    struct ast_file_size_size_map_pair wrapped = wrapper_build_wrapper_file(checked, target_idx, sc);
    struct ast_file wrapper = wrapped.first;
    struct size_size_map req_counts = wrapped.second;
    struct strings_strings *strings = checked->types.shapes.strings;
    struct plan plan = {};
    struct compile_error_list plan_errors = {};
    if (!lowered_or_keyed_plan(&wrapper, eval_one_compile_wrapper, strings, &plan, &plan_errors)) {
        struct slice step = TEXT("lower");
        if (plan_errors.count && slice_is(plan_errors.at[0].pass, "types"))
            step = TEXT("typecheck");
        else if (plan_errors.count && slice_is(plan_errors.at[0].pass, "analyze"))
            step = TEXT("analyze");
        struct slice_list messages = {};
        EACH (e, plan_errors)
            PUSH(&messages, e->message);
        *error = vnext_assert_err(TEXT("assert-eval"),
                                  format("failed to {} `assert {}` scenario wrapper: {}", step, sc->component,
                                         slice_join(messages, TEXT("; "))),
                                  sc->span);
        return false;
    }

    // 3. Boot pure `exact_core_eval` scenario executor and collect lifted target state slot names.
    struct pure_scenario runner = {};
    struct slice boot_error = {};
    if (!pure_scenario_boot(plan_clone(&plan), &runner, &boot_error)) {
        *error = vnext_assert_err(
            TEXT("assert-eval"), format("failed to boot `assert {}` scenario: {}", sc->component, boot_error),
            sc->span);
        return false;
    }
    struct slice_slice_pair_list slot_pairs = {};
    EACH (st, target->states)
        PUSH(&slot_pairs, ((struct slice_slice_pair){st->name, st->name}));

    // Check initial slot finiteness & `where` refinements after boot.
    struct slice_plan_value_pair_list initial_slots = assert_scenarios_snapshot_slots(&runner, slot_pairs);
    if (!assert_scenarios_check_state_invariants(file, sc->component, initial_slots, 0, TEXT("boot"),
                                                 sc->span, error))
        return false;

    // 4. Step through `do` and `expect` statements up to `MAX_ASSERT_TURNS`.
    size_t turns = 0;
    struct slice last_action = TEXT("initial state");
    struct slice last_diff = TEXT("(initial state)");
    for (size_t step_idx = 0; step_idx < sc->steps.count; step_idx++) {
        const struct assert_step *step = &sc->steps.at[step_idx];
        if (step->kind == ASSERT_STEP_DO) {
            const struct slice action = step->do_.action;
            const struct expr_list args = step->do_.args;
            const struct syntax_span span = step->do_.span;
            turns++;
            if (turns > MAX_ASSERT_TURNS) {
                *error = vnext_assert_err(
                    TEXT("assert-budget"),
                    format("`assert {}` exceeded {} action turns", sc->component, (size_t)MAX_ASSERT_TURNS),
                    span);
                return false;
            }

            // 4a. Check `Action.requires` preconditions BEFORE executing `do` step.
            size_t n_reqs = 0;
            const size_t *req_count = size_size_map_get(req_counts, step_idx);
            if (req_count)
                n_reqs = *req_count;
            for (size_t req_idx = 0; req_idx < n_reqs; req_idx++) {
                struct slice dname = format("__assert_req_{}_{}", step_idx, req_idx);
                struct slice_option lifted = assert_scenarios_find_lifted_derive(&plan, dname);
                const struct plan_value *val =
                    lifted.some ? pure_scenario_derive(&runner, lifted.value) : nullptr;
                if (!(val && val->kind == PLAN_VALUE_BOOL && val->bool_)) {
                    struct slice snap = assert_scenarios_format_snapshot(
                        assert_scenarios_snapshot_slots(&runner, slot_pairs));
                    *error = vnext_assert_err(
                        TEXT("assert-state-failed"),
                        format("turn {} (`do {}`): `requires` precondition failed before step (state: {})",
                               turns, action, snap),
                        span);
                    return false;
                }
            }

            // 4b. Read canonically evaluated `do` arguments and verify numeric finiteness.
            struct plan_value_list arg_vals = {};
            for (size_t arg_idx = 0; arg_idx < args.count; arg_idx++) {
                struct slice dname = format("__assert_arg_{}_{}", step_idx, arg_idx);
                const struct plan_value *val = pure_scenario_slot(&runner, dname);
                if (!val) {
                    *error = vnext_assert_err(
                        TEXT("assert-eval"),
                        format("failed to evaluate argument {} of `do {}`", arg_idx, action), span);
                    return false;
                }
                if (!assert_scenarios_value_is_finite(val)) {
                    *error = vnext_assert_err(TEXT("assert-state-failed"),
                                              format("turn {} (`do {}`): non-finite numeric argument `{}`",
                                                     turns, action, vnext_format_value(val)),
                                              span);
                    return false;
                }
                struct plan_value copy = plan_value_clone(val);
                PUSH(&arg_vals, copy);
            }

            struct slice_plan_value_pair_list before = assert_scenarios_snapshot_slots(&runner, slot_pairs);
            struct slice_option lifted_action = assert_scenarios_find_lifted_action(&plan, action);
            if (!lifted_action.some) {
                *error =
                    vnext_assert_err(TEXT("assert-eval"),
                                     format("lifted action `{}` not found in scenario plan", action), span);
                return false;
            }
            struct slice trap_text = {};
            if (!pure_scenario_act(&runner, lifted_action.value, arg_vals, &trap_text)) {
                // The message is quoted as `{:?}` of the Rust `String`.
                struct builder quoted = {};
                put_text_debug(&quoted, trap_text);
                *error = vnext_assert_err(
                    TEXT("assert-state-failed"),
                    format("turn {} (`do {}`): action trapped: {}", turns, action, built(&quoted)), span);
                return false;
            }

            struct slice_plan_value_pair_list after = assert_scenarios_snapshot_slots(&runner, slot_pairs);
            if (!assert_scenarios_check_state_invariants(file, sc->component, after, turns, action, span,
                                                         error))
                return false;
            last_diff = assert_scenarios_format_slot_diff(before, after);
            last_action = format("do {}", action);
            continue;
        }

        // `expect`: the left side, and the right side when the step has `===`.
        const struct syntax_span span = step->expect.span;
        struct slice lhs_name = format("__assert_expect_{}_lhs", step_idx);
        struct slice_option lhs_lifted = assert_scenarios_find_lifted_derive(&plan, lhs_name);
        const struct plan_value *lhs_ptr =
            lhs_lifted.some ? pure_scenario_derive(&runner, lhs_lifted.value) : nullptr;
        if (!lhs_ptr) {
            *error = vnext_assert_err(TEXT("assert-eval"),
                                      format("failed to evaluate `expect` at turn {}", turns), span);
            return false;
        }
        struct plan_value lhs_val = plan_value_clone(lhs_ptr);
        if (step->expect.rhs.some) {
            struct slice rhs_name = format("__assert_expect_{}_rhs", step_idx);
            struct slice_option rhs_lifted = assert_scenarios_find_lifted_derive(&plan, rhs_name);
            const struct plan_value *rhs_ptr =
                rhs_lifted.some ? pure_scenario_derive(&runner, rhs_lifted.value) : nullptr;
            if (!rhs_ptr) {
                *error = vnext_assert_err(TEXT("assert-eval"),
                                          format("failed to evaluate `expect` rhs at turn {}", turns), span);
                return false;
            }
            struct plan_value rhs_val = plan_value_clone(rhs_ptr);
            struct bool_option equal = core_eval_equal(&lhs_val, &rhs_val);
            if (!equal.some) {
                *error = vnext_assert_err(TEXT("assert-state-failed"),
                                          format("turn {} ({}): incomparable values `{}` and `{}`; slots: {}",
                                                 turns, last_action, vnext_format_value(&lhs_val),
                                                 vnext_format_value(&rhs_val), last_diff),
                                          span);
                return false;
            }
            if (!equal.value) {
                bool both_nan = lhs_val.kind == PLAN_VALUE_NUMBER && rhs_val.kind == PLAN_VALUE_NUMBER
                                && isnan(lhs_val.number) && isnan(rhs_val.number);
                struct slice note =
                    both_nan ? TEXT("; note: under IEEE-754, NaN === NaN is always false") : TEXT("");
                *error = vnext_assert_err(TEXT("assert-state-failed"),
                                          format("turn {} ({}): expected `{}`, got `{}`{}; slots: {}", turns,
                                                 last_action, vnext_format_value(&rhs_val),
                                                 vnext_format_value(&lhs_val), note, last_diff),
                                          span);
                return false;
            }
        } else if (!(lhs_val.kind == PLAN_VALUE_BOOL && lhs_val.bool_)) {
            *error = vnext_assert_err(
                TEXT("assert-state-failed"),
                format("turn {} ({}): `expect` evaluated to `{}` (expected `true`); slots: {}", turns,
                       last_action, vnext_format_value(&lhs_val), last_diff),
                span);
            return false;
        }
    }

    return true;
}

// The walk's node reads the router: an `outlet`, or a route in one of its expressions.
static bool node_uses_route(const struct ast_node *node, struct slice rslot) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        if (slice_is(node->element.tag, "outlet"))
            return true;
        for (uint32_t i = 0; i < node->element.positional.count; i++)
            if (assert_scenarios_expr_uses_route(&node->element.positional.at[i], rslot))
                return true;
        for (uint32_t i = 0; i < node->element.attrs.count; i++)
            if (assert_scenarios_expr_uses_route(&node->element.attrs.at[i].value, rslot))
                return true;
        return false;
    case AST_NODE_USE:
        for (uint32_t i = 0; i < node->use.args.count; i++)
            if (assert_scenarios_expr_uses_route(&node->use.args.at[i].value, rslot))
                return true;
        return false;
    case AST_NODE_WITH_STYLE:
        for (uint32_t i = 0; i < node->with_style.attrs.count; i++)
            if (assert_scenarios_expr_uses_route(&node->with_style.attrs.at[i].value, rslot))
                return true;
        return false;
    case AST_NODE_WHEN:
        return assert_scenarios_expr_uses_route(&node->when.cond, rslot);
    case AST_NODE_EACH:
        return assert_scenarios_expr_uses_route(&node->each.list, rslot)
               || assert_scenarios_expr_uses_route(&node->each.key, rslot);
    case AST_NODE_MATCH:
        return assert_scenarios_expr_uses_route(&node->match.subject, rslot);
    case AST_NODE_MATCH_ARMS:
        return assert_scenarios_expr_uses_route(&node->match_arms.subject, rslot);
    case AST_NODE_LET:
        return assert_scenarios_expr_uses_route(&node->let.value, rslot);
    case AST_NODE_SECTION:
        for (uint32_t i = 0; i < node->section.attrs.count; i++)
            if (assert_scenarios_expr_uses_route(&node->section.attrs.at[i].value, rslot))
                return true;
        return node->section.when.some && assert_scenarios_expr_uses_route(&node->section.when.value, rslot);
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_HOLE:
    case AST_NODE_SLOT:
        return false;
    }
    UNREACHABLE("node kind");
}

// Whether the component's derives, states, actions or view read the router.
static bool component_reads_route(const struct ast_component *comp, struct slice rslot) {
    EACH (d, comp->derives)
        if (assert_scenarios_expr_uses_route(&d->expr, rslot))
            return true;
    EACH (s, comp->states)
        if (assert_scenarios_expr_uses_route(&s->expr, rslot))
            return true;
    EACH (a, comp->actions)
        if (assert_scenarios_stmts_use_route(a->body, rslot))
            return true;
    EACH (n, ast_node_walk(comp->view))
        if (node_uses_route(*n, rslot))
            return true;
    return false;
}

// assert_scenarios.rs:511-597
static bool assert_scenarios_check_component_purity(const struct ast_file *file,
                                                    const struct ast_component *comp, struct syntax_span span,
                                                    struct slice_set *visited, struct compile_error *error) {
    if (!slice_set_add(visited, comp->name))
        return true;
    struct slice reason = {};
    bool impure = true;
    if (comp->resources.count)
        reason = format("resource `{}`", comp->resources.at[0].name);
    else if (comp->mutations.count)
        reason = format("mutation `{}`", comp->mutations.at[0].name);
    else if (comp->injects.count)
        reason = format("inject `{}`", comp->injects.at[0].name);
    else if (comp->tasks.count)
        reason = format("task `{}`", comp->tasks.at[0].name);
    else if (comp->sequences.count)
        reason = TEXT("sequence");
    else
        impure = false;
    if (impure) {
        *error = vnext_assert_err(TEXT("assert-component-impure"),
                                  format("component `{}` declares {} and is not pure for compile-time "
                                         "`assert`: test stateful/networked "
                                         "flows in `app.test.contract` instead",
                                         comp->name, reason),
                                  span);
        return false;
    }

    // Refuse route slot / outlet / navigation verb usage inside pure component assertions.
    if (file->routes.some && component_reads_route(comp, file->routes.value.slot)) {
        *error = vnext_assert_err(
            TEXT("assert-component-impure"),
            format(
                "component `{}` reads `routes` (`{}`) and is not pure for compile-time `assert`: test routed "
                "flows in `app.test.contract` instead",
                comp->name, file->routes.value.slot),
            span);
        return false;
    }

    // Recursively check instantiated child components.
    EACH (n, ast_node_walk(comp->view)) {
        if ((*n)->kind != AST_NODE_USE)
            continue;
        EACH (child, file->components)
            if (slice_equal(child->name, (*n)->use.name)) {
                if (!assert_scenarios_check_component_purity(file, child, span, visited, error))
                    return false;
                break;
            }
    }
    return true;
}

// assert_scenarios.rs:599-621
static bool assert_scenarios_check_do_actions_purity(const struct types_checked *checked, size_t target_idx,
                                                     const struct ast_component *target,
                                                     const struct assert_scenario_decl *sc,
                                                     struct compile_error *error) {
    const struct component_types *ct = &checked->types.components.at[target_idx];
    struct slice_set action_props = {};
    for (uint32_t i = 0; i < target->props.count; i++)
        if (i < ct->props.count && ct->props.at[i].kind == TYPES_TY_ACTION)
            slice_set_add(&action_props, target->props.at[i].name);

    EACH (step, sc->steps) {
        if (step->kind != ASSERT_STEP_DO)
            continue;
        struct slice_set visited = {};
        if (!assert_scenarios_check_action_body_purity(target, step->do_.action, action_props, step->do_.span,
                                                       &visited, error))
            return false;
    }
    return true;
}

// assert_scenarios.rs:623-637
bool assert_scenarios_check_action_body_purity(const struct ast_component *target, struct slice action_name,
                                               struct slice_set action_props, struct syntax_span span,
                                               struct slice_set *visited, struct compile_error *error) {
    if (!slice_set_add(visited, action_name))
        return true;
    EACH (act, target->actions)
        if (slice_equal(act->name, action_name))
            return assert_scenarios_check_stmts_purity(target, act->body, action_name, action_props, span,
                                                       visited, error);
    return true;
}
