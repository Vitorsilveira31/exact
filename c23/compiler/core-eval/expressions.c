// engine/core-eval/src/expressions.rs
#include "core-eval.h"

static bool expressions_scope_depth(const struct core_eval_frame *f, const struct core_eval_step *s,
                                    uint16_t *out, struct trap *error);

static struct plan_value expressions_list_value(struct plan_value_list items) {
    return (struct plan_value){.kind = PLAN_VALUE_LIST, .list = items};
}

static struct plan_value expressions_record_value(struct plan_value_list items) {
    return (struct plan_value){.kind = PLAN_VALUE_RECORD, .record = items};
}

static double expressions_sum(double a, double b) {
    return a + b;
}

static double expressions_difference(double a, double b) {
    return a - b;
}

static double expressions_product(double a, double b) {
    return a * b;
}

static double expressions_quotient(double a, double b) {
    return a / b;
}

static bool expressions_number_gt(double a, double b) {
    return a > b;
}

static bool expressions_number_lt(double a, double b) {
    return a < b;
}

static bool expressions_number_le(double a, double b) {
    return a <= b;
}

static bool expressions_number_ge(double a, double b) {
    return a >= b;
}

static bool expressions_order_gt(int order) {
    return order > 0;
}

static bool expressions_order_lt(int order) {
    return order < 0;
}

static bool expressions_order_le(int order) {
    return order <= 0;
}

static bool expressions_order_ge(int order) {
    return order >= 0;
}

static struct bool_option expressions_known(bool value) {
    return (struct bool_option){true, value};
}

// The bit pattern of a number, which `to_bits` compares.
static uint64_t expressions_bits(double x) {
    uint64_t bits;
    memcpy(&bits, &x, sizeof bits);
    return bits;
}

// expressions.rs:4-7
bool expressions_unit(struct core_eval_frame *f, const struct core_eval_step *arg1, struct trap *error) {
    (void)error;
    (void)arg1;
    struct plan_value value = {.kind = PLAN_VALUE_UNIT};
    PUSH(&f->stack, value);
    return true;
}

// expressions.rs:8-11
bool expressions_boolean(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    (void)error;
    struct plan_value value = {.kind = PLAN_VALUE_BOOL, .bool_ = s->operand != 0};
    PUSH(&f->stack, value);
    return true;
}

// expressions.rs:12-21
bool expressions_param(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    if (f->depth != 0) {
        *error = (struct trap){.kind = TRAP_BAD_PARAM, .bad_param = {s->pc, (uint16_t)s->operand}};
        return false;
    }
    struct plan_value value;
    if (!f->scope->param(f->scope->self, (uint16_t)s->operand, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// expressions.rs:23-30
static bool expressions_scope_depth(const struct core_eval_frame *f, const struct core_eval_step *s,
                                    uint16_t *out, struct trap *error) {
    uint16_t operand = (uint16_t)s->operand;
    if (f->cut > UINT16_MAX - operand) {
        *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {s->pc, UINT16_MAX}};
        return false;
    }
    *out = (uint16_t)(f->cut + operand);
    return true;
}

// expressions.rs:32-38
bool expressions_index(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint16_t depth;
    if (!expressions_scope_depth(f, s, &depth, error))
        return false;
    fuel_record(f->fuel, (struct core_eval_cache_input){.kind = CORE_EVAL_CACHE_INPUT_INDEX, .index = depth});
    struct plan_value value;
    if (!f->scope->index(f->scope->self, depth, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// expressions.rs:39-45
bool expressions_item(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint16_t depth;
    if (!expressions_scope_depth(f, s, &depth, error))
        return false;
    fuel_record(f->fuel, (struct core_eval_cache_input){.kind = CORE_EVAL_CACHE_INPUT_ITEM, .item = depth});
    struct plan_value value;
    if (!f->scope->item(f->scope->self, depth, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// expressions.rs:46-52
bool expressions_bound(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint16_t depth;
    if (!expressions_scope_depth(f, s, &depth, error))
        return false;
    fuel_record(f->fuel, (struct core_eval_cache_input){.kind = CORE_EVAL_CACHE_INPUT_BOUND, .bound = depth});
    struct plan_value value;
    if (!f->scope->bound(f->scope->self, depth, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// expressions.rs:54-58
bool expressions_field(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value *top;
    if (!core_eval_frame_top_mut(f, s->pc, &top, error))
        return false;
    struct plan_value field;
    if (!expressions_record_field(top, (uint16_t)s->operand, s->pc, &field, error))
        return false;
    *top = field;
    return true;
}

// expressions.rs:59-70
bool expressions_record_field(const struct plan_value *value, uint16_t index, size_t pc,
                              struct plan_value *out, struct trap *error) {
    if (value->kind != PLAN_VALUE_RECORD) {
        *error = (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {pc, OPCODE_FIELD}};
        return false;
    }
    if (index >= value->record.count) {
        *error = (struct trap){.kind = TRAP_BAD_FIELD, .bad_field = {pc, index}};
        return false;
    }
    *out = plan_value_clone(&value->record.at[index]);
    return true;
}

// expressions.rs:71-75
bool expressions_concat(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value b;
    if (!core_eval_frame_pop(f, s->pc, &b, error))
        return false;
    struct plan_value *top;
    if (!core_eval_frame_top_mut(f, s->pc, &top, error))
        return false;
    return expressions_join_text(top, b, s->pc, error);
}

// expressions.rs:78-113
bool expressions_join_text(struct plan_value *top, struct plan_value b, size_t pc, struct trap *error) {
    if (!plan_value_is_str(top) || !plan_value_is_str(&b)) {
        *error = (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {pc, OPCODE_CONCAT}};
        return false;
    }
    size_t a_len = plan_value_text_len(top);
    size_t b_len = plan_value_text_len(&b);
    if (a_len + b_len > MAX_STRING) {
        *error = (struct trap){.kind = TRAP_STRING_TOO_LONG, .string_too_long = {pc}};
        return false;
    }
    if (b_len == 0)
        return true;
    if (a_len == 0) {
        *top = b;
        return true;
    }
    *top = plan_value_str(format("{}{}", plan_value_text(top), plan_value_text(&b)));
    return true;
}

// expressions.rs:114-127
bool expressions_arithmetic(struct core_eval_frame *f, const struct core_eval_step *s, enum opcode op,
                            double (*binary)(double, double), struct trap *error) {
    struct plan_value b;
    if (!core_eval_frame_pop(f, s->pc, &b, error))
        return false;
    struct plan_value *a;
    if (!core_eval_frame_top_mut(f, s->pc, &a, error))
        return false;
    if (a->kind != PLAN_VALUE_NUMBER || b.kind != PLAN_VALUE_NUMBER) {
        *error = core_eval_step_mismatch(s, op);
        return false;
    }
    a->number = binary(a->number, b.number);
    return true;
}

// expressions.rs:128-130
bool expressions_add(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_arithmetic(f, s, OPCODE_ADD, expressions_sum, error);
}

// expressions.rs:131-133
bool expressions_mul(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_arithmetic(f, s, OPCODE_MUL, expressions_product, error);
}

// expressions.rs:136-138
bool expressions_div(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_arithmetic(f, s, OPCODE_DIV, expressions_quotient, error);
}

// expressions.rs:139-145
bool expressions_neg(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value *n;
    if (!core_eval_frame_top_mut(f, s->pc, &n, error))
        return false;
    if (n->kind != PLAN_VALUE_NUMBER) {
        *error = core_eval_step_mismatch(s, OPCODE_NEG);
        return false;
    }
    n->number = -n->number;
    return true;
}

// expressions.rs:146-158
bool expressions_equal(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    bool same_requested = s->operand == 0;
    struct plan_value b;
    if (!core_eval_frame_pop(f, s->pc, &b, error))
        return false;
    struct plan_value *top;
    if (!core_eval_frame_top_mut(f, s->pc, &top, error))
        return false;
    enum opcode op = same_requested ? OPCODE_EQ : OPCODE_NE;
    struct bool_option same = expressions_compare(top, &b, false);
    if (!same.some) {
        *error = core_eval_step_mismatch(s, op);
        return false;
    }
    *top = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = same.value == same_requested};
    return true;
}

static struct bool_option expressions_compare_items(const struct plan_value_list *a,
                                                    const struct plan_value_list *b, bool bits) {
    if (bits && a->at == b->at && a->count == b->count)
        return expressions_known(true);
    if (a->count != b->count)
        return expressions_known(false);
    for (uint32_t i = 0; i < a->count; i++) {
        struct bool_option same = expressions_compare(&a->at[i], &b->at[i], bits);
        if (!same.some)
            return same;
        if (!same.value)
            return expressions_known(false);
    }
    return expressions_known(true);
}

// expressions.rs:159-191
struct bool_option expressions_compare(const struct plan_value *a, const struct plan_value *b, bool bits) {
    if (a->kind == PLAN_VALUE_NUMBER && b->kind == PLAN_VALUE_NUMBER) {
        if (bits)
            return expressions_known(expressions_bits(a->number) == expressions_bits(b->number));
        return expressions_known(a->number == b->number);
    }
    if (a->kind == PLAN_VALUE_BOOL && b->kind == PLAN_VALUE_BOOL)
        return expressions_known(a->bool_ == b->bool_);
    if (a->kind == PLAN_VALUE_STR && b->kind == PLAN_VALUE_STR)
        return expressions_known(plan_value_text_len(a) == plan_value_text_len(b)
                                 && (plan_value_same_str(a, b) || plan_value_equal(a, b)));
    if (a->kind == PLAN_VALUE_UNIT && b->kind == PLAN_VALUE_UNIT)
        return expressions_known(true);
    if (a->kind == PLAN_VALUE_OPTION && b->kind == PLAN_VALUE_OPTION && a->option && b->option) {
        if (bits && a->option == b->option)
            return expressions_known(true);
        return expressions_compare(a->option, b->option, bits);
    }
    if (a->kind == PLAN_VALUE_OPTION && b->kind == PLAN_VALUE_OPTION)
        return expressions_known(!a->option && !b->option);
    if ((a->kind == PLAN_VALUE_LIST && b->kind == PLAN_VALUE_LIST)
        || (a->kind == PLAN_VALUE_RECORD && b->kind == PLAN_VALUE_RECORD)) {
        const struct plan_value_list *x = a->kind == PLAN_VALUE_LIST ? &a->list : &a->record;
        const struct plan_value_list *y = b->kind == PLAN_VALUE_LIST ? &b->list : &b->record;
        return expressions_compare_items(x, y, bits);
    }
    return (struct bool_option){};
}

// expressions.rs:192-202
bool expressions_jump(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    size_t next = s->operand;
    const struct callback_callback *callback = core_eval_frame_active_callback(f);
    if (next < f->next || (callback && next > callback->end)) {
        *error = (struct trap){.kind = TRAP_BAD_JUMP, .bad_jump = {s->pc, core_eval_frame_wire(f, next)}};
        return false;
    }
    f->next = next;
    return true;
}

// expressions.rs:203-209
bool expressions_conditional(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value v;
    if (!core_eval_frame_pop(f, s->pc, &v, error))
        return false;
    if (v.kind == PLAN_VALUE_BOOL) {
        if (v.bool_)
            return true;
        return expressions_jump(f, s, error);
    }
    *error = core_eval_step_mismatch(s, OPCODE_JUMP_IF_FALSE);
    return false;
}

// expressions.rs:210-213
bool expressions_none(struct core_eval_frame *f, const struct core_eval_step *arg1, struct trap *error) {
    (void)error;
    (void)arg1;
    struct plan_value value = {.kind = PLAN_VALUE_OPTION};
    PUSH(&f->stack, value);
    return true;
}

// expressions.rs:214-220
bool expressions_some(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value *top;
    if (!core_eval_frame_top_mut(f, s->pc, &top, error))
        return false;
    struct plan_value v = plan_value_some(REPLACE(top, plan_value_default()));
    if (!bounds_check(&v, s->pc, error))
        return false;
    *top = v;
    return true;
}

// expressions.rs:221-232
bool expressions_collect(struct core_eval_frame *f, size_t pc, size_t count,
                         struct plan_value (*build)(struct plan_value_list), struct trap *error) {
    struct size_option at = core_eval_frame_arguments(f, count);
    if (!at.some) {
        *error = (struct trap){.kind = TRAP_STACK_UNDERFLOW, .stack_underflow = {pc}};
        return false;
    }
    struct plan_value_list items = COPY(SUBLIST(f->stack, at.value, f->stack.count));
    f->stack.count = (uint32_t)at.value;
    struct plan_value value = build(items);
    if (!bounds_check(&value, pc, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// expressions.rs:233-237
bool expressions_record(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    if (s->operand >= f->plan->types.count) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    uint32_t fields = f->plan->types.at[s->operand].fields.len;
    return expressions_collect(f, s->pc, fields, expressions_record_value, error);
}

// expressions.rs:238-240
bool expressions_list(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_collect(f, s->pc, s->operand, expressions_list_value, error);
}

// expressions.rs:242-244
bool expressions_greater(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_ordered(f, s, OPCODE_GT, expressions_number_gt, expressions_order_gt, error);
}

// expressions.rs:245-251
bool expressions_not(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value *value;
    if (!core_eval_frame_top_mut(f, s->pc, &value, error))
        return false;
    if (value->kind != PLAN_VALUE_BOOL) {
        *error = core_eval_step_mismatch(s, OPCODE_NOT);
        return false;
    }
    value->bool_ = !value->bool_;
    return true;
}

// expressions.rs:252-258
bool expressions_if_none(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value *top;
    if (!core_eval_frame_top_mut(f, s->pc, &top, error))
        return false;
    if (top->kind != PLAN_VALUE_OPTION) {
        *error = core_eval_step_mismatch(s, OPCODE_JUMP_IF_NONE);
        return false;
    }
    if (!top->option)
        return expressions_jump(f, s, error);
    return true;
}

// expressions.rs:259-261
bool expressions_pop(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value value;
    return core_eval_frame_pop(f, s->pc, &value, error);
}

// expressions.rs:262-272
bool expressions_unwrap(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct plan_value *top;
    if (!core_eval_frame_top_mut(f, s->pc, &top, error))
        return false;
    struct plan_value taken = REPLACE(top, plan_value_default());
    if (taken.kind == PLAN_VALUE_OPTION && taken.option) {
        *top = is_shared(taken.option) ? plan_value_clone(taken.option) : *taken.option;
        return true;
    }
    if (taken.kind == PLAN_VALUE_OPTION) {
        *error = (struct trap){.kind = TRAP_UNWRAP_NONE, .unwrap_none = {s->pc}};
        return false;
    }
    *error = core_eval_step_mismatch(s, OPCODE_UNWRAP);
    return false;
}

// expressions.rs:274-276
bool expressions_sub(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_arithmetic(f, s, OPCODE_SUB, expressions_difference, error);
}

// expressions.rs:280-282
bool expressions_rem(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_arithmetic(f, s, OPCODE_REM, expressions_rem_f64, error);
}

// expressions.rs:284-298
double expressions_rem_f64(double a, double b) {
    const double EXACT = 9007199254740992.0;
    if (fabs(a) < EXACT && fabs(b) < EXACT && b != 0.0) {
        int64_t ai = (int64_t)a, bi = (int64_t)b;
        if ((double)ai == a && (double)bi == b) {
            double r = (double)(ai % bi);
            return r == 0.0 && signbit(a) ? -0.0 : r;
        }
    }
    return fmod(a, b);
}

// expressions.rs:301-319
bool expressions_ordered(struct core_eval_frame *f, const struct core_eval_step *s, enum opcode op,
                         bool (*numbers)(double, double), bool (*texts)(int), struct trap *error) {
    struct plan_value right;
    if (!core_eval_frame_pop(f, s->pc, &right, error))
        return false;
    struct plan_value *left;
    if (!core_eval_frame_top_mut(f, s->pc, &left, error))
        return false;
    bool holds;
    if (left->kind == PLAN_VALUE_NUMBER && right.kind == PLAN_VALUE_NUMBER) {
        holds = numbers(left->number, right.number);
    } else {
        struct slice_option a = plan_value_as_str(left);
        if (!a.some) {
            *error = core_eval_step_mismatch(s, op);
            return false;
        }
        struct slice_option b = plan_value_as_str(&right);
        if (!b.some) {
            *error = core_eval_step_mismatch(s, op);
            return false;
        }
        holds = texts(strings_order(a.value, b.value));
    }
    *left = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = holds};
    return true;
}

// expressions.rs:320-322
bool expressions_less(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_ordered(f, s, OPCODE_LT, expressions_number_lt, expressions_order_lt, error);
}

// expressions.rs:323-325
bool expressions_at_most(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_ordered(f, s, OPCODE_LE, expressions_number_le, expressions_order_le, error);
}

// expressions.rs:326-328
bool expressions_at_least(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return expressions_ordered(f, s, OPCODE_GE, expressions_number_ge, expressions_order_ge, error);
}
