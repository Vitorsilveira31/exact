// engine/core-engine/src/refusal.rs
#include "core-engine.h"

// refusal.rs:48-50
struct model_refusal_option core_engine_core_engine_resize_refusal(struct core_engine_core_engine *self) {
    return turn_log_resize_refusal(&self->log);
}

// refusal.rs:149-188
struct slice action_refusal_message(const struct action_refusal *self, const struct plan *plan) {
    if (self->retry) {
        if (self->action.some)
            return format("Continuation `{}` remains due. Retry when a turn can be reserved.",
                          plan_str(plan, plan_action(plan, self->action.value)->name));
        return TEXT("The waiting send remains due. Retry when a turn can be reserved.");
    }
#if CORE_ENGINE_DEVELOPMENT
    if (self->detail.some)
        return self->detail.value;
#endif
    if (self->error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP && self->error.trap.kind == TRAP_READER)
        return trap_message(&self->error.trap, plan);
    struct slice detail = {};
    switch (self->error.kind) {
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP:
        detail = trap_message(&self->error.trap, plan);
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_VALUE:
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_DERIVE: {
        struct builder b = {};
        put(&b, TEXT("NonFiniteValue { name: "));
        put_text_debug(&b, self->error.non_finite_value.name);
        put(&b, TEXT(" }"));
        return built(&b);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE:
        return field_style_refusal(plan, self->error.malformed_style.binding);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_SLOT_TYPE:
        detail = format("the write to `{}` has the wrong type", self->error.slot_type.slot);
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARGUMENT_TYPE:
        detail = format("argument `{}` has the wrong type", self->error.argument_type.param);
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED:
        detail = TEXT("the router it writes is refused");
        break;
    default:
        if (self->error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE
            && self->error.core.kind == CORE_VERDICT_REFUSED
            && self->error.core.refused.kind == REFUSAL_CAUSE_FAULT
            && self->error.core.refused.fault.kind == CORE_FAULT_LAYOUT_REFUSED) {
            enum layout_refusal_key key = self->error.core.refused.fault.layout_refused;
            detail = format("{}: {}", layout_refusal_key_key(key), layout_refusal_key_fix(key));
        } else {
            struct builder b = {};
            action_fault_u32_event_error_trap_debug(&b, &self->error);
            detail = built(&b);
        }
        break;
    }
    if (self->action.some && self->action.value < plan->actions.count)
        return format("Action `{}` refused because {}",
                      plan_str(plan, plan->actions.at[self->action.value].name), detail);
    return detail;
}
