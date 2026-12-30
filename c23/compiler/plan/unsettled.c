// plan/src/unsettled.rs
#include "plan.h"

static const struct derives_row *plan_executable_alias(const struct plan *self, struct u8_list code);
static size_t unsettled_operand_width(struct generated_operand operand);
static struct u8_list_option unsettled_skip_literals(struct u8_list code);
static bool unsettled_is_literal_with_derives(const struct plan *plan, struct u8_list first);

// unsettled.rs:6-8
const struct derives_row *plan_unsettled_body(const struct plan *self, uint32_t index) {
    if (index >= self->derives.count || !self->derives.at[index].unsettled)
        return nullptr;
    return &self->derives.at[index];
}

// unsettled.rs:12-25
struct u8_list_u32_option_option_pair plan_read_code(const struct plan *self, struct u8_list code) {
    struct u32_option_option owner = {};
    for (uint32_t i = 0; i < 64; i++) {
        const struct derives_row *row = plan_executable_alias(self, code);
        if (!row)
            break;
        code = plan_code(self, row->body);
        owner = (struct u32_option_option){true, row->owner};
    }
    return (struct u8_list_u32_option_option_pair){code, owner};
}

// unsettled.rs:28-42
struct u8_list_u32_option_option_pair plan_read_code_at(const struct plan *self, struct plan_code code) {
    struct u8_list bytes = plan_code_at(self, code);
    struct u32_option_option owner = {};
    for (uint32_t i = 0; i < 64; i++) {
        const struct derives_row *row = plan_executable_alias(self, bytes);
        if (!row)
            break;
        bytes = plan_code_at(self, row->body);
        owner = (struct u32_option_option){true, row->owner};
    }
    return (struct u8_list_u32_option_option_pair){bytes, owner};
}

// unsettled.rs:44-50
static const struct derives_row *plan_executable_alias(const struct plan *self, struct u8_list code) {
    if (code.count != 6 || code.at[0] != OPCODE_LOAD_DERIVE || code.at[5] != OPCODE_RETURN)
        return nullptr;
    const uint8_t *b = code.at;
    uint32_t index = (uint32_t)b[1] | (uint32_t)b[2] << 8 | (uint32_t)b[3] << 16 | (uint32_t)b[4] << 24;
    return plan_unsettled_body(self, index);
}

// unsettled.rs:93-104
struct u32_option plan_frame_cut(const struct plan *self, struct u32_option reader, struct u32_option owner) {
    uint32_t cut = 0;
    while (!u32_option_equal(reader, owner)) {
        if (!reader.some)
            return (struct u32_option){};
        reader = plan_region(self, plan_arm(self, reader.value)->region)->arm;
        cut++;
    }
    return (struct u32_option){true, cut};
}

// unsettled.rs:106-141
bool plan_validate_unsettled_in(const struct plan *self, struct u8_list *code, struct plan_error *error) {
    for (uint32_t i = 0; i < self->derives.count; i++) {
        const struct derives_row *row = &self->derives.at[i];
        if (!row->unsettled) {
            if (row->owner.some) {
                *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                             .bad_reference = {TEXT("derives"), i, TEXT("owner")}};
                return false;
            }
            continue;
        }
        struct u8_list bytes = SUBLIST(*code, row->body.offset, row->body.offset + row->body.len);
        struct bytes_reader reader = bytes_reader_new(bytes);
        while (!bytes_reader_is_empty(&reader)) {
            uint8_t wire = 0;
            TRY(bytes_reader_u8(&reader, &wire, error));
            struct opcode_option op = opcode_from_wire(wire);
            if (!op.some)
                UNREACHABLE("validated opcode");
            if (op.value == OPCODE_LOAD_DERIVE) {
                uint32_t n = 0;
                TRY(bytes_reader_u32(&reader, &n, error));
                if (plan_unsettled_body(self, n) && n >= i) {
                    *error = (struct plan_error){.kind = PLAN_ERROR_DERIVE_ORDER, .derive_order = {i, n}};
                    return false;
                }
                continue;
            }
            struct generated_operand_list operands = opcode_operands(op.value);
            EACH (operand, operands) {
                struct u8_list skipped = {};
                TRY(bytes_reader_bytes(&reader, unsettled_operand_width(*operand), &skipped, error));
            }
        }
    }
    return true;
}

// unsettled.rs:145-152
static size_t unsettled_operand_width(struct generated_operand operand) {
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

// unsettled.rs:156-177
static struct u8_list_option unsettled_skip_literals(struct u8_list code) {
    while (code.count) {
        struct opcode_option op = opcode_from_wire(code.at[0]);
        if (!op.some)
            return (struct u8_list_option){};
        if (op.value == OPCODE_LOAD_DERIVE)
            break;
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
            return (struct u8_list_option){};
        }
        struct u8_list tail = SUBLIST(code, 1, code.count);
        struct generated_operand_list operands = opcode_operands(op.value);
        if (operands.count == 0) {
            code = tail;
        } else if (operands.count == 1) {
            size_t width = unsettled_operand_width(operands.at[0]);
            if (width > tail.count)
                return (struct u8_list_option){};
            code = SUBLIST(tail, width, tail.count);
        } else {
            return (struct u8_list_option){};
        }
    }
    return (struct u8_list_option){true, code};
}

// unsettled.rs:188-190
bool unsettled_is_literal(const struct plan *plan, struct u8_list code) {
    struct u8_list_option tail = unsettled_skip_literals(code);
    return tail.some && (tail.value.count == 0 || unsettled_is_literal_with_derives(plan, tail.value));
}

// unsettled.rs:193-223
static bool unsettled_is_literal_with_derives(const struct plan *plan, struct u8_list first) {
    struct plan_code_list bodies = {};
    struct u32_set seen = {};
    struct u8_list body = first;
    for (;;) {
        struct u8_list tail = body;
        for (;;) {
            struct u8_list_option rest = unsettled_skip_literals(tail);
            if (!rest.some)
                return false;
            if (rest.value.count == 0)
                break;
            struct u8_list rest_bytes = rest.value;
            if (rest_bytes.count < 5)
                return false;
            const uint8_t *b = rest_bytes.at;
            uint32_t id = (uint32_t)b[1] | (uint32_t)b[2] << 8 | (uint32_t)b[3] << 16 | (uint32_t)b[4] << 24;
            const struct derives_row *row = plan_unsettled_body(plan, id);
            if (!row)
                return false;
            if (u32_set_add(&seen, id))
                PUSH(&bodies, row->body);
            tail = SUBLIST(rest_bytes, 5, rest_bytes.count);
        }
        struct plan_code *next = POP(&bodies);
        if (!next)
            return true;
        body = plan_code_at(plan, *next);
    }
}
