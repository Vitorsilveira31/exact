// engine/core-plan/src/code_wheel.rs
#include "core-plan.h"

// code_wheel.rs:6-21
struct bool_option wheel_consumption(const struct plan *plan, uint32_t id) {
    struct u8_list bytes = plan_read_code_at(plan, plan_action(plan, id)->body).first;
    bool straight = true;
    EACH (ins, code_scan_instructions(bytes)) {
        switch (ins->op) {
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_JUMP_IF_NONE:
        case OPCODE_RETURN:
            straight = false;
            break;
        case OPCODE_COMMAND:
            if (slice_is(plan_str(plan, (struct str_id){(uint32_t)ins->args.at[0]}), "preventDefault"))
                return straight ? (struct bool_option){true, true} : (struct bool_option){};
            break;
        default:
            break;
        }
    }
    return (struct bool_option){true, false};
}

// code_wheel.rs:23-34
bool wheel_conditional_wheel_veto(const struct plan *plan, enum admission_host host, struct slice key) {
    if (!(WHEEL_ROWS && host == ADMISSION_HOST_APP_KIT && slice_is(key, "command.preventDefault")))
        return false;
    EACH (h, plan->handlers) {
        if (h->event == EVENT_KIND_WHEEL && !wheel_consumption(plan, h->action).some)
            return true;
    }
    return false;
}
