// The `{:?}` text of types of core-regions.h: what messages and tests show.
#include "core-regions.h"

void event_error_debug(struct builder *b, const struct event_error *x) {
    switch (x->kind) {
    case EVENT_ERROR_UNKNOWN_TARGET:
        put(b, TEXT("UnknownTarget("));
        slot_id_debug(b, x->unknown_target);
        put(b, TEXT(")"));
        break;
    case EVENT_ERROR_MISSING_HANDLER:
        put(b, TEXT("MissingHandler("));
        event_kind_debug(b, x->missing_handler);
        put(b, TEXT(")"));
        break;
    case EVENT_ERROR_CONTROL_PAYLOAD:
        put(b, TEXT("ControlPayload("));
        put_text_debug(b, x->control_payload);
        put(b, TEXT(")"));
        break;
    case EVENT_ERROR_VIEW_PAYLOAD:
        put(b, TEXT("ViewPayload("));
        put_text_debug(b, x->view_payload);
        put(b, TEXT(")"));
        break;
    case EVENT_ERROR_ARGUMENT:
        put(b, TEXT("Argument("));
        trap_debug(b, &x->argument);
        put(b, TEXT(")"));
        break;
    }
}

void action_fault_u32_event_error_trap_debug(struct builder *b, const struct action_fault_u32_event_error_trap *x) {
    switch (x->kind) {
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_UNKNOWN_ACTION:
        put(b, TEXT("UnknownAction("));
        put_format(b, "ActionsId({})", x->unknown_action);
        put(b, TEXT(")"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT:
        put(b, TEXT("Event("));
        event_error_debug(b, &x->event);
        put(b, TEXT(")"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP:
        put(b, TEXT("Trap("));
        trap_debug(b, &x->trap);
        put(b, TEXT(")"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE:
        put(b, TEXT("Core("));
        core_verdict_debug(b, x->core);
        put(b, TEXT(")"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE:
        put(b, TEXT("MalformedStyle { "));
        put(b, TEXT("binding: "));
        put_format(b, "{}", x->malformed_style.binding);
        put(b, TEXT(" }"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARITY:
        put(b, TEXT("Arity { "));
        put(b, TEXT("action: "));
        put_text_debug(b, x->arity.action);
        put(b, TEXT(", expected: "));
        put_format(b, "{}", x->arity.expected);
        put(b, TEXT(", actual: "));
        put_format(b, "{}", x->arity.actual);
        put(b, TEXT(" }"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARGUMENT_TYPE:
        put(b, TEXT("ArgumentType { "));
        put(b, TEXT("action: "));
        put_text_debug(b, x->argument_type.action);
        put(b, TEXT(", param: "));
        put_text_debug(b, x->argument_type.param);
        put(b, TEXT(" }"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_VALUE:
        put(b, TEXT("NonFiniteValue { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->non_finite_value.name);
        put(b, TEXT(" }"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_DERIVE:
        put(b, TEXT("NonFiniteDerive { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->non_finite_derive.name);
        put(b, TEXT(" }"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_SLOT_TYPE:
        put(b, TEXT("SlotType { "));
        put(b, TEXT("slot: "));
        put_text_debug(b, x->slot_type.slot);
        put(b, TEXT(" }"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_STRING_TOO_LONG:
        put(b, TEXT("StringTooLong { "));
        put(b, TEXT("name: "));
        put_text_debug(b, x->string_too_long.name);
        put(b, TEXT(" }"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_CLOCK:
        put(b, TEXT("NonFiniteClock"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_CLOCK_OUT_OF_RANGE:
        put(b, TEXT("ClockOutOfRange"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_TASK_INTERVAL:
        put(b, TEXT("TaskInterval"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER:
        put(b, TEXT("MissingRouter"));
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED:
        put(b, TEXT("RouterRefused"));
        break;
    }
}
