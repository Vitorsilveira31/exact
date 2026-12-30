// engine/core-plan/src/state/timers.rs
#include "../core-plan.h"

// timers.rs:145-224
bool timers_transition_false(const struct plan *p, struct state_state *state, size_t index,
                             const struct timer_slot *slot, struct image *scope, double now_ms,
                             struct timer_update_option *out,
                             struct action_fault_u32_event_error_trap *error) {
    return timers_transition(p, state, index, slot, scope, now_ms, out, error);
}

// timers.rs:516-601
bool timers_reconcile_false(const struct plan *p, struct state_state *state,
                            struct instances_instances_plan_value_ref_list live,
                            struct size_plan_value_map changes, struct slice_u32_plan_value_map_map locals,
                            struct size_core_data_question_map_option questions, double now_ms,
                            struct size_slice_pair_timers_instance_map *out,
                            struct action_fault_u32_event_error_trap *error) {
    return timers_reconcile(p, state, live, changes, locals, questions, now_ms, out, error);
}
