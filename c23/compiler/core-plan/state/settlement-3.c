// engine/core-plan/src/state/settlement.rs
#include "../core-plan.h"

// settlement.rs:1317-1326
struct core_fault settlement_region_fault(
    const struct plan *plan, struct rows_failure failure,
    struct core_fault (*refuse)(void *context, struct action_fault_u32_event_error_trap, struct core_fault),
    void *context) {
    if (failure.kind == ROWS_FAILURE_TRAP)
        return refuse(context, settlement_region_refusal(plan, failure.trap),
                      (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
    return failure.fault;
}
