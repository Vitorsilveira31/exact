// The `{:?}` text of types of core.h: what messages and tests show.
#include "core.h"

void slot_id_debug(struct builder *b, struct slot_id x) {
    put(b, TEXT("SlotId { "));
    put(b, TEXT("slot: "));
    put_format(b, "{}", x.slot);
    put(b, TEXT(", generation: "));
    put_format(b, "{}", x.generation);
    put(b, TEXT(" }"));
}

void door_verdict_debug(struct builder *b, enum door_verdict x) {
    switch (x) {
    case DOOR_VERDICT_BUSY:
        put(b, TEXT("Busy"));
        break;
    case DOOR_VERDICT_SUSPENDED:
        put(b, TEXT("Suspended"));
        break;
    case DOOR_VERDICT_INVALID_IDENTITY:
        put(b, TEXT("InvalidIdentity"));
        break;
    case DOOR_VERDICT_WRONG_CLASS:
        put(b, TEXT("WrongClass"));
        break;
    case DOOR_VERDICT_WRONG_SEQUENCE:
        put(b, TEXT("WrongSequence"));
        break;
    }
}

void layout_refusal_key_debug(struct builder *b, enum layout_refusal_key x) {
    switch (x) {
    case LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT:
        put(b, TEXT("GridTrackLimit"));
        break;
    case LAYOUT_REFUSAL_KEY_WRITING_MODE:
        put(b, TEXT("WritingMode"));
        break;
    case LAYOUT_REFUSAL_KEY_UNLINKED_FLEX:
        put(b, TEXT("UnlinkedFlex"));
        break;
    case LAYOUT_REFUSAL_KEY_UNLINKED_GRID:
        put(b, TEXT("UnlinkedGrid"));
        break;
    case LAYOUT_REFUSAL_KEY_UNLINKED_INLINE:
        put(b, TEXT("UnlinkedInline"));
        break;
    case LAYOUT_REFUSAL_KEY_UNLINKED_COLUMNS:
        put(b, TEXT("UnlinkedColumns"));
        break;
    case LAYOUT_REFUSAL_KEY_UNLINKED_SOLVER:
        put(b, TEXT("UnlinkedSolver"));
        break;
    case LAYOUT_REFUSAL_KEY_SPACE:
        put(b, TEXT("Space"));
        break;
    case LAYOUT_REFUSAL_KEY_FRAGMENTATION:
        put(b, TEXT("Fragmentation"));
        break;
    case LAYOUT_REFUSAL_KEY_LENGTH:
        put(b, TEXT("Length"));
        break;
    case LAYOUT_REFUSAL_KEY_LEAF:
        put(b, TEXT("Leaf"));
        break;
    case LAYOUT_REFUSAL_KEY_NODE:
        put(b, TEXT("Node"));
        break;
    case LAYOUT_REFUSAL_KEY_FONT_RANGE:
        put(b, TEXT("FontRange"));
        break;
    case LAYOUT_REFUSAL_KEY_REVERSE_SCROLL:
        put(b, TEXT("ReverseScroll"));
        break;
#if EXACT_LAYOUT_DIAGNOSTICS
    case LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS:
        put(b, TEXT("UnstableInsets"));
        break;
#endif
    }
}

void core_fault_debug(struct builder *b, struct core_fault x) {
    switch (x.kind) {
    case CORE_FAULT_DIV_BY_ZERO:
        put(b, TEXT("DivByZero"));
        break;
    case CORE_FAULT_CYCLE_DETECTED:
        put(b, TEXT("CycleDetected"));
        break;
    case CORE_FAULT_INVALID_PHASE:
        put(b, TEXT("InvalidPhase"));
        break;
    case CORE_FAULT_STEP_BUDGET_EXCEEDED:
        put(b, TEXT("StepBudgetExceeded"));
        break;
    case CORE_FAULT_DEPTH_BUDGET_EXCEEDED:
        put(b, TEXT("DepthBudgetExceeded"));
        break;
    case CORE_FAULT_TYPE_MISMATCH:
        put(b, TEXT("TypeMismatch"));
        break;
    case CORE_FAULT_OUT_OF_BOUNDS:
        put(b, TEXT("OutOfBounds"));
        break;
    case CORE_FAULT_ALLOCATION_REFUSED:
        put(b, TEXT("AllocationRefused"));
        break;
    case CORE_FAULT_RESOURCE_EXHAUSTED:
        put(b, TEXT("ResourceExhausted"));
        break;
    case CORE_FAULT_INVALID_PLAN:
        put(b, TEXT("InvalidPlan"));
        break;
    case CORE_FAULT_MALFORMED_RECORD:
        put(b, TEXT("MalformedRecord"));
        break;
    case CORE_FAULT_MALFORMED_STYLE:
        put(b, TEXT("MalformedStyle"));
        break;
    case CORE_FAULT_INTEGER_OVERFLOW:
        put(b, TEXT("IntegerOverflow"));
        break;
    case CORE_FAULT_STALE_SLOT:
        put(b, TEXT("StaleSlot"));
        break;
    case CORE_FAULT_STALE_BASE:
        put(b, TEXT("StaleBase"));
        break;
    case CORE_FAULT_BUDGET_EXCEEDED:
        put(b, TEXT("BudgetExceeded"));
        break;
    case CORE_FAULT_STALE_SCOPE:
        put(b, TEXT("StaleScope"));
        break;
    case CORE_FAULT_SENDS_WAITING:
        put(b, TEXT("SendsWaiting"));
        break;
    case CORE_FAULT_LAYOUT_REFUSED:
        put(b, TEXT("LayoutRefused("));
        layout_refusal_key_debug(b, x.layout_refused);
        put(b, TEXT(")"));
        break;
    }
}

void refusal_cause_debug(struct builder *b, struct refusal_cause x) {
    switch (x.kind) {
    case REFUSAL_CAUSE_FAULT:
        put(b, TEXT("Fault("));
        core_fault_debug(b, x.fault);
        put(b, TEXT(")"));
        break;
    }
}

void core_verdict_debug(struct builder *b, struct core_verdict x) {
    switch (x.kind) {
    case CORE_VERDICT_DOOR:
        put(b, TEXT("Door("));
        door_verdict_debug(b, x.door);
        put(b, TEXT(")"));
        break;
    case CORE_VERDICT_RESOURCE_EXHAUSTED:
        put(b, TEXT("ResourceExhausted"));
        break;
    case CORE_VERDICT_REFUSED:
        put(b, TEXT("Refused("));
        refusal_cause_debug(b, x.refused);
        put(b, TEXT(")"));
        break;
    }
}
