// engine/core-plan/src/display_scope.rs
#include "core-plan.h"

enum : uint8_t { LATE = 1 };
enum : uint8_t { CALLER_ONLY = 2 };

static struct size_list display_scope_input_order(const struct plan *p, const struct callers *callers);
static struct u8_list display_scope_input_readiness(const struct display_scope *self);

struct rank_context {
    struct dependency_order *order;
    size_t body, slot_base;
};

static void display_scope_rank_step(void *context, struct bytecode_instruction step) {
    struct rank_context *r = context;
    size_t source = step.args.at[0];
    switch (step.op) {
    case OPCODE_LOAD_DERIVE:
        dependency_order_reads(r->order, r->body, source);
        break;
    case OPCODE_LOAD_SLOT:
        dependency_order_reads(r->order, r->body, r->slot_base + source);
        break;
    default:
        break;
    }
}

// Records the bodies that an expression reads, in the order of its dependencies.
static void display_scope_rank(const struct plan *p, struct dependency_order *order, size_t slot_base,
                               size_t body, struct plan_code expr) {
    struct rank_context context = {order, body, slot_base};
    struct code_scan scan = {};
    code_scan_walk(&scan, plan_code_at(p, expr), display_scope_rank_step, &context);
}

// display_scope.rs:294-328
static struct size_list display_scope_input_order(const struct plan *p, const struct callers *callers) {
    size_t slot_base = p->derives.count;
    struct dependency_order order = dependency_order_new(slot_base + p->slots.count);
    for (uint32_t i = 0; i < p->derives.count; i++) {
        const struct derives_row *row = &p->derives.at[i];
        struct u32_option_plan_code_bool_triple_list_option args = {};
        if (callers)
            args = key_table_u32_option_plan_code_bool_triple_list_get(&callers->arguments, i);
        if (args.some) {
            EACH (argument, args.value)
                display_scope_rank(p, &order, slot_base, i, argument->second);
        } else {
            display_scope_rank(p, &order, slot_base, i, row->body);
        }
    }
    // The renderer initializes each frame's slots in declaration order.
    struct size_option_list last = {};
    for (uint32_t arm = 0; arm < p->arms.count; arm++)
        PUSH(&last, (struct size_option){});
    for (uint32_t i = 0; i < p->slots.count; i++) {
        const struct slots_row *slot = &p->slots.at[i];
        if (!slot->owner.some)
            continue;
        size_t id = slot_base + i;
        display_scope_rank(p, &order, slot_base, id, slot->init);
        struct size_option previous = last.at[slot->owner.value];
        last.at[slot->owner.value] = (struct size_option){true, id};
        if (previous.some)
            dependency_order_reads(&order, id, previous.value);
    }
    return dependency_order_resolvable(order);
}

// display_scope.rs:360-372
bool display_scope_style_in_scope(struct display_scope *scope, const struct nodes_row *node,
                                  struct bindings_row binding) {
    if (bindings_row_is_style(binding, GENERATED_STYLE_ID_FILTER))
        return display_scope_inputs_in_scope(scope, node, binding)
               && scalar_filter_choice(scope, node->arm, binding);
    return display_scope_display_in_scope(scope, node, binding);
}

// display_scope.rs:375-382
bool display_scope_display_in_scope(struct display_scope *scope, const struct nodes_row *node,
                                    struct bindings_row binding) {
    return binding.id == GENERATED_STYLE_ID_DISPLAY && display_scope_inputs_in_scope(scope, node, binding);
}

// display_scope.rs:386-401
bool display_scope_inputs_in_scope(struct display_scope *scope, const struct nodes_row *node,
                                   struct bindings_row binding) {
    if (!scope->ready.some) {
        if (scope->plan->component_defs.count)
            scope->callers = (struct callers_option){true, display_scope_caller_inputs(scope->plan)};
        scope->ready = (struct u8_list_option){true, display_scope_input_readiness(scope)};
    }
    return display_scope_available(scope, node->arm, binding.expr);
}

// display_scope.rs:404-411
struct display_scope display_scope_new(const struct plan *plan, struct size_list order) {
    return (struct display_scope){.plan = plan, .order = order};
}

// display_scope.rs:413-418
const struct callers *display_scope_callers(const struct display_scope *self) {
    return self->callers.some ? &self->callers.value : nullptr;
}

// display_scope.rs:420-433
bool display_scope_available(const struct display_scope *self, struct u32_option arm, struct plan_code expr) {
    const struct callers *callers = display_scope_callers(self);
    bool blocked =
        arm.some && callers && arm.value < callers->blocked_arms.count && callers->blocked_arms.at[arm.value];
    return !blocked && (display_scope_reads(self, arm, expr, self->ready.value, callers) & UNAVAILABLE) == 0;
}

struct reads_context {
    const struct plan *plan;
    const struct callers *callers;
    struct u32_option arm;
    struct u8_list resolved;
    uint8_t ready;
};

struct derive_bits {
    bool some;
    uint8_t bits;
};

static bool display_scope_owns(void *context, uint32_t id, size_t depth) {
    (void)depth;
    return id == *(const uint32_t *)context;
}

static bool display_scope_accessible(void *context, uint32_t id, bool across) {
    (void)id;
    const struct derive_bits *derive = context;
    return !across || !derive->some || (derive->bits & CALLER_ONLY) == 0;
}

static bool display_scope_reads_available(void *context, enum opcode op, size_t index) {
    struct reads_context *r = context;
    const struct plan *p = r->plan;
    struct u32_option owner = {};
    switch (op) {
    case OPCODE_LOAD_SLOT: {
        const struct slots_row *slot = &p->slots.at[index];
        if (slot->owner.some)
            r->ready |= r->resolved.at[p->derives.count + index];
        r->ready |= slot->late ? LATE : 0;
        owner = slot->owner;
        break;
    }
    case OPCODE_LOAD_DERIVE:
        r->ready |= r->resolved.at[index];
        owner = p->derives.at[index].owner;
        break;
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_INDEX:
    case OPCODE_LOAD_BOUND:
        return display_scope_guard_payload(true, p, r->callers, r->arm, index, op) != nullptr;
    default:
        return false;
    }
    if (r->ready & UNAVAILABLE)
        return false;
    if (!owner.some)
        return true;
    if (r->callers) {
        struct derive_bits derive = {op == OPCODE_LOAD_DERIVE,
                                     op == OPCODE_LOAD_DERIVE ? r->resolved.at[index] : 0};
        uint32_t owner_id = owner.value;
        return (derive.some || !callers_unframed(r->callers, owner_id))
               && display_scope_guard_frames(true, p, &r->callers->fills, r->arm, display_scope_owns,
                                             &owner_id, display_scope_accessible, &derive);
    }
    return plan_frame_cut(p, r->arm, owner).some;
}

// display_scope.rs:435-485
uint8_t display_scope_reads(const struct display_scope *self, struct u32_option arm, struct plan_code expr,
                            struct u8_list resolved, const struct callers *callers) {
    struct reads_context context = {self->plan, callers, arm, resolved, 0};
    if (stack_inputs_in_scope(plan_code_at(self->plan, expr), display_scope_reads_available, &context))
        return context.ready;
    return UNAVAILABLE;
}

// display_scope.rs:487-534
static struct u8_list display_scope_input_readiness(const struct display_scope *self) {
    const struct plan *p = self->plan;
    const struct callers *callers = display_scope_callers(self);
    bool has_slot_owner = false;
    for (uint32_t i = 0; i < p->slots.count; i++)
        has_slot_owner |= p->slots.at[i].owner.some;
    bool ordered_some = callers || has_slot_owner;
    struct size_list ordered = {};
    if (ordered_some)
        ordered = display_scope_input_order(p, callers);
    uint32_t slots = ordered_some ? p->slots.count : 0;
    struct u8_list ready = {};
    for (uint32_t i = 0; i < p->derives.count + slots; i++)
        PUSH(&ready, UNAVAILABLE);
    struct u8_list blocked = {};
    for (uint32_t i = 0; i < (slots == 0 ? 0 : p->arms.count); i++)
        PUSH(&blocked, 0);
    struct size_list sequence = ordered_some ? ordered : self->order;
    for (uint32_t k = 0; k < sequence.count; k++) {
        size_t i = sequence.at[k];
        if (i >= p->derives.count) {
            // The ordinary order also includes resources. Only the extended
            // order contains slots, which capture their initializer's value.
            if (ordered_some) {
                const struct slots_row *slot = &p->slots.at[i - p->derives.count];
                if (slot->owner.some && blocked.at[slot->owner.value] == 0) {
                    ready.at[i] =
                        display_scope_reads(self, slot->owner, slot->init, ready, callers) & UNAVAILABLE;
                    blocked.at[slot->owner.value] = ready.at[i];
                }
            }
            continue;
        }
        const struct derives_row *row = &p->derives.at[i];
        struct u32_option_plan_code_bool_triple_list_option args = {};
        if (callers)
            args = key_table_u32_option_plan_code_bool_triple_list_get(&callers->arguments, i);
        if (callers && args.some) {
            // A shared body needs an argument from every caller.
            if (!row->owner.some)
                continue;
            if (args.value.count == 0 || args.value.count != callers->calls.at[row->owner.value].count)
                continue;
            uint8_t input = 0;
            EACH (argument, args.value)
                input |= display_scope_reads(self, argument->first, argument->second, ready, callers);
            // A fill reads the argument's value without entering its caller's frame.
            if (input & CALLER_ONLY)
                input = (uint8_t)((input | LATE) & ~CALLER_ONLY);
            ready.at[i] = input;
            continue;
        }
        uint8_t input = display_scope_reads(self, row->owner, row->body, ready, callers);
        if (input == 0 || display_scope_reads_at_use(p, row)) {
            if (callers && row->owner.some && callers_unframed(callers, row->owner.value))
                input |= CALLER_ONLY;
            ready.at[i] = input;
        }
    }
    return ready;
}
