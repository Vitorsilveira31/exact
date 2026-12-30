// plan/src/bytecode/stack.rs
#ifndef COMPILER_PLAN_BYTECODE_TRACE_H
#define COMPILER_PLAN_BYTECODE_TRACE_H
#include "../plan.h"

struct stack_trace {
    void *context;
    struct stack_input_option (*read)(void *context, struct bytecode_instruction step);
    void (*inspect)(void *context, struct bytecode_instruction step, struct type_kind_detail_pair_list stack);
};

struct type_kind_detail_pair_option stack_types_trace(struct stack_types *self, const struct plan *plan,
                                                      struct u8_list code, struct stack_trace trace);
#endif
