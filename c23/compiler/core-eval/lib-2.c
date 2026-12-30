// engine/core-eval/src/lib.rs
#include "core-eval.h"

static bool op_derive_value(bool share, struct core_eval_frame *f, uint32_t derive, size_t pc,
                            struct plan_value *out, struct trap *error);
static bool op_derive_body(struct core_eval_frame *f, uint32_t derive, uint16_t cut, size_t pc,
                           struct plan_value *out, struct trap *error);
static bool op_capped_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
static bool op_failed_more_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                    struct trap *error);
static bool op_failed_mutation(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
static bool op_failure_more_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                     struct trap *error);
static bool op_has_more_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                 struct trap *error);
static bool op_pending_more_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                     struct trap *error);
static bool op_pending_mutation(struct core_eval_frame *f, const struct core_eval_step *s,
                                struct trap *error);
static bool op_call_fn(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);
static bool op_failure_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                struct trap *error);
static bool op_failure_mutation(struct core_eval_frame *f, const struct core_eval_step *s,
                                struct trap *error);
static bool op_store_slot(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error);

// The arguments of a derive body that a shared read runs.
struct derive_body_call {
    uint32_t derive;
    uint16_t cut;
    size_t pc;
};

static bool derive_body_call_run(void *context, struct core_eval_frame *f, struct plan_value *out,
                                 struct trap *error) {
    const struct derive_body_call *call = context;
    return op_derive_body(f, call->derive, call->cut, call->pc, out, error);
}

// The bit pattern of a number, which `to_bits` compares.
static uint64_t lib_bits(double x) {
    uint64_t bits;
    memcpy(&bits, &x, sizeof bits);
    return bits;
}

static double lib_from_bits(uint64_t bits) {
    double x;
    memcpy(&x, &bits, sizeof x);
    return x;
}

// lib.rs:898-903
bool op_string(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    if (s->operand >= f->plan->strings.count) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    PUSH(&f->stack, plan_value_str(f->plan->strings.at[s->operand]));
    return true;
}

// lib.rs:904-918
bool op_load_slot(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint32_t slot;
    if (!core_eval_frame_index(f, s, f->plan->slots.count, &slot, error))
        return false;
    if (f->depth != 0) {
        struct u32_option owner = plan_slot(f->plan, slot)->owner;
        if (owner.some) {
            fuel_record(f->fuel,
                        (struct core_eval_cache_input){.kind = CORE_EVAL_CACHE_INPUT_SLOT, .slot = slot});
            uint32_t region = plan_arm(f->plan, owner.value)->region;
            struct u16_option cut = f->scope->cut(f->scope->self, (struct u32_option){true, region});
            if (!(cut.some && cut.value >= f->cut)) {
                *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {s->pc, 0}};
                return false;
            }
        }
    }
    struct plan_value value;
    if (!f->scope->slot(f->scope->self, slot, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// lib.rs:923-925
bool op_load_shared_derive(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return op_load(f, s, error);
}

// lib.rs:926-931
bool op_load(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint32_t derive;
    if (!core_eval_frame_index(f, s, f->plan->derives.count, &derive, error))
        return false;
    struct plan_value value;
    if (!op_derive_value(true, f, derive, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// lib.rs:934-947
bool op_direct_derive(const struct plan *plan, struct core_eval_scope *scope, uint32_t id, size_t depth,
                      struct plan_value *out, struct trap *error) {
    struct fuel fuel = {};
    if (id >= plan->derives.count) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {0}};
        return false;
    }
    struct core_eval_frame frame = core_eval_frame_new((struct core_eval_step_list){}, plan, scope, &fuel);
    frame.depth = depth;
    return op_derive_value(false, &frame, id, 0, out, error);
}

// lib.rs:949-977
static bool op_derive_value(bool share, struct core_eval_frame *f, uint32_t derive, size_t pc,
                            struct plan_value *out, struct trap *error) {
    const struct derives_row *row = plan_unsettled_body(f->plan, derive);
    if (!row)
        return f->scope->derive(f->scope->self, derive, pc, out, error);
    // Only a component has props. A scope with an index can answer other derives.
    if (f->plan->component_defs.count != 0 || f->scope->indexes_derives(f->scope->self)) {
        struct plan_value_option prop = {};
        if (!f->scope->component_prop(f->scope->self, f->plan, derive, pc, f->depth, &prop, error))
            return false;
        if (prop.some) {
            fuel_record(f->fuel,
                        (struct core_eval_cache_input){.kind = CORE_EVAL_CACHE_INPUT_PROP, .prop = derive});
            *out = prop.value;
            return true;
        }
    }
    struct u32_option region = {};
    if (row->owner.some)
        region = (struct u32_option){true, plan_arm(f->plan, row->owner.value)->region};
    struct u16_option cut = f->scope->cut(f->scope->self, region);
    if (!(cut.some && cut.value >= f->cut)) {
        *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {pc, 0}};
        return false;
    }
    if (share) {
        struct derive_body_call call = {derive, cut.value, pc};
        return cache_read(f, derive, region, cut.value, derive_body_call_run, &call, out, error);
    }
    return op_derive_body(f, derive, cut.value, pc, out, error);
}

// lib.rs:978-1011
static bool op_derive_body(struct core_eval_frame *f, uint32_t derive, uint16_t cut, size_t pc,
                           struct plan_value *out, struct trap *error) {
    if (f->depth >= MAX_CALL_DEPTH) {
        *error = (struct trap){.kind = TRAP_CALL_DEPTH, .call_depth = {pc}};
        return false;
    }
    f->fuel->calls += 1;
    if (f->fuel->calls > MAX_CALLS) {
        *error = (struct trap){.kind = TRAP_CALL_LIMIT, .call_limit = {pc}};
        return false;
    }
    if (f->fuel->deepest < f->depth + 1)
        f->fuel->deepest = f->depth + 1;
    struct core_eval_step_list_option body = f->scope->executable(f->scope->self, derive);
    if (!body.some) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {pc}};
        return false;
    }
    // A derive starts above the caller's values and suspended callbacks.
    // A trap discards the entire evaluation, including the borrowed storage.
    struct core_eval_frame child = core_eval_frame_new(body.value, f->plan, f->scope, f->fuel);
    child.stack_base = f->stack.count;
    child.locals_base = f->locals.count;
    child.callback_base = f->callbacks.count;
    child.stack = TAKE(&f->stack);
    child.locals = TAKE(&f->locals);
    child.callbacks = TAKE(&f->callbacks);
    child.depth = f->depth + 1;
    child.cut = cut;
    struct plan_value result;
    if (!core_eval_execute(&child, &result, error))
        return false;
    if (child.stack.count > child.stack_base)
        child.stack.count = (uint32_t)child.stack_base;
    if (child.locals.count > child.locals_base)
        child.locals.count = (uint32_t)child.locals_base;
    f->stack = child.stack;
    f->locals = child.locals;
    f->callbacks = child.callbacks;
    *out = result;
    return true;
}

// lib.rs:1022-1037
static bool op_capped_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                               struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_CAPPED, error);
}

// lib.rs:1022-1037
bool op_current_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_CURRENT, error);
}

// lib.rs:1022-1037
static bool op_failed_more_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                    struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_FAILED_MORE, error);
}

// lib.rs:1022-1037
static bool op_failed_mutation(struct core_eval_frame *f, const struct core_eval_step *s,
                               struct trap *error) {
    return op_mutation(f, s, true, error);
}

// lib.rs:1022-1037
bool op_failed_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_FAILED, error);
}

// lib.rs:1022-1037
static bool op_failure_more_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                     struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_FAILURE_MORE, error);
}

// lib.rs:1022-1037
static bool op_has_more_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                 struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_HAS_MORE, error);
}

// lib.rs:1022-1037
bool op_load_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_VALUE, error);
}

// lib.rs:1022-1037
bool op_more(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return op_demand(f, s, DEMAND_MORE, error);
}

// lib.rs:1022-1037
static bool op_pending_more_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                     struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_PENDING_MORE, error);
}

// lib.rs:1022-1037
static bool op_pending_mutation(struct core_eval_frame *f, const struct core_eval_step *s,
                                struct trap *error) {
    return op_mutation(f, s, false, error);
}

// lib.rs:1022-1037
bool op_pending_resource(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return op_resource(f, s, RESOURCE_PART_PENDING, error);
}

// lib.rs:1022-1037
bool op_refresh(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return op_demand(f, s, DEMAND_REFRESH, error);
}

// lib.rs:1022-1037
bool op_retry(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    return op_demand(f, s, DEMAND_RETRY, error);
}

// lib.rs:1042-1080
// Keep arguments below a private stack floor. Arithmetic uses the caller's existing storage and
// handlers without entering a derive or a callback.
static bool op_call_fn(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint32_t id;
    if (!core_eval_frame_index(f, s, f->plan->functions.count, &id, error))
        return false;
    const struct functions_row *row = &f->plan->functions.at[id];
    struct trap malformed = {.kind = TRAP_MALFORMED, .malformed = {s->pc}};
    struct size_option at = core_eval_frame_arguments(f, row->arity);
    if (!at.some) {
        *error = malformed;
        return false;
    }
    for (size_t i = at.value; i < f->stack.count; i++) {
        if (f->stack.at[i].kind != PLAN_VALUE_NUMBER) {
            *error = core_eval_step_mismatch(s, OPCODE_CALL_FN);
            return false;
        }
    }
    size_t base = f->stack_base;
    f->stack_base = f->stack.count;
    struct u8_list code = plan_code_at(f->plan, row->body);
    struct bytecode_instruction_bytecode_decode_error_result_list instructions = bytecode_instructions(code);
    EACH (r, instructions) {
        if (!r->ok) {
            *error = malformed;
            return false;
        }
        const struct bytecode_instruction *ins = &r->value;
        switch (ins->op) {
        case OPCODE_NUMBER:
            PUSH(&f->stack, ((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = ins->number}));
            break;
        case OPCODE_LOAD_LOCAL: {
            uint64_t index = ins->args.at[0];
            if (index >= f->stack_base - at.value) {
                *error = malformed;
                return false;
            }
            struct plan_value arg = plan_value_clone(&f->stack.at[at.value + index]);
            PUSH(&f->stack, arg);
            break;
        }
        case OPCODE_NEG:
            if (!expressions_neg(f, s, error))
                return false;
            break;
        case OPCODE_ADD:
            if (!expressions_add(f, s, error))
                return false;
            break;
        case OPCODE_SUB:
            if (!expressions_sub(f, s, error))
                return false;
            break;
        case OPCODE_MUL:
            if (!expressions_mul(f, s, error))
                return false;
            break;
        case OPCODE_DIV:
            if (!expressions_div(f, s, error))
                return false;
            break;
        case OPCODE_REM:
            if (!expressions_rem(f, s, error))
                return false;
            break;
        case OPCODE_RETURN: {
            if (f->stack.count != f->stack_base + 1) {
                *error = malformed;
                return false;
            }
            struct plan_value result;
            if (!core_eval_frame_pop(f, s->pc, &result, error))
                return false;
            f->stack_base = base;
            f->stack.count = (uint32_t)at.value;
            PUSH(&f->stack, result);
            return true;
        }
        default:
            *error = malformed;
            return false;
        }
    }
    *error = malformed;
    return false;
}

// lib.rs:1081-1085
bool op_resource(struct core_eval_frame *f, const struct core_eval_step *s, enum resource_part part,
                 struct trap *error) {
    uint32_t index;
    if (!core_eval_frame_index(f, s, f->plan->resources.count, &index, error))
        return false;
    struct plan_value value;
    if (!f->scope->resource(f->scope->self, index, part, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// lib.rs:1086-1091
static bool op_failure_resource(struct core_eval_frame *f, const struct core_eval_step *s,
                                struct trap *error) {
    uint32_t index;
    if (!core_eval_frame_index(f, s, f->plan->resources.count, &index, error))
        return false;
    struct plan_value value;
    if (!f->scope->resource_failure(f->scope->self, index, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// lib.rs:1092-1098
bool op_demand(struct core_eval_frame *f, const struct core_eval_step *s, enum demand demand,
               struct trap *error) {
    uint32_t index;
    if (!core_eval_frame_index(f, s, f->plan->resources.count, &index, error))
        return false;
    if (f->depth != 0) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    return f->scope->demand(f->scope->self, index, demand, s->pc, error);
}

// lib.rs:1099-1103
static bool op_failure_mutation(struct core_eval_frame *f, const struct core_eval_step *s,
                                struct trap *error) {
    size_t index;
    uint32_t raw;
    if (!core_eval_frame_index(f, s, f->plan->mutations.count, &raw, error))
        return false;
    index = raw;
    struct plan_value value;
    if (!f->scope->mutation_failure(f->scope->self, index, s->pc, &value, error))
        return false;
    PUSH(&f->stack, value);
    return true;
}

// lib.rs:1104-1114
bool op_mutation(struct core_eval_frame *f, const struct core_eval_step *s, bool failed, struct trap *error) {
    uint32_t raw;
    if (!core_eval_frame_index(f, s, f->plan->mutations.count, &raw, error))
        return false;
    struct plan_value value;
    if (!f->scope->mutation(f->scope->self, raw, failed, s->pc, &value, error))
        return false;
    if (value.kind == PLAN_VALUE_LIST)
        value = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value.list.count != 0};
    PUSH(&f->stack, value);
    return true;
}

// lib.rs:1115-1123
bool op_send(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    size_t index = (size_t)(s->operand >> 40);
    struct str_id source = {(uint32_t)((s->operand >> 16) & 0xff'ffff)};
    if (index >= f->plan->mutations.count || source.value >= f->plan->strings.count) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    struct plan_value_list args;
    if (!core_eval_frame_intent_args(f, s, &args, error))
        return false;
    return f->scope->send(f->scope->self, index, source, args, s->pc, error);
}

// lib.rs:1124-1131
bool op_command(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    struct str_id name = {(uint32_t)(s->operand >> 16)};
    if (name.value >= f->plan->strings.count) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    struct plan_value_list args;
    if (!core_eval_frame_intent_args(f, s, &args, error))
        return false;
    return f->scope->command(f->scope->self, name, args, s->pc, error);
}

// lib.rs:1132-1139
bool op_call_action_prop(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint32_t prop = (uint32_t)(s->operand >> 16);
    if (!plan_component_action_prop(f->plan, prop).some) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    struct plan_value_list args;
    if (!core_eval_frame_intent_args(f, s, &args, error))
        return false;
    return f->scope->call_action_prop(f->scope->self, prop, args, s->pc, error);
}

// lib.rs:1140-1147
static bool op_store_slot(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    uint32_t slot;
    if (!core_eval_frame_index(f, s, f->plan->slots.count, &slot, error))
        return false;
    if (f->depth != 0) {
        *error = (struct trap){.kind = TRAP_WRITE_NOT_DECLARED, .write_not_declared = {s->pc, slot}};
        return false;
    }
    struct plan_value value;
    if (!core_eval_frame_pop(f, s->pc, &value, error))
        return false;
    return f->scope->store(f->scope->self, slot, value, s->pc, error);
}

// lib.rs:1148-1165
bool op_native_props(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    if (s->operand > SIZE_MAX / 2) {
        *error = (struct trap){.kind = TRAP_STACK_UNDERFLOW, .stack_underflow = {s->pc}};
        return false;
    }
    size_t count = (size_t)s->operand * 2;
    struct size_option start = core_eval_frame_arguments(f, count);
    if (!start.some) {
        *error = (struct trap){.kind = TRAP_STACK_UNDERFLOW, .stack_underflow = {s->pc}};
        return false;
    }
    struct plan_value_list pairs = {f->stack.at + start.value, (uint32_t)(f->stack.count - start.value), 0};
    struct slice_option json = native_props_serialize(pairs);
    if (!json.some) {
        *error = (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {s->pc, OPCODE_NATIVE_PROPS}};
        return false;
    }
    if (json.value.length > MAX_STRING) {
        *error = (struct trap){.kind = TRAP_STRING_TOO_LONG, .string_too_long = {s->pc}};
        return false;
    }
    f->stack.count = (uint32_t)start.value;
    PUSH(&f->stack, plan_value_str(json.value));
    return true;
}

// lib.rs:1166-1173
bool op_finish(struct core_eval_frame *f, const struct core_eval_step *s, struct trap *error) {
    if ((size_t)f->callbacks.count != f->callback_base) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {s->pc}};
        return false;
    }
    f->done = true;
    f->next = f->steps.count;
    return true;
}

// lib.rs:1228-1275
static struct core_eval_operation_slice_pair_option core_eval_entry(
    bool (*run)(struct core_eval_frame *, const struct core_eval_step *, struct trap *), struct slice name) {
    return (struct core_eval_operation_slice_pair_option){true, {{run}, name}};
}

// lib.rs:1228-1275
struct size_option core_eval_fixed_inputs(enum opcode op) {
    switch (op) {
    case OPCODE_NUMBER:
    case OPCODE_BOOL:
    case OPCODE_STR:
    case OPCODE_NONE:
    case OPCODE_LOAD_LOCAL:
    case OPCODE_UNIT:
    case OPCODE_LOAD_SLOT:
    case OPCODE_LOAD_DERIVE:
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_BOUND:
    case OPCODE_LOAD_INDEX:
    case OPCODE_LOAD_PARAM:
    case OPCODE_LOAD_RESOURCE:
    case OPCODE_PENDING_RESOURCE:
    case OPCODE_FAILED_RESOURCE:
    case OPCODE_FAILURE_RESOURCE:
    case OPCODE_CURRENT_RESOURCE:
    case OPCODE_HAS_MORE_RESOURCE:
    case OPCODE_CAPPED_RESOURCE:
    case OPCODE_PENDING_MORE_RESOURCE:
    case OPCODE_FAILED_MORE_RESOURCE:
    case OPCODE_FAILURE_MORE_RESOURCE:
    case OPCODE_PENDING_MUTATION:
    case OPCODE_FAILED_MUTATION:
    case OPCODE_FAILURE_MUTATION:
        return (struct size_option){true, 0};
    case OPCODE_FIELD:
    case OPCODE_NEG:
    case OPCODE_NOT:
    case OPCODE_UNWRAP:
    case OPCODE_SOME:
    case OPCODE_COUNT_SCALARS:
        return (struct size_option){true, 1};
    case OPCODE_ADD:
    case OPCODE_SUB:
    case OPCODE_MUL:
    case OPCODE_DIV:
    case OPCODE_REM:
    case OPCODE_CONCAT:
    case OPCODE_EQ:
    case OPCODE_NE:
    case OPCODE_LT:
    case OPCODE_LE:
    case OPCODE_GT:
    case OPCODE_GE:
        return (struct size_option){true, 2};
    default:
        return (struct size_option){};
    }
}

// lib.rs:1228-1275
bool core_eval_local_expression(enum opcode op) {
    switch (op) {
    case OPCODE_NUMBER:
    case OPCODE_STR:
    case OPCODE_BOOL:
    case OPCODE_NONE:
    case OPCODE_LOAD_LOCAL:
    case OPCODE_FIELD:
    case OPCODE_NEG:
    case OPCODE_NOT:
    case OPCODE_UNWRAP:
    case OPCODE_SOME:
    case OPCODE_ADD:
    case OPCODE_SUB:
    case OPCODE_MUL:
    case OPCODE_DIV:
    case OPCODE_REM:
    case OPCODE_CONCAT:
    case OPCODE_EQ:
    case OPCODE_NE:
    case OPCODE_LT:
    case OPCODE_LE:
    case OPCODE_GT:
    case OPCODE_GE:
    case OPCODE_POP:
    case OPCODE_BIND_LOCAL:
    case OPCODE_DROP_LOCAL:
    case OPCODE_RECORD:
    case OPCODE_LIST:
    case OPCODE_COUNT_SCALARS:
    case OPCODE_CALL_FN:
        return true;
    default:
        return false;
    }
}

// lib.rs:1228-1275
struct core_eval_operation_slice_pair_option core_eval_select(enum opcode op) {
    switch (op) {
    case OPCODE_NUMBER:
        return core_eval_entry(op_number, TEXT("op::number"));
    case OPCODE_STR:
        return core_eval_entry(op_string, TEXT("op::string"));
    case OPCODE_BOOL:
        return core_eval_entry(expressions_boolean, TEXT("op::boolean"));
    case OPCODE_NONE:
        return core_eval_entry(expressions_none, TEXT("op::none"));
    case OPCODE_LOAD_LOCAL:
        return core_eval_entry(callback_local, TEXT("op::local"));
    case OPCODE_FIELD:
        return core_eval_entry(expressions_field, TEXT("op::field"));
    case OPCODE_NEG:
        return core_eval_entry(expressions_neg, TEXT("op::neg"));
    case OPCODE_NOT:
        return core_eval_entry(expressions_not, TEXT("op::not"));
    case OPCODE_UNWRAP:
        return core_eval_entry(expressions_unwrap, TEXT("op::unwrap"));
    case OPCODE_SOME:
        return core_eval_entry(expressions_some, TEXT("op::some"));
    case OPCODE_ADD:
        return core_eval_entry(expressions_add, TEXT("op::add"));
    case OPCODE_SUB:
        return core_eval_entry(expressions_sub, TEXT("op::sub"));
    case OPCODE_MUL:
        return core_eval_entry(expressions_mul, TEXT("op::mul"));
    case OPCODE_DIV:
        return core_eval_entry(expressions_div, TEXT("op::div"));
    case OPCODE_REM:
        return core_eval_entry(expressions_rem, TEXT("op::rem"));
    case OPCODE_CONCAT:
        return core_eval_entry(expressions_concat, TEXT("op::concat"));
    case OPCODE_EQ:
    case OPCODE_NE:
        return core_eval_entry(expressions_equal, TEXT("op::equal"));
    case OPCODE_LT:
        return core_eval_entry(expressions_less, TEXT("op::less"));
    case OPCODE_LE:
        return core_eval_entry(expressions_at_most, TEXT("op::at_most"));
    case OPCODE_GT:
        return core_eval_entry(expressions_greater, TEXT("op::greater"));
    case OPCODE_GE:
        return core_eval_entry(expressions_at_least, TEXT("op::at_least"));
    case OPCODE_POP:
        return core_eval_entry(expressions_pop, TEXT("op::pop"));
    case OPCODE_BIND_LOCAL:
        return core_eval_entry(callback_bind, TEXT("op::bind"));
    case OPCODE_DROP_LOCAL:
        return core_eval_entry(callback_drop_local, TEXT("op::drop_local"));
    case OPCODE_RECORD:
        return core_eval_entry(expressions_record, TEXT("op::record"));
    case OPCODE_LIST:
        return core_eval_entry(expressions_list, TEXT("op::list"));
    case OPCODE_COUNT_SCALARS:
        return core_eval_entry(strings_count_scalars, TEXT("op::count_scalars"));
    case OPCODE_CALL_FN:
        return core_eval_entry(op_call_fn, TEXT("op::call_fn"));
    case OPCODE_UNIT:
        return core_eval_entry(expressions_unit, TEXT("op::unit"));
    case OPCODE_LOAD_SLOT:
        return core_eval_entry(op_load_slot, TEXT("op::load_slot"));
    case OPCODE_LOAD_DERIVE:
        return core_eval_entry(op_load_shared_derive, TEXT("op::load_shared_derive"));
    case OPCODE_LOAD_ITEM:
        return core_eval_entry(expressions_item, TEXT("op::item"));
    case OPCODE_LOAD_BOUND:
        return core_eval_entry(expressions_bound, TEXT("op::bound"));
    case OPCODE_LOAD_INDEX:
        return core_eval_entry(expressions_index, TEXT("op::index"));
    case OPCODE_LOAD_PARAM:
        return core_eval_entry(expressions_param, TEXT("op::param"));
    case OPCODE_LOAD_RESOURCE:
        return core_eval_entry(op_load_resource, TEXT("op::load_resource"));
    case OPCODE_PENDING_RESOURCE:
        return core_eval_entry(op_pending_resource, TEXT("op::pending_resource"));
    case OPCODE_FAILED_RESOURCE:
        return core_eval_entry(op_failed_resource, TEXT("op::failed_resource"));
    case OPCODE_FAILURE_RESOURCE:
        return core_eval_entry(op_failure_resource, TEXT("op::failure_resource"));
    case OPCODE_CURRENT_RESOURCE:
        return core_eval_entry(op_current_resource, TEXT("op::current_resource"));
    case OPCODE_HAS_MORE_RESOURCE:
        return core_eval_entry(op_has_more_resource, TEXT("op::has_more_resource"));
    case OPCODE_CAPPED_RESOURCE:
        return core_eval_entry(op_capped_resource, TEXT("op::capped_resource"));
    case OPCODE_PENDING_MORE_RESOURCE:
        return core_eval_entry(op_pending_more_resource, TEXT("op::pending_more_resource"));
    case OPCODE_FAILED_MORE_RESOURCE:
        return core_eval_entry(op_failed_more_resource, TEXT("op::failed_more_resource"));
    case OPCODE_FAILURE_MORE_RESOURCE:
        return core_eval_entry(op_failure_more_resource, TEXT("op::failure_more_resource"));
    case OPCODE_PENDING_MUTATION:
        return core_eval_entry(op_pending_mutation, TEXT("op::pending_mutation"));
    case OPCODE_FAILED_MUTATION:
        return core_eval_entry(op_failed_mutation, TEXT("op::failed_mutation"));
    case OPCODE_FAILURE_MUTATION:
        return core_eval_entry(op_failure_mutation, TEXT("op::failure_mutation"));
    case OPCODE_STORE_SLOT:
        return core_eval_entry(op_store_slot, TEXT("op::store_slot"));
    case OPCODE_RETURN:
        return core_eval_entry(op_finish, TEXT("op::finish"));
    case OPCODE_REFRESH:
        return core_eval_entry(op_refresh, TEXT("op::refresh"));
    case OPCODE_MORE_RESOURCE:
        return core_eval_entry(op_more, TEXT("op::more"));
    case OPCODE_RETRY_RESOURCE:
        return core_eval_entry(op_retry, TEXT("op::retry"));
    case OPCODE_COMMAND:
        return core_eval_entry(op_command, TEXT("op::command"));
    case OPCODE_SEND:
        return core_eval_entry(op_send, TEXT("op::send"));
    case OPCODE_CALL_ACTION_PROP:
        return core_eval_entry(op_call_action_prop, TEXT("op::call_action_prop"));
    case OPCODE_JUMP:
        return core_eval_entry(expressions_jump, TEXT("op::jump"));
    case OPCODE_JUMP_IF_FALSE:
        return core_eval_entry(expressions_conditional, TEXT("op::conditional"));
    case OPCODE_JUMP_IF_NONE:
        return core_eval_entry(expressions_if_none, TEXT("op::if_none"));
    case OPCODE_MAP:
        return core_eval_entry(callback_map, TEXT("op::map"));
    case OPCODE_FILTER:
        return core_eval_entry(callback_filter, TEXT("op::filter"));
    case OPCODE_NATIVE_PROPS:
        return core_eval_entry(op_native_props, TEXT("op::native_props"));
    case OPCODE_SEND_KEY:
        return core_eval_entry(keys_send_key, TEXT("op::send_key"));
    case OPCODE_PENDING_KEY:
        return core_eval_entry(keys_pending_key, TEXT("op::pending_key"));
    default:
        return (struct core_eval_operation_slice_pair_option){};
    }
}

// lib.rs:1228-1275
bool core_eval_supported_opcode(enum opcode op) {
    if (op == OPCODE_CALL)
        return true;
    return core_eval_select(op).some;
}

// lib.rs:1228-1275
bool core_eval_supports(struct slice name) {
    return slice_in(name, "Call", "Number", "Str", "Bool", "None", "LoadLocal", "Field", "Neg", "Not",
                    "Unwrap", "Some", "Add", "Sub", "Mul", "Div", "Rem", "Concat", "Eq", "Ne", "Lt", "Le",
                    "Gt", "Ge", "Pop", "BindLocal", "DropLocal", "Record", "List", "CountScalars", "CallFn",
                    "Unit", "LoadSlot", "LoadDerive", "LoadItem", "LoadBound", "LoadIndex", "LoadParam",
                    "LoadResource", "PendingResource", "FailedResource", "FailureResource", "CurrentResource",
                    "HasMoreResource", "CappedResource", "PendingMoreResource", "FailedMoreResource",
                    "FailureMoreResource", "PendingMutation", "FailedMutation", "FailureMutation",
                    "StoreSlot", "Return", "Refresh", "MoreResource", "RetryResource", "Command", "Send",
                    "CallActionProp", "Jump", "JumpIfFalse", "JumpIfNone", "Map", "Filter", "NativeProps",
                    "SendKey", "PendingKey");
}

// lib.rs:1280-1282
struct bool_option core_eval_equal(const struct plan_value *a, const struct plan_value *b) {
    return expressions_compare(a, b, false);
}

// lib.rs:1287-1299
bool core_eval_same(const struct plan_value *a, const struct plan_value *b) {
    switch (a->kind) {
    case PLAN_VALUE_NUMBER:
        return b->kind == PLAN_VALUE_NUMBER && lib_bits(a->number) == lib_bits(b->number);
    case PLAN_VALUE_BOOL:
        return b->kind == PLAN_VALUE_BOOL && a->bool_ == b->bool_;
    case PLAN_VALUE_UNIT:
        return b->kind == PLAN_VALUE_UNIT;
    case PLAN_VALUE_OPTION:
        if (!a->option)
            return b->kind == PLAN_VALUE_OPTION && !b->option;
        return b->kind == PLAN_VALUE_OPTION && b->option && a->option == b->option;
    case PLAN_VALUE_STR:
        return plan_value_same_str(a, b);
    case PLAN_VALUE_LIST:
        return b->kind == PLAN_VALUE_LIST && a->list.at == b->list.at && a->list.count == b->list.count;
    case PLAN_VALUE_RECORD:
        return b->kind == PLAN_VALUE_RECORD && a->record.at == b->record.at
               && a->record.count == b->record.count;
    default:
        return false;
    }
}

// lib.rs:1302-1304
bool core_eval_equivalent(const struct plan_value *a, const struct plan_value *b) {
    struct bool_option same = expressions_compare(a, b, true);
    return same.some && same.value;
}

// lib.rs:1312-1340
static bool one_nan_other(const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        return isnan(value->number) && lib_bits(value->number) != ONE_NAN;
    case PLAN_VALUE_LIST:
        EACH (item, value->list)
            if (one_nan_other(item))
                return true;
        return false;
    case PLAN_VALUE_RECORD:
        EACH (item, value->record)
            if (one_nan_other(item))
                return true;
        return false;
    case PLAN_VALUE_OPTION:
        return value->option && one_nan_other(value->option);
    default:
        return false;
    }
}

static struct plan_value one_nan_held(const struct plan_value *value);

static struct plan_value one_nan_beside(const struct plan_value *item) {
    return one_nan_other(item) ? one_nan_held(item) : plan_value_clone(item);
}

// `value`, which holds another NaN, with each made the one NaN.
static struct plan_value one_nan_held(const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        return (struct plan_value){.kind = PLAN_VALUE_NUMBER,
                                   .number = lib_from_bits(action_held_bits(value->number))};
    case PLAN_VALUE_LIST: {
        struct plan_value_list items = {};
        EACH (item, value->list)
            PUSH(&items, one_nan_beside(item));
        return (struct plan_value){.kind = PLAN_VALUE_LIST, .list = items};
    }
    case PLAN_VALUE_RECORD: {
        struct plan_value_list items = {};
        EACH (item, value->record)
            PUSH(&items, one_nan_beside(item));
        return (struct plan_value){.kind = PLAN_VALUE_RECORD, .record = items};
    }
    case PLAN_VALUE_OPTION:
        if (value->option)
            return plan_value_some(one_nan_held(value->option));
        return plan_value_clone(value);
    default:
        return plan_value_clone(value);
    }
}

// lib.rs:1312-1340
struct plan_value core_eval_one_nan(struct plan_value value) {
    if (one_nan_other(&value))
        return one_nan_held(&value);
    return value;
}
