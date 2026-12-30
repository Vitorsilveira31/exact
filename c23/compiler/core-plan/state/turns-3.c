// engine/core-plan/src/state/turns.rs
#include "../core-plan.h"

// turns.rs:21-45
#if CORE_PLAN_LOCALIZED
struct u32_slice_pair_option_host_facts_option_pair state_state_stage_host_facts_false(
    struct state_state *self, const struct plan *plan, struct host_facts_option facts,
    const struct device *pending) {
    (void)facts;
    struct u32_slice_pair_option locale = {};
    if (plan->locale.some) {
        const struct device *device = pending ? pending : self->locale;
        if (device)
            locale = (struct u32_slice_pair_option){
                true, {plan->locale.value, plan_str(plan, device_table(device))}};
    }
    return (struct u32_slice_pair_option_host_facts_option_pair){.first = locale};
}
#else
struct u32_slice_pair_option_host_facts_option_pair state_state_stage_host_facts_false(
    struct state_state *self, const struct plan *plan, struct host_facts_option facts) {
    (void)self;
    (void)plan;
    (void)facts;
    return (struct u32_slice_pair_option_host_facts_option_pair){};
}
#endif

// turns.rs:65-65
void state_session_set_layout_env_revision(struct state_session *self, uint64_t rev) {
    core_session_set_layout_env_revision(&self->core, rev);
}

#if EXACT_HOST_APPKIT
// turns.rs:72-72
bool state_session_remeasure_text(struct state_session *self, struct core_verdict *error) {
    return core_session_remeasure_text(&self->core, error);
}
#endif

// turns.rs:475-495
bool state_session_refresh_terminal_sources(struct state_session *self, struct slice_list sources, bool *out,
                                            struct action_fault_u32_event_error_trap *error) {
    struct action_intents intents = {};
    for (size_t i = 0; i < self->plan->resources.count; i++) {
        const struct resources_row *row = &self->plan->resources.at[i];
        struct slice name = plan_str(self->plan, row->source);
        if (!sources_runner_owned_source(name) && (sources.count == 0 || slice_list_has(sources, name)))
            size_demand_map_put(&intents.demands, i, DEMAND_REFRESH);
    }
    if (intents.demands.count == 0) {
        *out = false;
        return true;
    }
    struct u32_list settled = {};
    if (!state_session_settle_intents(self, intents, &settled, error))
        return false;
    *out = true;
    return true;
}
