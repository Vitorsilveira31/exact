// engine/core-plan/src/code/scalar.rs
#include "../core-plan.h"

// The state that the closures of `result` read, for the walk with COMPONENTS = false, SELECT = 0,
// FILTER = false and ROWS = 1: the plan, the rotation of the binding, the callers of the scope and
// the body being checked.
struct scalar_cx {
    const struct plan *plan;
    bool rotation;
    const struct callers *inputs;
    struct u32_option arm;
    size_t depth;
    struct scalar_checked *checked;
};

// The reader of a payload's input: its arm and the depth it is checked at.
struct scalar_read {
    struct scalar_cx *cx;
    struct u32_option reader;
    size_t depth;
};

struct scalar_conform {
    const struct plan *plan;
    uint32_t ty;
};

static struct stack_input_option scalar_declared(uint32_t ty) {
    return (struct stack_input_option){true, {STACK_INPUT_DECLARED, .declared = ty}};
}

static struct type_kind_detail_pair_option scalar_none_operand(void *context) {
    (void)context;
    return (struct type_kind_detail_pair_option){};
}

// scalar.rs:198-204 the `visit` closure of `result`: the slot of an input at its depth, and whether
// that slot is new. Mounted and mode are false in this walk.
static struct u32_bool_pair scalar_visit(struct scalar_checked *checked, size_t index, size_t depth) {
    unsigned __int128 key = ((unsigned __int128)index << 64) | ((unsigned __int128)depth << 2);
    return key_table_type_kind_detail_pair_option_get_or_insert_with(&checked->seen, key, scalar_none_operand,
                                                                     nullptr);
}

// scalar.rs:225-238 the `check_value` closure of `result`: a body of the walk to check later.
static void scalar_check_value(struct scalar_cx *cx, struct u32_option arm, struct plan_code expr,
                               uint32_t ty, bool at_mount, size_t depth) {
    struct goal goal = {GOAL_INPUT, .input = {ty, at_mount}};
    struct scalar_body body = {arm, expr, goal, depth, {}};
    PUSH(&cx->checked->pending, body);
}

// scalar.rs:205-257 the `checked_input` closure of `result`: the declared type of one input read by
// a reader. A derive's body is queued to be checked unless its slot was seen at this depth.
static struct stack_input_option scalar_checked_input(struct scalar_cx *cx, struct u32_option reader,
                                                      enum opcode op, uint32_t id, size_t depth) {
    const struct plan *plan = cx->plan;
    struct u32_option found = display_scope_input_type(false, plan, reader, op, id, cx->rotation, false);
    if (!found.some)
        return (struct stack_input_option){};
    uint32_t ty = found.value;
    // A slot that is not mounted is read at its declared type.
    if (op == OPCODE_LOAD_SLOT)
        return scalar_declared(ty);
    // A derive is checked one level deeper than its reader.
    struct u32_bool_pair visit = scalar_visit(cx->checked, id, depth + 1);
    if (!visit.second)
        return scalar_declared(ty);
    struct u32_option_plan_code_bool_triple_list_option args = {};
    if (cx->inputs)
        args = key_table_u32_option_plan_code_bool_triple_list_get(&cx->inputs->arguments, id);
    if (args.some) {
        // A placeholder takes its value from each caller, even in hidden arms.
        EACH (arg, args.value)
            scalar_check_value(cx, arg->first, arg->second, ty, true, arg->third ? 0 : depth + 1);
    } else {
        const struct derives_row *row = &plan->derives.at[id];
        scalar_check_value(cx, row->owner, row->body, ty, false, depth + 1);
    }
    return scalar_declared(ty);
}

// scalar.rs:297-299 the `input` closure of the payload arm: `checked_input` read by the payload's own
// reader.
static struct stack_input_option scalar_read_input(void *context, enum opcode op, uint32_t id) {
    struct scalar_read *read = context;
    return scalar_checked_input(read->cx, read->reader, op, id, read->depth);
}

// scalar.rs:292-335 the `LoadItem`, `LoadBound` and `LoadIndex` arm of the `resolve` closure, for a
// walk that is not a filter: the payload is read directly from its declared source.
static struct stack_input_option scalar_payload(struct scalar_cx *cx, enum opcode op, uint64_t arg) {
    const struct regions_row *source =
        display_scope_guard_payload(false, cx->plan, cx->inputs, cx->arm, arg, op);
    if (!source)
        return (struct stack_input_option){};
    // The renderer evaluates the subject before entering the row.
    struct scalar_read read = {cx, source->arm, cx->depth};
    return stack_input_direct_payload(cx->plan, source, op, scalar_read_input, &read);
}

static bool scalar_conforms(void *context, struct plan_value value) {
    struct scalar_conform *conform = context;
    return plan_value_conforms(&value, conform->plan, conform->ty);
}

// scalar.rs:272-345 the `resolve` closure of `result`: what one instruction of the expression reads,
// or nothing when the instruction is not allowed here. Guard calls are off with SELECT = 0, and the
// resource arm needs a producer or the viewport guard, which this walk has neither of.
static struct stack_input_option scalar_resolve(void *context, struct bytecode_instruction step,
                                                [[maybe_unused]] struct type_kind_detail_pair_option receiver,
                                                [[maybe_unused]] size_t next) {
    struct scalar_cx *cx = context;
    uint64_t arg = step.args.at[0];
    if (step.op == OPCODE_LOAD_SLOT || step.op == OPCODE_LOAD_DERIVE)
        return scalar_checked_input(cx, cx->arm, step.op, (uint32_t)arg, cx->depth);
    if (step.op == OPCODE_LOAD_ITEM || step.op == OPCODE_LOAD_BOUND || step.op == OPCODE_LOAD_INDEX)
        return scalar_payload(cx, step.op, arg);
    return (struct stack_input_option){};
}

// scalar.rs:109-115
bool scalar_boolean_choice_false(const struct plan *p, struct u32_option arm, struct bindings_row b) {
    struct type_kind_option found =
        scalar_choice_false_0_false_1(p, arm, b, nullptr, false, EXPRESSION_GUARD);
    return found.some && found.value == TYPE_KIND_BOOL;
}

// scalar.rs:44-107
struct type_kind_option scalar_choice_false_0_false_1(const struct plan *p, struct u32_option arm,
                                                      struct bindings_row b,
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
    struct type_kind_detail_pair_option value =
        scalar_result_false_0_false_1(p, b, root, &checked, &types, nullptr);
    if (!value.some)
        return (struct type_kind_option){};
    while (checked.pending.count) {
        struct scalar_body input = *POP(&checked.pending);
        if (!scalar_result_false_0_false_1(p, b, input, &checked, &types, nullptr).some)
            return (struct type_kind_option){};
    }
    return (struct type_kind_option){true, value.value.first};
}

// scalar.rs:148-371
struct type_kind_detail_pair_option scalar_result_false_0_false_1(
    const struct plan *plan, struct bindings_row binding, struct scalar_body arg2,
    struct scalar_checked *checked, struct stack_types *types, struct resume *resume) {
    struct bindings_row b = binding;
    b.expr = arg2.expr;
    // The domain walk bounds the returned values. Check the stack on every path
    // to a decision, including predicates and alternatives inside derives.
    if (arg2.depth > MAX_CHOICE_DEPTH - 1)
        return (struct type_kind_detail_pair_option){};
    bool rotation = paint_rotates(b);
    struct u8_list code = plan_code_at(plan, b.expr);
    // An input or producer goal expects its declared type.
    struct u32_option expected = {};
    if (arg2.goal.kind == GOAL_INPUT)
        expected = (struct u32_option){true, arg2.goal.input.first};
    else if (arg2.goal.kind == GOAL_PRODUCER)
        expected = (struct u32_option){true, arg2.goal.producer.first};
    const struct display_scope *scope = checked->scope;
    struct scalar_cx cx = {
        .plan = plan,
        .rotation = rotation,
        .inputs = scope ? display_scope_callers(scope) : nullptr,
        .arm = arg2.arm,
        .depth = arg2.depth,
        .checked = checked,
    };
    struct type_kind_detail_pair_option operand =
        stack_types_expression_false(types, plan, code, checked->mode, expected, resume, scalar_resolve, &cx);
    if (!operand.some)
        return (struct type_kind_detail_pair_option){};
    struct type_kind_detail_pair pair = operand.value;
    if (arg2.goal.kind == GOAL_CHOICE)
        return (struct type_kind_detail_pair_option){true, pair};
    if (arg2.goal.kind == GOAL_POSITIONS) {
        if (pair.first != TYPE_KIND_LIST)
            return (struct type_kind_detail_pair_option){};
        return (struct type_kind_detail_pair_option){true, pair};
    }
    // A payload goal and a producer goal need a computed walk, so they have no answer here.
    if (arg2.goal.kind != GOAL_INPUT)
        return (struct type_kind_detail_pair_option){};
    uint32_t ty = arg2.goal.input.first;
    const struct types_row *row = plan_type(plan, ty);
    if (row->kind != pair.first)
        return (struct type_kind_detail_pair_option){};
    if (pair.first == TYPE_KIND_STRING && row->fields.len
        && !(pair.second.kind == DETAIL_TYPED && pair.second.typed == ty)) {
        // A caller owes the declared enum, even if its slot has no writes.
        struct scalar_conform conform = {plan, ty};
        if (!code_binding_closed_values_with(0, plan, b, true, scalar_conforms, &conform))
            return (struct type_kind_detail_pair_option){};
    }
    return (struct type_kind_detail_pair_option){true, pair};
}
