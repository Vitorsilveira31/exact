// plan/src/unsettled.rs
#include "plan.h"

// unsettled.rs:145-152, as unsettled.c has it.
static size_t unsettled_own_literal_width(struct generated_operand operand) {
    switch (operand.kind) {
    case GENERATED_OPERAND_U8:
    case GENERATED_OPERAND_ENUM:
        return 1;
    case GENERATED_OPERAND_U16:
        return 2;
    case GENERATED_OPERAND_U32:
    case GENERATED_OPERAND_STR:
    case GENERATED_OPERAND_IDX:
        return 4;
    case GENERATED_OPERAND_F64:
        return 8;
    }
    UNREACHABLE("unknown operand");
}

// unsettled.rs:181-183. skip_literals (unsettled.rs:156-177) is written out here: unsettled.c keeps it static.
// A LoadDerive stops the scan with code left, so the body is not a literal.
bool unsettled_is_own_literal(struct u8_list code) {
    while (code.count) {
        struct opcode_option op = opcode_from_wire(code.at[0]);
        if (!op.some)
            return false;
        if (op.value == OPCODE_LOAD_DERIVE)
            return false;
        switch (op.value) {
        case OPCODE_NUMBER:
        case OPCODE_BOOL:
        case OPCODE_STR:
        case OPCODE_NONE:
        case OPCODE_UNIT:
        case OPCODE_SOME:
        case OPCODE_RETURN:
            break;
        default:
            return false;
        }
        struct u8_list tail = SUBLIST(code, 1, code.count);
        struct generated_operand_list operands = opcode_operands(op.value);
        if (operands.count == 0) {
            code = tail;
        } else if (operands.count == 1) {
            size_t width = unsettled_own_literal_width(operands.at[0]);
            if (width > tail.count)
                return false;
            code = SUBLIST(tail, width, tail.count);
        } else {
            return false;
        }
    }
    return true;
}
