// engine/core-plan/src/code/scalar.rs
#include "../core-plan.h"

// The state of one `result` call that its closures read: the flags of the walk, the binding with
// the expression of this body, and the checked state that the walk writes.
struct scalar_cx {
    uint32_t select;
    bool filter;
    uint8_t rows;
    bool guard_calls;
    bool rotation;
    bool guard;
    bool mounted;
    const struct plan *plan;
    struct bindings_row b;
    struct u32_option arm;
    size_t depth;
    struct u8_list code;
    const struct callers *inputs;
    const struct display_scope *scope;
    struct scalar_checked *checked;
};

// The reader of a payload's input: its arm, the step after the read and the depth it is checked at.
struct scalar_read {
    struct scalar_cx *cx;
    struct u32_option reader;
    size_t next;
    size_t depth;
};

// A computed body waiting for its inputs: the walk that suspended, at the count of inputs it had.
struct scalar_suspended {
    size_t start;
    struct scalar_body body;
    struct resume resume;
};
LIST(scalar_suspended_list, struct scalar_suspended);

struct scalar_current {
    bool some;
    struct scalar_body body;
    struct resume resume;
};

struct scalar_conform {
    const struct plan *plan;
    uint32_t ty;
};

// scalar.rs:44-107
struct type_kind_option code_scalar_choice(uint32_t select, bool filter, uint8_t rows, const struct plan *p,
                                           struct u32_option arm, struct bindings_row b,
                                           const struct display_scope *scope, bool calls,
                                           enum expression mode) {
    struct scalar_checked checked = {
        .seen = key_table_type_kind_detail_pair_option_default(),
        .calls = calls,
        .mode = mode,
        .scope = scope,
    };
    struct stack_types types = {};
    struct scalar_body root = {arm, b.expr, {GOAL_CHOICE}, 0, {}};
    // Direct readers can check each body once from its declared inputs.
    // Even an empty suspension stack can link its cleanup into the product.
    if (!filter || rows != 2) {
        struct type_kind_detail_pair_option value =
            scalar_result(select, filter, rows, p, b, root, &checked, &types, nullptr);
        if (!value.some)
            return (struct type_kind_option){};
        while (checked.pending.count) {
            struct scalar_body input = *POP(&checked.pending);
            if (!scalar_result(select, filter, rows, p, b, input, &checked, &types, nullptr).some)
                return (struct type_kind_option){};
        }
        return (struct type_kind_option){true, value.value.first};
    }
    struct type_kind_option kind = {};
    struct scalar_suspended_list suspended = {};
    struct scalar_current current = {true, root, {}};
    while (current.some) {
        struct scalar_body body = current.body;
        struct resume resume = current.resume;
        size_t start = checked.pending.count;
        struct type_kind_detail_pair_option value =
            scalar_result(select, filter, rows, p, b, body, &checked, &types, &resume);
        if (value.some) {
            if (body.save.some)
                *key_table_type_kind_detail_pair_option_by_index_mut(&checked.seen, body.save.value) = value;
            else if (body.goal.kind == GOAL_CHOICE)
                kind = (struct type_kind_option){true, value.value.first};
        } else if (resume_mode(&resume).some) {
            // A computed payload can carry a bound absent from the plan's
            // declared type. Finish that input before checking its consumer.
            struct scalar_suspended suspend = {start, body, resume};
            PUSH(&suspended, suspend);
        } else {
            return (struct type_kind_option){};
        }
        // Resume the innermost consumer once all the inputs it queued have finished.
        if (suspended.count && suspended.at[suspended.count - 1].start == checked.pending.count) {
            struct scalar_suspended *top = POP(&suspended);
            current = (struct scalar_current){true, top->body, top->resume};
        } else if (checked.pending.count) {
            struct scalar_body next = *POP(&checked.pending);
            current = (struct scalar_current){true, next, {}};
        } else {
            current = (struct scalar_current){};
        }
    }
    return kind;
}

// scalar.rs:109-115
bool scalar_boolean_choice(const struct plan *p, struct u32_option arm, struct bindings_row b) {
    struct type_kind_option found =
        code_scalar_choice(0, false, 1, p, arm, b, nullptr, false, EXPRESSION_GUARD);
    return found.some && found.value == TYPE_KIND_BOOL;
}

// scalar.rs:117-124
bool scalar_filter_choice(const struct display_scope *scope, struct u32_option arm, struct bindings_row b) {
    struct type_kind_option found =
        code_scalar_choice(LINKS_GUARD_CALLS, true, 2, scope->plan, arm, b, scope, true, EXPRESSION_GUARD);
    return found.some && found.value == TYPE_KIND_STRING;
}

// scalar.rs:127-144
bool code_scalar_scalar_choice(const struct plan *p, struct u32_option arm, struct bindings_row b, bool calls,
                               bool degrees) {
    enum expression mode = degrees ? EXPRESSION_ARITHMETIC : EXPRESSION_GUARD;
    // SELECT of this program.
    struct type_kind_option found = code_scalar_choice(32787, false, 1, p, arm, b, nullptr, calls, mode);
    if (found.some && found.value == TYPE_KIND_NUMBER)
        return true;
    if (found.some && found.value == TYPE_KIND_STRING)
        return !degrees;
    return false;
}

static struct type_kind_detail_pair scalar_plain(enum type_kind kind) {
    return (struct type_kind_detail_pair){kind, {.kind = DETAIL_PLAIN}};
}

static struct stack_input_option scalar_declared(uint32_t ty) {
    return (struct stack_input_option){true, {STACK_INPUT_DECLARED, .declared = ty}};
}

static struct stack_input_option scalar_known(struct type_kind_detail_pair operand) {
    return (struct stack_input_option){true, {STACK_INPUT_KNOWN, .known = operand}};
}

static struct stack_input_option scalar_pending(void) {
    return (struct stack_input_option){true, {STACK_INPUT_PENDING}};
}

static struct type_kind_detail_pair_option scalar_none_operand(void *context) {
    (void)context;
    return (struct type_kind_detail_pair_option){};
}

// `computed()` of `result`: the walk of a filter with two rows checks the producers of its inputs.
static bool scalar_computed(const struct scalar_cx *cx) {
    return cx->filter && cx->rows == 2;
}

static bool scalar_producer(const struct scalar_cx *cx) {
    return scalar_computed(cx) && !cx->guard;
}

// scalar.rs:198-204 the `visit` closure of `result`: the slot of an input at its depth and phase,
// and whether that slot is new. Reuse an input only at the same depth, evaluation phase and level
// of type checking.
static struct u32_bool_pair scalar_visit(struct scalar_checked *checked, size_t index, size_t depth,
                                         bool mounted, bool mode) {
    unsigned __int128 flags = (mounted ? 2 : 0) | (mode ? 1 : 0);
    unsigned __int128 key = ((unsigned __int128)index << 64) | ((unsigned __int128)depth << 2) | flags;
    return key_table_type_kind_detail_pair_option_get_or_insert_with(&checked->seen, key, scalar_none_operand,
                                                                     nullptr);
}

// scalar.rs:225-238 the `check_value` closure of `result`: a body of the walk to check later.
static void scalar_check_value(struct scalar_cx *cx, struct u32_option arm, struct plan_code expr,
                               bool in_producer, uint32_t ty, bool at_mount, size_t depth,
                               struct u32_option save) {
    struct goal goal = {GOAL_INPUT, .input = {ty, at_mount}};
    if (in_producer)
        goal = (struct goal){GOAL_PRODUCER, .producer = {ty, at_mount}};
    struct scalar_body body = {arm, expr, goal, depth, save};
    PUSH(&cx->checked->pending, body);
}

// scalar.rs:205-257 the `checked_input` closure of `result`: the type of one input read by a
// reader, checked as a body unless it is known already.
static struct stack_input_option scalar_checked_input(struct scalar_cx *cx, struct u32_option reader,
                                                      enum opcode op, uint32_t id, size_t next,
                                                      size_t depth) {
    const struct plan *plan = cx->plan;
    struct u32_option found = display_scope_input_type(true, plan, reader, op, id, cx->rotation, cx->mounted);
    if (!found.some)
        return (struct stack_input_option){};
    uint32_t ty = found.value;
    bool slot = op == OPCODE_LOAD_SLOT;
    if (slot && (!cx->mounted || !plan->slots.at[id].owner.some))
        return scalar_declared(ty);
    // A derive that supplies the paint itself still has to obey the
    // guard table. Its typed inputs can use ordinary expressions.
    bool in_producer = false;
    if (scalar_computed(cx)) {
        if (!cx->guard || slot || plan_type(plan, ty)->kind != TYPE_KIND_STRING) {
            in_producer = true;
        } else {
            struct bool_option returns = bytecode_returns_value(cx->code, next);
            if (!returns.some)
                return (struct stack_input_option){};
            in_producer = !returns.value;
        }
    }
    size_t index = id + (slot ? plan->derives.count : 0);
    bool lazy = !slot && (!cx->filter || plan->derives.at[index].unsettled);
    depth = lazy ? depth + 1 : 0;
    struct u32_bool_pair visit = scalar_visit(cx->checked, index, depth, cx->mounted, in_producer);
    if (!visit.second) {
        struct type_kind_detail_pair_option seen =
            key_table_type_kind_detail_pair_option_by_index(&cx->checked->seen, visit.first);
        if (seen.some && seen.value.second.kind == DETAIL_NESTED && scalar_producer(cx))
            return scalar_known(seen.value);
        return scalar_declared(ty);
    }
    if (slot) {
        const struct slots_row *local = &plan->slots.at[id];
        scalar_check_value(cx, local->owner, local->init, in_producer, ty, true, 0, (struct u32_option){});
    } else {
        struct u32_option_plan_code_bool_triple_list_option args = {};
        if (cx->inputs)
            args = key_table_u32_option_plan_code_bool_triple_list_get(&cx->inputs->arguments, id);
        if (args.some) {
            // A placeholder takes its value from each caller, even in hidden arms.
            EACH (arg, args.value)
                scalar_check_value(cx, arg->first, arg->second, in_producer, ty, true, arg->third ? 0 : depth,
                                   (struct u32_option){});
        } else {
            const struct derives_row *row = &plan->derives.at[id];
            bool at_mount = cx->mounted && display_scope_reads_at_use(plan, row);
            enum type_kind kind = plan_type(plan, ty)->kind;
            bool payload = in_producer && (kind == TYPE_KIND_LIST || kind == TYPE_KIND_OPTION);
            struct u32_option save = payload ? (struct u32_option){true, visit.first} : (struct u32_option){};
            scalar_check_value(cx, row->owner, row->body, in_producer, ty, at_mount, depth, save);
            if (payload)
                return scalar_pending();
        }
    }
    return scalar_declared(ty);
}

// scalar.rs:297-299 the `input` closure of the payload arm: `checked_input` read by the payload's
// own reader.
static struct stack_input_option scalar_read_input(void *context, enum opcode op, uint32_t id) {
    struct scalar_read *read = context;
    return scalar_checked_input(read->cx, read->reader, op, id, read->next, read->depth);
}

// scalar.rs:292-335 the `LoadItem`, `LoadBound` and `LoadIndex` arm of the `resolve` closure.
static struct stack_input_option scalar_payload(struct scalar_cx *cx, enum opcode op, uint64_t arg,
                                                size_t next) {
    const struct plan *plan = cx->plan;
    const struct regions_row *source = display_scope_guard_payload(false, plan, cx->inputs, cx->arm, arg, op);
    if (!source)
        return (struct stack_input_option){};
    // The renderer evaluates the subject before entering the row.
    size_t subject_depth = cx->filter ? 0 : cx->depth;
    struct scalar_read read = {cx, source->arm, next, subject_depth};
    if (cx->filter) {
        struct u32_option owner = source->arm;
        struct plan_code expr = source->subject;
        size_t index = plan->derives.count + plan->slots.count + source->arms.start;
        bool count = op == OPCODE_LOAD_INDEX;
        struct u32_bool_pair visit = scalar_visit(cx->checked, index, 0, true, count);
        if (visit.second) {
            if (!cx->scope || !display_scope_available(cx->scope, owner, expr))
                return (struct stack_input_option){};
            if (scalar_computed(cx)) {
                struct goal goal = {GOAL_PAYLOAD, .payload = TYPE_KIND_OPTION};
                if (op == OPCODE_LOAD_INDEX)
                    goal = (struct goal){GOAL_POSITIONS};
                else if (op == OPCODE_LOAD_ITEM)
                    goal = (struct goal){GOAL_PAYLOAD, .payload = TYPE_KIND_LIST};
                struct u32_option save =
                    count ? (struct u32_option){} : (struct u32_option){true, visit.first};
                struct scalar_body body = {owner, expr, goal, subject_depth, save};
                PUSH(&cx->checked->pending, body);
                if (!count)
                    return scalar_pending();
            } else if (count) {
                struct u32_option id = bytecode_direct(plan_code_at(plan, expr), OPCODE_LOAD_SLOT);
                if (!id.some)
                    return (struct stack_input_option){};
                struct stack_input_option input =
                    scalar_checked_input(cx, source->arm, OPCODE_LOAD_SLOT, id.value, next, subject_depth);
                if (!input.some)
                    return (struct stack_input_option){};
                struct type_kind_option kind = stack_input_kind(input.value, plan);
                if (!kind.some || kind.value != TYPE_KIND_LIST)
                    return (struct stack_input_option){};
            }
        }
        if (scalar_computed(cx) && !count) {
            struct type_kind_detail_pair_option known =
                key_table_type_kind_detail_pair_option_by_index(&cx->checked->seen, visit.first);
            return known.some ? scalar_known(known.value) : (struct stack_input_option){};
        }
    }
    return stack_input_direct_payload(plan, source, op, scalar_read_input, &read);
}

static bool scalar_conforms(void *context, struct plan_value value) {
    struct scalar_conform *conform = context;
    return plan_value_conforms(&value, conform->plan, conform->ty);
}

// scalar.rs:272-345 the `resolve` closure of `result`: what one instruction of the expression
// reads, or nothing when the instruction is not allowed here.
static struct stack_input_option scalar_resolve(void *context, struct bytecode_instruction step,
                                                struct type_kind_detail_pair_option receiver, size_t next) {
    struct scalar_cx *cx = context;
    const struct plan *plan = cx->plan;
    uint64_t arg = step.args.at[0];
    enum opcode op = step.op;
    if (op == OPCODE_LOAD_SLOT || op == OPCODE_LOAD_DERIVE)
        return scalar_checked_input(cx, cx->arm, op, (uint32_t)arg, next, cx->depth);
    if (op == OPCODE_LOAD_RESOURCE
        && (scalar_producer(cx) || ((cx->select & VIEWPORT_GUARD) != 0 && cx->rotation))) {
        if (arg >= plan->resources.count)
            return (struct stack_input_option){};
        const struct resources_row *resource = &plan->resources.at[arg];
        if (!scalar_producer(cx)
            && (!slice_is(plan_str(plan, resource->source), "exactViewport")
                || plan_type(plan, resource->ty)->kind != TYPE_KIND_RECORD))
            return (struct stack_input_option){};
        return scalar_declared(resource->ty);
    }
    if (scalar_producer(cx) && core_eval_reads_resource(op))
        return scalar_known(scalar_plain(TYPE_KIND_BOOL));
    if ((op == OPCODE_LOAD_ITEM || op == OPCODE_LOAD_BOUND || op == OPCODE_LOAD_INDEX) && cx->rows != 0)
        return scalar_payload(cx, op, arg, next);
    if (op == OPCODE_CALL) {
        if (!cx->guard_calls || !receiver.some || !stack_fits_kind(receiver.value, TYPE_KIND_STRING))
            return (struct stack_input_option){};
        struct stdlib_option function = code_guard_call(cx->b, op, arg);
        if (!function.some)
            return (struct stack_input_option){};
        if (function.value == STDLIB_TRIM)
            return scalar_known(scalar_plain(TYPE_KIND_STRING));
        if (function.value == STDLIB_IS_EMPTY)
            return scalar_known(scalar_plain(TYPE_KIND_BOOL));
        return (struct stack_input_option){};
    }
    return (struct stack_input_option){};
}

// scalar.rs:148-371
struct type_kind_detail_pair_option scalar_result(uint32_t select, bool filter, uint8_t rows,
                                                  const struct plan *plan, struct bindings_row binding,
                                                  struct scalar_body arg2, struct scalar_checked *checked,
                                                  struct stack_types *types, struct resume *resume) {
    struct bindings_row b = binding;
    b.expr = arg2.expr;
    // The domain walk bounds the returned values. Check the stack on every path
    // to a decision, including predicates and alternatives inside derives.
    // The domain walk bounds filter alternatives separately from the
    // evaluations nested inside their condition.
    size_t limit = filter ? MAX_CALL_DEPTH : MAX_CHOICE_DEPTH - 1;
    if (arg2.depth > limit)
        return (struct type_kind_detail_pair_option){};
    bool rotation = paint_rotates(b);
    bool guard_calls = (select & LINKS_GUARD_CALLS) != 0 && checked->calls;
    bool computed = filter && rows == 2;
    bool guard = arg2.goal.kind == GOAL_CHOICE || arg2.goal.kind == GOAL_INPUT;
    // Direct calls use the guard table. A call inside a typed input still
    // lets a call-free condition use arithmetic on the result.
    struct u8_list code = plan_code_at(plan, b.expr);
    enum expression mode = checked->mode;
    if (filter) {
        if (computed && !guard) {
            mode = EXPRESSION_PRODUCER;
        } else if (resume && resume_mode(resume).some) {
            mode = resume_mode(resume).value;
        } else {
            mode = EXPRESSION_ARITHMETIC;
            struct bytecode_instruction_list steps = code_scan_instructions(code);
            EACH (step, steps) {
                if (step->op == OPCODE_CALL) {
                    mode = EXPRESSION_TYPED_GUARD;
                    break;
                }
            }
        }
    }
    struct u32_option expected = {};
    bool mounted = filter;
    if (arg2.goal.kind == GOAL_INPUT) {
        expected = (struct u32_option){true, arg2.goal.input.first};
        mounted = filter && arg2.goal.input.second;
    } else if (arg2.goal.kind == GOAL_PRODUCER) {
        expected = (struct u32_option){true, arg2.goal.producer.first};
        mounted = filter && arg2.goal.producer.second;
    }
    const struct display_scope *scope = checked->scope;
    const struct callers *inputs = scope ? display_scope_callers(scope) : nullptr;
    struct scalar_cx cx = {
        .select = select,
        .filter = filter,
        .rows = rows,
        .guard_calls = guard_calls,
        .rotation = rotation,
        .guard = guard,
        .mounted = mounted,
        .plan = plan,
        .b = b,
        .arm = arg2.arm,
        .depth = arg2.depth,
        .code = code,
        .inputs = inputs,
        .scope = scope,
        .checked = checked,
    };
    struct type_kind_detail_pair_option operand =
        computed
            ? stack_types_expression_true(types, plan, code, mode, expected, resume, scalar_resolve, &cx)
            : stack_types_expression_false(types, plan, code, mode, expected, resume, scalar_resolve, &cx);
    if (!operand.some)
        return (struct type_kind_detail_pair_option){};
    enum type_kind result = operand.value.first;
    struct detail value = operand.value.second;
    struct type_kind_detail_pair pair = {result, value};
    if (arg2.goal.kind == GOAL_CHOICE)
        return (struct type_kind_detail_pair_option){true, pair};
    if (arg2.goal.kind == GOAL_PAYLOAD && computed) {
        if (result != arg2.goal.payload)
            return (struct type_kind_detail_pair_option){};
        return stack_types_element(types, plan, value);
    }
    if (arg2.goal.kind == GOAL_POSITIONS) {
        if (result != TYPE_KIND_LIST)
            return (struct type_kind_detail_pair_option){};
        return (struct type_kind_detail_pair_option){true, {TYPE_KIND_LIST, value}};
    }
    if (arg2.goal.kind == GOAL_PRODUCER && computed) {
        if (!stack_types_assign(types, plan, pair, arg2.goal.producer.first))
            return (struct type_kind_detail_pair_option){};
        return (struct type_kind_detail_pair_option){true, pair};
    }
    if (arg2.goal.kind != GOAL_INPUT)
        return (struct type_kind_detail_pair_option){};
    uint32_t ty = arg2.goal.input.first;
    const struct types_row *row = plan_type(plan, ty);
    if (row->kind != result)
        return (struct type_kind_detail_pair_option){};
    if (result == TYPE_KIND_STRING && row->fields.len && !(value.kind == DETAIL_TYPED && value.typed == ty)) {
        // A caller owes the declared enum, even if its slot has no writes.
        if (filter)
            return (struct type_kind_detail_pair_option){};
        struct scalar_conform conform = {plan, ty};
        if (!code_binding_closed_values_with(select, plan, b, true, scalar_conforms, &conform))
            return (struct type_kind_detail_pair_option){};
    }
    return (struct type_kind_detail_pair_option){true, pair};
}
