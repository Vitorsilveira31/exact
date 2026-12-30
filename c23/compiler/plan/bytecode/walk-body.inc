// plan/src/bytecode/stack.rs, StackTypes::walk. Only the trace retains string origins and accepts writes.
#if WALK_TRACE
struct type_kind_detail_pair_option stack_types_trace(struct stack_types *self, const struct plan *plan,
                                                      struct u8_list code, struct stack_trace trace) {
    const enum expression mode = EXPRESSION_PRODUCER;
    const struct u32_option expected = {};
    struct resume *resume = nullptr;
    const bool producers = true;
#else
// stack.rs:442-850
static struct type_kind_detail_pair_option walk_body(struct stack_types *self, const struct plan *plan,
                                                     struct u8_list code, enum expression mode,
                                                     struct u32_option expected, struct resume *resume,
                                                     walk_resolve resolve, void *resolve_context,
                                                     bool producers) {
#endif
    bool producer = false;
    if (mode == EXPRESSION_PRODUCER) {
        if (!producers)
            return (struct type_kind_detail_pair_option){};
        producer = true;
    }
    if (!producers)
        resume = nullptr;
    bool typed = mode != EXPRESSION_GUARD;
    bool arithmetic = mode == EXPRESSION_ARITHMETIC || mode == EXPRESSION_PRODUCER;
    struct u32_option constraint = {};
    if (expected.some) {
        const struct types_row *first = plan_type(plan, expected.value);
        uint32_t ty = first->elem.some ? first->elem.value : expected.value;
        const struct types_row *row = plan_type(plan, ty);
        if (typed && row->kind == TYPE_KIND_STRING && row->fields.len)
            constraint = (struct u32_option){true, ty};
    }
    struct type_kind_detail_pair_list stack = {};
    struct stack_branch_list joins = {};
    size_t saved_values = BYTECODE_MAX_VALUE_NODES;
    struct locals locals = {};
    bool falls_through = true;
    struct walk_prefix prefix = {};
    size_t pc = 0;
    struct stack_callback_list saved = {};
    struct stack_callback_list *callbacks = nullptr;
    if (producers) {
        struct paused *paused = resume ? TAKE(&resume->value) : nullptr;
        if (paused) {
            pc = paused->pc;
            stack = paused->stack;
            joins = paused->joins;
            saved_values = paused->saved_values;
            locals = paused->locals;
            saved = paused->callbacks;
        }
        callbacks = &saved;
    }
    struct bytecode_instruction_bytecode_decode_error_result_list ops = bytecode_instructions_at(code, pc);
    size_t next_op = 0;
    while (next_op < ops.count) {
        const struct bytecode_instruction_bytecode_decode_error_result *entry = &ops.at[next_op++];
        if (!entry->ok)
            return (struct type_kind_detail_pair_option){};
        struct bytecode_instruction step = entry->value;
        bool target = false;
        size_t level = 0;
        for (;;) {
            size_t active = callbacks ? callbacks->count : 0;
            target = false;
            while (joins.count && joins.at[0].target.first == step.pc
                   && joins.at[0].target.second == active) {
                struct stack_branch incoming;
                walk_branches_pop(&joins, &incoming);
                target = true;
                if (falls_through) {
                    if (!locals_equal(&incoming.locals, &locals))
                        return (struct type_kind_detail_pair_option){};
#if WALK_TRACE
                    if (!trace_join(self, plan, &stack, incoming.stack, producer))
#else
                    if (!walk_join(self, plan, &stack, incoming.stack, producers, producer))
#endif
                        return (struct type_kind_detail_pair_option){};
                } else {
                    stack = incoming.stack;
                    locals = incoming.locals;
                    falls_through = true;
                }
            }
            if (!falls_through)
                return (struct type_kind_detail_pair_option){};
            if (!producer || !active || callbacks->at[active - 1].end != step.pc) {
                level = active;
                break;
            }
            // The end of a callback: its body's value is the item of the list it maps or filters.
            if (stack.count != 1)
                return (struct type_kind_detail_pair_option){};
            struct type_kind_detail_pair output = stack.at[0];
            struct stack_callback cb = *POP(callbacks);
            if (locals.typed.count != cb.locals + 2)
                return (struct type_kind_detail_pair_option){};
            locals.typed.count = (uint32_t)cb.locals;
            prefix = (struct walk_prefix){};
            if (cb.keys)
                prefix = (struct walk_prefix){true, {.kind = PREFIX_KEYS}};
            stack = cb.stack;
            struct detail item;
            if (cb.filter) {
                if (!stack_fits_kind(output, TYPE_KIND_BOOL))
                    return (struct type_kind_detail_pair_option){};
                item = cb.input;
            } else {
                item = stack_types_mapped(self, plan, cb.input, output);
            }
            PUSH(&stack, ((struct type_kind_detail_pair){TYPE_KIND_LIST, item}));
        }
        uint64_t arg = step.args.at[0];
        struct walk_prefix prior = prefix;
        if (target)
            prior = (struct walk_prefix){};
        prefix = (struct walk_prefix){};
        if (producer) {
            if (step.op == OPCODE_JUMP_IF_NONE)
                prefix = (struct walk_prefix){true, {.kind = PREFIX_PRESENT}};
            else if (step.op == OPCODE_LOAD_LOCAL && walk_prefix_is(prior, PREFIX_LOCAL)
                     && prior.value.local == arg)
                prefix = (struct walk_prefix){true, {.kind = PREFIX_COPIES}};
            else if (step.op == OPCODE_LOAD_LOCAL)
                prefix = (struct walk_prefix){true, {.kind = PREFIX_LOCAL, .local = arg}};
            else if (step.op == OPCODE_BOOL && walk_prefix_is(prior, PREFIX_KEYS))
                prefix = (struct walk_prefix){true, {.kind = PREFIX_DIRECTION}};
        }
#if WALK_TRACE
        if (trace.inspect)
            trace.inspect(trace.context, step, stack);
        if (step.op == OPCODE_STORE_SLOT || step.op == OPCODE_COMMAND || step.op == OPCODE_CALL_ACTION_PROP
            || step.op == OPCODE_SEND || step.op == OPCODE_SEND_KEY) {
            uint64_t n = step.op == OPCODE_STORE_SLOT || step.op == OPCODE_SEND_KEY ? 1
                         : step.op == OPCODE_SEND ? step.args.at[2] : step.args.at[1];
            if (n > stack.count)
                return (struct type_kind_detail_pair_option){};
            stack.count -= (uint32_t)n;
            continue;
        }
        if (step.op == OPCODE_REFRESH || step.op == OPCODE_RETRY_RESOURCE || step.op == OPCODE_MORE_RESOURCE)
            continue;
#endif
        // A callback's guard can only fail on the list's own kind: the guard of a map or filter.
        bool callback = false;
        if ((step.op == OPCODE_MAP || step.op == OPCODE_FILTER) && producer) {
            if (!stack.count)
                return (struct type_kind_detail_pair_option){};
            callback = stack_fits_kind(stack.at[stack.count - 1], TYPE_KIND_LIST);
        }
        // A `CountScalars` takes its operand in the guard, which is evaluated whatever the producer.
        bool count_scalars = false;
        if (step.op == OPCODE_COUNT_SCALARS) {
            struct type_kind_detail_pair top;
            if (!walk_pop(&stack, &top))
                return (struct type_kind_detail_pair_option){};
            count_scalars = stack_fits_kind(top, TYPE_KIND_STRING);
        }
        struct type_kind_detail_pair value = {};
#if WALK_TRACE
        if (step.op == OPCODE_NATIVE_PROPS) {
            if (arg > stack.count / 2)
                return (struct type_kind_detail_pair_option){};
            stack.count -= 2 * (uint32_t)arg;
            value = plain_of(TYPE_KIND_STRING);
        } else
#endif
        if (step.op == OPCODE_BOOL) {
            value = plain_of(TYPE_KIND_BOOL);
        } else if (step.op == OPCODE_UNIT && producer) {
            value = plain_of(TYPE_KIND_UNIT);
        } else if (step.op == OPCODE_STR) {
            struct str_id id = {(uint32_t)arg};
            struct detail detail = {.kind = DETAIL_PLAIN};
            if (producer) {
                detail = (struct detail){.kind = DETAIL_LITERAL, .literal = id};
            } else if (constraint.some && stack_enum_member(plan, constraint.value, id)) {
                detail = (struct detail){.kind = DETAIL_TYPED, .typed = constraint.value};
            }
            value = (struct type_kind_detail_pair){TYPE_KIND_STRING, detail};
        } else if (step.op == OPCODE_NUMBER && isfinite(step.number)) {
            uint32_t n = walk_u32_of(step.number);
            struct detail detail = {.kind = DETAIL_PLAIN};
            if (producer && (double)n == step.number)
                detail = (struct detail){.kind = DETAIL_CONSTANT, .constant = n};
            value = (struct type_kind_detail_pair){TYPE_KIND_NUMBER, detail};
        } else if (step.op == OPCODE_BIND_LOCAL) {
            struct type_kind_detail_pair bound;
            if (!walk_pop(&stack, &bound))
                return (struct type_kind_detail_pair_option){};
            if (producer) {
                PUSH(&locals.typed, bound);
            } else {
                if (!stack_fits_kind(bound, TYPE_KIND_BOOL))
                    return (struct type_kind_detail_pair_option){};
                locals.booleans++;
            }
            continue;
        } else if (step.op == OPCODE_LOAD_LOCAL && !producer) {
            if (!(arg < locals.booleans))
                return (struct type_kind_detail_pair_option){};
            value = plain_of(TYPE_KIND_BOOL);
        } else if (step.op == OPCODE_LOAD_LOCAL) {
            if (arg >= locals.typed.count)
                return (struct type_kind_detail_pair_option){};
            value = locals.typed.at[arg];
        } else if (step.op == OPCODE_DROP_LOCAL && !producer) {
            if (!locals.booleans)
                return (struct type_kind_detail_pair_option){};
            locals.booleans--;
            continue;
        } else if (step.op == OPCODE_DROP_LOCAL) {
            if (!callbacks)
                return (struct type_kind_detail_pair_option){};
            struct stack_callback *last = LAST(*callbacks);
            if (last && locals.typed.count <= last->locals + 2)
                return (struct type_kind_detail_pair_option){};
            if (!POP(&locals.typed))
                return (struct type_kind_detail_pair_option){};
            continue;
        } else if (producer
                   && (step.op == OPCODE_SOME || step.op == OPCODE_NONE || step.op == OPCODE_LIST
                       || step.op == OPCODE_RECORD)) {
            struct type_kind_detail_pair_option built =
                stack_types_construct(self, plan, step.op, arg, &stack);
            if (!built.some)
                return (struct type_kind_detail_pair_option){};
            value = built.value;
        } else if (step.op == OPCODE_LIST || step.op == OPCODE_SOME || step.op == OPCODE_NONE) {
            if (!expected.some)
                return (struct type_kind_detail_pair_option){};
            const struct types_row *row = plan_type(plan, expected.value);
            struct u64_option count = stack_payload_count(step, row->kind);
            if (!count.some || !row->elem.some)
                return (struct type_kind_detail_pair_option){};
            const struct types_row *item = plan_type(plan, row->elem.value);
            if ((uint64_t)stack.count != count.value
                || plan_list_length_violation(plan, expected.value, stack.count).some
                || (!typed && item->fields.len != 0)
                || !(item->kind == TYPE_KIND_BOOL || item->kind == TYPE_KIND_NUMBER
                     || item->kind == TYPE_KIND_STRING))
                return (struct type_kind_detail_pair_option){};
            for (uint32_t i = 0; i < stack.count; i++) {
                struct type_kind_detail_pair operand = stack.at[i];
                if (operand.first != item->kind
                    || (item->fields.len != 0
                        && !detail_equal(operand.second,
                                         (struct detail){.kind = DETAIL_TYPED, .typed = row->elem.value})))
                    return (struct type_kind_detail_pair_option){};
            }
            stack.count = 0;
            value = plain_of(row->kind);
        } else if (step.op == OPCODE_UNWRAP && producer && walk_prefix_is(prior, PREFIX_PRESENT)) {
            struct type_kind_detail_pair popped;
            if (!walk_pop(&stack, &popped))
                return (struct type_kind_detail_pair_option){};
            struct type_kind_detail_pair_option element = stack_types_element(self, plan, popped.second);
            if (!element.some)
                return (struct type_kind_detail_pair_option){};
            value = element.value;
        } else if (step.op == OPCODE_POP && producer) {
            struct type_kind_detail_pair ignored;
            if (!walk_pop(&stack, &ignored))
                return (struct type_kind_detail_pair_option){};
            continue;
        } else if (callback) {
            size_t end = arg;
            bool keys = step.op == OPCODE_MAP && walk_prefix_is(prior, PREFIX_COPIES);
            struct type_kind_detail_pair popped;
            if (!walk_pop(&stack, &popped))
                return (struct type_kind_detail_pair_option){};
            struct detail input = popped.second;
            struct type_kind_detail_pair_option item = stack_types_element(self, plan, input);
            if (!item.some || !callbacks)
                return (struct type_kind_detail_pair_option){};
            PUSH(&locals.typed, item.value);
            PUSH(&locals.typed, plain_of(TYPE_KIND_NUMBER));
            struct type_kind_detail_pair_list kept = TAKE(&stack);
            struct stack_callback cb = {
                .end = end,
                .stack = kept,
                .locals = locals.typed.count - 2,
                .input = input,
                .filter = step.op == OPCODE_FILTER,
                .keys = keys,
            };
            PUSH(callbacks, cb);
            continue;
        } else if (count_scalars) {
            value = plain_of(TYPE_KIND_NUMBER);
        } else if (step.op == OPCODE_CALL_FN && arithmetic) {
            if (arg >= plan->functions.count)
                return (struct type_kind_detail_pair_option){};
            uint16_t arity = plan->functions.at[arg].arity;
            for (uint16_t i = 0; i < arity; i++) {
                struct type_kind_detail_pair top;
                if (!walk_pop(&stack, &top) || !stack_fits_kind(top, TYPE_KIND_NUMBER))
                    return (struct type_kind_detail_pair_option){};
            }
            value = plain_of(TYPE_KIND_NUMBER);
        } else if (step.op == OPCODE_CALL && producer) {
            struct stdlib_option found = stdlib_from_wire((uint8_t)arg);
            if (!found.some)
                return (struct type_kind_detail_pair_option){};
            enum stdlib call = found.value;
            if (call == STDLIB_SORT_BY && !walk_prefix_is(prior, PREFIX_DIRECTION))
                return (struct type_kind_detail_pair_option){};
            // Callbacks have their own opcodes. A producer cannot depend on host geometry or a
            // shared file query.
            switch (call) {
            case STDLIB_MAP:
            case STDLIB_FILTER:
            case STDLIB_FRAME:
            case STDLIB_MEASURE:
            case STDLIB_RANGE_FRAME:
            case STDLIB_SHARED_FILES:
            case STDLIB_ELEMENT_FROM_POINT:
            case STDLIB_ELEMENTS_FROM_POINT:
            case STDLIB_QUERY_SELECTOR_ALL:
            case STDLIB_SCROLL_METRICS:
            case STDLIB_LANG_OF:
                return (struct type_kind_detail_pair_option){};
            default:
                break;
            }
            struct type_kind_detail_pair_option called = stack_types_call(self, plan, call, &stack);
            if (!called.some)
                return (struct type_kind_detail_pair_option){};
            value = called.value;
        } else if ((step.op == OPCODE_CONCAT || step.op == OPCODE_ADD || step.op == OPCODE_SUB
                    || step.op == OPCODE_MUL || step.op == OPCODE_DIV || step.op == OPCODE_REM)
                   && arithmetic) {
            enum type_kind kind = step.op == OPCODE_CONCAT ? TYPE_KIND_STRING : TYPE_KIND_NUMBER;
            struct type_kind_detail_pair_option p = walk_pair(self, plan, &stack, producers, producer);
            if (!p.some)
                return (struct type_kind_detail_pair_option){};
            if (type_kind_detail_pair_equal(p.value, NO_ITEM))
                value = NO_ITEM;
            else if (p.value.first == kind)
                value = plain_of(kind);
            else
                return (struct type_kind_detail_pair_option){};
        } else if (step.op == OPCODE_NEG || step.op == OPCODE_NOT) {
            struct type_kind_detail_pair top;
            if (!walk_pop(&stack, &top))
                return (struct type_kind_detail_pair_option){};
            if (type_kind_detail_pair_equal(top, NO_ITEM))
                value = NO_ITEM;
            else if (top.first == TYPE_KIND_NUMBER && step.op == OPCODE_NEG)
                value = plain_of(TYPE_KIND_NUMBER);
            else if (top.first == TYPE_KIND_BOOL && step.op == OPCODE_NOT)
                value = plain_of(TYPE_KIND_BOOL);
            else
                return (struct type_kind_detail_pair_option){};
        } else if (step.op == OPCODE_EQ || step.op == OPCODE_NE || step.op == OPCODE_LT
                   || step.op == OPCODE_LE || step.op == OPCODE_GT || step.op == OPCODE_GE) {
            struct type_kind_detail_pair_option p = walk_pair(self, plan, &stack, producers, producer);
            if (!p.some)
                return (struct type_kind_detail_pair_option){};
            bool ok = step.op == OPCODE_EQ || step.op == OPCODE_NE || p.value.first == TYPE_KIND_NUMBER
                      || p.value.first == TYPE_KIND_STRING || type_kind_detail_pair_equal(p.value, NO_ITEM);
            if (!ok)
                return (struct type_kind_detail_pair_option){};
            value = plain_of(TYPE_KIND_BOOL);
        } else if (step.op == OPCODE_JUMP_IF_FALSE || step.op == OPCODE_JUMP_IF_NONE
                   || step.op == OPCODE_JUMP) {
            // List literals leave earlier items on the stack. Bound the total work of saving branches
            // independently of guard depth.
            falls_through = step.op != OPCODE_JUMP;
            if (step.op == OPCODE_JUMP_IF_FALSE) {
                struct type_kind_detail_pair top;
                if (!walk_pop(&stack, &top) || !stack_fits_kind(top, TYPE_KIND_BOOL))
                    return (struct type_kind_detail_pair_option){};
            }
            if (step.op == OPCODE_JUMP_IF_NONE && !producer)
                return (struct type_kind_detail_pair_option){};
            if (step.op == OPCODE_JUMP_IF_NONE && !stack.count)
                return (struct type_kind_detail_pair_option){};
            if (step.op == OPCODE_JUMP_IF_NONE
                && !stack_fits_kind(stack.at[stack.count - 1], TYPE_KIND_OPTION))
                return (struct type_kind_detail_pair_option){};
            if (!producer && stack.count > WALK_GUARD_DEPTH)
                return (struct type_kind_detail_pair_option){};
            if (producer) {
                if (saved_values < (size_t)stack.count + locals.typed.count)
                    return (struct type_kind_detail_pair_option){};
                saved_values -= (size_t)stack.count + locals.typed.count;
            }
            walk_branches_push(&joins, (struct stack_branch){
                                           .target = {arg, level},
                                           .stack = type_kind_detail_pair_list_clone(stack),
                                           .locals = locals_clone(&locals),
                                       });
            continue;
        } else if (step.op == OPCODE_RETURN) {
#if WALK_TRACE
            if (!stack.count)
                PUSH(&stack, plain_of(TYPE_KIND_UNIT));
#endif
            if (stack.count != 1)
                return (struct type_kind_detail_pair_option){};
            struct type_kind_detail_pair result = stack.at[0];
            // An empty result has no element to inspect. Its declaration supplies the item type but
            // cannot encode a zero maximum.
            if (producer && expected.some && result.first == TYPE_KIND_LIST
                && result.second.kind == DETAIL_EMPTY) {
                struct type_kind_detail_pair_option limited = stack_types_limit(
                    self, plan, stack_declared(plan, expected.value), (struct u32_option){true, 0});
                if (!limited.some)
                    return (struct type_kind_detail_pair_option){};
                result = limited.value;
            }
            bool done = locals.booleans == 0 && locals.typed.count == 0 && level == 0 && joins.count == 0
                        && next_op >= ops.count;
            if (!done)
                return (struct type_kind_detail_pair_option){};
            return (struct type_kind_detail_pair_option){true, result};
        } else if ((step.op == OPCODE_FAILURE_RESOURCE || step.op == OPCODE_FAILURE_MUTATION
                    || step.op == OPCODE_FAILURE_MORE_RESOURCE)
                   && producer) {
            // An inlined failure record need not have a row in the type table.
            value = (struct type_kind_detail_pair){TYPE_KIND_OPTION, {.kind = DETAIL_FAILURE}};
        } else if ((step.op == OPCODE_PENDING_MUTATION || step.op == OPCODE_FAILED_MUTATION) && producer) {
            value = plain_of(TYPE_KIND_BOOL);
        } else if (step.op == OPCODE_PENDING_KEY && producer) {
            struct type_kind_detail_pair ignored;
            if (!walk_pop(&stack, &ignored))
                return (struct type_kind_detail_pair_option){};
            value = plain_of(TYPE_KIND_BOOL);
        } else if (step.op == OPCODE_FIELD && !producer && target) {
            return (struct type_kind_detail_pair_option){};
        } else {
            if (next_op >= ops.count || !ops.at[next_op].ok)
                return (struct type_kind_detail_pair_option){};
            struct bytecode_instruction next = ops.at[next_op].value;
            struct stack_input read = {};
            if (step.op == OPCODE_FIELD) {
                struct type_kind_detail_pair top;
                if (!walk_pop(&stack, &top))
                    return (struct type_kind_detail_pair_option){};
                if (type_kind_detail_pair_equal(top, NO_ITEM)) {
                    read = (struct stack_input){.kind = STACK_INPUT_KNOWN, .known = NO_ITEM};
                } else if (top.first == TYPE_KIND_RECORD && top.second.kind == DETAIL_TYPED) {
                    const struct types_row *row = plan_type(plan, top.second.typed);
                    if (arg >= row->fields.len)
                        return (struct type_kind_detail_pair_option){};
                    uint32_t field = row->fields.start + (uint32_t)arg;
                    read = (struct stack_input){.kind = STACK_INPUT_DECLARED,
                                                .declared = plan_field(plan, field)->ty};
                } else if (top.first == TYPE_KIND_RECORD && top.second.kind == DETAIL_FAILURE
                           && arg < PLAN_FAILURE_FIELDS.count) {
                    read = (struct stack_input){.kind = STACK_INPUT_KNOWN,
                                                .known = {TYPE_KIND_STRING, {.kind = DETAIL_PLAIN}}};
                } else {
                    return (struct type_kind_detail_pair_option){};
                }
            } else {
                struct type_kind_detail_pair_option input = {};
                if (step.op == OPCODE_CALL) {
                    struct type_kind_detail_pair top;
                    if (!walk_pop(&stack, &top))
                        return (struct type_kind_detail_pair_option){};
                    input = (struct type_kind_detail_pair_option){true, top};
                }
#if WALK_TRACE
                (void)input;
                struct stack_input_option resolved = trace.read(trace.context, step);
#else
                struct stack_input_option resolved = resolve(resolve_context, step, input, next.pc);
#endif
                if (!resolved.some)
                    return (struct type_kind_detail_pair_option){};
                read = resolved.value;
            }
            if (read.kind == STACK_INPUT_KNOWN) {
                value = read.known;
            } else if (read.kind == STACK_INPUT_DECLARED && producer) {
                value = stack_declared(plan, read.declared);
            } else if (read.kind == STACK_INPUT_DECLARED) {
                uint32_t ty = read.declared;
                const struct types_row *row = plan_type(plan, ty);
                bool can_project = typed || step.op == OPCODE_LOAD_ITEM || step.op == OPCODE_LOAD_RESOURCE;
                struct detail detail = {.kind = DETAIL_PLAIN};
                if (row->kind == TYPE_KIND_BOOL || row->kind == TYPE_KIND_NUMBER) {
                    detail = (struct detail){.kind = DETAIL_PLAIN};
                } else if (row->kind == TYPE_KIND_STRING) {
                    if (constraint.some && walk_fits(plan, ty, constraint.value, typed))
                        detail = (struct detail){.kind = DETAIL_TYPED, .typed = constraint.value};
                } else if (row->kind == TYPE_KIND_RECORD && can_project && next.op == OPCODE_FIELD) {
                    detail = (struct detail){.kind = DETAIL_TYPED, .typed = ty};
                } else if (row->kind == TYPE_KIND_RECORD && typed && expected.some && expected.value == ty) {
                    detail = (struct detail){.kind = DETAIL_PLAIN};
                } else if ((row->kind == TYPE_KIND_LIST || row->kind == TYPE_KIND_OPTION) && expected.some
                           && walk_fits(plan, ty, expected.value, typed)) {
                    detail = (struct detail){.kind = DETAIL_PLAIN};
                } else {
                    return (struct type_kind_detail_pair_option){};
                }
                value = (struct type_kind_detail_pair){row->kind, detail};
            } else {
                // These loads consume no operands and end any instruction prefix.
                if (!(step.op == OPCODE_LOAD_DERIVE || step.op == OPCODE_LOAD_ITEM
                      || step.op == OPCODE_LOAD_BOUND))
                    return (struct type_kind_detail_pair_option){};
                if (!resume || !callbacks)
                    return (struct type_kind_detail_pair_option){};
                struct paused *state = NEW(struct paused);
                state->mode = mode;
                state->pc = step.pc;
                state->stack = stack;
                state->joins = joins;
                state->saved_values = saved_values;
                state->locals = locals;
                state->callbacks = TAKE(callbacks);
                resume->value = state;
                return (struct type_kind_detail_pair_option){};
            }
        }
        if (!producer && stack.count
            && (value.first == TYPE_KIND_LIST || value.first == TYPE_KIND_OPTION
                || (value.first == TYPE_KIND_RECORD && value.second.kind == DETAIL_PLAIN)))
            return (struct type_kind_detail_pair_option){};
#if WALK_TRACE
        struct detail origin = {.kind = DETAIL_SOURCE, .source = step.pc};
        if (value.first == TYPE_KIND_STRING
            && (value.second.kind == DETAIL_PLAIN || value.second.kind == DETAIL_TYPED))
            value.second = origin;
        else if (value.first == TYPE_KIND_OPTION && value.second.kind == DETAIL_SCALAR
                 && value.second.scalar == TYPE_KIND_STRING)
            value.second = stack_types_payload(self, (struct type_kind_detail_pair){TYPE_KIND_STRING, origin});
#endif
        PUSH(&stack, value);
    }
    return (struct type_kind_detail_pair_option){};
}
