// plan/src/bytecode/stack.rs
#include "../plan.h"

static const struct type_kind_detail_pair NO_ITEM = {TYPE_KIND_UNIT, {.kind = DETAIL_EMPTY}};

static bool stack_types_strings_fit(const struct stack_types *self, const struct plan *p, struct detail value,
                                    uint32_t ty);

// Whether one node of a string's domain fits the enum `ty`. The Rust walks the domain with a stack
// of pending nodes; every node is checked and the result does not depend on the order, so each
// choice recurses into its two arms.
static bool stack_types_string_fit_one(const struct stack_types *self, const struct plan *p,
                                       struct detail value, uint32_t ty, struct size_set *seen) {
    switch (value.kind) {
    case DETAIL_LITERAL:
        return stack_enum_member(p, ty, value.literal);
    case DETAIL_TYPED:
        return stack_type_fits(p, value.typed, ty);
    case DETAIL_CHOICE: {
        if (!size_set_add(seen, value.choice))
            return true;
        if (value.choice >= self->choices.count)
            return false;
        const struct detail_detail_pair pair = self->choices.at[value.choice];
        return stack_types_string_fit_one(self, p, pair.first, ty, seen)
               && stack_types_string_fit_one(self, p, pair.second, ty, seen);
    }
    default:
        return false;
    }
}

// stack.rs:896-901
struct detail stack_types_mapped(struct stack_types *self, const struct plan *p, struct detail source,
                                 struct type_kind_detail_pair result) {
    if (type_kind_detail_pair_equal(result, NO_ITEM))
        return (struct detail){.kind = DETAIL_EMPTY};
    return stack_types_wrap(self, result, stack_types_maximum(self, p, source));
}

// stack.rs:903-931
static bool stack_types_strings_fit(const struct stack_types *self, const struct plan *p, struct detail value,
                                    uint32_t ty) {
    if (plan_type(p, ty)->fields.len == 0)
        return true;
    struct size_set seen = {};
    return stack_types_string_fit_one(self, p, value, ty, &seen);
}

// stack.rs:935-961
bool stack_types_assign(const struct stack_types *self, const struct plan *p,
                        struct type_kind_detail_pair value, uint32_t ty) {
    for (uint32_t depth = 0; depth <= BYTECODE_MAX_VALUE_DEPTH; depth++) {
        if (type_kind_detail_pair_equal(value, NO_ITEM))
            return true;
        const struct types_row *row = plan_type(p, ty);
        if (value.first != row->kind)
            return false;
        switch (value.first) {
        case TYPE_KIND_STRING:
            return stack_types_strings_fit(self, p, value.second, ty);
        case TYPE_KIND_RECORD: {
            const struct detail typed = {.kind = DETAIL_TYPED, .typed = ty};
            return detail_equal(value.second, typed)
                   || (value.second.kind == DETAIL_FAILURE && plan_is_failure_record(p, ty));
        }
        case TYPE_KIND_LIST:
        case TYPE_KIND_OPTION: {
            if (value.second.kind == DETAIL_EMPTY)
                return true;
            struct u32_option limit = plan_list_maximum(p, ty);
            if (limit.some) {
                struct u32_option maximum = stack_types_maximum(self, p, value.second);
                if (!maximum.some || maximum.value > limit.value)
                    return false;
            }
            struct type_kind_detail_pair_option element = stack_types_element(self, p, value.second);
            if (!element.some || !row->elem.some)
                return false;
            value = element.value;
            ty = row->elem.value;
            break;
        }
        default:
            return true;
        }
    }
    return false;
}

// stack.rs:964-978
static struct type_kind_detail_pair_option stack_types_common_plain(struct type_kind_detail_pair a,
                                                                    struct type_kind_detail_pair b) {
    if (type_kind_detail_pair_equal(a, b))
        return (struct type_kind_detail_pair_option){true, a};
    if (a.first == b.first && (a.first == TYPE_KIND_NUMBER || a.first == TYPE_KIND_STRING))
        return (struct type_kind_detail_pair_option){true, {a.first, {.kind = DETAIL_PLAIN}}};
    return (struct type_kind_detail_pair_option){};
}

// stack.rs:964-978
struct type_kind_detail_pair_option stack_types_common_false(struct stack_types *self, const struct plan *p,
                                                             struct type_kind_detail_pair a,
                                                             struct type_kind_detail_pair b, bool producer) {
    (void)self;
    (void)p;
    (void)producer;
    return stack_types_common_plain(a, b);
}

// stack.rs:964-978
struct type_kind_detail_pair_option stack_types_common_true(struct stack_types *self, const struct plan *p,
                                                            struct type_kind_detail_pair a,
                                                            struct type_kind_detail_pair b, bool producer) {
    if (producer)
        return stack_types_combine(self, p, a, b);
    return stack_types_common_plain(a, b);
}

// stack.rs:981-999
bool stack_types_join_false_false(struct stack_types *self, const struct plan *p,
                                  struct type_kind_detail_pair_list *stack,
                                  struct type_kind_detail_pair_list other, bool producer) {
    if (stack->count != other.count)
        return false;
    for (uint32_t i = 0; i < stack->count; i++) {
        struct type_kind_detail_pair_option joined =
            stack_types_common_false(self, p, stack->at[i], other.at[i], producer);
        if (!joined.some)
            return false;
        stack->at[i] = joined.value;
    }
    return true;
}

// stack.rs:981-999
bool stack_types_join_true_false(struct stack_types *self, const struct plan *p,
                                 struct type_kind_detail_pair_list *stack,
                                 struct type_kind_detail_pair_list other, bool producer) {
    if (stack->count != other.count)
        return false;
    for (uint32_t i = 0; i < stack->count; i++) {
        struct type_kind_detail_pair_option joined =
            stack_types_common_true(self, p, stack->at[i], other.at[i], producer);
        if (!joined.some)
            return false;
        stack->at[i] = joined.value;
    }
    return true;
}

// stack.rs:1002-1004
struct type_kind_detail_pair_option stack_types_combine(struct stack_types *self, const struct plan *p,
                                                        struct type_kind_detail_pair a,
                                                        struct type_kind_detail_pair b) {
    return stack_types_merge(self, p, a, b, BYTECODE_MAX_VALUE_DEPTH);
}

// stack.rs:1006-1037
struct type_kind_detail_pair_option stack_types_merge(struct stack_types *self, const struct plan *p,
                                                      struct type_kind_detail_pair a,
                                                      struct type_kind_detail_pair b, uint32_t depth) {
    if (type_kind_detail_pair_equal(a, b) || type_kind_detail_pair_equal(b, NO_ITEM))
        return (struct type_kind_detail_pair_option){true, a};
    if (type_kind_detail_pair_equal(a, NO_ITEM))
        return (struct type_kind_detail_pair_option){true, b};
    if (a.first != b.first)
        return (struct type_kind_detail_pair_option){};
    const enum type_kind kind = a.first;
    const struct detail x = a.second, y = b.second;
    switch (kind) {
    case TYPE_KIND_NUMBER:
        return (struct type_kind_detail_pair_option){true, {kind, {.kind = DETAIL_PLAIN}}};
    case TYPE_KIND_STRING:
        if (x.kind == DETAIL_PLAIN || y.kind == DETAIL_PLAIN)
            return (struct type_kind_detail_pair_option){true, {kind, {.kind = DETAIL_PLAIN}}};
        PUSH(&self->choices, ((struct detail_detail_pair){x, y}));
        return (struct type_kind_detail_pair_option){
            true, {kind, {.kind = DETAIL_CHOICE, .choice = self->choices.count - 1}}};
    case TYPE_KIND_RECORD: {
        if (!((x.kind == DETAIL_FAILURE && y.kind == DETAIL_TYPED)
              || (x.kind == DETAIL_TYPED && y.kind == DETAIL_FAILURE)))
            return (struct type_kind_detail_pair_option){};
        const uint32_t ty = x.kind == DETAIL_TYPED ? x.typed : y.typed;
        if (!plan_is_failure_record(p, ty))
            return (struct type_kind_detail_pair_option){};
        return (struct type_kind_detail_pair_option){true, {kind, {.kind = DETAIL_TYPED, .typed = ty}}};
    }
    case TYPE_KIND_OPTION:
    case TYPE_KIND_LIST: {
        if (x.kind == DETAIL_EMPTY)
            return (struct type_kind_detail_pair_option){true, b};
        if (y.kind == DETAIL_EMPTY)
            return (struct type_kind_detail_pair_option){true, a};
        if (depth == 0)
            return (struct type_kind_detail_pair_option){};
        struct u32_option x_maximum = stack_types_maximum(self, p, x);
        struct u32_option y_maximum = stack_types_maximum(self, p, y);
        struct u32_option maximum = {};
        if (x_maximum.some && y_maximum.some)
            maximum = (struct u32_option){true, x_maximum.value > y_maximum.value ? x_maximum.value
                                                                                  : y_maximum.value};
        struct type_kind_detail_pair_option x_element = stack_types_element(self, p, x);
        if (!x_element.some)
            return (struct type_kind_detail_pair_option){};
        struct type_kind_detail_pair_option y_element = stack_types_element(self, p, y);
        if (!y_element.some)
            return (struct type_kind_detail_pair_option){};
        struct type_kind_detail_pair_option element =
            stack_types_merge(self, p, x_element.value, y_element.value, depth - 1);
        if (!element.some)
            return (struct type_kind_detail_pair_option){};
        return (struct type_kind_detail_pair_option){true,
                                                     {kind, stack_types_wrap(self, element.value, maximum)}};
    }
    default:
        return (struct type_kind_detail_pair_option){};
    }
}

// stack.rs:1040-1085
struct type_kind_detail_pair_option stack_types_construct(struct stack_types *self, const struct plan *p,
                                                          enum opcode op, uint64_t arg,
                                                          struct type_kind_detail_pair_list *stack) {
    uint32_t count = 0;
    struct type_kind_detail_pair value;
    switch (op) {
    case OPCODE_NONE:
        value = (struct type_kind_detail_pair){TYPE_KIND_OPTION, {.kind = DETAIL_EMPTY}};
        break;
    case OPCODE_SOME:
        if (stack->count == 0)
            return (struct type_kind_detail_pair_option){};
        count = 1;
        value = (struct type_kind_detail_pair){TYPE_KIND_OPTION,
                                               stack_types_payload(self, stack->at[stack->count - 1])};
        break;
    case OPCODE_RECORD: {
        if (arg > UINT32_MAX)
            return (struct type_kind_detail_pair_option){};
        const uint32_t ty = (uint32_t)arg;
        if (ty >= p->types.count)
            return (struct type_kind_detail_pair_option){};
        const struct types_row *row = &p->types.at[ty];
        if (row->kind != TYPE_KIND_RECORD)
            return (struct type_kind_detail_pair_option){};
        const uint32_t n = row->fields.len;
        if (n > stack->count)
            return (struct type_kind_detail_pair_option){};
        const struct u32_list fields = fields_range_iter(row->fields);
        const struct type_kind_detail_pair *inputs = stack->at + (stack->count - n);
        for (uint32_t i = 0; i < n; i++) {
            if (!stack_types_assign(self, p, inputs[i], plan_field(p, fields.at[i])->ty))
                return (struct type_kind_detail_pair_option){};
        }
        count = n;
        value = (struct type_kind_detail_pair){TYPE_KIND_RECORD, {.kind = DETAIL_TYPED, .typed = ty}};
        break;
    }
    case OPCODE_LIST: {
        const size_t n = arg;
        if (n > stack->count)
            return (struct type_kind_detail_pair_option){};
        const struct type_kind_detail_pair *items = stack->at + (stack->count - n);
        struct detail detail = {.kind = DETAIL_EMPTY};
        if (n > 0) {
            struct type_kind_detail_pair common = items[0];
            for (size_t i = 1; i < n; i++) {
                struct type_kind_detail_pair_option combined = stack_types_combine(self, p, common, items[i]);
                if (!combined.some)
                    return (struct type_kind_detail_pair_option){};
                common = combined.value;
            }
            if (n > UINT32_MAX)
                return (struct type_kind_detail_pair_option){};
            detail = stack_types_wrap(self, common, (struct u32_option){true, (uint32_t)n});
            if (common.first == TYPE_KIND_LIST && detail.kind == DETAIL_NESTED) {
                // A literal can contain lists of unequal length: their sum bounds the flat list.
                struct u32_option flattened = {true, 0};
                for (size_t i = 0; i < n && flattened.some; i++) {
                    struct u32_option maximum = stack_types_maximum(self, p, items[i].second);
                    uint32_t sum;
                    flattened = maximum.some && !__builtin_add_overflow(flattened.value, maximum.value, &sum)
                                    ? (struct u32_option){true, sum}
                                    : (struct u32_option){};
                }
                self->nested.at[detail.nested].flattened = flattened;
            }
        }
        count = (uint32_t)n;
        value = (struct type_kind_detail_pair){TYPE_KIND_LIST, detail};
        break;
    }
    default:
        return (struct type_kind_detail_pair_option){};
    }
    stack->count -= count;
    return (struct type_kind_detail_pair_option){true, value};
}

// stack.rs:1087-1093
struct type_kind_detail_pair_option stack_types_simple(const struct stack_types *self, const struct plan *p,
                                                       struct type_kind_detail_pair value) {
    if (value.first == TYPE_KIND_LIST && value.second.kind != DETAIL_EMPTY) {
        struct type_kind_detail_pair_option element = stack_types_element(self, p, value.second);
        if (!element.some)
            return (struct type_kind_detail_pair_option){};
        return (struct type_kind_detail_pair_option){
            true, {TYPE_KIND_LIST, {.kind = DETAIL_SCALAR, .scalar = element.value.first}}};
    }
    return (struct type_kind_detail_pair_option){true, value};
}

// stack.rs:1095-1101
struct type_kind_detail_pair_option stack_types_limit(struct stack_types *self, const struct plan *p,
                                                      struct type_kind_detail_pair value,
                                                      struct u32_option maximum) {
    if (value.first != TYPE_KIND_LIST)
        return (struct type_kind_detail_pair_option){};
    if (value.second.kind == DETAIL_EMPTY)
        return (struct type_kind_detail_pair_option){true, {TYPE_KIND_LIST, {.kind = DETAIL_EMPTY}}};
    struct type_kind_detail_pair_option element = stack_types_element(self, p, value.second);
    if (!element.some)
        return (struct type_kind_detail_pair_option){};
    return (struct type_kind_detail_pair_option){
        true, {TYPE_KIND_LIST, stack_types_wrap(self, element.value, maximum)}};
}

// The operands of a call, read from the top of the stack down, as the Rust iterator does. Each
// read consumes one operand.
struct call_args {
    const struct type_kind_detail_pair_list *stack;
    uint32_t used;
};

static bool call_next(struct call_args *args, struct type_kind_detail_pair *out) {
    if (args->used >= args->stack->count)
        return false;
    *out = args->stack->at[args->stack->count - 1 - args->used];
    args->used++;
    return true;
}

// Reads the next operand, which must have the kind; `out` may be null.
static bool call_take(struct call_args *args, enum type_kind kind, struct detail *out) {
    struct type_kind_detail_pair value;
    if (!call_next(args, &value) || value.first != kind)
        return false;
    if (out)
        *out = value.second;
    return true;
}

// Whether a detail is empty, or a scalar of one of the allowed kinds.
static bool call_scalar_or_empty(struct detail d, bool number, bool boolean, bool string) {
    return d.kind == DETAIL_EMPTY
           || (d.kind == DETAIL_SCALAR
               && ((number && d.scalar == TYPE_KIND_NUMBER) || (boolean && d.scalar == TYPE_KIND_BOOL)
                   || (string && d.scalar == TYPE_KIND_STRING)));
}

struct call_pop {
    const struct stack_types *self;
    const struct plan *p;
    struct call_args *args;
};

// The operand reader of `fixed_result`: the next operand, as a simple value.
static struct type_kind_detail_pair_option call_pop_simple(void *context) {
    struct call_pop *pop = context;
    struct type_kind_detail_pair value;
    if (!call_next(pop->args, &value))
        return (struct type_kind_detail_pair_option){};
    return stack_types_simple(pop->self, pop->p, value);
}

// The result of a call whose type is fixed by its signature, with the range and minimum rules.
static bool call_fixed(struct stack_types *self, const struct plan *p, enum stdlib call,
                       struct call_args *args, struct type_kind_detail_pair *result) {
    struct call_pop pop = {self, p, args};
    struct type_kind_detail_pair_option fixed = stdlib_fixed_result(call, p, call_pop_simple, &pop);
    if (!fixed.some)
        return false;
    // The operands of the call, in wire order.
    const uint32_t n = args->used;
    const struct type_kind_detail_pair *inputs = args->stack->at + (args->stack->count - n);
    struct type_kind_detail_pair value = fixed.value;
    if (call == STDLIB_RANGE && n == 1) {
        struct u32_option count = {};
        if (inputs[0].second.kind == DETAIL_CONSTANT)
            count = (struct u32_option){true, inputs[0].second.constant};
        else if (inputs[0].second.kind == DETAIL_UPPER)
            count = (struct u32_option){true, inputs[0].second.upper};
        struct type_kind_detail_pair_option limited = stack_types_limit(self, p, value, count);
        if (!limited.some)
            return false;
        value = limited.value;
    } else if (call == STDLIB_MIN) {
        struct u32_option least = {};
        for (uint32_t i = 0; i < n; i++) {
            struct u32_option count = {};
            if (inputs[i].second.kind == DETAIL_CONSTANT)
                count = (struct u32_option){true, inputs[i].second.constant};
            else if (inputs[i].second.kind == DETAIL_UPPER)
                count = (struct u32_option){true, inputs[i].second.upper};
            if (count.some && (!least.some || count.value < least.value))
                least = count;
        }
        value = (struct type_kind_detail_pair){
            TYPE_KIND_NUMBER, least.some ? (struct detail){.kind = DETAIL_UPPER, .upper = least.value}
                                         : (struct detail){.kind = DETAIL_PLAIN}};
    }
    *result = value;
    return true;
}

// stack.rs:1105-1230
struct type_kind_detail_pair_option stack_types_call(struct stack_types *self, const struct plan *p,
                                                     enum stdlib call,
                                                     struct type_kind_detail_pair_list *stack) {
    const size_t arity = stdlib_arity(call);
    if (stack->count < arity)
        return (struct type_kind_detail_pair_option){};
    const uint32_t start = stack->count - (uint32_t)arity;
    for (uint32_t i = start; i < stack->count; i++) {
        if (type_kind_detail_pair_equal(stack->at[i], NO_ITEM)) {
            stack->count = start;
            return (struct type_kind_detail_pair_option){true, NO_ITEM};
        }
    }
    struct call_args args = {stack, 0};
    struct type_kind_detail_pair result = {};
    switch (call) {
    case STDLIB_FIRST: {
        struct detail list;
        if (!call_take(&args, TYPE_KIND_LIST, &list))
            return (struct type_kind_detail_pair_option){};
        result = (struct type_kind_detail_pair){TYPE_KIND_OPTION, list};
        break;
    }
    case STDLIB_AT: {
        struct detail list;
        if (!call_take(&args, TYPE_KIND_NUMBER, NULL) || !call_take(&args, TYPE_KIND_LIST, &list))
            return (struct type_kind_detail_pair_option){};
        result = (struct type_kind_detail_pair){TYPE_KIND_OPTION, list};
        break;
    }
    case STDLIB_SLICE: {
        // A negative end is relative to the end of the list.
        struct detail end_detail, start_detail;
        if (!call_take(&args, TYPE_KIND_NUMBER, &end_detail))
            return (struct type_kind_detail_pair_option){};
        struct u32_option end = {};
        if (end_detail.kind == DETAIL_CONSTANT)
            end = (struct u32_option){true, end_detail.constant};
        if (!call_take(&args, TYPE_KIND_NUMBER, &start_detail))
            return (struct type_kind_detail_pair_option){};
        struct type_kind_detail_pair next;
        if (!call_next(&args, &next))
            return (struct type_kind_detail_pair_option){};
        if (next.first == TYPE_KIND_STRING) {
            result = (struct type_kind_detail_pair){TYPE_KIND_STRING, {.kind = DETAIL_PLAIN}};
            break;
        }
        if (next.first != TYPE_KIND_LIST)
            return (struct type_kind_detail_pair_option){};
        const uint32_t start_count = start_detail.kind == DETAIL_CONSTANT ? start_detail.constant : 0;
        struct u32_option maximum = stack_types_maximum(self, p, next.second);
        struct u32_option max = end;
        if (maximum.some && (!max.some || maximum.value < max.value))
            max = maximum;
        if (max.some)
            max.value = max.value > start_count ? max.value - start_count : 0;
        struct type_kind_detail_pair_option limited = stack_types_limit(self, p, next, max);
        if (!limited.some)
            return (struct type_kind_detail_pair_option){};
        result = limited.value;
        break;
    }
    case STDLIB_SORT_BY: {
        struct detail list, sorted;
        if (!call_take(&args, TYPE_KIND_BOOL, NULL) || !call_take(&args, TYPE_KIND_LIST, &list))
            return (struct type_kind_detail_pair_option){};
        struct type_kind_detail_pair_option simple =
            stack_types_simple(self, p, (struct type_kind_detail_pair){TYPE_KIND_LIST, list});
        if (!simple.some || !call_scalar_or_empty(simple.value.second, true, false, true))
            return (struct type_kind_detail_pair_option){};
        if (!call_take(&args, TYPE_KIND_LIST, &sorted))
            return (struct type_kind_detail_pair_option){};
        result = (struct type_kind_detail_pair){TYPE_KIND_LIST, sorted};
        break;
    }
    case STDLIB_CONCAT: {
        struct detail x, y;
        if (!call_take(&args, TYPE_KIND_LIST, &x) || !call_take(&args, TYPE_KIND_LIST, &y))
            return (struct type_kind_detail_pair_option){};
        struct type_kind_detail_pair_option both =
            stack_types_combine(self, p, (struct type_kind_detail_pair){TYPE_KIND_LIST, x},
                                (struct type_kind_detail_pair){TYPE_KIND_LIST, y});
        if (!both.some)
            return (struct type_kind_detail_pair_option){};
        struct u32_option x_maximum = stack_types_maximum(self, p, x);
        struct u32_option y_maximum = stack_types_maximum(self, p, y);
        struct u32_option max = {};
        uint32_t sum;
        if (x_maximum.some && y_maximum.some
            && !__builtin_add_overflow(x_maximum.value, y_maximum.value, &sum))
            max = (struct u32_option){true, sum};
        struct type_kind_detail_pair_option limited = stack_types_limit(self, p, both.value, max);
        if (!limited.some)
            return (struct type_kind_detail_pair_option){};
        result = limited.value;
        break;
    }
    case STDLIB_FLAT: {
        struct detail list;
        if (!call_take(&args, TYPE_KIND_LIST, &list))
            return (struct type_kind_detail_pair_option){};
        if (list.kind == DETAIL_EMPTY) {
            result = (struct type_kind_detail_pair){TYPE_KIND_LIST, {.kind = DETAIL_EMPTY}};
            break;
        }
        struct type_kind_detail_pair_option inner_option = stack_types_element(self, p, list);
        if (!inner_option.some)
            return (struct type_kind_detail_pair_option){};
        const struct type_kind_detail_pair inner = inner_option.value;
        struct u32_option max = {};
        if (list.kind == DETAIL_NESTED) {
            if (list.nested >= self->nested.count)
                return (struct type_kind_detail_pair_option){};
            max = self->nested.at[list.nested].flattened;
        }
        if (!max.some) {
            struct u32_option outer = stack_types_maximum(self, p, list);
            struct u32_option element = stack_types_maximum(self, p, inner.second);
            uint32_t product;
            if (outer.some && element.some && !__builtin_mul_overflow(outer.value, element.value, &product))
                max = (struct u32_option){true, product};
        }
        struct type_kind_detail_pair_option limited = stack_types_limit(self, p, inner, max);
        if (!limited.some)
            return (struct type_kind_detail_pair_option){};
        result = limited.value;
        break;
    }
    case STDLIB_JOIN: {
        struct detail list;
        if (!call_take(&args, TYPE_KIND_STRING, NULL) || !call_take(&args, TYPE_KIND_LIST, &list))
            return (struct type_kind_detail_pair_option){};
        struct type_kind_detail_pair_option simple =
            stack_types_simple(self, p, (struct type_kind_detail_pair){TYPE_KIND_LIST, list});
        if (!simple.some || !call_scalar_or_empty(simple.value.second, true, true, true))
            return (struct type_kind_detail_pair_option){};
        result = (struct type_kind_detail_pair){TYPE_KIND_STRING, {.kind = DETAIL_PLAIN}};
        break;
    }
    case STDLIB_LENGTH:
    case STDLIB_IS_EMPTY: {
        struct type_kind_detail_pair value;
        if (!call_next(&args, &value) || (value.first != TYPE_KIND_LIST && value.first != TYPE_KIND_STRING))
            return (struct type_kind_detail_pair_option){};
        if (call == STDLIB_LENGTH) {
            struct u32_option maximum = stack_types_maximum(self, p, value.second);
            struct detail length = {.kind = DETAIL_PLAIN};
            if (maximum.some)
                length = (struct detail){.kind = DETAIL_UPPER, .upper = maximum.value};
            result = (struct type_kind_detail_pair){TYPE_KIND_NUMBER, length};
        } else {
            result = (struct type_kind_detail_pair){TYPE_KIND_BOOL, {.kind = DETAIL_PLAIN}};
        }
        break;
    }
    case STDLIB_TO_STRING: {
        // The argument is consumed by the guard; when it is not a printable kind the fixed result takes over.
        struct type_kind_detail_pair value;
        if (!call_next(&args, &value))
            return (struct type_kind_detail_pair_option){};
        if (value.first == TYPE_KIND_BOOL || value.first == TYPE_KIND_NUMBER
            || value.first == TYPE_KIND_STRING) {
            result = (struct type_kind_detail_pair){TYPE_KIND_STRING, {.kind = DETAIL_PLAIN}};
            break;
        }
        if (!call_fixed(self, p, call, &args, &result))
            return (struct type_kind_detail_pair_option){};
        break;
    }
    case STDLIB_INDEX_OF:
    case STDLIB_INCLUDES: {
        struct type_kind_detail_pair needle_operand, haystack;
        if (!call_next(&args, &needle_operand))
            return (struct type_kind_detail_pair_option){};
        const enum type_kind needle = needle_operand.first;
        if (needle != TYPE_KIND_BOOL && needle != TYPE_KIND_NUMBER && needle != TYPE_KIND_STRING)
            return (struct type_kind_detail_pair_option){};
        if (!call_next(&args, &haystack))
            return (struct type_kind_detail_pair_option){};
        struct type_kind_detail_pair_option simple = stack_types_simple(self, p, haystack);
        if (!simple.some)
            return (struct type_kind_detail_pair_option){};
        const enum type_kind kind = simple.value.first;
        const struct detail d = simple.value.second;
        const bool found = (kind == TYPE_KIND_STRING && needle == TYPE_KIND_STRING)
                           || (kind == TYPE_KIND_LIST && d.kind == DETAIL_SCALAR && d.scalar == needle)
                           || (kind == TYPE_KIND_LIST && d.kind == DETAIL_EMPTY);
        if (!found)
            return (struct type_kind_detail_pair_option){};
        result = (struct type_kind_detail_pair){call == STDLIB_INCLUDES ? TYPE_KIND_BOOL : TYPE_KIND_NUMBER,
                                                {.kind = DETAIL_PLAIN}};
        break;
    }
    default:
        if (!call_fixed(self, p, call, &args, &result))
            return (struct type_kind_detail_pair_option){};
        break;
    }
    stack->count -= args.used;
    return (struct type_kind_detail_pair_option){true, result};
}

// Looks up a field of a record type by name and returns the element type of its list.
static struct u32_option stack_entry_element(const struct plan *p, uint32_t ty, struct slice name) {
    struct size_option index = plan_field_index(p, ty, name);
    if (!index.some)
        return (struct u32_option){};
    const struct types_row *row = plan_type(p, ty);
    if (index.value >= row->fields.len)
        return (struct u32_option){};
    const struct u32_list fields = fields_range_iter(row->fields);
    const struct fields_row *field = plan_field(p, fields.at[index.value]);
    return plan_type(p, field->ty)->elem;
}

// stack.rs:1233-1235
struct detail_option stack_router(const struct plan *p) {
    if (!p->router.some)
        return (struct detail_option){};
    const struct slots_row *slot = plan_slot(p, p->router.value);
    return (struct detail_option){true, {.kind = DETAIL_TYPED, .typed = slot->ty}};
}

// stack.rs:1237-1245
struct detail_option stack_entry(const struct plan *p) {
    if (!p->router.some)
        return (struct detail_option){};
    const struct slots_row *slot = plan_slot(p, p->router.value);
    struct u32_option tab = stack_entry_element(p, slot->ty, TEXT("tabs"));
    if (!tab.some)
        return (struct detail_option){};
    struct u32_option stack_ty = stack_entry_element(p, tab.value, TEXT("stack"));
    if (!stack_ty.some)
        return (struct detail_option){};
    return (struct detail_option){true, {.kind = DETAIL_TYPED, .typed = stack_ty.value}};
}

// The record `Grapheme { segment: string, index: number }`, with exactly those two fields in that order.
static bool stack_grapheme_row(const struct plan *p, const struct types_row *row) {
    const struct u32_list fields = fields_range_iter(row->fields);
    if (fields.count != 2)
        return false;
    const struct fields_row *segment = plan_field(p, fields.at[0]);
    const struct fields_row *index = plan_field(p, fields.at[1]);
    return slice_is(plan_str(p, segment->name), "segment")
           && plan_type(p, segment->ty)->kind == TYPE_KIND_STRING
           && slice_is(plan_str(p, index->name), "index")
           && plan_type(p, index->ty)->kind == TYPE_KIND_NUMBER;
}

// stack.rs:1249-1260
struct detail_option stack_grapheme(const struct plan *p) {
    for (uint32_t i = 0; i < p->types.count; i++) {
        const struct types_row *row = &p->types.at[i];
        if (row->kind == TYPE_KIND_RECORD && slice_is(plan_str(p, row->name), "Grapheme")
            && stack_grapheme_row(p, row))
            return (struct detail_option){true, {.kind = DETAIL_TYPED, .typed = i}};
    }
    return (struct detail_option){};
}
