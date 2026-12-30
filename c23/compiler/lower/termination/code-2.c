// contract/lower/src/termination/code.rs
#include "../lower.h"

enum : size_t { MAX_SNAPSHOT = 256 };

static void termination_pass_note_iteration(struct termination_pass *self, struct lower_code_scope scope,
                                            size_t pc);

// Pops the top value of `work` into `out`; false when the stack is empty.
static bool block_pop(struct code_state *work, struct lower_values_value *out) {
    struct lower_values_value *top = POP(&work->stack);
    if (top)
        *out = *top;
    return top != nullptr;
}

// code.rs:324-631
struct evaluation_option termination_pass_block(struct termination_pass *self, struct bytes_reader *reader,
                                                size_t end, struct lower_code_scope scope,
                                                struct code_state state, size_t depth, bool *reads_scope) {
    struct code_state_option current = {true, state};
    struct size_code_state_pair_list targets = {};
    struct lower_values_value_option returned = {};
    size_t returned_steps = ZERO;
    struct code_page page = {CODE_PAGE_NONE};
    while (bytes_reader_position(reader) < end) {
        size_t pc = bytes_reader_position(reader);
        struct size_code_state_pair *last = LAST(targets);
        if (last && last->first == pc)
            page = (struct code_page){CODE_PAGE_NONE};
        if (!termination_pass_join_at(self, &targets, pc, &current))
            return (struct evaluation_option){};
        values_graph_count(&self->graph, 1);
        struct code_instruction_option read = code_instruction_read(reader);
        if (!read.some)
            return (struct evaluation_option){};
        struct code_instruction ins = read.value;
        struct code_page previous = page;
        page = code_page_advance(page, &ins);
        if (!current.some)
            continue;
        struct code_state *work = &current.value;
        uint32_t a = ins.args.at[0], b = ins.args.at[1], c = ins.args.at[2];
        struct lower_values_value value;
        switch (ins.op) {
        case OPCODE_JUMP: {
            struct code_state_option taken = TAKE(&current);
            if (!termination_pass_arrival(self, &targets, a, taken.value))
                return (struct evaluation_option){};
            continue;
        }
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_JUMP_IF_NONE: {
            if (ins.op == OPCODE_JUMP_IF_FALSE) {
                struct lower_values_value discarded;
                if (!block_pop(work, &discarded))
                    return (struct evaluation_option){};
            }
            if (code_state_size(work) > MAX_SNAPSHOT) {
                self->analysis_limit = (struct termination_input_option){
                    true, {.kind = TERMINATION_INPUT_ANALYSIS_SNAPSHOT_LIMIT}};
                return (struct evaluation_option){};
            }
            values_graph_count(&self->graph, code_state_size(work));
            if (!termination_pass_arrival(self, &targets, a, code_state_clone(work)))
                return (struct evaluation_option){};
            continue;
        }
        case OPCODE_RETURN: {
            returned_steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, returned_steps, work->steps);
            if (depth > 0) {
                current = (struct code_state_option){};
                continue;
            }
            struct lower_values_value v;
            if (!block_pop(work, &v))
                v = termination_pass_other(self);
            if (returned.some)
                returned.value = termination_pass_join(self, returned.value, v);
            else
                returned = (struct lower_values_value_option){true, v};
            current = (struct code_state_option){};
            continue;
        }
        case OPCODE_MAP:
        case OPCODE_FILTER: {
            termination_pass_note_iteration(self, scope, pc);
            struct lower_values_value subject;
            if (!block_pop(work, &subject))
                return (struct evaluation_option){};
            struct lower_values_value item = termination_pass_element(self, subject);
            struct lower_values_value index = lower_values_value_measured(
                subject.size, (struct values_form){VALUES_FORM_NONNEGATIVE}, subject.input);
            size_t callback_end = a;
            if (callback_end > end)
                return (struct evaluation_option){};
            bool indexed = false;
            if (ins.op == OPCODE_FILTER && callback_end < end) {
                struct u32_u16_pair_option member = bytecode_membership_count(*reader, callback_end);
                indexed = member.some && member.value.second == work->locals.count;
            }
            if (depth >= 64) {
                self->analysis_limit = (struct termination_input_option){
                    true, {.kind = TERMINATION_INPUT_ANALYSIS_CALLBACK_LIMIT}};
                return (struct evaluation_option){};
            }
            if (work->locals.count > MAX_SNAPSHOT - 2) {
                self->analysis_limit = (struct termination_input_option){
                    true, {.kind = TERMINATION_INPUT_ANALYSIS_SNAPSHOT_LIMIT}};
                return (struct evaluation_option){};
            }
            values_graph_count(&self->graph, work->locals.count);
            struct lower_values_value_list locals = lower_values_value_list_clone(work->locals);
            PUSH(&locals, item);
            PUSH(&locals, index);
            struct evaluation_option inner_option =
                termination_pass_block(self, reader, callback_end, scope,
                                       (struct code_state){.locals = locals}, depth + 1, reads_scope);
            if (!inner_option.some)
                return (struct evaluation_option){};
            struct evaluation inner = inner_option.value;
            size_t length = values_graph_charge(&self->graph, subject.size, REMEDY_LIST);
            size_t charge;
            if (indexed) {
                // Only a nonempty filter can read the selection. Text
                // includes has no list charge, so its bound is unchanged.
                size_t reads = values_graph_pair(&self->graph, VALUES_OP_MINIMUM, ONE, length);
                size_t scan = values_graph_pair(&self->graph, VALUES_OP_PRODUCT, reads, inner.steps);
                charge = values_graph_pair(&self->graph, VALUES_OP_SUM, length, scan);
            } else {
                size_t per_item = values_graph_pair(&self->graph, VALUES_OP_SUM, ONE, inner.steps);
                charge = termination_pass_callback_steps(self, length, per_item);
            }
            work->steps = values_graph_pair(&self->graph, VALUES_OP_SUM, work->steps, charge);
            struct lower_values_value output = ins.op == OPCODE_MAP ? inner.value : item;
            value = termination_pass_list(self, subject.size, output, subject.input);
            break;
        }
        case OPCODE_NUMBER:
            value = termination_pass_number(self, ins.number);
            break;
        case OPCODE_STR:
            value = termination_pass_text(self, (struct str_id){a});
            break;
        case OPCODE_BOOL:
        case OPCODE_UNIT:
            value = termination_pass_other(self);
            break;
        case OPCODE_NONE:
            value =
                lower_values_value_measured(ZERO, (struct values_form){VALUES_FORM_ABSENT},
                                            (struct termination_input){.kind = TERMINATION_INPUT_PLAN_VALUE});
            break;
        case OPCODE_SOME: {
            struct lower_values_value v;
            if (!block_pop(work, &v))
                return (struct evaluation_option){};
            value = termination_pass_option(self, v);
            break;
        }
        case OPCODE_UNWRAP: {
            struct lower_values_value v;
            if (!block_pop(work, &v))
                return (struct evaluation_option){};
            value = termination_pass_element(self, v);
            break;
        }
        case OPCODE_LOAD_SLOT:
            value = termination_pass_slot(self, a);
            break;
        case OPCODE_LOAD_RESOURCE:
            value = termination_pass_resource(self, a);
            break;
        case OPCODE_LOAD_DERIVE: {
            if (plan_derive(self->plan, a)->unsettled) {
                size_t steps = self->derives.at[a].steps;
                if (depth > 0)
                    steps = values_graph_repeat(&self->graph, steps, a);
                work->steps = values_graph_pair(&self->graph, VALUES_OP_SUM, work->steps, steps);
            }
            value = self->derives.at[a].value;
            break;
        }
        case OPCODE_LOAD_PARAM:
            *reads_scope = true;
            if (a == 0 && scope.member.some)
                value = scope.member.value.second;
            else if (a == 1 && scope.previous_cursor.some)
                value = self->values.at[scope.previous_cursor.value];
            else
                value = termination_pass_parameter(self, scope.action, (uint16_t)a);
            break;
        case OPCODE_LOAD_ITEM:
        case OPCODE_LOAD_INDEX:
        case OPCODE_LOAD_BOUND: {
            *reads_scope = true;
            size_t n = scope.frames.count;
            if (n > a) {
                const struct code_frame *frame = &scope.frames.at[n - a - 1];
                if (ins.op == OPCODE_LOAD_INDEX)
                    value = frame->index;
                else if (ins.op == OPCODE_LOAD_ITEM)
                    value = frame->item;
                else
                    value = frame->bound;
            } else {
                value =
                    termination_pass_opaque(self, (struct termination_input){.kind = TERMINATION_INPUT_ROW});
            }
            break;
        }
        case OPCODE_FIELD: {
            struct lower_values_value v;
            if (!block_pop(work, &v))
                return (struct evaluation_option){};
            value = termination_pass_field(self, v, a);
            break;
        }
        case OPCODE_RECORD: {
            size_t fields = plan_type(self->plan, a)->fields.len;
            struct lower_values_value_list_option values = code_state_take(work, fields);
            if (!values.some)
                return (struct evaluation_option){};
            value = termination_pass_record(self, values.value);
            break;
        }
        case OPCODE_LIST: {
            struct lower_values_value_list_option values = code_state_take(work, a);
            if (!values.some)
                return (struct evaluation_option){};
            values_graph_count(&self->graph, values.value.count);
            struct lower_values_value item;
            if (values.value.count) {
                item = values.value.at[0];
                for (uint32_t i = 1; i < values.value.count; i++)
                    item = termination_pass_join(self, item, values.value.at[i]);
            } else {
                item = lower_values_value_measured(
                    ZERO, (struct values_form){VALUES_FORM_EMPTY_ITEM},
                    (struct termination_input){.kind = TERMINATION_INPUT_PLAN_VALUE});
            }
            size_t size = values_graph_number(&self->graph, a);
            value = termination_pass_list(self, size, item, item.input);
            break;
        }
        case OPCODE_NATIVE_PROPS:
            if (!code_state_discard(work, 2 * (size_t)a))
                return (struct evaluation_option){};
            value =
                termination_pass_unknown(self, (struct values_form){VALUES_FORM_TEXT},
                                         (struct termination_input){.kind = TERMINATION_INPUT_PLAN_VALUE});
            break;
        case OPCODE_ADD:
        case OPCODE_SUB:
        case OPCODE_MUL:
        case OPCODE_DIV:
        case OPCODE_REM:
        case OPCODE_CONCAT: {
            struct lower_values_value right, left;
            if (!block_pop(work, &right) || !block_pop(work, &left))
                return (struct evaluation_option){};
            value = termination_pass_binary(self, ins.op, left, right);
            break;
        }
        case OPCODE_COUNT_SCALARS: {
            struct lower_values_value text;
            if (!block_pop(work, &text))
                return (struct evaluation_option){};
            value = lower_values_value_measured(text.size, (struct values_form){VALUES_FORM_NONNEGATIVE},
                                                text.input);
            break;
        }
        case OPCODE_NEG: {
            struct lower_values_value v;
            if (!block_pop(work, &v))
                return (struct evaluation_option){};
            struct f64_option n = lower_values_value_number(v);
            if (n.some)
                value = termination_pass_number(self, -n.value);
            else
                value = termination_pass_project(self, v, (struct values_form){VALUES_FORM_NUMBER});
            break;
        }
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_LT:
        case OPCODE_LE:
        case OPCODE_GT:
        case OPCODE_GE:
            if (!code_state_discard(work, 2))
                return (struct evaluation_option){};
            value = termination_pass_other(self);
            break;
        case OPCODE_NOT:
            if (!code_state_discard(work, 1))
                return (struct evaluation_option){};
            value = termination_pass_other(self);
            break;
        case OPCODE_CALL: {
            struct stdlib_option f = stdlib_from_wire((uint8_t)a);
            if (!f.some)
                return (struct evaluation_option){};
            struct lower_values_value_list_option args = code_state_take(work, stdlib_arity(f.value));
            if (!args.some)
                return (struct evaluation_option){};
            struct evaluation_bool_pair call = termination_pass_call(self, f.value, args.value, previous);
            if (call.second)
                termination_pass_note_iteration(self, scope, pc);
            work->steps = values_graph_pair(&self->graph, VALUES_OP_SUM, work->steps, call.first.steps);
            value = call.first.value;
            break;
        }
        case OPCODE_STORE_SLOT: {
            struct lower_values_value v;
            if (!block_pop(work, &v))
                return (struct evaluation_option){};
            termination_pass_record_write(self, a, v);
            continue;
        }
        // The pass visits a bound action at its declaration.
        case OPCODE_COMMAND:
        case OPCODE_SEND:
        case OPCODE_CALL_ACTION_PROP: {
            size_t n = ins.op == OPCODE_SEND ? c : b;
            if (!code_state_discard(work, n))
                return (struct evaluation_option){};
            continue;
        }
        case OPCODE_PENDING_KEY: {
            struct lower_values_value discarded;
            if (!block_pop(work, &discarded))
                return (struct evaluation_option){};
            value = termination_pass_other(self);
            break;
        }
        case OPCODE_SEND_KEY:
        case OPCODE_POP: {
            struct lower_values_value discarded;
            if (!block_pop(work, &discarded))
                return (struct evaluation_option){};
            continue;
        }
        case OPCODE_BIND_LOCAL: {
            struct lower_values_value v;
            if (!block_pop(work, &v))
                return (struct evaluation_option){};
            PUSH(&work->locals, v);
            continue;
        }
        case OPCODE_LOAD_LOCAL:
            if (a >= work->locals.count)
                return (struct evaluation_option){};
            value = work->locals.at[a];
            break;
        case OPCODE_DROP_LOCAL:
            if (!POP(&work->locals))
                return (struct evaluation_option){};
            continue;
        case OPCODE_REFRESH:
        case OPCODE_MORE_RESOURCE:
        case OPCODE_RETRY_RESOURCE:
            continue;
        case OPCODE_PENDING_RESOURCE:
        case OPCODE_PENDING_MUTATION:
        case OPCODE_FAILED_RESOURCE:
        case OPCODE_FAILED_MUTATION:
        case OPCODE_HAS_MORE_RESOURCE:
        case OPCODE_CAPPED_RESOURCE:
        case OPCODE_PENDING_MORE_RESOURCE:
        case OPCODE_FAILED_MORE_RESOURCE:
        case OPCODE_CURRENT_RESOURCE:
            value = termination_pass_other(self);
            break;
        case OPCODE_FAILURE_RESOURCE:
        case OPCODE_FAILURE_MORE_RESOURCE:
            value = termination_pass_opaque(
                self, (struct termination_input){.kind = TERMINATION_INPUT_REPLY, .reply = a});
            break;
        case OPCODE_FAILURE_MUTATION:
            value = termination_pass_opaque(
                self, (struct termination_input){.kind = TERMINATION_INPUT_MUTATION, .mutation = a});
            break;
        // A compiled-once body is read at its call, its arguments as its locals,
        // as if it were written there.
        case OPCODE_CALL_FN: {
            if (a >= self->plan->functions.count)
                return (struct evaluation_option){};
            const struct functions_row *row = &self->plan->functions.at[a];
            termination_pass_visit_expression(self, COVERAGE_KIND_FUNCTION, a);
            struct lower_values_value_list_option taken = code_state_take(work, row->arity);
            if (!taken.some)
                return (struct evaluation_option){};
            struct bytes_reader body = bytes_reader_new(plan_code(self->plan, row->body));
            struct code_state called = {.locals = taken.value};
            struct evaluation_option at =
                termination_pass_block(self, &body, row->body.len, scope, called, 0, reads_scope);
            if (!at.some)
                return (struct evaluation_option){};
            work->steps = values_graph_pair(&self->graph, VALUES_OP_SUM, work->steps, at.value.steps);
            value = at.value.value;
            break;
        }
        }
        PUSH(&work->stack, value);
    }
    if (bytes_reader_position(reader) != end)
        return (struct evaluation_option){};
    if (!termination_pass_join_at(self, &targets, end, &current))
        return (struct evaluation_option){};
    size_t completed = current.some ? current.value.steps : ZERO;
    size_t steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, returned_steps, completed);
    struct lower_values_value value;
    if (returned.some) {
        value = returned.value;
    } else {
        struct lower_values_value *last = current.some ? LAST(current.value.stack) : nullptr;
        value = last ? *last : termination_pass_other(self);
    }
    return (struct evaluation_option){true, {value, steps}};
}

// code.rs:633-663
struct lower_values_value termination_pass_binary(struct termination_pass *self, enum opcode op,
                                                  struct lower_values_value a, struct lower_values_value b) {
    struct termination_input input = values_prefer(a.input, b.input);
    if (op == OPCODE_CONCAT) {
        size_t size = values_graph_pair(&self->graph, VALUES_OP_SUM, a.size, b.size);
        return lower_values_value_measured(size, (struct values_form){VALUES_FORM_TEXT}, input);
    }
    struct f64_option x = lower_values_value_number(a);
    struct f64_option y = lower_values_value_number(b);
    if (x.some && y.some) {
        double n;
        switch (op) {
        case OPCODE_ADD:
            n = x.value + y.value;
            break;
        case OPCODE_SUB:
            n = x.value - y.value;
            break;
        case OPCODE_MUL:
            n = x.value * y.value;
            break;
        case OPCODE_DIV:
            n = x.value / y.value;
            break;
        case OPCODE_REM:
            n = fmod(x.value, y.value);
            break;
        default:
            UNREACHABLE("binary of a non-arithmetic opcode");
        }
        return termination_pass_number(self, n);
    }
    if (lower_values_value_nonnegative(a) && lower_values_value_nonnegative(b)
        && (op == OPCODE_ADD || op == OPCODE_MUL)) {
        enum values_op number_op = op == OPCODE_ADD ? VALUES_OP_NUMBER_SUM : VALUES_OP_NUMBER_PRODUCT;
        size_t size = values_graph_pair(&self->graph, number_op, a.size, b.size);
        return lower_values_value_measured(size, (struct values_form){VALUES_FORM_NONNEGATIVE}, input);
    }
    size_t influence = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, a.size, b.size);
    size_t size = values_graph_project(&self->graph, influence, input);
    return lower_values_value_measured(size, (struct values_form){VALUES_FORM_NUMBER}, input);
}

// code.rs:665-670
static void termination_pass_note_iteration(struct termination_pass *self, struct lower_code_scope scope,
                                            size_t pc) {
    if (self->iterations.some) {
        u32_set_add(&self->iterations.value, scope.code_offset + (uint32_t)pc);
        values_graph_count(&self->graph, 1);
    }
}

// code.rs:672-678
struct lower_values_value termination_pass_unknown_call(struct termination_pass *self,
                                                        struct values_form form,
                                                        struct lower_values_value_list args,
                                                        struct termination_input fallback) {
    size_t influence = ZERO;
    EACH (arg, args)
        influence = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, influence, arg->size);
    size_t size = values_graph_project(&self->graph, influence, fallback);
    return lower_values_value_measured(size, form, fallback);
}
