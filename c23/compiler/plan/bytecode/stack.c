// plan/src/bytecode/stack.rs
#include "../plan.h"

static const struct type_kind_detail_pair NO_ITEM = {TYPE_KIND_UNIT, {.kind = DETAIL_EMPTY}};

static bool stack_locals_in_scope(struct u8_list code,
                                  void (*filter)(void *context, struct bytes_reader, size_t, uint32_t),
                                  void *context);

// stack.rs:14-32
bool stack_inputs_in_scope(struct u8_list code, bool (*available)(void *context, enum opcode, size_t),
                           void *context) {
    bool check_flow = false;
    struct bytecode_instruction_bytecode_decode_error_result_list steps = bytecode_instructions(code);
    EACH (step, steps) {
        if (!step->ok)
            return false;
        size_t arg = step->value.args.at[0];
        switch (step->value.op) {
        case OPCODE_LOAD_SLOT:
        case OPCODE_LOAD_DERIVE:
        case OPCODE_LOAD_PARAM:
        case OPCODE_LOAD_ITEM:
        case OPCODE_LOAD_INDEX:
        case OPCODE_LOAD_BOUND:
            if (!available(context, step->value.op, arg))
                return false;
            break;
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_NONE:
        case OPCODE_JUMP_IF_FALSE:
            if (arg == code.count)
                check_flow = true;
            break;
        case OPCODE_LOAD_LOCAL:
        case OPCODE_BIND_LOCAL:
        case OPCODE_DROP_LOCAL:
        case OPCODE_MAP:
        case OPCODE_FILTER:
            check_flow = true;
            break;
        default:
            break;
        }
    }
    return !check_flow || stack_locals_in_scope(code, nullptr, nullptr);
}

struct stack_membership_search {
    const struct plan *plan;
    bool found;
};

static void stack_membership_filter(void *context, struct bytes_reader body, size_t end, uint32_t depth) {
    struct stack_membership_search *search = context;
    struct u32_u16_pair_option membership = bytecode_membership_count(body, end);
    if (!membership.some)
        return;
    const struct plan *plan = search->plan;
    if (membership.value.second != depth || membership.value.first >= plan->slots.count)
        return;
    if (plan_type(plan, plan->slots.at[membership.value.first].ty)->kind == TYPE_KIND_LIST)
        search->found = true;
}

// stack.rs:35-50
// Only link the index when a filter searches a list for its current item.
bool stack_uses_membership_count(const struct plan *plan, struct u8_list code) {
    bool has_filter = false;
    EACH (op, code) {
        if (*op == OPCODE_FILTER)
            has_filter = true;
    }
    if (!has_filter)
        return false;
    struct stack_membership_search search = {plan, false};
    stack_locals_in_scope(code, stack_membership_filter, &search);
    return search.found;
}

// A path that reaches `target` with `depth` locals. Inside a callback the path must end at the
// callback's end with the callback's floor, and every other path into `target` must agree.
static bool stack_reach(struct u32_list *depths, size_t target, uint32_t depth,
                        const struct size_u32_pair *callback) {
    if (target >= depths->count)
        return false;
    uint32_t *incoming = &depths->at[target];
    if (callback) {
        if (target == callback->first)
            return depth == callback->second;
        if (*incoming != UINT32_MAX && *incoming != depth)
            return false;
    }
    if (depth < *incoming)
        *incoming = depth;
    return true;
}

// stack.rs:54-113
static bool stack_locals_in_scope(struct u8_list code,
                                  void (*filter)(void *context, struct bytes_reader, size_t, uint32_t),
                                  void *context) {
    struct bytes_reader reader = bytes_reader_new(code);
    struct u32_list depths = {};
    for (uint32_t i = 0; i <= code.count; i++)
        PUSH(&depths, UINT32_MAX);
    depths.at[0] = 0;
    struct size_u32_pair_list callbacks = {};
    while (!bytes_reader_is_empty(&reader)) {
        struct bytecode_instruction step = {};
        struct bytecode_decode_error decode_error = {};
        if (!bytecode_decode(&reader, &step, &decode_error))
            return false;
        while (callbacks.count && LAST(callbacks)->first == step.pc)
            POP(&callbacks);
        uint32_t depth = depths.at[step.pc];
        if (depth == UINT32_MAX)
            continue;
        size_t arg = step.args.at[0];
        switch (step.op) {
        case OPCODE_LOAD_LOCAL:
            if (arg >= depth)
                return false;
            break;
        case OPCODE_BIND_LOCAL:
            depth += 1;
            break;
        case OPCODE_DROP_LOCAL:
            if (depth <= (callbacks.count ? LAST(callbacks)->second : 0))
                return false;
            depth -= 1;
            break;
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_JUMP_IF_NONE:
        case OPCODE_MAP:
        case OPCODE_FILTER:
            if (!stack_reach(&depths, arg, depth, LAST(callbacks)))
                return false;
            if (step.op == OPCODE_JUMP)
                continue;
            if (step.op == OPCODE_MAP || step.op == OPCODE_FILTER) {
                if (filter && step.op == OPCODE_FILTER && (!callbacks.count || arg < LAST(callbacks)->first))
                    filter(context, reader, arg, depth);
                // An empty list skips the body. Each iteration adds item and index.
                if (arg <= bytes_reader_position(&reader))
                    return false;
                depth += 2;
                PUSH(&callbacks, {arg, depth});
            }
            break;
        case OPCODE_RETURN:
            if (callbacks.count)
                return false;
            continue;
        default:
            break;
        }
        if (!stack_reach(&depths, bytes_reader_position(&reader), depth, LAST(callbacks)))
            return false;
    }
    return depths.at[code.count] == UINT32_MAX;
}

// stack.rs:123-125
bool stack_fits_kind(struct type_kind_detail_pair value, enum type_kind kind) {
    return value.first == kind || (value.first == NO_ITEM.first && value.second.kind == NO_ITEM.second.kind);
}

// stack.rs:157-159
bool stack_enum_member(const struct plan *p, uint32_t ty, struct str_id member) {
    return plan_field_index(p, ty, plan_str(p, member)).some;
}

// stack.rs:162-193
bool stack_type_fits(const struct plan *p, uint32_t source, uint32_t target) {
    uint32_t from = source, to = target;
    for (uint32_t i = 0; i <= BYTECODE_MAX_VALUE_DEPTH; i++) {
        if (from == to)
            return true;
        const struct types_row *a = plan_type(p, from);
        const struct types_row *b = plan_type(p, to);
        if (a->kind != b->kind)
            return false;
        if (a->kind == TYPE_KIND_STRING) {
            if (b->fields.len == 0)
                return true;
            if (a->fields.len == 0)
                return false;
            for (uint32_t f = a->fields.start; f < a->fields.start + a->fields.len; f++) {
                if (!stack_enum_member(p, to, plan_field(p, f)->name))
                    return false;
            }
            return true;
        }
        if (a->kind != TYPE_KIND_LIST && a->kind != TYPE_KIND_OPTION)
            return false;
        struct u32_option maximum = plan_list_maximum(p, to);
        if (maximum.some) {
            struct u32_option source_maximum = plan_list_maximum(p, from);
            if (!source_maximum.some || source_maximum.value > maximum.value)
                return false;
        }
        if (!a->elem.some || !b->elem.some)
            return false;
        from = a->elem.value;
        to = b->elem.value;
    }
    return false;
}

// stack.rs:195-202
struct detail stack_item(const struct plan *p, uint32_t ty) {
    const struct types_row *row = plan_type(p, ty);
    if (row->kind == TYPE_KIND_STRING && row->fields.len)
        return (struct detail){.kind = DETAIL_TYPED, .typed = ty};
    if (row->kind == TYPE_KIND_BOOL || row->kind == TYPE_KIND_NUMBER || row->kind == TYPE_KIND_STRING)
        return (struct detail){.kind = DETAIL_SCALAR, .scalar = row->kind};
    return (struct detail){.kind = DETAIL_TYPED, .typed = ty};
}

// stack.rs:205-214
struct type_kind_detail_pair stack_declared(const struct plan *p, uint32_t ty) {
    const struct types_row *row = plan_type(p, ty);
    struct detail detail = {.kind = DETAIL_PLAIN};
    if (row->kind == TYPE_KIND_RECORD)
        detail = (struct detail){.kind = DETAIL_TYPED, .typed = ty};
    else if (row->kind == TYPE_KIND_STRING && row->fields.len)
        detail = (struct detail){.kind = DETAIL_TYPED, .typed = ty};
    else if (row->kind == TYPE_KIND_LIST && plan_list_maximum(p, ty).some)
        detail = (struct detail){.kind = DETAIL_BOUNDED, .bounded = ty};
    else if (row->elem.some)
        detail = stack_item(p, row->elem.value);
    return (struct type_kind_detail_pair){row->kind, detail};
}

// stack.rs:259-261
bool stack_branch_equal(const struct stack_branch *self, const struct stack_branch *other) {
    return self->target.first == other->target.first && self->target.second == other->target.second;
}

// stack.rs:267-269
int stack_branch_compare(const struct stack_branch *self, const struct stack_branch *other) {
    // The max-heap visits the nearest target first, then the innermost callback at that offset.
    if (self->target.first != other->target.first)
        return self->target.first < other->target.first ? 1 : -1;
    if (self->target.second != other->target.second)
        return self->target.second < other->target.second ? -1 : 1;
    return 0;
}

// stack.rs:297-304
struct u64_option stack_payload_count(struct bytecode_instruction step, enum type_kind kind) {
    if (step.op == OPCODE_LIST && kind == TYPE_KIND_LIST)
        return (struct u64_option){true, step.args.at[0]};
    if (step.op == OPCODE_SOME && kind == TYPE_KIND_OPTION)
        return (struct u64_option){true, 1};
    if (step.op == OPCODE_NONE && kind == TYPE_KIND_OPTION)
        return (struct u64_option){true, 0};
    return (struct u64_option){};
}

// stack.rs:309-351
// Read an index, a declared payload or a homogeneous literal without building a stack. The caller
// checks the frame and any named source.
struct stack_input_option stack_input_direct_payload(
    const struct plan *p, const struct regions_row *source, enum opcode op,
    struct stack_input_option (*read)(void *context, enum opcode, uint32_t), void *context) {
    if (op == OPCODE_LOAD_INDEX)
        return (struct stack_input_option){
            true, {STACK_INPUT_KNOWN, .known = {TYPE_KIND_NUMBER, {.kind = DETAIL_PLAIN}}}};
    enum type_kind container;
    if (op == OPCODE_LOAD_ITEM)
        container = TYPE_KIND_LIST;
    else if (op == OPCODE_LOAD_BOUND)
        container = TYPE_KIND_OPTION;
    else
        return (struct stack_input_option){};
    struct u8_list body = plan_code_at(p, source->subject);
    const enum opcode loads[] = {OPCODE_LOAD_SLOT, OPCODE_LOAD_DERIVE};
    for (size_t i = 0; i < 2; i++) {
        struct u32_option id = bytecode_direct(body, loads[i]);
        if (!id.some)
            continue;
        struct stack_input_option input = read(context, loads[i], id.value);
        if (!input.some || input.value.kind != STACK_INPUT_DECLARED)
            return (struct stack_input_option){};
        const struct types_row *row = plan_type(p, input.value.declared);
        if (row->kind != container || !row->elem.some)
            return (struct stack_input_option){};
        return (struct stack_input_option){true, {STACK_INPUT_DECLARED, .declared = row->elem.value}};
    }
    struct bytecode_instruction_bytecode_decode_error_result_list steps = bytecode_instructions(body);
    size_t pos = 0;
    struct type_kind_option kind = {};
    uint32_t count = 0;
    for (;;) {
        if (pos >= steps.count)
            return (struct stack_input_option){};
        const struct bytecode_instruction_bytecode_decode_error_result *item = &steps.at[pos++];
        if (!item->ok)
            return (struct stack_input_option){};
        const struct bytecode_instruction *step = &item->value;
        enum type_kind next_kind;
        if (step->op == OPCODE_BOOL)
            next_kind = TYPE_KIND_BOOL;
        else if (step->op == OPCODE_STR)
            next_kind = TYPE_KIND_STRING;
        else if (step->op == OPCODE_NUMBER && isfinite(step->number))
            next_kind = TYPE_KIND_NUMBER;
        else if (step->op == OPCODE_NEG && kind.some && kind.value == TYPE_KIND_NUMBER)
            continue;
        else {
            struct u64_option payload = stack_payload_count(*step, container);
            if (payload.some && payload.value == count)
                break;
            return (struct stack_input_option){};
        }
        if (kind.some && kind.value != next_kind)
            return (struct stack_input_option){};
        kind = (struct type_kind_option){true, next_kind};
        count += 1;
    }
    if (pos >= steps.count)
        return (struct stack_input_option){};
    const struct bytecode_instruction_bytecode_decode_error_result *last = &steps.at[pos++];
    if (!last->ok || last->value.op != OPCODE_RETURN || pos != steps.count || !kind.some)
        return (struct stack_input_option){};
    return (struct stack_input_option){true,
                                       {STACK_INPUT_KNOWN, .known = {kind.value, {.kind = DETAIL_PLAIN}}}};
}

// stack.rs:354-360
struct type_kind_option stack_input_kind(struct stack_input self, const struct plan *p) {
    switch (self.kind) {
    case STACK_INPUT_DECLARED:
        return (struct type_kind_option){true, plan_type(p, self.declared)->kind};
    case STACK_INPUT_KNOWN:
        return (struct type_kind_option){true, self.known.first};
    case STACK_INPUT_PENDING:
        return (struct type_kind_option){};
    }
    UNREACHABLE("stack input kind");
}

// stack.rs:370-372
struct expression_option resume_mode(const struct resume *self) {
    if (!self->value)
        return (struct expression_option){};
    return (struct expression_option){true, self->value->mode};
}

// The walk of an expression needs no observer.
static void stack_no_inspect(void *context, struct bytecode_instruction step,
                             struct type_kind_detail_pair_list stack) {
    (void)context;
    (void)step;
    (void)stack;
}

// stack.rs:405-415
struct type_kind_detail_pair_option stack_types_expression_false(
    struct stack_types *self, const struct plan *plan, struct u8_list code, enum expression mode,
    struct u32_option expected, struct resume *resume,
    struct stack_input_option (*resolve)(void *context, struct bytecode_instruction,
                                         struct type_kind_detail_pair_option, size_t),
    void *context) {
    return stack_types_walk_false_false(self, plan, code, mode, expected, resume, resolve, context,
                                        stack_no_inspect, nullptr);
}

// stack.rs:405-415
struct type_kind_detail_pair_option stack_types_expression_true(
    struct stack_types *self, const struct plan *plan, struct u8_list code, enum expression mode,
    struct u32_option expected, struct resume *resume,
    struct stack_input_option (*resolve)(void *context, struct bytecode_instruction,
                                         struct type_kind_detail_pair_option, size_t),
    void *context) {
    return stack_types_walk_true_false(self, plan, code, mode, expected, resume, resolve, context,
                                       stack_no_inspect, nullptr);
}
