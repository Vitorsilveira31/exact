// engine/core-eval/src/shared.rs
#include "core-eval.h"

static bool shared_repeatable(enum stdlib call);

// A route verb journals each refusal, and a measured box marks its reader for the next render.
static bool shared_repeatable(enum stdlib call) {
    switch (call) {
    case STDLIB_T:
    case STDLIB_TOP:
    case STDLIB_STACK:
    case STDLIB_DEPTH:
    case STDLIB_PARAMS:
    case STDLIB_SEARCH_PARAM:
    case STDLIB_FRAGMENT:
    case STDLIB_PERFORMANCE_NOW:
        return true;
    default:
        return calls_pure(call);
    }
}

// shared.rs:9-29
// Only a body with its own call or callback warrants a lookup. Follow its inputs through lazy
// component arguments, which can refuse navigation.
bool shared_candidate(const struct plan *plan, uint32_t derive) {
    const struct derives_row *row = plan_unsettled_body(plan, derive);
    if (!row)
        return false;
    struct u8_list code = plan_code_at(plan, row->body);
    bool found = false;
    EACH (s, bytecode_instructions(code)) {
        if (s->ok
            && (s->value.op == OPCODE_CALL || s->value.op == OPCODE_MAP || s->value.op == OPCODE_FILTER)) {
            found = true;
            break;
        }
    }
    if (!found)
        return false;
    EACH (step, bytecode_input_instructions(plan, code)) {
        if (!step->ok)
            return false;
        const struct bytecode_instruction *s = &step->value;
        bool repeats;
        switch (s->op) {
        case OPCODE_CALL: {
            struct stdlib_option call = stdlib_from_wire((uint8_t)s->args.at[0]);
            repeats = call.some && shared_repeatable(call.value);
            break;
        }
        case OPCODE_LOAD_PARAM:
        case OPCODE_STORE_SLOT:
        case OPCODE_COMMAND:
        case OPCODE_SEND:
        case OPCODE_REFRESH:
        case OPCODE_MORE_RESOURCE:
        case OPCODE_RETRY_RESOURCE:
        case OPCODE_CALL_ACTION_PROP:
            repeats = false;
            break;
        default:
            repeats = true;
            break;
        }
        if (!repeats)
            return false;
    }
    return true;
}

struct shared_loads {
    const struct plan *plan;
    struct u8_list *loads;
};

static void shared_count_load(void *context, struct plan_code body) {
    struct shared_loads *s = context;
    EACH (step, bytecode_instructions_of(plan_code_at(s->plan, body))) {
        if (!step->ok || step->value.op != OPCODE_LOAD_DERIVE)
            continue;
        size_t index = step->value.args.at[0];
        if (index < s->loads->count && s->loads->at[index] < UINT8_MAX)
            s->loads->at[index]++;
    }
}

static size_t shared_larger(size_t a, size_t b) {
    return a > b ? a : b;
}

// shared.rs:44-75
// A lone load in an ordinary binding cannot reuse its result. A load in a callback, an arm or
// another derive can run again at the same site.
struct bool_option_list shared_readers(const struct plan *plan) {
    struct u8_list loads = {};
    for (uint32_t i = 0; i < plan->derives.count; i++)
        PUSH(&loads, 0);
    struct shared_loads counting = {plan, &loads};
    plan_each_step_body(plan, shared_count_load, &counting);
    EACH (node, plan->nodes) {
        if (node->arm.some)
            continue;
        EACH (id, bindings_range_iter(node->bindings)) {
            struct bindings_row binding = plan_binding(plan, *id);
            size_t end = 0;
            EACH (step, bytecode_instructions_of(plan_code_at(plan, binding.expr))) {
                if (!step->ok)
                    continue;
                const struct bytecode_instruction *s = &step->value;
                if (s->op == OPCODE_MAP || s->op == OPCODE_FILTER) {
                    end = shared_larger(end, s->args.at[0]);
                } else if (s->op == OPCODE_LOAD_DERIVE && s->pc >= end) {
                    size_t index = s->args.at[0];
                    if (index < loads.count && loads.at[index] == 1)
                        loads.at[index] = 0;
                }
            }
        }
    }
    struct bool_option_list out = {};
    for (uint32_t i = 0; i < loads.count; i++)
        PUSH(&out, ((struct bool_option){loads.at[i] == 0, false}));
    return out;
}

// shared.rs:105-111
bool shareable_get(struct shareable *self, const struct plan *plan, uint32_t derive) {
    if (!self->value.count)
        self->value = shared_readers(plan);
    if (derive >= self->value.count)
        panic(format("index out of bounds: the len is {} but the index is {}", self->value.count, derive));
    struct bool_option *found = &self->value.at[derive];
    if (!found->some)
        *found = (struct bool_option){true, shared_candidate(plan, derive)};
    return found->value;
}

// shared.rs:126-132
void fuel_record(struct fuel *self, struct core_eval_cache_input input) {
    if (!self->inputs.some)
        return;
    struct core_eval_cache_input_list *reads = &self->inputs.value;
    EACH (read, *reads)
        if (core_eval_cache_input_equal(*read, input))
            return;
    PUSH(reads, input);
}

// shared.rs:151-153
bool cache_shared_find(const struct cache_shared *self, uint32_t derive, size_t *out, size_t *error) {
    uint32_t lo = 0, hi = self->value.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (self->value.at[mid].first < derive)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < self->value.count && self->value.at[lo].first == derive) {
        *out = lo;
        return true;
    }
    *error = lo;
    return false;
}

// The cached value of `derive` in the frame of `frame`, or null.
static struct cache_kept *shared_kept_in(struct core_eval_frame *f, uint32_t derive,
                                         struct u32_option frame) {
    struct cache_shared *values = f->scope->values(f->scope->self, frame);
    if (!values)
        return nullptr;
    size_t at, missing;
    if (!cache_shared_find(values, derive, &at, &missing))
        return nullptr;
    return values->value.at[at].second;
}

// A window's cut, moved from the cut of the kept value to the cut of this reader.
static bool shared_depth(uint16_t d, uint16_t kept_cut, uint16_t cut, uint16_t *out) {
    if (d < kept_cut)
        return false;
    uint32_t depth = (uint32_t)(d - kept_cut) + cut;
    if (depth > UINT16_MAX)
        return false;
    *out = (uint16_t)depth;
    return true;
}

// shared.rs:217-269
struct plan_value_option cache_kept(struct core_eval_frame *f, uint32_t derive, struct u32_option region,
                                    uint16_t cut) {
    struct cache_kept *kept = shared_kept_in(f, derive, (struct u32_option){});
    if (!kept && region.some)
        kept = shared_kept_in(f, derive, region);
    if (!kept)
        return (struct plan_value_option){};
    // Past a limit the body runs, so the trap names the instruction that passed it.
    if (f->depth + kept->levels > MAX_CALL_DEPTH || f->fuel->calls + kept->calls > MAX_CALLS
        || f->fuel->lists + kept->lists > MAX_LISTS)
        return (struct plan_value_option){};
    // Replay the same local reads through this reader's window and key observers.
    // The derive may have been filled by a reader at a different lexical depth.
    for (uint32_t i = 0; i < kept->inputs.count; i++) {
        struct core_eval_cache_input input = kept->inputs.at[i];
        struct plan_value scratch_value;
        struct plan_value_option scratch_option;
        struct trap scratch_error;
        switch (input.kind) {
        case CORE_EVAL_CACHE_INPUT_SLOT:
            if (!f->scope->slot(f->scope->self, input.slot, 0, &scratch_value, &scratch_error))
                return (struct plan_value_option){};
            break;
        case CORE_EVAL_CACHE_INPUT_PROP:
            if (!f->scope->component_prop(f->scope->self, f->plan, input.prop, 0, f->depth, &scratch_option,
                                          &scratch_error)
                || !scratch_option.some)
                return (struct plan_value_option){};
            break;
        case CORE_EVAL_CACHE_INPUT_ITEM: {
            uint16_t d;
            if (!shared_depth(input.item, kept->cut, cut, &d)
                || !f->scope->item(f->scope->self, d, 0, &scratch_value, &scratch_error))
                return (struct plan_value_option){};
            input.item = d;
            break;
        }
        case CORE_EVAL_CACHE_INPUT_INDEX: {
            uint16_t d;
            if (!shared_depth(input.index, kept->cut, cut, &d)
                || !f->scope->index(f->scope->self, d, 0, &scratch_value, &scratch_error))
                return (struct plan_value_option){};
            input.index = d;
            break;
        }
        case CORE_EVAL_CACHE_INPUT_BOUND: {
            uint16_t d;
            if (!shared_depth(input.bound, kept->cut, cut, &d)
                || !f->scope->bound(f->scope->self, d, 0, &scratch_value, &scratch_error))
                return (struct plan_value_option){};
            input.bound = d;
            break;
        }
        }
        fuel_record(f->fuel, input);
    }
    f->fuel->lists += kept->lists;
    f->fuel->calls += kept->calls;
    f->fuel->deepest = shared_larger(f->fuel->deepest, f->depth + kept->levels);
    struct size_set *reads = f->scope->reads(f->scope->self);
    if (reads)
        EACH (cell, kept->cells)
            size_set_add(reads, *cell);
    return (struct plan_value_option){true, plan_value_clone(&kept->value)};
}

// shared.rs:158-215
// Run `body`, or answer with the value an earlier reader of the same frame left. The reader
// subscribes to the same cells and spends the same steps either way.
bool cache_read(struct core_eval_frame *f, uint32_t derive, struct u32_option region, uint16_t cut,
                bool (*body)(void *context, struct core_eval_frame *, struct plan_value *out,
                             struct trap *error),
                void *context, struct plan_value *out, struct trap *error) {
    struct shareable *share = f->scope->shareable(f->scope->self);
    if (!share || !shareable_get(share, f->plan, derive))
        return body(context, f, out, error);
    struct plan_value_option hit = cache_kept(f, derive, region, cut);
    if (hit.some) {
        *out = hit.value;
        return true;
    }
    struct core_eval_cache_input_list_option outer = f->fuel->inputs;
    f->fuel->inputs = (struct core_eval_cache_input_list_option){true, {}};
    size_t lists = f->fuel->lists, calls = f->fuel->calls;
    size_t deepest = f->fuel->deepest;
    f->fuel->deepest = f->depth;
    struct size_set_option earlier = {};
    struct size_set *reads = f->scope->reads(f->scope->self);
    if (reads)
        earlier = (struct size_set_option){true, TAKE(reads)};
    struct plan_value result;
    struct trap result_error;
    bool ok = body(context, f, &result, &result_error);
    struct size_set cells = {};
    reads = f->scope->reads(f->scope->self);
    if (reads && earlier.some) {
        cells = REPLACE(reads, earlier.value);
        EACH (cell, cells)
            size_set_add(reads, *cell);
    }
    struct core_eval_cache_input_list inputs = f->fuel->inputs.value;
    f->fuel->inputs = outer;
    if (!ok) {
        *error = result_error;
        return false;
    }
    EACH (input, inputs) {
        // Only a window subscribes to an owned slot. Replay it through the
        // next reader's scope instead of copying the window's subscription.
        if (input->kind == CORE_EVAL_CACHE_INPUT_SLOT)
            size_set_remove(&cells, input->slot);
        fuel_record(f->fuel, *input);
    }
    struct u32_option frame = {region.some && inputs.count > 0, region.value};
    size_t levels = f->fuel->deepest - f->depth;
    f->fuel->deepest = shared_larger(f->fuel->deepest, deepest);
    if (!region.some && inputs.count) {
        *out = result;
        return true;
    }
    struct cache_kept kept_value = {
        .value = plan_value_clone(&result),
        .cells = cells,
        .inputs = inputs,
        .cut = cut,
        .lists = f->fuel->lists - lists,
        .calls = f->fuel->calls - calls,
        .levels = levels,
    };
    struct cache_kept *kept = BOX(kept_value);
    struct cache_shared *values = f->scope->values(f->scope->self, frame);
    if (values) {
        size_t at, missing;
        if (!cache_shared_find(values, derive, &at, &missing))
            INSERT(&values->value, missing, ((struct u32_cache_kept_shared_pair){derive, kept}));
    }
    *out = result;
    return true;
}
