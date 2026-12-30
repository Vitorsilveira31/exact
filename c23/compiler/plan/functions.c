// plan/src/functions.rs
#include "plan.h"

// functions.rs:9-15
void plan_each_code(const struct plan *self, void (*f)(void *context, struct plan_code), void *context) {
    plan_each_step_body(self, f, context);
    EACH (row, self->functions)
        f(context, row->body);
}

static bool plan_functions_bad(uint32_t row, struct slice field, struct plan_error *error) {
    *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                 .bad_reference = {TEXT("functions"), row, field}};
    return false;
}

// Whether `op` may run in a function body: `last` tells that no instruction follows it, and `depth` is the
// number of values on the stack before it. Sets how many values it pops and pushes.
static bool plan_function_effect(const struct bytecode_instruction *op, bool last, size_t depth,
                                 uint16_t arity, size_t *pops, size_t *pushes) {
    switch (op->op) {
    case OPCODE_NUMBER:
        *pops = 0;
        *pushes = 1;
        return isfinite(op->number);
    case OPCODE_LOAD_LOCAL:
        *pops = 0;
        *pushes = 1;
        return op->args.at[0] < arity;
    case OPCODE_NEG:
        *pops = 1;
        *pushes = 1;
        return true;
    case OPCODE_ADD:
    case OPCODE_SUB:
    case OPCODE_MUL:
    case OPCODE_DIV:
    case OPCODE_REM:
        *pops = 2;
        *pushes = 1;
        return true;
    case OPCODE_RETURN:
        *pops = 1;
        *pushes = 0;
        return last && depth == 1;
    default:
        return false;
    }
}

// functions.rs:22-56
bool plan_validate_functions_in(const struct plan *self, struct u8_list *code, struct plan_error *error) {
    for (uint32_t i = 0; i < self->functions.count; i++) {
        const struct functions_row *row = &self->functions.at[i];
        if (row->arity == 0)
            return plan_functions_bad(i, TEXT("arity"), error);
        if ((uint64_t)row->body.offset + row->body.len > code->count)
            return plan_functions_bad(i, TEXT("body"), error);
        struct u8_list bytes = {.at = code->at + row->body.offset, .count = row->body.len};
        size_t depth = 0;
        bool returned = false;
        struct bytecode_instruction_bytecode_decode_error_result_list ops = bytecode_instructions(bytes);
        for (uint32_t k = 0; k < ops.count; k++) {
            const struct bytecode_instruction_bytecode_decode_error_result *item = &ops.at[k];
            if (!item->ok)
                return plan_functions_bad(i, TEXT("body"), error);
            const struct bytecode_instruction *op = &item->value;
            size_t pops, pushes;
            if (!plan_function_effect(op, k + 1 == ops.count, depth, row->arity, &pops, &pushes))
                return plan_functions_bad(i, TEXT("body"), error);
            returned = op->op == OPCODE_RETURN;
            if (depth < pops)
                return plan_functions_bad(i, TEXT("body"), error);
            depth = depth - pops + pushes;
        }
        if (!returned)
            return plan_functions_bad(i, TEXT("body"), error);
    }
    return true;
}
