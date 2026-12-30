// engine/core/src/vm/action.rs
#include "../../core-regions/core-regions.h"

struct argument_context {
    struct slice action, name;
};

// action.rs:55-58
static struct action_fault_u32_event_error_trap argument_wrong_type(void *context) {
    const struct argument_context *c = context;
    return (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARGUMENT_TYPE,
        .argument_type = {c->action, c->name},
    };
}

// action.rs:54-59
struct action_fault_u32_event_error_trap action_fault_u32_event_error_trap_argument(enum value_error err,
                                                                                    struct slice action,
                                                                                    struct slice name) {
    struct argument_context context = {action, name};
    return action_fault_u32_event_error_trap_boundary(err, name, argument_wrong_type, &context);
}

struct slot_context {
    struct slice name;
};

// action.rs:61
static struct action_fault_u32_event_error_trap write_wrong_type(void *context) {
    const struct slot_context *c = context;
    return (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_SLOT_TYPE,
        .slot_type = {c->name},
    };
}

// action.rs:60-62
struct action_fault_u32_event_error_trap action_fault_u32_event_error_trap_write(enum value_error err,
                                                                                 struct slice name) {
    struct slot_context context = {name};
    return action_fault_u32_event_error_trap_boundary(err, name, write_wrong_type, &context);
}

// action.rs:63-69
struct action_fault_u32_event_error_trap action_fault_u32_event_error_trap_boundary(
    enum value_error err, struct slice name,
    struct action_fault_u32_event_error_trap (*wrong_type)(void *context), void *context) {
    switch (err) {
    case VALUE_ERROR_TYPE:
        return wrong_type(context);
    case VALUE_ERROR_NON_FINITE:
        return (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_VALUE,
            .non_finite_value = {name},
        };
    case VALUE_ERROR_STRING_TOO_LONG:
        return (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_STRING_TOO_LONG,
            .string_too_long = {name},
        };
    }
    UNREACHABLE("value error");
}

// action.rs:78-84
uint64_t action_held_bits(double n) {
    return isnan(n) ? ONE_NAN : double_bits(n);
}
