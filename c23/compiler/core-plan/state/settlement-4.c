// engine/core-plan/src/state/settlement.rs
#include "../core-plan.h"

// settlement.rs:1331-1343
struct action_fault_u32_event_error_trap settlement_region_refusal(const struct plan *plan, struct trap e) {
    if (e.kind != TRAP_SLOT_VALUE)
        return (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP,
                                                          .trap = e};
    enum value_error cause = e.slot_value.typed ? VALUE_ERROR_NON_FINITE : VALUE_ERROR_TYPE;
    return action_fault_u32_event_error_trap_write(cause,
                                                   plan_str(plan, plan->slots.at[e.slot_value.slot].name));
}

// settlement.rs:1346-1351
static int last_writes_by_slot(const void *a, const void *b) {
    const struct u32_plan_value_pair *x = a, *y = b;
    return (x->first > y->first) - (x->first < y->first);
}

void settlement_last_writes(struct u32_plan_value_pair_list *writes) {
    // Stable sorting keeps the final write first within each slot.
    REVERSE(writes);
    SORT(writes, last_writes_by_slot);
    DEDUP(writes, last_writes_by_slot);
}
