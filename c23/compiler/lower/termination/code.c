// contract/lower/src/termination/code.rs
#include "../lower.h"

enum : size_t { MAX_SNAPSHOT = 256 };

static bool code_return_at_end(struct bytes_reader *body);
static struct evaluation termination_pass_unknown_evaluation(struct termination_pass *self,
                                                             struct u32_option action,
                                                             struct termination_input reason);

// code.rs:48-62
struct scope_key lower_code_scope_key(struct lower_code_scope self) {
    if (self.action.some)
        return (struct scope_key){SCOPE_KEY_ACTION, .action = self.action.value};
    if (self.member.some) {
        if (self.previous_cursor.some)
            return (struct scope_key){SCOPE_KEY_CONTINUATION, .continuation = self.member.value.first};
        return (struct scope_key){SCOPE_KEY_MEMBER, .member = self.member.value.first};
    }
    if (self.frames.count)
        return (struct scope_key){SCOPE_KEY_ROW, .row = LAST(self.frames)->region};
    return (struct scope_key){SCOPE_KEY_ROOT};
}

// code.rs:81-84
struct lower_values_value_list_option code_state_take(struct code_state *self, size_t n) {
    if (n > self->stack.count)
        return (struct lower_values_value_list_option){};
    uint32_t at = self->stack.count - n;
    struct lower_values_value_list taken = COPY(SUBLIST(self->stack, at, self->stack.count));
    self->stack.count = at;
    return (struct lower_values_value_list_option){true, taken};
}

// code.rs:86-89
bool code_state_discard(struct code_state *self, size_t n) {
    if (n > self->stack.count)
        return false;
    self->stack.count -= n;
    return true;
}

// code.rs:91-93
size_t code_state_size(const struct code_state *self) {
    return self->stack.count + self->locals.count;
}

// code.rs:108-122
struct code_page code_page_advance(struct code_page self, const struct code_instruction *ins) {
    if (ins->op == OPCODE_LOAD_SLOT) {
        if ((self.kind == CODE_PAGE_START && self.start == ins->args.at[0])
            || (self.kind == CODE_PAGE_REPEATED && self.repeated == ins->args.at[0]))
            return (struct code_page){CODE_PAGE_REPEATED, .repeated = ins->args.at[0]};
        return (struct code_page){CODE_PAGE_START, .start = ins->args.at[0]};
    }
    if (self.kind == CODE_PAGE_REPEATED && ins->op == OPCODE_NUMBER && ins->number >= 0.0
        && ins->number <= (double)UINT32_MAX)
        return (struct code_page){CODE_PAGE_WIDTH, .width = (uint64_t)ceil(ins->number)};
    if (self.kind == CODE_PAGE_WIDTH && ins->op == OPCODE_ADD)
        return (struct code_page){CODE_PAGE_END, .end = self.width};
    return (struct code_page){CODE_PAGE_NONE};
}

// code.rs:132-148
struct code_instruction_option code_instruction_read(struct bytes_reader *r) {
    struct plan_error ignored;
    uint8_t wire;
    if (!bytes_reader_u8(r, &wire, &ignored))
        return (struct code_instruction_option){};
    struct opcode_option op = opcode_from_wire(wire);
    if (!op.some)
        return (struct code_instruction_option){};
    struct code_instruction ins = {.op = op.value};
    struct generated_operand_list operands = opcode_operands(op.value);
    for (uint32_t i = 0; i < operands.count && i < 3; i++) {
        switch (operands.at[i].kind) {
        case GENERATED_OPERAND_U8:
        case GENERATED_OPERAND_ENUM: {
            uint8_t v;
            if (!bytes_reader_u8(r, &v, &ignored))
                return (struct code_instruction_option){};
            ins.args.at[i] = v;
            break;
        }
        case GENERATED_OPERAND_U16: {
            uint16_t v;
            if (!bytes_reader_u16(r, &v, &ignored))
                return (struct code_instruction_option){};
            ins.args.at[i] = v;
            break;
        }
        case GENERATED_OPERAND_U32:
        case GENERATED_OPERAND_STR:
        case GENERATED_OPERAND_IDX:
            if (!bytes_reader_u32(r, &ins.args.at[i], &ignored))
                return (struct code_instruction_option){};
            break;
        case GENERATED_OPERAND_F64:
            if (!bytes_reader_f64(r, &ins.number, &ignored))
                return (struct code_instruction_option){};
            break;
        }
    }
    return (struct code_instruction_option){true, ins};
}

// code.rs:152-186
struct u64_option code_guarded_length(const struct plan *plan, struct u32_option arm, struct plan_code list) {
    if (!arm.some)
        return (struct u64_option){};
    const struct regions_row *guard = plan_region(plan, plan_arm(plan, arm.value)->region);
    if (guard->kind != REGION_KIND_WHEN || !guard->arms.len || guard->arms.start != arm.value)
        return (struct u64_option){};

    struct bytes_reader list_reader = bytes_reader_new(plan_code(plan, list));
    struct code_instruction_option slot_read = code_instruction_read(&list_reader);
    if (!slot_read.some || slot_read.value.op != OPCODE_LOAD_SLOT || !code_return_at_end(&list_reader))
        return (struct u64_option){};
    struct code_instruction slot = slot_read.value;

    struct bytes_reader body = bytes_reader_new(plan_code(plan, guard->subject));
    struct code_instruction steps[4];
    for (uint32_t i = 0; i < 4; i++) {
        struct code_instruction_option step = code_instruction_read(&body);
        if (!step.some)
            return (struct u64_option){};
        steps[i] = step.value;
    }
    struct code_instruction read = steps[0], length = steps[1], constant = steps[2], compare = steps[3];
    if (!code_return_at_end(&body) || read.op != OPCODE_LOAD_SLOT || read.args.at[0] != slot.args.at[0]
        || length.op != OPCODE_CALL)
        return (struct u64_option){};
    struct stdlib_option f = stdlib_from_wire((uint8_t)length.args.at[0]);
    if (!f.some || f.value != STDLIB_LENGTH || constant.op != OPCODE_NUMBER
        || !(constant.number >= 0.0 && constant.number <= (double)UINT32_MAX))
        return (struct u64_option){};

    if (compare.op == OPCODE_LE)
        return (struct u64_option){true, (uint64_t)floor(constant.number)};
    if (compare.op == OPCODE_LT) {
        uint64_t bound = (uint64_t)ceil(constant.number);
        return (struct u64_option){true, bound ? bound - 1 : 0};
    }
    return (struct u64_option){};
}

// code.rs:188-190
static bool code_return_at_end(struct bytes_reader *body) {
    struct code_instruction_option ins = code_instruction_read(body);
    return ins.some && ins.value.op == OPCODE_RETURN && bytes_reader_is_empty(body);
}

// code.rs:193-251
struct evaluation termination_pass_evaluate(struct termination_pass *self, struct plan_code code,
                                            struct lower_code_scope scope) {
    if (code.len == 0) {
        struct termination_input input = {.kind = TERMINATION_INPUT_PLAN_VALUE};
        return (struct evaluation){.value = termination_pass_opaque(self, input), .steps = ZERO};
    }
    struct u32_u32_pair key = {code.offset, code.len};
    struct scope_key scope_id = lower_code_scope_key(scope);
    values_graph_count(&self->graph, 1);
    struct cached *cached = u32_u32_pair_cached_map_get(self->code_cache, key);
    struct evaluation_termination_input_result_option previous = {};
    if (cached) {
        previous = cached->general;
        if (!previous.some) {
            struct evaluation_termination_input_result *found =
                scope_key_evaluation_termination_input_result_map_get(cached->scopes, scope_id);
            if (found)
                previous = (struct evaluation_termination_input_result_option){true, *found};
        }
    }

    struct evaluation_termination_input_result result;
    if (previous.some) {
        result = previous.value;
    } else {
        bool reads_scope = false;
        struct bytes_reader reader = bytes_reader_new(plan_code(self->plan, code));
        struct lower_code_scope inner = scope;
        inner.code_offset = code.offset;
        self->analysis_limit = (struct termination_input_option){};
        struct evaluation_option block =
            termination_pass_block(self, &reader, code.len, inner, (struct code_state){}, 0, &reads_scope);
        if (block.some) {
            result = (struct evaluation_termination_input_result){.ok = true, .value = block.value};
        } else {
            struct termination_input_option limit = TAKE(&self->analysis_limit);
            struct termination_input reason = {.kind = TERMINATION_INPUT_ANALYSIS_INCOMPLETE};
            if (limit.some)
                reason = limit.value;
            result = (struct evaluation_termination_input_result){.ok = false, .error = reason};
        }
        struct cached *entry = u32_u32_pair_cached_map_entry(&self->code_cache, key, nullptr);
        if (reads_scope)
            scope_key_evaluation_termination_input_result_map_put(&entry->scopes, scope_id, result);
        else
            entry->general = (struct evaluation_termination_input_result_option){true, result};
    }
    if (result.ok)
        return result.value;
    return termination_pass_unknown_evaluation(self, scope.action, result.error);
}

// code.rs:253-267
static struct evaluation termination_pass_unknown_evaluation(struct termination_pass *self,
                                                             struct u32_option action,
                                                             struct termination_input reason) {
    if (action.some) {
        const struct actions_row *row = plan_action(self->plan, action.value);
        for (uint32_t w = row->writes.start; w < row->writes.start + row->writes.len; w++) {
            values_graph_count(&self->graph, 1);
            uint32_t slot = plan_write(self->plan, w)->slot;
            struct termination_input input = {.kind = TERMINATION_INPUT_SLOT, .slot = slot};
            termination_pass_record_write(self, slot, termination_pass_opaque(self, input));
        }
    }
    struct lower_values_value value = termination_pass_opaque(self, reason);
    return (struct evaluation){.value = value, .steps = value.size};
}

// code.rs:269-288
struct code_state_option termination_pass_merge(struct termination_pass *self, struct code_state a,
                                                struct code_state b) {
    if (a.stack.count != b.stack.count || a.locals.count != b.locals.count)
        return (struct code_state_option){};
    if (code_state_size(&a) > MAX_SNAPSHOT) {
        self->analysis_limit =
            (struct termination_input_option){true, {.kind = TERMINATION_INPUT_ANALYSIS_SNAPSHOT_LIMIT}};
        return (struct code_state_option){};
    }
    values_graph_count(&self->graph, code_state_size(&a));
    a.steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, a.steps, b.steps);
    for (uint32_t i = 0; i < a.stack.count + a.locals.count; i++) {
        struct lower_values_value *x = i < a.stack.count ? &a.stack.at[i] : &a.locals.at[i - a.stack.count];
        struct lower_values_value y = i < b.stack.count ? b.stack.at[i] : b.locals.at[i - b.stack.count];
        *x = termination_pass_join(self, *x, y);
    }
    return (struct code_state_option){true, a};
}

// code.rs:290-306
bool termination_pass_arrival(struct termination_pass *self, struct size_code_state_pair_list *targets,
                              size_t target, struct code_state state) {
    // The next forward jump is last, so ordinary instructions only
    // inspect that target even inside nested branches.
    uint32_t low = 0, high = targets->count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (targets->at[mid].first > target)
            low = mid + 1;
        else
            high = mid;
    }
    if (low < targets->count && targets->at[low].first == target) {
        struct code_state previous = TAKE(&targets->at[low].second);
        struct code_state_option merged = termination_pass_merge(self, previous, state);
        if (!merged.some)
            return false;
        targets->at[low].second = merged.value;
        return true;
    }
    INSERT(targets, low, ((struct size_code_state_pair){target, state}));
    return true;
}

// code.rs:308-322
bool termination_pass_join_at(struct termination_pass *self, struct size_code_state_pair_list *targets,
                              size_t pc, struct code_state_option *state) {
    struct size_code_state_pair *last = LAST(*targets);
    if (last && last->first == pc) {
        struct size_code_state_pair arrived = *POP(targets);
        struct code_state_option previous = TAKE(state);
        if (!previous.some) {
            *state = (struct code_state_option){true, arrived.second};
            return true;
        }
        struct code_state_option merged = termination_pass_merge(self, previous.value, arrived.second);
        if (!merged.some)
            return false;
        *state = merged;
    }
    return true;
}
