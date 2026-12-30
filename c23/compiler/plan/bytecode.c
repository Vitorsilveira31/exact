// plan/src/bytecode.rs
#include "plan.h"

static bool bytecode_page_call_allowed(enum stdlib function, bool direct);

// Reads one instruction, with the error of its first failed read left to the caller.
static bool decode_instruction(struct bytes_reader *r, struct bytecode_instruction *out) {
    struct plan_error ignored = {};
    struct bytecode_instruction ins = {.pc = bytes_reader_position(r)};
    uint8_t wire;
    if (!bytes_reader_u8(r, &wire, &ignored))
        return false;
    struct opcode_option op = opcode_from_wire(wire);
    if (!op.some)
        return false;
    ins.op = op.value;
    struct generated_operand_list operands = opcode_operands(op.value);
    for (uint32_t i = 0; i < operands.count; i++) {
        switch (operands.at[i].kind) {
        case GENERATED_OPERAND_U8:
        case GENERATED_OPERAND_ENUM: {
            uint8_t v;
            if (!bytes_reader_u8(r, &v, &ignored))
                return false;
            ins.args.at[i] = v;
            break;
        }
        case GENERATED_OPERAND_U16: {
            uint16_t v;
            if (!bytes_reader_u16(r, &v, &ignored))
                return false;
            ins.args.at[i] = v;
            break;
        }
        case GENERATED_OPERAND_U32:
        case GENERATED_OPERAND_STR:
        case GENERATED_OPERAND_IDX: {
            uint32_t v;
            if (!bytes_reader_u32(r, &v, &ignored))
                return false;
            ins.args.at[i] = v;
            break;
        }
        case GENERATED_OPERAND_F64:
            if (!bytes_reader_f64(r, &ins.number, &ignored))
                return false;
            break;
        }
    }
    *out = ins;
    return true;
}

// Decode one instruction, or give the position where decoding failed.
// bytecode.rs:64-97
bool bytecode_decode(struct bytes_reader *r, struct bytecode_instruction *out,
                     struct bytecode_decode_error *error) {
    size_t pc = bytes_reader_position(r);
    if (decode_instruction(r, out))
        return true;
    *error = (struct bytecode_decode_error){pc};
    return false;
}

// The instructions of `r` in order, ending with the first malformed one.
static struct bytecode_instruction_bytecode_decode_error_result_list decode_all(struct bytes_reader r) {
    struct bytecode_instruction_bytecode_decode_error_result_list out = {};
    while (!bytes_reader_is_empty(&r)) {
        struct bytecode_instruction_bytecode_decode_error_result item = {};
        item.ok = bytecode_decode(&r, &item.value, &item.error);
        PUSH(&out, item);
        if (!item.ok)
            break;
    }
    return out;
}

static bool decode_step(struct bytes_reader *r, struct bytecode_instruction *out) {
    struct bytecode_decode_error ignored;
    return bytecode_decode(r, out, &ignored);
}

// bytecode.rs:30-39
bool opcode_reads_mutation(enum opcode self) {
    if (self == OPCODE_PENDING_KEY)
        return true;
    switch (self) {
    case OPCODE_PENDING_MUTATION:
    case OPCODE_FAILED_MUTATION:
    case OPCODE_FAILURE_MUTATION:
        return true;
    default:
        return false;
    }
}

// Every instruction of `code` in order, without following jumps; stops after the first malformed one.
// bytecode.rs:101-103
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_instructions(struct u8_list code) {
    return decode_all(bytes_reader_new(code));
}

// bytecode.rs:105-119
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_instructions_at(struct u8_list code,
                                                                                       size_t pc) {
    return decode_all(bytes_reader_at(code, pc));
}

// bytecode.rs:123-128
// The single 32-bit operand of a load followed immediately by a return.
struct u32_option bytecode_direct(struct u8_list body, enum opcode load) {
    if (body.count != 6)
        return (struct u32_option){};
    const uint8_t *b = body.at;
    if (b[0] != (uint8_t)load || b[5] != (uint8_t)OPCODE_RETURN)
        return (struct u32_option){};
    uint32_t value = (uint32_t)b[1] | (uint32_t)b[2] << 8 | (uint32_t)b[3] << 16 | (uint32_t)b[4] << 24;
    return (struct u32_option){true, value};
}

// bytecode.rs:133-147
// Does the expression return the value on top of the stack unchanged? A helper may drop locals
// and a branch may jump over its alternative. A malformed exit or a backward jump has no answer.
struct bool_option bytecode_returns_value(struct u8_list code, size_t next) {
    struct plan_error ignored = {};
    struct u8_list skipped = {};
    struct bytes_reader reader = bytes_reader_new(code);
    if (!bytes_reader_bytes(&reader, next, &skipped, &ignored))
        return (struct bool_option){};
    for (;;) {
        struct bytecode_instruction step;
        if (!decode_step(&reader, &step))
            return (struct bool_option){};
        switch (step.op) {
        case OPCODE_DROP_LOCAL:
            break;
        case OPCODE_JUMP: {
            size_t position = bytes_reader_position(&reader);
            if (step.args.at[0] < position)
                return (struct bool_option){};
            if (!bytes_reader_bytes(&reader, step.args.at[0] - position, &skipped, &ignored))
                return (struct bool_option){};
            break;
        }
        default:
            return (struct bool_option){true, step.op == OPCODE_RETURN};
        }
    }
}

// bytecode.rs:151-167
// Every instruction of `code` in order: the same as `bytecode_instructions`.
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_instructions_of(struct u8_list code) {
    return decode_all(bytes_reader_new(code));
}

// bytecode.rs:172-185
// At the start of a filter callback, recognize `slot.includes(local)` followed immediately by the
// filter's length. The caller checks the receiver type, the item local and that the length is
// inside the enclosing callback.
struct u32_u16_pair_option bytecode_membership_count(struct bytes_reader body, size_t end) {
    struct bytecode_instruction slot, item, includes, length;
    if (!decode_step(&body, &slot) || !decode_step(&body, &item) || !decode_step(&body, &includes)
        || !decode_step(&body, &length))
        return (struct u32_u16_pair_option){};
    bool match = slot.op == OPCODE_LOAD_SLOT && item.op == OPCODE_LOAD_LOCAL && includes.op == OPCODE_CALL
                 && includes.args.at[0] == STDLIB_INCLUDES && length.pc == end && length.op == OPCODE_CALL
                 && length.args.at[0] == STDLIB_LENGTH;
    if (!match)
        return (struct u32_u16_pair_option){};
    return (struct u32_u16_pair_option){
        true, {.first = (uint32_t)slot.args.at[0], .second = (uint16_t)item.args.at[0]}};
}

// Takes the next instruction, which must be `op`; false when there is none, it is malformed or
// it is another opcode.
static bool take_instruction(struct bytecode_instruction_bytecode_decode_error_result_list list, uint32_t *at,
                             enum opcode op, struct bytecode_instruction *out) {
    if (*at >= list.count)
        return false;
    const struct bytecode_instruction_bytecode_decode_error_result *next = &list.at[(*at)++];
    if (!next->ok || next->value.op != op)
        return false;
    *out = next->value;
    return true;
}

// bytecode.rs:202-231
// Accept only the complete expression. A callback that uses the index, captures another cell or
// applies any other operation runs in the VM.
struct page_projection_option bytecode_page_projection(const struct plan *p, struct u8_list body) {
    struct bytecode_instruction_bytecode_decode_error_result_list code = bytecode_instructions(body);
    uint32_t at = 0;
    struct bytecode_instruction ins, call;
    if (!take_instruction(code, &at, OPCODE_LOAD_RESOURCE, &ins))
        return (struct page_projection_option){};
    uint32_t resource = (uint32_t)ins.args.at[0];
    if (!plan_pagination(p, resource))
        return (struct page_projection_option){};
    if (!take_instruction(code, &at, OPCODE_MAP, &ins))
        return (struct page_projection_option){};
    size_t end = ins.args.at[0];
    if (!take_instruction(code, &at, OPCODE_LOAD_LOCAL, &ins) || ins.args.at[0] != 0)
        return (struct page_projection_option){};
    if (!take_instruction(code, &at, OPCODE_FIELD, &ins))
        return (struct page_projection_option){};
    size_t field = ins.args.at[0];
    if (!take_instruction(code, &at, OPCODE_CALL, &call))
        return (struct page_projection_option){};
    if (!take_instruction(code, &at, OPCODE_RETURN, &ins))
        return (struct page_projection_option){};
    if (call.pc != end || call.args.at[0] != STDLIB_FLAT || at < code.count)
        return (struct page_projection_option){};
    const struct types_row *resource_type = plan_type(p, plan_resource(p, resource)->ty);
    if (!resource_type->elem.some)
        return (struct page_projection_option){};
    const struct types_row *page = plan_type(p, resource_type->elem.value);
    if (field >= page->fields.len)
        return (struct page_projection_option){};
    const struct types_row *list = plan_type(p, plan_field(p, page->fields.start + field)->ty);
    if (page->kind != TYPE_KIND_RECORD || list->kind != TYPE_KIND_LIST)
        return (struct page_projection_option){};
    if (!list->elem.some)
        return (struct page_projection_option){};
    return (struct page_projection_option){
        true,
        {.resource = resource, .field = field, .item = list->elem.value, .pc = call.pc},
    };
}

// bytecode.rs:234-242
// The projection of a settled root derive with a matching list element type.
struct page_projection_option bytecode_page_derive(const struct plan *p, size_t index) {
    if (index >= p->derives.count)
        return (struct page_projection_option){};
    const struct derives_row *row = &p->derives.at[index];
    if (row->unsettled || row->owner.some)
        return (struct page_projection_option){};
    struct page_projection_option view = bytecode_page_projection(p, plan_code_at(p, row->body));
    if (!view.some)
        return (struct page_projection_option){};
    const struct types_row *result = plan_type(p, row->ty);
    bool matches =
        result->kind == TYPE_KIND_LIST && result->elem.some && result->elem.value == view.value.item;
    return matches ? view : (struct page_projection_option){};
}

// Pushes the bodies that supply the derive `id`, unless it is a component's value prop.
static void push_derive_bodies(const struct plan *plan, uint32_t id, const struct derives_row *row,
                               bool inputs, struct plan_code_list *bodies) {
    struct u32_u32_pair_option prop = {};
    if (inputs && row->unsettled)
        prop = plan_component_prop(plan, id);
    if (!prop.some) {
        PUSH(bodies, row->body);
        return;
    }
    EACH (site, plan->component_uses)
        if (site->def == prop.value.first && prop.value.second < site->args.len)
            PUSH(bodies, plan_arg(plan, site->args.start + prop.value.second)->expr);
}

// The instructions that supply an expression: the bodies of its derives, its slots (when `inputs`)
// and the arguments of the component uses that set them. Each body is listed once.
static struct bytecode_instruction_bytecode_decode_error_result_list collect_dependencies(
    const struct plan *plan, struct u8_list code, bool inputs) {
    struct bytecode_instruction_bytecode_decode_error_result_list out = {};
    struct plan_code_list bodies = {};
    struct u32_set seen = {};
    struct bytecode_instruction_bytecode_decode_error_result_list current = bytecode_instructions_of(code);
    uint32_t at = 0;
    for (;;) {
        if (at == current.count) {
            struct plan_code *body = POP(&bodies);
            if (!body)
                return out;
            current = bytecode_instructions_of(plan_code_at(plan, *body));
            at = 0;
            continue;
        }
        const struct bytecode_instruction_bytecode_decode_error_result *next = &current.at[at++];
        PUSH(&out, *next);
        if (!next->ok)
            continue;
        const struct bytecode_instruction *ins = &next->value;
        uint32_t id = (uint32_t)ins->args.at[0];
        if (inputs && ins->op == OPCODE_LOAD_SLOT) {
            if (id < plan->slots.count && plan->slots.at[id].owner.some
                && u32_set_add(&seen, plan->derives.count + id))
                PUSH(&bodies, plan->slots.at[id].init);
        } else if (ins->op == OPCODE_LOAD_DERIVE && id < plan->derives.count) {
            const struct derives_row *row = &plan->derives.at[id];
            if ((inputs || row->unsettled) && u32_set_add(&seen, id))
                push_derive_bodies(plan, id, row, inputs, &bodies);
        }
    }
}

// bytecode.rs:255-260
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_input_instructions(
    const struct plan *plan, struct u8_list code) {
    return collect_dependencies(plan, code, true);
}

// bytecode.rs:262-302
struct bytecode_instruction_bytecode_decode_error_result_list bytecode_dependencies(const struct plan *plan,
                                                                                    struct u8_list code) {
    return collect_dependencies(plan, code, false);
}

// The code of a range of the pool, or false when the range is outside it.
static bool code_range(struct u8_list pool, struct plan_code c, struct u8_list *out) {
    if ((uint64_t)c.offset + c.len > pool.count)
        return false;
    *out = (struct u8_list){pool.at + c.offset, c.len, 0};
    return true;
}

static bool page_key_fail(struct slice field, struct slice *error) {
    *error = field;
    return false;
}

// bytecode.rs:308-314
// Assemble the canonical page identity or name the invalid input field (LLP 1262).
// Lowered bodies resolve shadowing and inline calls. Each reactive read contributes
// its value once, in first-use order, including a derive read as a single value.
// A gate that closes clears the pages itself, so its reads are checked and not kept.
bool bytecode_page_query_key(const struct plan *plan, uint32_t resource, struct plan_code next,
                             struct asm_ *out, struct slice *error) {
    struct u8_list code = plan->code;
    return bytecode_page_query_key_in(plan, &code, resource, next, out, error);
}

// bytecode.rs:316-386
bool bytecode_page_query_key_in(const struct plan *plan, struct u8_list *reader, uint32_t resource,
                                struct plan_code next, struct asm_ *out, struct slice *error) {
    // Each (op, index) pair is one u64 key: the op in the high half.
    struct u64_set seen = {};
    uint32_t seen_total = 0;
    struct u32_set checked = {};
    struct plan_code_list bodies = {};
    struct bool_list direct_bodies = {};
    const struct resources_row *row = plan_resource(plan, resource);
    struct asm_ key = asm__new();
    // The arguments, then the gate, then the next expression, with their parameter counts.
    for (uint32_t group = 0; group < 3; group++) {
        struct slice field = group == 0 ? TEXT("args") : group == 1 ? TEXT("gate") : TEXT("next_expr");
        uint32_t params = group == 0 ? 1 : group == 1 ? 0 : 2;
        uint32_t count = group == 0 ? row->args.len : group == 1 ? row->gate.len : 1;
        uint32_t start = group == 0 ? row->args.start : row->gate.start;
        for (uint32_t k = 0; k < count; k++) {
            struct plan_code code = group == 2 ? next : plan_arg(plan, start + k)->expr;
            // Derives have no page parameters. Only their values enter the key.
            PUSH(&bodies, code);
            PUSH(&direct_bodies, true);
            while (bodies.count) {
                struct plan_code body = *POP(&bodies);
                bool direct = *POP(&direct_bodies);
                struct u8_list bytes = {};
                if (!code_range(*reader, body, &bytes))
                    return page_key_fail(field, error);
                struct bytes_reader r = bytes_reader_new(bytes);
                while (!bytes_reader_is_empty(&r)) {
                    struct bytecode_instruction step;
                    if (!decode_step(&r, &step))
                        return page_key_fail(field, error);
                    uint32_t index = (uint32_t)step.args.at[0];
                    if (step.op == OPCODE_LOAD_PARAM && (!direct || index >= params))
                        return page_key_fail(field, error);
                    switch (step.op) {
                    case OPCODE_CALL: {
                        struct stdlib_option call = stdlib_from_wire((uint8_t)index);
                        if (!call.some || !bytecode_page_call_allowed(call.value, direct))
                            return page_key_fail(field, error);
                        continue;
                    }
                    case OPCODE_LOAD_ITEM:
                    case OPCODE_LOAD_INDEX:
                    case OPCODE_LOAD_BOUND:
                    case OPCODE_NATIVE_PROPS:
                    case OPCODE_STORE_SLOT:
                    case OPCODE_SEND:
                    case OPCODE_COMMAND:
                    case OPCODE_CALL_ACTION_PROP:
                    case OPCODE_REFRESH:
                    case OPCODE_MORE_RESOURCE:
                    case OPCODE_RETRY_RESOURCE:
                    // The query key holds whole reads and has no place for a local key.
                    case OPCODE_SEND_KEY:
                    case OPCODE_PENDING_KEY:
                        return page_key_fail(field, error);
                    case OPCODE_LOAD_SLOT:
                        if (index >= plan->slots.count || plan->slots.at[index].owner.some)
                            return page_key_fail(field, error);
                        break;
                    case OPCODE_LOAD_DERIVE:
                        if (u32_set_add(&checked, index)) {
                            if (index >= plan->derives.count || plan->derives.at[index].owner.some)
                                return page_key_fail(field, error);
                            PUSH(&bodies, plan->derives.at[index].body);
                            PUSH(&direct_bodies, false);
                        }
                        break;
                    case OPCODE_LOAD_RESOURCE:
                    case OPCODE_CURRENT_RESOURCE:
                    case OPCODE_PENDING_RESOURCE:
                    case OPCODE_FAILED_RESOURCE:
                    case OPCODE_FAILURE_RESOURCE:
                    case OPCODE_PENDING_MUTATION:
                    case OPCODE_FAILED_MUTATION:
                    case OPCODE_FAILURE_MUTATION:
                    case OPCODE_HAS_MORE_RESOURCE:
                    case OPCODE_CAPPED_RESOURCE:
                    case OPCODE_PENDING_MORE_RESOURCE:
                    case OPCODE_FAILED_MORE_RESOURCE:
                    case OPCODE_FAILURE_MORE_RESOURCE:
                        break;
                    default:
                        continue;
                    }
                    if (direct && !slice_is(field, "gate")
                        && u64_set_add(&seen, ((uint64_t)step.op << 32) | index)) {
                        seen_total++;
                        struct asm_arg arg = {.kind = ASM_ARG_IDX, .idx = index};
                        asm__op(&key, step.op, (struct asm_arg_list){.at = &arg, .count = 1});
                    }
                }
            }
        }
    }
    asm__list(&key, seen_total);
    *out = key;
    return true;
}

// bytecode.rs:388-408
static bool bytecode_page_call_allowed(enum stdlib function, bool direct) {
    switch (function) {
    // A derive exposes the current shared files as a reactive value.
    case STDLIB_SHARED_FILES:
        return !direct;
    case STDLIB_PERFORMANCE_NOW:
    case STDLIB_FRAME:
    case STDLIB_RANGE_FRAME:
    case STDLIB_MEASURE:
    case STDLIB_ELEMENT_FROM_POINT:
    case STDLIB_ELEMENTS_FROM_POINT:
    case STDLIB_QUERY_SELECTOR_ALL:
    case STDLIB_SCROLL_METRICS:
    case STDLIB_LANG_OF:
    // These callbacks have their own opcodes with inline bodies.
    case STDLIB_MAP:
    case STDLIB_FILTER:
        return false;
    default:
        return true;
    }
}
