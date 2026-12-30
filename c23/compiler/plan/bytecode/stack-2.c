// plan/src/bytecode/stack.rs
#include "trace.h"

static const struct type_kind_detail_pair NO_ITEM = {TYPE_KIND_UNIT, {.kind = DETAIL_EMPTY}};

// The branches a walk still has to reach: a max-heap ordered by `stack_branch_compare`, with the
// sifts of Rust's `BinaryHeap`, so that branches with equal targets come out in the same order.

// The guard depth of every `StackTypes` that is built.
enum { WALK_GUARD_DEPTH = 32 };

// An `Option<Prefix>`.
struct walk_prefix {
    bool some;
    struct prefix value;
};

typedef struct stack_input_option (*walk_resolve)(void *context, struct bytecode_instruction,
                                                  struct type_kind_detail_pair_option, size_t);

static void walk_branches_sift_up(struct stack_branch_list *heap, size_t start, size_t pos) {
    struct stack_branch moved = heap->at[pos];
    while (pos > start) {
        size_t parent = (pos - 1) / 2;
        if (stack_branch_compare(&moved, &heap->at[parent]) <= 0)
            break;
        heap->at[pos] = heap->at[parent];
        pos = parent;
    }
    heap->at[pos] = moved;
}

static void walk_branches_sift_down_to_bottom(struct stack_branch_list *heap, size_t pos) {
    size_t end = heap->count, start = pos;
    struct stack_branch moved = heap->at[pos];
    size_t child = 2 * pos + 1;
    while (end >= 2 && child <= end - 2) {
        child += stack_branch_compare(&heap->at[child], &heap->at[child + 1]) <= 0;
        heap->at[pos] = heap->at[child];
        pos = child;
        child = 2 * pos + 1;
    }
    if (end >= 1 && child == end - 1) {
        heap->at[pos] = heap->at[child];
        pos = child;
    }
    heap->at[pos] = moved;
    walk_branches_sift_up(heap, start, pos);
}

static void walk_branches_push(struct stack_branch_list *heap, struct stack_branch item) {
    uint32_t old = heap->count;
    PUSH(heap, item);
    walk_branches_sift_up(heap, 0, old);
}

static bool walk_branches_pop(struct stack_branch_list *heap, struct stack_branch *out) {
    if (!heap->count)
        return false;
    struct stack_branch item = heap->at[--heap->count];
    if (heap->count) {
        SWAP(&item, &heap->at[0]);
        walk_branches_sift_down_to_bottom(heap, 0);
    }
    *out = item;
    return true;
}

static struct type_kind_detail_pair plain_of(enum type_kind kind) {
    return (struct type_kind_detail_pair){kind, {.kind = DETAIL_PLAIN}};
}

static bool walk_pop(struct type_kind_detail_pair_list *stack, struct type_kind_detail_pair *out) {
    struct type_kind_detail_pair *top = POP(stack);
    if (top)
        *out = *top;
    return top != nullptr;
}

static bool walk_prefix_is(struct walk_prefix prefix, enum prefix_kind kind) {
    return prefix.some && prefix.value.kind == kind;
}

static bool walk_fits(const struct plan *plan, uint32_t ty, uint32_t to, bool typed) {
    return ty == to || (typed && stack_type_fits(plan, ty, to));
}

// A finite number as Rust's `as u32` gives it: truncated, and saturated at both ends.
static uint32_t walk_u32_of(double n) {
    if (n <= 0)
        return 0;
    if (n >= 4294967295.0)
        return UINT32_MAX;
    return (uint32_t)n;
}

// The `pair` closure of the walk: the common shape of the two operands on top of the stack, or
// `NO_ITEM` when either is absent.
static struct type_kind_detail_pair_option walk_pair(struct stack_types *self, const struct plan *plan,
                                                     struct type_kind_detail_pair_list *stack, bool producers,
                                                     bool producer) {
    struct type_kind_detail_pair a, b;
    if (!walk_pop(stack, &a) || !walk_pop(stack, &b))
        return (struct type_kind_detail_pair_option){};
    if (type_kind_detail_pair_equal(a, NO_ITEM) || type_kind_detail_pair_equal(b, NO_ITEM))
        return (struct type_kind_detail_pair_option){true, NO_ITEM};
    return producers ? stack_types_common_true(self, plan, a, b, producer)
                     : stack_types_common_false(self, plan, a, b, producer);
}

static bool walk_join(struct stack_types *self, const struct plan *plan,
                      struct type_kind_detail_pair_list *stack, struct type_kind_detail_pair_list other,
                      bool producers, bool producer) {
    return producers ? stack_types_join_true_false(self, plan, stack, other, producer)
                     : stack_types_join_false_false(self, plan, stack, other, producer);
}

// Compile the trace separately so a runtime can omit it.
#define WALK_TRACE 0
#include "walk-body.inc"
#undef WALK_TRACE

// stack.rs:442-850
struct type_kind_detail_pair_option stack_types_walk_false_false(
    struct stack_types *self, const struct plan *plan, struct u8_list code, enum expression mode,
    struct u32_option expected, struct resume *resume,
    struct stack_input_option (*resolve)(void *context, struct bytecode_instruction,
                                         struct type_kind_detail_pair_option, size_t),
    void *resolve_context,
    void (*inspect)(void *context, struct bytecode_instruction, struct type_kind_detail_pair_list),
    void *inspect_context) {
    (void)inspect;
    (void)inspect_context;
    return walk_body(self, plan, code, mode, expected, resume, resolve, resolve_context, false);
}

// stack.rs:442-850
struct type_kind_detail_pair_option stack_types_walk_true_false(
    struct stack_types *self, const struct plan *plan, struct u8_list code, enum expression mode,
    struct u32_option expected, struct resume *resume,
    struct stack_input_option (*resolve)(void *context, struct bytecode_instruction,
                                         struct type_kind_detail_pair_option, size_t),
    void *resolve_context,
    void (*inspect)(void *context, struct bytecode_instruction, struct type_kind_detail_pair_list),
    void *inspect_context) {
    (void)inspect;
    (void)inspect_context;
    return walk_body(self, plan, code, mode, expected, resume, resolve, resolve_context, true);
}

// stack.rs:853-855
struct detail stack_types_payload(struct stack_types *self, struct type_kind_detail_pair value) {
    return stack_types_wrap(self, value, (struct u32_option){});
}

// stack.rs:857-871
struct detail stack_types_wrap(struct stack_types *self, struct type_kind_detail_pair value,
                               struct u32_option maximum) {
    if (!maximum.some) {
        if (value.first == TYPE_KIND_RECORD
            || (value.first == TYPE_KIND_STRING && value.second.kind == DETAIL_TYPED))
            return value.second;
        if (value.first == TYPE_KIND_BOOL || value.first == TYPE_KIND_NUMBER)
            return (struct detail){.kind = DETAIL_SCALAR, .scalar = value.first};
        if (value.first == TYPE_KIND_STRING && value.second.kind == DETAIL_PLAIN)
            return (struct detail){.kind = DETAIL_SCALAR, .scalar = TYPE_KIND_STRING};
    }
    PUSH(&self->nested, ((struct payload){.element = value, .maximum = maximum}));
    return (struct detail){.kind = DETAIL_NESTED, .nested = self->nested.count - 1};
}

// stack.rs:874-884
struct type_kind_detail_pair_option stack_types_element(const struct stack_types *self, const struct plan *p,
                                                        struct detail detail) {
    switch (detail.kind) {
    case DETAIL_EMPTY:
        return (struct type_kind_detail_pair_option){true, NO_ITEM};
    case DETAIL_NESTED:
        if (detail.nested >= self->nested.count)
            return (struct type_kind_detail_pair_option){};
        return (struct type_kind_detail_pair_option){true, self->nested.at[detail.nested].element};
    case DETAIL_FAILURE:
        return (struct type_kind_detail_pair_option){true, {TYPE_KIND_RECORD, {.kind = DETAIL_FAILURE}}};
    case DETAIL_BOUNDED: {
        const struct types_row *row = plan_type(p, detail.bounded);
        if (!row->elem.some)
            return (struct type_kind_detail_pair_option){};
        return (struct type_kind_detail_pair_option){true, stack_declared(p, row->elem.value)};
    }
    case DETAIL_TYPED:
        return (struct type_kind_detail_pair_option){true, stack_declared(p, detail.typed)};
    case DETAIL_SCALAR:
        return (struct type_kind_detail_pair_option){true, {detail.scalar, {.kind = DETAIL_PLAIN}}};
    default:
        return (struct type_kind_detail_pair_option){};
    }
}

// stack.rs:886-893
struct u32_option stack_types_maximum(const struct stack_types *self, const struct plan *p,
                                      struct detail value) {
    switch (value.kind) {
    case DETAIL_EMPTY:
        return (struct u32_option){true, 0};
    case DETAIL_BOUNDED:
        return plan_list_maximum(p, value.bounded);
    case DETAIL_NESTED:
        if (value.nested >= self->nested.count)
            return (struct u32_option){};
        return self->nested.at[value.nested].maximum;
    default:
        return (struct u32_option){};
    }
}

static bool trace_join(struct stack_types *self, const struct plan *plan,
                       struct type_kind_detail_pair_list *stack, struct type_kind_detail_pair_list other,
                       bool producer) {
    // Of a named length and a number only the string arm has an origin.
    if (stack->count != other.count)
        return false;
    for (uint32_t i = 0; i < stack->count; i++) {
        struct type_kind_detail_pair a = stack->at[i], b = other.at[i];
        if (a.first == TYPE_KIND_STRING && b.first == TYPE_KIND_NUMBER)
            continue;
        if (a.first == TYPE_KIND_NUMBER && b.first == TYPE_KIND_STRING) {
            stack->at[i] = b;
            continue;
        }
        struct type_kind_detail_pair_option joined = stack_types_common_true(self, plan, a, b, producer);
        if (!joined.some)
            return false;
        stack->at[i] = joined.value;
    }
    return true;
}

#define WALK_TRACE 1
#include "walk-body.inc"
#undef WALK_TRACE
