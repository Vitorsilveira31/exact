// engine/core-plan/src/code.rs
#include "core-plan.h"

struct offset_values_filter {
    const struct plan *p;
    struct u32_option value_type;
    bool (*accept)(void *context, const struct plan_value *);
    void *context;
};

struct word_callback {
    void (*word)(void *context, struct slice);
    void *context;
};

struct word_test {
    bool reject_numbers;
    bool (*valid)(void *context, struct slice);
    void *context;
};

static struct plan_value code_str_value(struct slice text) {
    return (struct plan_value){.kind = PLAN_VALUE_STR, .str = text};
}

static struct plan_value code_number_value(double number) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = number};
}

static bool offset_values_add(void *context, struct plan_value value) {
    struct offset_values_filter *filter = context;
    if (filter->value_type.some && !plan_value_conforms(&value, filter->p, filter->value_type.value))
        return false;
    if (value.kind == PLAN_VALUE_STR && theme_any_token(filter->p, value.str).some)
        return false;
    return filter->accept(filter->context, &value);
}

static bool closed_words_add(void *context, struct slice word) {
    struct word_callback *callback = context;
    callback->word(callback->context, word);
    return true;
}

static bool closed_string_words_add(void *context, struct plan_value value) {
    struct word_callback *callback = context;
    if (value.kind != PLAN_VALUE_STR)
        return false;
    callback->word(callback->context, value.str);
    return true;
}

static bool word_domain_add(void *context, struct plan_value value) {
    struct word_test *test = context;
    if (value.kind == PLAN_VALUE_NUMBER)
        return !test->reject_numbers;
    if (value.kind != PLAN_VALUE_STR)
        return true;
    return test->valid(test->context, value.str);
}

static bool press_cue_none_add(void *context, struct plan_value value) {
    (void)context;
    return value.kind == PLAN_VALUE_STR && slice_is(value.str, "none");
}

static bool choices_add(void *context, struct plan_value value) {
    PUSH((struct plan_value_bool_pair_list *)context, ((struct plan_value_bool_pair){value, true}));
    return true;
}

// The arm of a string test: its offset in the code and its text.
static bool tested_literal(const struct plan *p, struct plan_code expr, struct u32_option ty, uint64_t pc,
                           uint64_t id, struct u32_slice_pair *out) {
    struct slice word = plan_str(p, (struct str_id){(uint32_t)id});
    if (ty.some
        && !plan_value_conforms(&(struct plan_value){.kind = PLAN_VALUE_STR, .str = word}, p, ty.value))
        return false;
    if (pc > UINT32_MAX || expr.offset > UINT32_MAX - (uint32_t)pc)
        return false;
    uint32_t offset = expr.offset + (uint32_t)pc;
    if (offset == UINT32_MAX)
        return false;
    *out = (struct u32_slice_pair){offset + 1, word};
    return true;
}

// code.rs:957-1011
bool code_offset_values(const struct plan *p, struct bindings_row b, bool terminal,
                        bool (*accept)(void *context, const struct plan_value *), void *context) {
    struct plan_code_u32_option_pair_option settled = code_settled_expr(p, b, true);
    if (!settled.some)
        return false;
    struct plan_code expr = settled.value.first;
    struct u32_option ty = settled.value.second;
    struct u64_opcode_u64_triple_list_u64_pair_option decoded = domain_decode(plan_code_at(p, expr));
    if (!decoded.some)
        return false;
    struct u64_opcode_u64_triple_list steps = decoded.value.first;
    if (!steps.count || steps.at[0].second != OPCODE_LOAD_SLOT)
        return false;
    uint32_t id = (uint32_t)steps.at[0].third;
    const struct slots_row *slot = plan_slot(p, id);
    struct u32_option route_hold = plan_route_hold_slot(p);
    if (slot->owner.some || slot->late || (route_hold.some && route_hold.value == id))
        return false;
    const struct u64_opcode_u64_triple *rest = steps.at + 1;
    uint32_t rest_count = steps.count - 1;
    struct u32_option value_type = {};
    if (!rest_count) {
        // Terminal reload can carry root slots even when the plan declares a GUI.
        enum type_kind kind = plan_type(p, slot->ty)->kind;
        if (terminal || ty.some || domain_external_slot(p, id)
            || (kind != TYPE_KIND_STRING && kind != TYPE_KIND_NUMBER))
            return false;
        value_type = (struct u32_option){true, slot->ty};
    } else {
        if (rest_count != 4 || rest[0].second != OPCODE_JUMP_IF_FALSE || rest[2].second != OPCODE_JUMP)
            return false;
        enum opcode op = rest[1].second;
        if ((op != OPCODE_NUMBER && op != OPCODE_STR) || rest[3].second != op)
            return false;
        struct code_value_option init = code_scan_scalar(plan_code_at(p, slot->init));
        if (!init.some || init.value.kind != CODE_VALUE_BOOL)
            return false;
        value_type = ty;
    }
    struct offset_values_filter filter = {p, value_type, accept, context};
    return code_closed_values(p, b, offset_values_add, &filter);
}

// code.rs:1015-1024
struct u32_option_u32_slice_pair_x2_pair_option code_string_choice(const struct plan *p,
                                                                   struct bindings_row b) {
    struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option tested = code_tested_strings(p, b);
    if (!tested.some)
        return (struct u32_option_u32_slice_pair_x2_pair_option){};
    struct u32_option slot = {};
    struct opcode_u64_pair_option guard = tested.value.first;
    if (guard.some) {
        uint32_t id = (uint32_t)guard.value.second;
        if (!plan_slot(p, id)->owner.some)
            slot = (struct u32_option){true, id};
    }
    return (struct u32_option_u32_slice_pair_x2_pair_option){true, {slot, tested.value.second}};
}

// Only a direct Boolean test identifies the guard. Two comparisons of the
// same string slot can select different arms.
// code.rs:1028-1090
struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option code_tested_strings(const struct plan *p,
                                                                                struct bindings_row b) {
    struct plan_code_u32_option_pair_option settled = code_settled_expr(p, b, false);
    if (!settled.some)
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    struct plan_code expr = settled.value.first;
    struct u32_option ty = settled.value.second;
    struct u64_opcode_u64_triple_list_u64_pair_option decoded = domain_decode(plan_code_at(p, expr));
    if (!decoded.some)
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    struct u64_opcode_u64_triple_list steps = decoded.value.first;
    uint64_t ret = decoded.value.second;
    if (steps.count < 4)
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    uint32_t guard_count = steps.count - 4;
    const struct u64_opcode_u64_triple *tail = steps.at + guard_count;
    if (tail[0].second != OPCODE_JUMP_IF_FALSE || tail[1].second != OPCODE_STR
        || tail[2].second != OPCODE_JUMP || tail[3].second != OPCODE_STR)
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    uint64_t target = tail[0].third, yes = tail[1].first, left = tail[1].third;
    uint64_t end = tail[2].third, no = tail[3].first, right = tail[3].third;
    // A branch inside the guard could bypass these arms with a component prop.
    enum type_kind kind = TYPE_KIND_BOOL;
    uint64_t id = 0;
    const struct u64_opcode_u64_triple *guard = steps.at;
    if (guard_count == 1 && guard[0].second == OPCODE_LOAD_SLOT) {
        id = guard[0].third;
    } else if (guard_count == 3 && (guard[2].second == OPCODE_EQ || guard[2].second == OPCODE_NE)
               && ((guard[0].second == OPCODE_LOAD_SLOT && guard[1].second == OPCODE_STR)
                   || (guard[0].second == OPCODE_STR && guard[1].second == OPCODE_LOAD_SLOT))) {
        id = (guard[0].second == OPCODE_LOAD_SLOT ? guard[0] : guard[1]).third;
        kind = TYPE_KIND_STRING;
    } else {
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    }
    // The guard is a slot here, so the walk through derives does not apply.
    bool root = ty.some;
    if (id >= p->slots.count)
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    const struct slots_row *slot = &p->slots.at[id];
    if (root && (slot->late || slot->owner.some))
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    uint32_t input = slot->ty;
    if (target != no || end != ret || plan_type(p, input)->kind != kind)
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    struct opcode_u64_pair_option flag = {};
    if (kind == TYPE_KIND_BOOL)
        flag = (struct opcode_u64_pair_option){true, {OPCODE_LOAD_SLOT, id}};
    struct u32_slice_pair_x2 arms = {};
    if (!tested_literal(p, expr, ty, yes, left, &arms.at[0])
        || !tested_literal(p, expr, ty, no, right, &arms.at[1]))
        return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){};
    return (struct opcode_u64_pair_option_u32_slice_pair_x2_pair_option){true, {flag, arms}};
}

// code.rs:1092-1098
bool code_closed_values(const struct plan *p, struct bindings_row b,
                        bool (*add)(void *context, struct plan_value), void *context) {
    return domain_values(0, p, b, (struct u32_option){}, false, false, add, context);
}

// code.rs:1108-1136
bool code_template_step(struct code_template *self, const struct plan *p, enum opcode op, uint64_t arg) {
    struct plan_value value = {};
    switch (op) {
    case OPCODE_BIND_LOCAL: {
        struct plan_value *top = POP(&self->stack);
        if (!top)
            return false;
        PUSH(&self->locals, *top);
        return true;
    }
    case OPCODE_DROP_LOCAL:
        return POP(&self->locals) != nullptr;
    case OPCODE_LOAD_LOCAL:
        if (arg >= self->locals.count)
            return false;
        value = plan_value_clone(&self->locals.at[arg]);
        break;
    case OPCODE_STR:
        if (arg >= p->strings.count)
            return false;
        value = code_str_value(p->strings.at[arg]);
        break;
    case OPCODE_NUMBER:
        value = code_number_value(bits_double(arg));
        break;
    case OPCODE_NEG: {
        struct plan_value *top = POP(&self->stack);
        if (!top || top->kind != PLAN_VALUE_NUMBER)
            return false;
        value = code_number_value(-top->number);
        break;
    }
    case OPCODE_CALL: {
        if (arg != STDLIB_TO_STRING)
            return false;
        struct plan_value *top = POP(&self->stack);
        if (!top)
            return false;
        struct plan_value_option text = calls_text_of(top);
        if (!text.some)
            return false;
        value = text.value;
        break;
    }
    case OPCODE_CONCAT: {
        struct plan_value *right = POP(&self->stack);
        if (!right)
            return false;
        struct plan_value operand = *right;
        struct plan_value *top = LAST(self->stack);
        if (!top)
            return false;
        struct trap error = {};
        if (!expressions_join_text(top, operand, 0, &error))
            return false;
        self->joined = true;
        return true;
    }
    default:
        return false;
    }
    PUSH(&self->stack, value);
    return true;
}

// code.rs:1138-1149
struct plan_value_option code_template_result(struct u8_list code, const struct plan *p) {
    struct code_template template = {};
    struct bytes_reader reader = bytes_reader_new(code);
    while (!bytes_reader_is_empty(&reader)) {
        struct opcode_u64_x3_pair instruction = {};
        struct trap error = {};
        if (!steps_instruction(&reader, &instruction, &error))
            return (struct plan_value_option){};
        if (instruction.first == OPCODE_RETURN && bytes_reader_is_empty(&reader) && template.joined) {
            struct plan_value *top = POP(&template.stack);
            return top ? (struct plan_value_option){true, *top} : (struct plan_value_option){};
        }
        if (!code_template_step(&template, p, instruction.first, instruction.second.at[0]))
            return (struct plan_value_option){};
    }
    return (struct plan_value_option){};
}

// code.rs:1152-1154
struct plan_value_option code_fixed_template(const struct plan *p, struct bindings_row b) {
    return code_template_result(plan_code_at(p, b.expr), p);
}

// code.rs:1165-1200
struct plan_value_bool_pair_list_bool_pair_option line_heights_choices(const struct plan *p,
                                                                       struct bindings_row b) {
    struct plan_value_bool_pair_list guarded = {};
    if (code_guarded_values(LINKS_GUARD_CALLS, p, b, choices_add, &guarded))
        return (struct plan_value_bool_pair_list_bool_pair_option){true, {guarded, true}};
    struct plan_value_option fixed = code_fixed_template(p, b);
    if (fixed.some) {
        struct plan_value_bool_pair_list values = {};
        PUSH(&values, ((struct plan_value_bool_pair){fixed.value, true}));
        return (struct plan_value_bool_pair_list_bool_pair_option){true, {values, true}};
    }
    struct writer_use_option source = line_heights_writer_use(p, b);
    if (!source.some)
        return (struct plan_value_bool_pair_list_bool_pair_option){true, {}};
    struct plan_value_bool_pair_list_bool_pair_option known = heights_open(p, b);
    struct plan_value_bool_pair_list values = {};
    if (source.value == WRITER_USE_REQUIRED) {
        if (!known.some)
            return (struct plan_value_bool_pair_list_bool_pair_option){};
        values = known.value.first;
    } else {
        // Link what the scan found, but validate a choice only when selected.
        if (known.some)
            values = known.value.first;
        EACH (item, values)
            item->second = false;
    }
    return (struct plan_value_bool_pair_list_bool_pair_option){true, {values, false}};
}

// code.rs:1204-1216
bool code_guarded_values(uint32_t select, const struct plan *p, struct bindings_row b,
                         bool (*add)(void *context, struct plan_value), void *context) {
    bool position = links_positions(select) && bindings_row_is_style(b, GENERATED_STYLE_ID_POSITION_TYPE)
                    && !computed_literal_value(p, b).some;
    bool strict_slots = position || bindings_row_is_style(b, GENERATED_STYLE_ID_FILTER)
                        || bindings_row_is_style(b, GENERATED_STYLE_ID_LINE_HEIGHT);
    return domain_values(select, p, b, (struct u32_option){}, position, strict_slots, add, context);
}

// code.rs:1223-1231
struct stdlib_option code_guard_call(struct bindings_row b, enum opcode op, uint64_t function) {
    if (op != OPCODE_CALL || b.kind != BINDING_KIND_STYLE)
        return (struct stdlib_option){};
    struct stdlib_option call = stdlib_from_wire((uint8_t)function);
    if (!call.some)
        return (struct stdlib_option){};
    EACH (pair, SUPPORT_GUARD_CALLS)
        if (pair->first == b.id && pair->second == call.value)
            return call;
    return (struct stdlib_option){};
}

// code.rs:1235-1243
struct plan_value_option code_binding_literal_value(const struct plan *p, struct bindings_row b) {
    struct u8_list code = plan_code_at(p, b.expr);
    if (code.count == 2 && code.at[0] == OPCODE_NONE && code.at[1] == OPCODE_RETURN)
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_OPTION, .option = nullptr}};
    return computed_literal_value(p, b);
}

// code.rs:1248-1254
bool code_binding_closed_values(const struct plan *p, struct bindings_row b,
                                bool (*add)(void *context, struct plan_value), void *context) {
    return code_binding_closed_values_with(0, p, b, true, add, context);
}

// code.rs:1258-1268
bool code_binding_closed_values_with(uint32_t select, const struct plan *p, struct bindings_row b,
                                     bool allow_identical_arms, bool (*add)(void *context, struct plan_value),
                                     void *context) {
    struct plan_value_option literal = code_binding_literal_value(p, b);
    if (literal.some)
        return add(context, literal.value);
    return domain_values(select, p, b, (struct u32_option){}, allow_identical_arms, true, add, context);
}

// code.rs:1271-1274
bool code_has_press_action(const struct plan *plan, const struct nodes_row *node) {
    if (sites_press_handler(plan, node))
        return true;
    struct bindings_row_list rows = sites_node_bindings(plan, node);
    EACH (row, rows)
        if (bindings_row_is_prop(*row, GENERATED_PROP_ID_HREF))
            return true;
    return false;
}

// code.rs:1281-1289
bool code_selected_press_cue(const struct plan *p, struct bindings_row b, uint32_t mask) {
    if (!bindings_row_is_style(b, GENERATED_STYLE_ID_PRESS_HAPTIC))
        return false;
    uint32_t select = (UINT32_MAX & mask & LINKS_GUARD_CALLS) ? UINT32_MAX : 0;
    return !domain_values(select, p, b, (struct u32_option){}, true, true, press_cue_none_add, nullptr);
}

// code.rs:1292-1301
bool code_closed_words(const struct plan *p, struct bindings_row b, void (*word)(void *context, struct slice),
                       void *context) {
    struct word_callback callback = {word, context};
    return code_word_domain(false, p, b, closed_words_add, &callback);
}

// code.rs:1306-1312
bool code_closed_string_words(const struct plan *p, struct bindings_row b,
                              void (*word)(void *context, struct slice), void *context) {
    struct word_callback callback = {word, context};
    return code_binding_closed_values(p, b, closed_string_words_add, &callback);
}

// code.rs:1315-1335
bool code_word_domain(bool reject_numbers, const struct plan *p, struct bindings_row b,
                      bool (*valid)(void *context, struct slice), void *context) {
    struct code_scan scan = {};
    struct code_value value = {};
    struct expression_error error = {};
    if (code_scan_literal(&scan, plan_code_at(p, b.expr), &value, &error)) {
        if (value.kind == CODE_VALUE_STR)
            return valid(context, plan_str(p, value.str));
        if (value.kind == CODE_VALUE_NUMBER)
            return !reject_numbers;
        return true;
    }
    struct word_test test = {reject_numbers, valid, context};
    return domain_values(0, p, b, (struct u32_option){}, true, false, word_domain_add, &test);
}
