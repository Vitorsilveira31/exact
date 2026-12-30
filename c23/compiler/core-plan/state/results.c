// engine/core-plan/src/state/results.rs
#include "../core-plan.h"

// results.rs:22-26
const struct results_visits VISITS = {
    core_route_routes_top_visit,
    core_route_routes_top_entry,
    core_route_routes_visit_pairs,
};

static bool results_fail(enum action_fault_u32_event_error_trap_kind kind,
                         struct action_fault_u32_event_error_trap *error) {
    *error = (struct action_fault_u32_event_error_trap){.kind = kind};
    return false;
}

static bool results_equivalent(void *context, const struct plan_value *a, const struct plan_value *b) {
    (void)context;
    return core_eval_equivalent(a, b);
}

// results.rs:36-102
bool results_intent_stage(struct results_intent self, const struct plan *plan, struct state_state *state,
                          const struct instances_context_plan_value *context, const struct plan_value *next,
                          struct slice_u32_plan_value_map_map *locals, struct slice_list *journal,
                          struct u64_u64_pair_results_receiver_pair_option *out,
                          struct action_fault_u32_event_error_trap *error) {
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (!routing.some)
        return results_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER, error);
    struct core_route_routes *routes = routing.value.first;
    const struct results_visits *visits = &routing.value.second.operations->visits;
    const struct plan_value *current = &state->graph.slots.at[plan->router.value].value;
    struct u64_option from = visits->top(routes, current);
    if (!from.some)
        return results_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED, error);
    struct u64_option to = visits->top(routes, next);
    if (!to.some)
        return results_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED, error);
    if (from.value == to.value) {
        *out = (struct u64_u64_pair_results_receiver_pair_option){};
        return true;
    }
    const struct plan_value *top = visits->entry(routes, current);
    struct u16_option cut = instances_context_plan_value_cut(context, (struct u32_option){});
    uint32_t depths = cut.some ? cut.value : 0;
    bool entered = false;
    for (uint16_t depth = 0; depth < depths && !entered; depth++) {
        struct plan_value_ref_size_pair_option item = instances_context_plan_value_item(context, depth);
        entered = item.some && top && plan_value_equal(item.value.first, top);
    }
    if (!entered)
        return results_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED, error);
    if (self.kind == RESULTS_INTENT_PUSH) {
        const struct actions_row *row = plan_action(plan, self.push);
        if (!row->writes.len)
            return results_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED, error);
        uint32_t write = row->writes.start;
        struct slice_option address =
            instances_context_plan_value_owner_address(context, plan_write(plan, write)->slot);
        if (!address.some)
            return results_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED, error);
        struct u64_u64_pair pair = {from.value, to.value};
        struct results_receiver receiver = {address.value, self.push};
        *out = (struct u64_u64_pair_results_receiver_pair_option){true, {pair, receiver}};
        return true;
    }
    struct results_receiver *receiver =
        u64_u64_pair_results_receiver_map_get(state->receivers, (struct u64_u64_pair){to.value, from.value});
    if (!receiver) {
        *out = (struct u64_u64_pair_results_receiver_pair_option){};
        return true;
    }
    struct instances_context_plan_value_option owner = {};
    if (state->region.some)
        owner = instances_instances_plan_value_mounted_context(&state->region.value.live, receiver->address);
    if (!owner.some) {
        *out = (struct u64_u64_pair_results_receiver_pair_option){};
        return true;
    }
    struct plan_value_list args = LIST_OF(struct plan_value_list, self.back);
    struct image scope = image_new(UINT32_MAX, state, (struct size_plan_value_map){});
    scope.context = instances_context_plan_value_clone(&owner.value);
    struct actions_call call = {};
    TRY(actions_call_new(plan, receiver->action, args, &call, error));
    TRY(image_evaluate(&scope, plan, call, error));
    struct action_intents turn = {};
    TRY(image_intents(scope, &turn, error));
    settlement_last_writes(&turn.writes);
    EACH (write, turn.writes) {
        uint32_t id = write->first;
        const struct slots_row *slot = plan_slot(plan, id);
        enum value_error err;
        if (!core_eval_check_value(plan, slot->ty, &write->second, false, &err)) {
            *error = action_fault_u32_event_error_trap_write(err, plan_str(plan, slot->name));
            return false;
        }
        struct core_fault fault;
        if (!instances_context_plan_value_stage(&owner.value, locals, id, write->second, results_equivalent,
                                                nullptr, &fault))
            return results_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED, error);
    }
    EXTEND(journal, turn.journal);
    *out = (struct u64_u64_pair_results_receiver_pair_option){};
    return true;
}

// results.rs:106-123
void state_state_commit_results(struct state_state *self, const struct plan *plan,
                                struct u64_u64_pair_results_receiver_pair_option opening) {
    if (opening.some)
        u64_u64_pair_results_receiver_map_put(&self->receivers, opening.value.first, opening.value.second);
    if (!self->receivers.count)
        return;
    const struct plan_value *current = &self->graph.slots.at[plan->router.value].value;
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(self);
    if (!routing.some)
        UNREACHABLE("a plan with receivers has a router");
    struct u64_u64_pair_set pairs =
        routing.value.second.operations->visits.pairs(routing.value.first, current);
    RETAIN(
        entry, &self->receivers,
        u64_u64_pair_set_has(pairs, entry->key) && self->region.some
            && instances_instances_plan_value_mounted_context(&self->region.value.live, entry->value.address)
                   .some);
}
