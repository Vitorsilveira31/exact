// engine/core-eval/src/steps.rs
#include "core-eval.h"

// The refusal of a malformed instruction at `pc`: the trap that Rust's `Trap::Malformed` gives.
static bool steps_malformed(size_t pc, struct trap *error) {
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

// Passes each symbol to the host's callback and resolves the step's handler.
struct steps_symbols {
    void (*symbol)(void *context, enum opcode, struct stdlib_option, struct slice);
    void *context;
};

static void steps_no_symbol(void *context, enum opcode op, struct stdlib_option call, struct slice name) {
    (void)context;
    (void)op;
    (void)call;
    (void)name;
}

static bool steps_symbol_step(void *context, enum opcode op, struct stdlib_option call,
                              struct core_eval_operation *out, struct slice *error) {
    struct steps_symbols *s = context;
    struct slice name;
    if (op == OPCODE_FILTER && call.some && call.value == STDLIB_INCLUDES) {
        *out = (struct core_eval_operation){callback_membership_count};
        name = TEXT("op::membership_count");
    } else if (call.some) {
        struct core_eval_operation_slice_pair_option found = calls_resolve_call(call.value);
        if (!found.some) {
            *error = format("stdlib.{}", stdlib_name(call.value));
            return false;
        }
        *out = found.value.first;
        name = found.value.second;
    } else {
        struct core_eval_operation_slice_pair_option found = core_eval_select(op);
        if (!found.some) {
            struct builder b = {};
            put(&b, TEXT("opcode."));
            opcode_debug(&b, op);
            *error = built(&b);
            return false;
        }
        *out = found.value.first;
        name = found.value.second;
    }
    s->symbol(s->context, op, call, name);
    return true;
}

// steps.rs:5-19
bool steps_instruction(struct bytes_reader *r, struct opcode_u64_x3_pair *out, struct trap *error) {
    size_t pc = bytes_reader_position(r);
    struct plan_error reader_error = {};
    uint8_t wire;
    if (!bytes_reader_u8(r, &wire, &reader_error))
        return steps_malformed(pc, error);
    struct opcode_option op = opcode_from_wire(wire);
    if (!op.some)
        return steps_malformed(pc, error);
    struct u64_x3 args = {};
    struct generated_operand_list operands = opcode_operands(op.value);
    // Only the first three operands are read: the Rust zips them with an array of three.
    for (uint32_t i = 0; i < operands.count && i < 3; i++) {
        switch (operands.at[i].kind) {
        case GENERATED_OPERAND_U8:
        case GENERATED_OPERAND_ENUM: {
            uint8_t v;
            if (!bytes_reader_u8(r, &v, &reader_error))
                return steps_malformed(pc, error);
            args.at[i] = v;
            break;
        }
        case GENERATED_OPERAND_U16: {
            uint16_t v;
            if (!bytes_reader_u16(r, &v, &reader_error))
                return steps_malformed(pc, error);
            args.at[i] = v;
            break;
        }
        case GENERATED_OPERAND_U32:
        case GENERATED_OPERAND_IDX:
        case GENERATED_OPERAND_STR: {
            uint32_t v;
            if (!bytes_reader_u32(r, &v, &reader_error))
                return steps_malformed(pc, error);
            args.at[i] = v;
            break;
        }
        case GENERATED_OPERAND_F64: {
            double v;
            if (!bytes_reader_f64(r, &v, &reader_error))
                return steps_malformed(pc, error);
            args.at[i] = double_bits(v);
            break;
        }
        }
    }
    *out = (struct opcode_u64_x3_pair){op.value, args};
    return true;
}

// steps.rs:21-79
bool steps_resolve(struct u8_list bytes, bool counts,
                   bool (*handler)(void *context, enum opcode, struct stdlib_option,
                                   struct core_eval_operation *out, struct slice *error),
                   void *context, struct core_eval_step_list *out, struct slice *error) {
    struct bytes_reader r = bytes_reader_new(bytes);
    struct core_eval_step_list steps = {};
    struct size_list jumps = {};
    while (!bytes_reader_is_empty(&r)) {
        size_t pc = bytes_reader_position(&r);
        struct opcode_u64_x3_pair decoded = {};
        struct trap trap_error = {};
        if (!steps_instruction(&r, &decoded, &trap_error)) {
            *error = format("Malformed {{ pc: {} }}", trap_error.malformed.pc);
            return false;
        }
        enum opcode op = decoded.first;
        struct u64_x3 args = decoded.second;
        struct stdlib_option call = {};
        if (op == OPCODE_CALL) {
            call = stdlib_from_wire((uint8_t)args.at[0]);
            if (!call.some) {
                *error = TEXT("invalid roster operand");
                return false;
            }
        }
        // The pair is a distinct link key in products that share a handler
        // table. Leave the callback and length steps available to other paths.
        struct stdlib_option handler_call = call;
        if (counts && op == OPCODE_FILTER
            && bytecode_membership_count(bytes_reader_clone(&r), args.at[0]).some)
            handler_call = (struct stdlib_option){true, STDLIB_INCLUDES};
        struct core_eval_operation run = {};
        if (!handler(context, op, handler_call, &run, error))
            return false;
        if (op == OPCODE_JUMP || op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE || op == OPCODE_MAP
            || op == OPCODE_FILTER)
            PUSH(&jumps, steps.count);
        uint64_t operand;
        if (op == OPCODE_NE) {
            operand = 1;
        } else if (op == OPCODE_SEND) {
            if (args.at[0] >= UINT64_C(1) << 24 || args.at[1] >= UINT64_C(1) << 24) {
                *error = TEXT("send.operand-range");
                return false;
            }
            operand = (args.at[0] << 40) | (args.at[1] << 16) | args.at[2];
        } else if (op == OPCODE_COMMAND || op == OPCODE_CALL_ACTION_PROP) {
            operand = (args.at[0] << 16) | (args.at[1] & 0xffff);
        } else {
            operand = call.some ? stdlib_arity(call.value) : args.at[0];
        }
        struct core_eval_step step = {run.call, pc, operand};
        PUSH(&steps, step);
    }
    EACH (index, jumps) {
        struct core_eval_step *step = &steps.at[*index];
        size_t target = step->operand;
        if (target <= step->pc) {
            *error = format("backward jump at {}", step->pc);
            return false;
        }
        uint32_t next;
        if (target == bytes.count) {
            next = steps.count;
        } else {
            uint32_t lo = 0, hi = steps.count;
            while (lo < hi) {
                uint32_t mid = lo + (hi - lo) / 2;
                if (steps.at[mid].pc < target)
                    lo = mid + 1;
                else
                    hi = mid;
            }
            if (lo == steps.count || steps.at[lo].pc != target) {
                *error = format("invalid jump target {}", target);
                return false;
            }
            next = lo;
        }
        step->operand = next;
    }
    *out = steps;
    return true;
}

// steps.rs:82-99
bool steps_resolve_symbols(struct u8_list bytes, const struct plan *plan,
                           void (*symbol)(void *context, enum opcode, struct stdlib_option, struct slice),
                           void *context, struct core_eval_step_list *out, struct slice *error) {
    bool counts = !plan || stack_uses_membership_count(plan, bytes);
    struct steps_symbols symbols = {symbol, context};
    return steps_resolve(bytes, counts, steps_symbol_step, &symbols, out, error);
}

// steps.rs:111-113
bool steps_lower(struct u8_list bytes, struct core_eval_step_list *out, struct slice *error) {
    return steps_resolve_symbols(bytes, nullptr, steps_no_symbol, nullptr, out, error);
}
