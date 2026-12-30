// contract/cli/src/assert_scenarios.rs
#include "driver.h"

static bool assert_scenarios_check_expr_purity(const struct ast_component *target, const struct expr *expr,
                                               struct slice action_name, struct syntax_span span,
                                               struct compile_error *error);

// assert_scenarios.rs:28-30 (NAV_VERBS, the navigation verbs a pure `assert` cannot run)
static bool assert_scenarios_nav_verb(struct slice name) {
    return slice_list_has(ASSERT_SCENARIOS_NAV_VERBS, name);
}

// assert_scenarios.rs:639-748
bool assert_scenarios_check_stmts_purity(const struct ast_component *target, struct stmt_list stmts,
                                         struct slice action_name, struct slice_set action_props,
                                         struct syntax_span span, struct slice_set *visited,
                                         struct compile_error *error) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_SEND:
            *error = vnext_assert_err(TEXT("assert-action-effectful"),
                                      format("action `{}.{}` sends mutation `{}` and cannot run in pure "
                                             "`assert`: test in `app.test.contract`",
                                             target->name, action_name, stmt->send.source),
                                      span);
            return false;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY: {
            struct slice res = stmt->kind == STMT_REFRESH ? stmt->refresh.target
                               : stmt->kind == STMT_MORE  ? stmt->more.target
                                                          : stmt->retry.target;
            *error = vnext_assert_err(TEXT("assert-action-effectful"),
                                      format("action `{}.{}` requests `{}` and cannot run in pure `assert`",
                                             target->name, action_name, res),
                                      span);
            return false;
        }
        case STMT_COMMAND: {
            EACH (arg, stmt->command.args)
                if (!assert_scenarios_check_expr_purity(target, arg, action_name, span, error))
                    return false;
            const struct ast_action *callee = nullptr;
            EACH (action, target->actions)
                if (slice_equal(action->name, stmt->command.name)) {
                    callee = action;
                    break;
                }
            if (callee) {
                if (!assert_scenarios_check_action_body_purity(target, callee->name, action_props, span,
                                                               visited, error))
                    return false;
            } else if (slice_set_has(action_props, stmt->command.name)) {
                *error = vnext_assert_err(
                    TEXT("assert-action-effectful"),
                    format("action `{}.{}` invokes callback prop `{}` which is stubbed in pure `assert`",
                           target->name, action_name, stmt->command.name),
                    span);
                return false;
            } else {
                *error = vnext_assert_err(
                    TEXT("assert-action-effectful"),
                    format("action `{}.{}` invokes host command `{}` and cannot run in pure `assert`",
                           target->name, action_name, stmt->command.name),
                    span);
                return false;
            }
            break;
        }
        case STMT_ASSIGN:
        case STMT_LET: {
            const struct expr *value = stmt->kind == STMT_LET ? &stmt->let.expr : &stmt->assign.expr;
            if (!assert_scenarios_check_expr_purity(target, value, action_name, span, error))
                return false;
            break;
        }
        case STMT_IF:
            if (!assert_scenarios_check_expr_purity(target, &stmt->if_.cond, action_name, span, error))
                return false;
            if (!assert_scenarios_check_stmts_purity(target, stmt->if_.then, action_name, action_props, span,
                                                     visited, error))
                return false;
            if (!assert_scenarios_check_stmts_purity(target, stmt->if_.otherwise, action_name, action_props,
                                                     span, visited, error))
                return false;
            break;
        case STMT_MATCH:
            if (!assert_scenarios_check_expr_purity(target, &stmt->match.subject, action_name, span, error))
                return false;
            if (!assert_scenarios_check_stmts_purity(target, stmt->match.some.second, action_name,
                                                     action_props, span, visited, error))
                return false;
            if (!assert_scenarios_check_stmts_purity(target, stmt->match.none, action_name, action_props,
                                                     span, visited, error))
                return false;
            break;
        case STMT_MATCH_ARMS:
            if (!assert_scenarios_check_expr_purity(target, &stmt->match_arms.subject, action_name, span,
                                                    error))
                return false;
            EACH (arm, stmt->match_arms.arms)
                if (!assert_scenarios_check_stmts_purity(target, arm->body, action_name, action_props, span,
                                                         visited, error))
                    return false;
            break;
        case STMT_CALL:
            EACH (arg, stmt->call.args)
                if (!assert_scenarios_check_expr_purity(target, arg, action_name, span, error))
                    return false;
            if (!assert_scenarios_check_stmts_purity(target, stmt->call.body, action_name, action_props, span,
                                                     visited, error))
                return false;
            break;
        }
    }
    return true;
}

// assert_scenarios.rs:750-787
static bool assert_scenarios_check_expr_purity(const struct ast_component *target, const struct expr *expr,
                                               struct slice action_name, struct syntax_span span,
                                               struct compile_error *error) {
    struct expr_ref_list subs = expr_walk(expr);
    EACH (sub, subs) {
        const struct expr *e = *sub;
        if (e->kind == EXPR_IDENT && slice_is(e->ident.name, "now")) {
            *error = vnext_assert_err(
                TEXT("assert-action-effectful"),
                format("action `{}.{}` reads wall-clock `now` and cannot run in pure `assert`", target->name,
                       action_name),
                span);
            return false;
        }
        if (e->kind == EXPR_CALL
            && (slice_in(e->call.name, "now", "performanceNow", "exactTime", "frame", "measure", "langOf")
                || assert_scenarios_nav_verb(e->call.name))) {
            *error = vnext_assert_err(
                TEXT("assert-action-effectful"),
                format("action `{}.{}` calls effectful `{}(...)` and cannot run in pure `assert`",
                       target->name, action_name, e->call.name),
                span);
            return false;
        }
    }
    return true;
}

// assert_scenarios.rs:789-795
bool assert_scenarios_expr_uses_route(const struct expr *expr, struct slice rslot) {
    struct expr_ref_list subs = expr_walk(expr);
    EACH (sub, subs) {
        const struct expr *e = *sub;
        if (e->kind == EXPR_IDENT && slice_equal(e->ident.name, rslot))
            return true;
        if (e->kind == EXPR_CALL && assert_scenarios_nav_verb(e->call.name))
            return true;
    }
    return false;
}

// assert_scenarios.rs:797-830
bool assert_scenarios_stmts_use_route(struct stmt_list stmts, struct slice rslot) {
    EACH (s, stmts) {
        switch (s->kind) {
        case STMT_ASSIGN:
            if (slice_equal(s->assign.target, rslot)
                || assert_scenarios_expr_uses_route(&s->assign.expr, rslot))
                return true;
            break;
        case STMT_LET:
            if (assert_scenarios_expr_uses_route(&s->let.expr, rslot))
                return true;
            break;
        case STMT_COMMAND:
        case STMT_SEND:
        case STMT_CALL: {
            struct expr_list args = s->kind == STMT_COMMAND ? s->command.args
                                    : s->kind == STMT_SEND  ? s->send.args
                                                            : s->call.args;
            EACH (arg, args)
                if (assert_scenarios_expr_uses_route(arg, rslot))
                    return true;
            const struct expr *key = stmt_send_key(s);
            if (key && assert_scenarios_expr_uses_route(key, rslot))
                return true;
            break;
        }
        case STMT_IF:
            if (assert_scenarios_expr_uses_route(&s->if_.cond, rslot)
                || assert_scenarios_stmts_use_route(s->if_.then, rslot)
                || assert_scenarios_stmts_use_route(s->if_.otherwise, rslot))
                return true;
            break;
        case STMT_MATCH:
            if (assert_scenarios_expr_uses_route(&s->match.subject, rslot)
                || assert_scenarios_stmts_use_route(s->match.some.second, rslot)
                || assert_scenarios_stmts_use_route(s->match.none, rslot))
                return true;
            break;
        case STMT_MATCH_ARMS:
            if (assert_scenarios_expr_uses_route(&s->match_arms.subject, rslot))
                return true;
            EACH (arm, s->match_arms.arms)
                if (assert_scenarios_stmts_use_route(arm->body, rslot))
                    return true;
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
    return false;
}

// assert_scenarios.rs:832-843
struct slice_option assert_scenarios_find_lifted_derive(const struct plan *plan, struct slice orig) {
    struct slice prefix = format("{}#", orig);
    EACH (d, plan->derives)
        if (!d->owner.some && slice_equal(plan_str(plan, d->name), orig))
            return (struct slice_option){true, plan_str(plan, d->name)};
    EACH (d, plan->derives)
        if (!d->owner.some && slice_starts(plan_str(plan, d->name), prefix))
            return (struct slice_option){true, plan_str(plan, d->name)};
    return (struct slice_option){};
}

// assert_scenarios.rs:845-856
struct slice_option assert_scenarios_find_lifted_action(const struct plan *plan, struct slice orig) {
    struct slice prefix = format("{}#", orig);
    EACH (a, plan->actions)
        if (slice_equal(plan_str(plan, a->name), orig))
            return (struct slice_option){true, plan_str(plan, a->name)};
    EACH (a, plan->actions)
        if (slice_starts(plan_str(plan, a->name), prefix))
            return (struct slice_option){true, plan_str(plan, a->name)};
    return (struct slice_option){};
}

// assert_scenarios.rs:858-865
struct slice_plan_value_pair_list assert_scenarios_snapshot_slots(const struct pure_scenario *runner,
                                                                  struct slice_slice_pair_list slot_pairs) {
    struct slice_plan_value_pair_list out = {};
    EACH (pair, slot_pairs) {
        const struct plan_value *value = pure_scenario_slot(runner, pair->second);
        if (value)
            PUSH(&out, {pair->first, plan_value_clone(value)});
    }
    return out;
}

// assert_scenarios.rs:867-876
struct slice assert_scenarios_format_snapshot(struct slice_plan_value_pair_list slots) {
    if (!slots.count)
        return TEXT("(no state)");
    struct slice_list parts = {};
    EACH (slot, slots)
        PUSH(&parts, format("{}={}", slot->first, vnext_format_value(&slot->second)));
    return slice_join(parts, TEXT(", "));
}

// assert_scenarios.rs:878-894
struct slice assert_scenarios_format_slot_diff(struct slice_plan_value_pair_list before,
                                               struct slice_plan_value_pair_list after) {
    struct slice_list changes = {};
    for (uint32_t i = 0; i < before.count && i < after.count; i++) {
        const struct slice_plan_value_pair *b = &before.at[i];
        const struct slice_plan_value_pair *a = &after.at[i];
        struct bool_option same = core_eval_equal(&b->second, &a->second);
        if (!same.some || !same.value)
            PUSH(&changes, format("{}: {} -> {}", b->first, vnext_format_value(&b->second),
                                  vnext_format_value(&a->second)));
    }
    if (!changes.count)
        return format("(unchanged: {})", assert_scenarios_format_snapshot(after));
    return slice_join(changes, TEXT(", "));
}

// assert_scenarios.rs:896-903
bool assert_scenarios_value_is_finite(const struct plan_value *val) {
    switch (val->kind) {
    case PLAN_VALUE_NUMBER:
        return isfinite(val->number);
    case PLAN_VALUE_OPTION:
        return !val->option || assert_scenarios_value_is_finite(val->option);
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        const struct plan_value_list items = val->kind == PLAN_VALUE_LIST ? val->list : val->record;
        EACH (item, items)
            if (!assert_scenarios_value_is_finite(item))
                return false;
        return true;
    }
    default:
        return true;
    }
}

// assert_scenarios.rs:905-954
bool assert_scenarios_check_state_invariants(const struct ast_file *file, struct slice comp_name,
                                             struct slice_plan_value_pair_list slots, size_t turn,
                                             struct slice action, struct syntax_span span,
                                             struct compile_error *error) {
    const struct v_next_syntax *vn = name_spans_vnext(&file->names);
    EACH (slot, slots) {
        const struct plan_value *val = &slot->second;
        if (!assert_scenarios_value_is_finite(val)) {
            *error = vnext_assert_err(TEXT("assert-state-failed"),
                                      format("turn {} (`{}`): state `{}.{}` became non-finite (`{}`)", turn,
                                             action, comp_name, slot->first, vnext_format_value(val)),
                                      span);
            return false;
        }
        if (!vn)
            continue;
        EACH (r, vn->refinements) {
            if (r->target.kind != REFINEMENT_TARGET_STATE)
                continue;
            if (!slice_equal(r->target.state.component, comp_name)
                || !slice_equal(r->target.state.state, slot->first))
                continue;
            bool ok = true;
            if (r->kind.kind == REFINEMENT_KIND_RANGE && val->kind == PLAN_VALUE_NUMBER)
                ok = isfinite(val->number) && val->number >= r->kind.range.min
                     && val->number <= r->kind.range.max;
            else if (r->kind.kind == REFINEMENT_KIND_NON_EMPTY && val->kind == PLAN_VALUE_STR)
                ok = val->str.length > 0;
            else if (r->kind.kind == REFINEMENT_KIND_NON_EMPTY && val->kind == PLAN_VALUE_LIST)
                ok = val->list.count > 0;
            if (!ok) {
                *error = vnext_assert_err(
                    TEXT("assert-state-failed"),
                    format("turn {} (`{}`): state `{}.{}` violated `where` refinement with value `{}`", turn,
                           action, comp_name, slot->first, vnext_format_value(val)),
                    span);
                return false;
            }
        }
    }
    return true;
}
