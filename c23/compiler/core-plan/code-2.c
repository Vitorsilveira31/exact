// engine/core-plan/src/code.rs
#include "core-plan.h"

SET(domain_literal_set, struct u8_u64_pair, u8_u64_pair_order);

static bool domain_host_supplied(const struct plan *p, uint32_t slot);
static struct plan_value_x2_option domain_display_toggle(const struct plan *p, uint32_t slot,
                                                         struct u8_list code);

// Whether a step of the branch starts at `pc`. The steps are in order of their pc.
static bool steps_has_pc(struct u64_opcode_u64_triple_list steps, uint64_t pc) {
    EACH (step, steps)
        if (step->first == pc)
            return true;
    return false;
}

// Whether `PROPERTY_GUARDS` holds the pair of a property and an operand.
static bool property_guard(uint16_t id, uint64_t arg) {
    EACH (guard, PROPERTY_GUARDS)
        if (guard->first == id && guard->second == arg)
            return true;
    return false;
}

static bool action_writes_slot(const struct plan *p, const struct actions_row *action, uint32_t slot) {
    for (uint32_t id = action->writes.start; id < action->writes.start + action->writes.len; id++)
        if (plan_write(p, id)->slot == slot)
            return true;
    return false;
}

// The callback of `domain_values` that appends to a list.
static bool push_plan_value(void *context, struct plan_value value) {
    struct plan_value_list *values = context;
    PUSH(values, value);
    return true;
}

// Whether a step of a branch's predicate may stay there: the test of the Rust `all` closure.
static bool guard_step_allowed(uint32_t select, const struct plan *p, struct bindings_row row,
                               struct u64_opcode_u64_triple_list guard, uint64_t decision, uint64_t other,
                               struct u64_opcode_u64_triple step) {
    enum opcode op = step.second;
    uint64_t at = step.first, arg = step.third;
    bool jump =
        op == OPCODE_JUMP || op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE || op == OPCODE_FILTER;
    if (op == OPCODE_LOAD_SLOT || op == OPCODE_LOAD_DERIVE || op == OPCODE_LOAD_ITEM
        || op == OPCODE_LOAD_INDEX || op == OPCODE_LOAD_BOUND || op == OPCODE_LOAD_PARAM)
        return true;
    if (opcode_reads_mutation(op) && op != OPCODE_FAILURE_MUTATION)
        return true;
    if (core_eval_local_expression(op) || resource_part_from_opcode(op).some)
        return true;
    if (jump && at < arg && arg <= decision && (arg == decision || steps_has_pc(guard, arg)))
        return true;
    if (slice_is(p->surface, "terminal") && (jump || op == OPCODE_MAP) && (arg <= decision || arg == other))
        return true;
    if (op == OPCODE_CALL && row.kind == BINDING_KIND_PROP && property_guard(row.id, arg))
        return true;
    return (select & LINKS_GUARD_CALLS) != 0 && code_guard_call(row, op, arg).some;
}

// The steps before the one at `pc`, which is where a jump to `pc` lands: the steps are in order of their pc.
static uint32_t steps_before(struct u64_opcode_u64_triple_list steps, uint64_t pc) {
    uint32_t index = 0;
    while (index < steps.count && steps.at[index].first < pc)
        index++;
    return index;
}

// Each literal that can be the result, and `None` for a result of any other kind.
// The initial value of a state slot stands beside its `None`.
// code.rs:552-598
struct plan_value_option_list domain_results(const struct plan *p, struct plan_code result) {
    struct plan_value_option_list values = {};
    struct u64_set seen = {}, slots = {};
    struct plan_code_list codes = {};
    PUSH(&codes, result);
    struct plan_code *popped;
    while ((popped = POP(&codes))) {
        struct plan_code code = *popped;
        struct u64_opcode_u64_triple_list_u64_pair_option decoded = domain_decode(plan_code_at(p, code));
        if (!decoded.some) {
            PUSH(&values, (struct plan_value_option){});
            continue;
        }
        struct u64_opcode_u64_triple_list steps = decoded.value.first;
        // A place is reached from the step before it and from each jump to it.
        struct u64_list ends = {};
        PUSH(&ends, decoded.value.second);
        uint64_t *popped_end;
        while ((popped_end = POP(&ends))) {
            uint64_t end = *popped_end;
            uint32_t before = steps_before(steps, end);
            for (uint32_t index = 0; index < before; index++) {
                struct u64_opcode_u64_triple step = steps.at[index];
                bool last = index + 1 == before;
                enum opcode op = step.second;
                uint64_t arg = step.third;
                if (op == OPCODE_RETURN) {
                    PUSH(&values, (struct plan_value_option){});
                } else if (op == OPCODE_JUMP && arg == end) {
                    PUSH(&ends, step.first);
                } else if ((op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE || op == OPCODE_FILTER
                            || op == OPCODE_MAP)
                           && arg == end) {
                    PUSH(&values, (struct plan_value_option){});
                } else if (op == OPCODE_JUMP) {
                    // The other jumps only move on.
                } else if (op == OPCODE_DROP_LOCAL && last) {
                    PUSH(&ends, step.first);
                } else if (op == OPCODE_LOAD_DERIVE && last) {
                    if (u64_set_add(&seen, arg)) {
                        struct plan_code_option body = arg <= UINT32_MAX
                                                           ? domain_alternative_body(p, (uint32_t)arg)
                                                           : (struct plan_code_option){};
                        if (body.some)
                            PUSH(&codes, body.value);
                        else
                            PUSH(&values, (struct plan_value_option){});
                    }
                } else if (op == OPCODE_LOAD_SLOT && last) {
                    PUSH(&values, (struct plan_value_option){});
                    if (u64_set_add(&slots, arg))
                        PUSH(&codes, plan_slot(p, (uint32_t)arg)->init);
                } else if (last) {
                    PUSH(&values, domain_literal(p, op, arg));
                }
            }
        }
    }
    return values;
}

// code.rs:600-607
struct plan_code_option domain_alternative_body(const struct plan *p, uint32_t id) {
    if (id >= p->derives.count)
        return (struct plan_code_option){};
    const struct derives_row *row = &p->derives.at[id];
    if (row->unsettled && plan_component_prop(p, id).some)
        return (struct plan_code_option){};
    return (struct plan_code_option){true, row->body};
}

// code.rs:609-742
bool domain_branch(uint32_t select, const struct plan *p, struct bindings_row row,
                   struct u64_opcode_u64_triple_list steps, uint64_t join, struct plan_value_list *values,
                   struct u64_size_pair_set *seen, size_t depth) {
    if (depth == MAX_CHOICE_DEPTH)
        return false;
    if (links_positions(select) && bindings_row_is_style(row, GENERATED_STYLE_ID_POSITION_TYPE)) {
        uint32_t count = steps.count;
        if (count >= 3 && steps.at[count - 3].second == OPCODE_BIND_LOCAL
            && steps.at[count - 2].second == OPCODE_LOAD_LOCAL && steps.at[count - 2].third == 0
            && steps.at[count - 1].second == OPCODE_DROP_LOCAL) {
            struct u64_opcode_u64_triple_list body = SUBLIST(steps, 0, count - 3);
            EACH (step, body)
                if (step->second == OPCODE_BIND_LOCAL)
                    return false;
            return domain_branch(select, p, row, body, steps.at[count - 3].first, values, seen, depth + 1);
        }
        if (steps.count == 1 && steps.at[0].second == OPCODE_LOAD_SLOT) {
            struct u32_option slot = {true, (uint32_t)steps.at[0].third};
            return domain_values(select, p, row, slot, true, true, push_plan_value, values);
        }
        struct u64_opcode_u64_triple_list_plan_value_x2_pair_option matched =
            keywords_matched(p, steps, join);
        if (matched.some) {
            for (int i = 0; i < 2; i++)
                PUSH(values, matched.value.second.at[i]);
            return true;
        }
    }
    // Only discard cleanup shared by every arm. A jump can skip the
    // last arm's inlined helper and land after its local bindings end.
    if (steps.count > 0 && steps.at[steps.count - 1].second == OPCODE_DROP_LOCAL) {
        uint64_t last_target = 0;
        EACH (step, steps)
            if (step->second == OPCODE_JUMP && step->third > last_target)
                last_target = step->third;
        while (steps.count > 0 && steps.at[steps.count - 1].second == OPCODE_DROP_LOCAL) {
            uint64_t pc = steps.at[steps.count - 1].first;
            if (pc < last_target)
                break;
            steps.count--;
            join = pc;
        }
    }
    if (steps.count == 1 && steps.at[0].second == OPCODE_LOAD_DERIVE) {
        // A shared arm adds its alternatives once. A longer path must still
        // respect the depth limit even if a shorter path reached it first.
        uint64_t derive_id = steps.at[0].third;
        if (!u64_size_pair_set_add(seen, (struct u64_size_pair){derive_id, depth}))
            return true;
        if (derive_id > UINT32_MAX)
            return false;
        struct plan_code_option body = domain_alternative_body(p, (uint32_t)derive_id);
        if (!body.some)
            return false;
        struct u64_opcode_u64_triple_list_u64_pair_option inner = domain_decode(plan_code_at(p, body.value));
        if (!inner.some)
            return false;
        return domain_branch(select, p, row, inner.value.first, inner.value.second, values, seen, depth + 1);
    }
    bool has_value = false;
    struct plan_value_option value = {};
    if (steps.count == 1) {
        value = domain_literal(p, steps.at[0].second, steps.at[0].third);
        if (!value.some)
            return false;
        has_value = true;
    } else if (steps.count == 2 && steps.at[0].second == OPCODE_NUMBER && steps.at[1].second == OPCODE_NEG) {
        // An authored negative number in a branch lowers to a negated literal; the
        // negation flips the sign bit, so a negated zero stays distinct from zero.
        value = (struct plan_value_option){
            true, {.kind = PLAN_VALUE_NUMBER, .number = -bits_double(steps.at[0].third)}};
        has_value = true;
    }
    if (has_value) {
        bool held = false;
        EACH (held_value, *values) {
            if (held_value->kind == PLAN_VALUE_NUMBER && value.value.kind == PLAN_VALUE_NUMBER)
                held = double_bits(held_value->number) == double_bits(value.value.number);
            else
                held = plan_value_equal(held_value, &value.value);
            if (held)
                break;
        }
        if (!held)
            PUSH(values, value.value);
        return true;
    }
    // The first jump to this join ends the true arm. Short-circuit guards
    // and nested choices have earlier joins, regardless of each arm's length.
    uint32_t end = 0;
    while (end < steps.count && !(steps.at[end].second == OPCODE_JUMP && steps.at[end].third == join))
        end++;
    if (end == steps.count)
        return false;
    struct u64_opcode_u64_triple_list before = SUBLIST(steps, 0, end);
    struct u64_opcode_u64_triple_list tail = SUBLIST(steps, end, steps.count);
    uint64_t skip = tail.at[0].first;
    struct u64_opcode_u64_triple_list otherwise_arm = SUBLIST(tail, 1, tail.count);
    if (otherwise_arm.count == 0)
        return false;
    uint64_t start = otherwise_arm.at[0].first;
    uint32_t conditional = 0;
    while (
        conditional < before.count
        && !(before.at[conditional].second == OPCODE_JUMP_IF_FALSE && before.at[conditional].third == start))
        conditional++;
    if (conditional == before.count)
        return false;
    struct u64_opcode_u64_triple_list guard = SUBLIST(before, 0, conditional);
    struct u64_opcode_u64_triple_list rest = SUBLIST(before, conditional, before.count);
    uint64_t decision = rest.at[0].first, other = rest.at[0].third;
    struct u64_opcode_u64_triple_list yes = SUBLIST(rest, 1, rest.count);
    // A predicate may compute local values and branch within itself. Every branch
    // must finish at the final decision before either literal arm can be read.
    if (guard.count == 0)
        return false;
    EACH (step, guard)
        if (!guard_step_allowed(select, p, row, guard, decision, other, *step))
            return false;
    if (guard.count == 1 && guard.at[0].second == OPCODE_LOAD_SLOT
        && plan_type(p, plan_slot(p, (uint32_t)guard.at[0].third)->ty)->kind != TYPE_KIND_BOOL)
        return false;
    if (!domain_branch(select, p, row, yes, skip, values, seen, depth + 1))
        return false;
    return domain_branch(select, p, row, otherwise_arm, join, values, seen, depth + 1);
}

// code.rs:762-769
static bool domain_host_supplied(const struct plan *p, uint32_t slot) {
    const struct slots_row *row = plan_slot(p, slot);
    if (row->persist || row->late || (p->locale.some && p->locale.value == slot)
        || (p->format.some && p->format.value == slot))
        return true;
    EACH (mutation, p->mutations)
        if (mutation->slot == slot)
            return true;
    return false;
}

// code.rs:772-781
struct plan_code_option domain_value_expr(const struct plan *p, struct bindings_row b) {
    struct plan_code expr = b.expr;
    for (int i = 0; i < 8; i++) {
        struct u32_option derive = bytecode_direct(plan_code_at(p, expr), OPCODE_LOAD_DERIVE);
        if (!derive.some)
            break;
        struct plan_code_option body = domain_alternative_body(p, derive.value);
        if (!body.some)
            return (struct plan_code_option){};
        expr = body.value;
    }
    return (struct plan_code_option){true, expr};
}

// code.rs:783-885
bool domain_values(uint32_t select, const struct plan *p, struct bindings_row b,
                   struct u32_option nested_slot, bool allow_identical_arms, bool strict_slots,
                   bool (*add)(void *context, struct plan_value), void *context) {
    struct plan_code_option value_expr = domain_value_expr(p, b);
    if (!value_expr.some)
        return false;
    struct plan_code expr = value_expr.value;
    struct u32_option slot = nested_slot;
    if (!slot.some)
        slot = bytecode_direct(plan_code_at(p, expr), OPCODE_LOAD_SLOT);
    if (!slot.some) {
        struct u64_opcode_u64_triple_list_u64_pair_option decoded = domain_decode(plan_code_at(p, expr));
        if (!decoded.some)
            return false;
        struct u64_opcode_u64_triple_list steps = decoded.value.first;
        uint64_t ret = decoded.value.second;
        if ((select & OPTIONAL_DISPLAY) != 0 && plan_code_equal(expr, b.expr) && domain_display(b)) {
            struct plan_value_x2_option pair = domain_optional_display(p, b, steps, ret);
            if (pair.some) {
                for (int i = 0; i < 2; i++)
                    if (!add(context, pair.value.at[i]))
                        return false;
                return true;
            }
        }
        struct plan_value_list values = {};
        struct u64_size_pair_set seen = {};
        if (!domain_branch(select, p, b, steps, ret, &values, &seen, 0))
            return false;
        bool repeated_policy = b.kind == BINDING_KIND_STYLE
                               && ((b.id == GENERATED_STYLE_ID_SAFE_AREA && steps.count > 1)
                                   || b.id == GENERATED_STYLE_ID_TRANSITION);
        bool single = allow_identical_arms || paint_rotates(b)
                      || bindings_row_is_style(b, GENERATED_STYLE_ID_POSITION_AREA)
                      || bindings_row_is_style(b, GENERATED_STYLE_ID_PRESS_HAPTIC)
                      || bindings_row_is_style(b, GENERATED_STYLE_ID_FILTER);
        if (values.count < 2 && !single && !repeated_policy)
            return false;
        EACH (item, values)
            if (!add(context, *item))
                return false;
        return true;
    }
    uint32_t slot_id = slot.value;
    // A persisted angle need not be one of the values written by an action.
    if (paint_rotates(b))
        return false;
    const struct slots_row *row = plan_slot(p, slot_id);
    if ((p->router.some && p->router.value == slot_id) || row->owner.some
        || (strict_slots && domain_host_supplied(p, slot_id)))
        return false;
    struct code_value_option scalar = code_scan_scalar(plan_code_at(p, row->init));
    if (!scalar.some)
        return false;
    struct opcode_u64_pair initial;
    if (scalar.value.kind == CODE_VALUE_NUMBER)
        initial = (struct opcode_u64_pair){OPCODE_NUMBER, double_bits(scalar.value.number)};
    else if (scalar.value.kind == CODE_VALUE_STR)
        initial = (struct opcode_u64_pair){OPCODE_STR, scalar.value.str.value};
    else
        return false;
    struct plan_value_option first = domain_literal(p, initial.first, initial.second);
    if (!first.some || !add(context, first.value))
        return false;
    struct domain_literal_set literals = {};
    bool has_heights = bindings_row_is_style(b, GENERATED_STYLE_ID_LINE_HEIGHT);
    struct writers heights = has_heights ? writers_new(p, slot_id) : (struct writers){};
    size_t remaining = plan_code_len(p);
    EACH (action, p->actions) {
        if (has_heights) {
            if (!writers_includes(&heights, action))
                continue;
            if (action->body.len > remaining)
                return false;
            remaining -= action->body.len;
        } else if (!action_writes_slot(p, action, slot_id)) {
            continue;
        }
        struct u8_list code = plan_code_at(p, action->body);
        if (links_positions(select) && bindings_row_is_style(b, GENERATED_STYLE_ID_POSITION_TYPE)) {
            if (!keywords_stores(p, b, slot_id, code, add, context))
                return false;
            continue;
        }
        struct bytes_reader r = bytes_reader_new(code);
        struct opcode_u64_pair_option last = {};
        while (!bytes_reader_is_empty(&r)) {
            struct opcode_u64_x3_pair instruction = {};
            struct trap error = {};
            if (!steps_instruction(&r, &instruction, &error))
                return false;
            enum opcode op = instruction.first;
            if (op == OPCODE_JUMP || op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE
                || op == OPCODE_MAP) {
                if (select == UINT32_MAX && bindings_row_is_prop(b, GENERATED_PROP_ID_NAVIGATION_BAR)) {
                    if (!keywords_stores(p, b, slot_id, code, add, context))
                        return false;
                    goto next_action;
                }
                if ((select & DISPLAY_TOGGLE) != 0 && op == OPCODE_JUMP_IF_FALSE
                    && plan_code_equal(b.expr, expr) && domain_display(b)) {
                    struct plan_value_x2_option toggles = domain_display_toggle(p, slot_id, code);
                    if (!toggles.some)
                        return false;
                    for (int i = 0; i < 2; i++)
                        if (!add(context, toggles.value.at[i]))
                            return false;
                    goto next_action;
                }
                return false;
            }
            if (op == OPCODE_STORE_SLOT && instruction.second.at[0] == slot_id) {
                struct opcode_u64_pair_option taken = TAKE(&last);
                if (!taken.some)
                    return false;
                enum opcode taken_op = taken.value.first;
                uint64_t taken_arg = taken.value.second;
                // The first store of a literal that is the same as the initial value is not listed again.
                bool wanted = !has_heights
                              || (!(taken_op == initial.first && taken_arg == initial.second)
                                  && domain_literal_set_add(
                                      &literals, (struct u8_u64_pair){(uint8_t)taken_op, taken_arg}));
                if (wanted) {
                    struct plan_value_option literal_value = domain_literal(p, taken_op, taken_arg);
                    if (!literal_value.some || !add(context, literal_value.value))
                        return false;
                }
            }
            last = (struct opcode_u64_pair_option){true, {op, instruction.second.at[0]}};
        }
next_action:;
    }
    return true;
}

// code.rs:902-904
bool domain_external_slot(const struct plan *p, uint32_t slot) {
    return slice_is(p->surface, "terminal") || domain_host_supplied(p, slot);
}

// The test of `domain_display_toggle`: a display binding that reads the slot.
struct display_of_slot {
    const struct plan *p;
    uint32_t slot;
};

static bool display_of_slot_test(void *context, struct bindings_row b) {
    const struct display_of_slot *test = context;
    struct u32_option read = bytecode_direct(plan_code_at(test->p, b.expr), OPCODE_LOAD_SLOT);
    return domain_display(b) && read.some && read.value == test->slot;
}

// code.rs:906-931
static struct plan_value_x2_option domain_display_toggle(const struct plan *p, uint32_t slot,
                                                         struct u8_list code) {
    if (domain_external_slot(p, slot) || plan_type(p, plan_slot(p, slot)->ty)->kind != TYPE_KIND_STRING)
        return (struct plan_value_x2_option){};
    struct display_of_slot test = {p, slot};
    if (domain_regional(p, display_of_slot_test, &test))
        return (struct plan_value_x2_option){};
    struct u64_opcode_u64_triple_list_u64_pair_option decoded = domain_decode(code);
    if (!decoded.some)
        return (struct plan_value_x2_option){};
    struct u64_opcode_u64_triple_list steps = decoded.value.first;
    if (steps.count != 8)
        return (struct plan_value_x2_option){};
    const struct u64_opcode_u64_triple *s = steps.at;
    if (s[0].second != OPCODE_LOAD_SLOT || s[1].second != OPCODE_STR || s[2].second != OPCODE_EQ
        || s[3].second != OPCODE_JUMP_IF_FALSE || s[4].second != OPCODE_STR || s[5].second != OPCODE_JUMP
        || s[6].second != OPCODE_STR || s[7].second != OPCODE_STORE_SLOT)
        return (struct plan_value_x2_option){};
    uint64_t read = s[0].third, yes = s[4].third, join = s[5].third, no = s[6].third;
    uint64_t other = s[3].third, otherwise = s[6].first, store = s[7].first, write = s[7].third;
    if (read != slot || write != read || other != otherwise || join != store)
        return (struct plan_value_x2_option){};
    struct plan_value_option first = domain_literal(p, OPCODE_STR, yes);
    if (!first.some)
        return (struct plan_value_x2_option){};
    struct plan_value_option second = domain_literal(p, OPCODE_STR, no);
    if (!second.some)
        return (struct plan_value_x2_option){};
    return (struct plan_value_x2_option){true, {.at = {first.value, second.value}}};
}

// A component argument can replace the body of an at-read derive.
// code.rs:947-953
struct plan_code_u32_option_pair_option code_settled_expr(const struct plan *p, struct bindings_row b,
                                                          bool root) {
    struct u32_option derive = bytecode_direct(plan_code_at(p, b.expr), OPCODE_LOAD_DERIVE);
    if (!derive.some)
        return (struct plan_code_u32_option_pair_option){true, {b.expr, {}}};
    if (derive.value >= p->derives.count)
        return (struct plan_code_u32_option_pair_option){};
    const struct derives_row *row = &p->derives.at[derive.value];
    if (row->unsettled || (root && row->owner.some))
        return (struct plan_code_u32_option_pair_option){};
    return (struct plan_code_u32_option_pair_option){true, {row->body, {true, row->ty}}};
}
