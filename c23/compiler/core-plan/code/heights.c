// engine/core-plan/src/code/heights.rs
#include "../core-plan.h"

// The values of a read are told apart by their text and by the bits of their number.
struct heights_seen_key {
    bool has_text;
    struct slice text;
    bool has_number;
    uint64_t bits;
};

static int heights_seen_order(const void *a, const void *b) {
    const struct heights_seen_key *x = a, *y = b;
    if (x->has_text != y->has_text)
        return x->has_text ? 1 : -1;
    int text = x->has_text ? slice_compare(x->text, y->text) : 0;
    if (text)
        return text;
    if (x->has_number != y->has_number)
        return x->has_number ? 1 : -1;
    if (x->bits == y->bits)
        return 0;
    return x->bits < y->bits ? -1 : 1;
}

SET(heights_seen, struct heights_seen_key, heights_seen_order);
LIST(heights_path_list, struct heights_path);
MAP(heights_branches, size_t, struct heights_path_list, size_order);

static struct heights_seen_key heights_seen_key_of(const struct plan_value *v) {
    struct slice_option text = plan_value_as_str(v);
    struct f64_option number = plan_value_as_number(v);
    return (struct heights_seen_key){text.some, text.value, number.some,
                                     number.some ? double_bits(number.value) : 0};
}

// `n.saturating_mul(8)`.
static size_t saturating_mul_eight(size_t n) {
    return n > SIZE_MAX / 8 ? SIZE_MAX : n * 8;
}

// heights.rs:20-31
struct writers writers_new(const struct plan *p, uint32_t slot) {
    struct u32_list targets = {};
    EACH (write, p->writes)
        if (write->slot == slot)
            PUSH(&targets, (uint32_t)(write - p->writes.at));
    return (struct writers){targets, {}};
}

// heights.rs:33-40
bool writers_includes(struct writers *self, const struct actions_row *action) {
    struct writes_range range = action->writes;
    uint32_t at = sorted_place(self->targets.at, self->targets.count, sizeof *self->targets.at, &range.start,
                               u32_order);
    return at < self->targets.count && self->targets.at[at] - range.start < range.len
           && u32_u32_pair_set_add(&self->seen, (struct u32_u32_pair){action->body.offset, action->body.len});
}

// heights.rs:57-95
struct writer_use_option line_heights_writer_use(const struct plan *p, struct bindings_row b) {
    struct plan_code_option code = domain_value_expr(p, b);
    if (!code.some)
        return (struct writer_use_option){};
    struct u8_list bytes = plan_code_at(p, code.value);
    if (bytecode_direct(bytes, OPCODE_LOAD_SLOT).some)
        return (struct writer_use_option){true, WRITER_USE_REQUIRED};
    bool pixels = false, load = false;
    struct writer_use_option choice = {};
    struct bool_option literal = {};
    struct size_option next = {true, 0};
    EACH (i, code_scan_instructions(bytes)) {
        if (i->op == OPCODE_BIND_LOCAL || (i->op == OPCODE_CONCAT && !pixels))
            return (struct writer_use_option){true, WRITER_USE_REQUIRED};
        pixels = i->op == OPCODE_STR && slice_is(plan_str(p, (struct str_id){(uint32_t)i->args.at[0]}), "px");
        // Until the first live branch there is only one path. After it,
        // a jump can supply a guard from outside the preceding instruction.
        if (next.some) {
            if (i->pc < next.value)
                continue;
            size_t target = i->args.at[0];
            switch (i->op) {
            case OPCODE_JUMP:
                next = (struct size_option){true, target};
                break;
            case OPCODE_JUMP_IF_FALSE:
                next = literal.some ? (struct size_option){true, literal.value ? 0 : target}
                                    : (struct size_option){};
                break;
            case OPCODE_JUMP_IF_NONE:
            case OPCODE_MAP:
            case OPCODE_FILTER:
                next = (struct size_option){};
                break;
            default:
                break;
            }
            literal = i->op == OPCODE_BOOL ? (struct bool_option){true, i->args.at[0] != 0}
                                           : (struct bool_option){};
        }
        // A jump can join a nested guard before the height is chosen.
        if (load) {
            struct bool_option returns = bytecode_returns_value(bytes, i->pc);
            if (returns.some && returns.value)
                choice = (struct writer_use_option){true, WRITER_USE_CONDITIONAL};
        }
        load = i->op == OPCODE_LOAD_SLOT || i->op == OPCODE_LOAD_DERIVE;
    }
    return choice;
}

// heights.rs:104-116
struct plan_value_bool_pair_list_bool_pair_option heights_open(const struct plan *p, struct bindings_row b) {
    struct plan_code_option code = domain_value_expr(p, b);
    if (!code.some)
        return (struct plan_value_bool_pair_list_bool_pair_option){};
    size_t total = plan_code_len(p) + p->actions.count + p->writes.count;
    struct heights_reads reads = {.remaining = saturating_mul_eight(total)};
    struct u32_option slot = bytecode_direct(plan_code_at(p, code.value), OPCODE_LOAD_SLOT);
    if (slot.some) {
        struct plan_value_bool_pair_list *values = heights_reads_load(&reads, p, true, slot.value);
        if (!values)
            return (struct plan_value_bool_pair_list_bool_pair_option){};
        struct plan_value_bool_pair_list list =
            is_shared(values) ? plan_value_bool_pair_list_clone(*values) : *values;
        return (struct plan_value_bool_pair_list_bool_pair_option){true, {list, !reads.partial}};
    }
    struct plan_value_bool_pair_list_option values =
        heights_reads_body(&reads, p, code.value, (struct u32_option){});
    if (!values.some)
        return (struct plan_value_bool_pair_list_bool_pair_option){};
    return (struct plan_value_bool_pair_list_bool_pair_option){true, {values.value, !reads.partial}};
}

// heights.rs:142-145
bool heights_reads_charge(struct heights_reads *self, size_t n) {
    if (self->remaining < n)
        return false;
    self->remaining -= n;
    return true;
}

// heights.rs:147-156
struct plan_value_bool_pair_list *heights_reads_resolve(struct heights_reads *self, const struct plan *p,
                                                        struct core_plan_heights_input input) {
    switch (input.kind) {
    case CORE_PLAN_HEIGHTS_INPUT_LOAD:
        return heights_reads_load(self, p, input.load.first, input.load.second);
    case CORE_PLAN_HEIGHTS_INPUT_VALUES:
        return input.values;
    case CORE_PLAN_HEIGHTS_INPUT_UNKNOWN:
        self->partial = true;
        return BOX((struct plan_value_bool_pair_list){});
    }
    UNREACHABLE("heights input kind");
}

// heights.rs:158-199
struct plan_value_bool_pair_list *heights_reads_load(struct heights_reads *self, const struct plan *p,
                                                     bool slot, uint32_t id) {
    struct bool_u32_pair key = {slot, id};
    struct plan_value_bool_pair_list **cached =
        bool_u32_pair_plan_value_bool_pair_list_shared_map_get(self->cache, key);
    if (cached)
        return SHARE(*cached);
    if (self->active.count == MAX_CHOICE_DEPTH || !bool_u32_pair_set_add(&self->active, key)) {
        self->cycles++;
        self->partial = true;
        return BOX((struct plan_value_bool_pair_list){});
    }
    size_t before = self->cycles;
    struct plan_value_bool_pair_list values = {};
    if (slot && !(p->router.some && p->router.value == id)) {
        const struct slots_row *row = plan_slot(p, id);
        self->partial |= row->owner.some || domain_external_slot(p, id);
        struct plan_value_bool_pair_list_option init =
            heights_reads_body(self, p, row->init, (struct u32_option){});
        if (!init.some)
            return nullptr;
        values = init.value;
        if (!heights_reads_charge(self, p->actions.count + p->writes.count))
            return nullptr;
        struct writers writers = writers_new(p, id);
        EACH (action, p->actions) {
            if (!writers_includes(&writers, action))
                continue;
            struct plan_value_bool_pair_list_option body =
                heights_reads_body(self, p, action->body, (struct u32_option){true, id});
            if (!body.some)
                return nullptr;
            EXTEND(&values, body.value);
        }
    } else {
        struct plan_code_option alternative = domain_alternative_body(p, id);
        if (alternative.some && !slot) {
            struct plan_value_bool_pair_list_option body =
                heights_reads_body(self, p, alternative.value, (struct u32_option){});
            if (!body.some)
                return nullptr;
            values = body.value;
        } else {
            self->partial = true;
        }
    }
    struct heights_seen seen = {};
    struct plan_value_bool_pair_list distinct = {};
    EACH (pair, values) {
        if (!heights_reads_charge(self, 1 + plan_value_text_len(&pair->first) / 32))
            return nullptr;
        if (heights_seen_add(&seen, heights_seen_key_of(&pair->first)))
            PUSH(&distinct, ((struct plan_value_bool_pair){plan_value_clone(&pair->first), pair->second}));
    }
    bool_u32_pair_set_remove(&self->active, key);
    struct plan_value_bool_pair_list *result = BOX(distinct);
    // A recursive read is valid only on the path that cut the cycle.
    if (before == self->cycles)
        bool_u32_pair_plan_value_bool_pair_list_shared_map_put(&self->cache, key, SHARE(result));
    return result;
}

// Pops the top input into `out`; false when the stack is empty.
static bool heights_pop(struct core_plan_heights_input_list *stack, struct core_plan_heights_input *out) {
    struct core_plan_heights_input *top = POP(stack);
    if (top)
        *out = *top;
    return top != nullptr;
}

static bool heights_drop(struct core_plan_heights_input_list *stack) {
    return POP(stack) != nullptr;
}

static bool heights_paths_has(struct heights_path_list paths, const struct heights_path *path) {
    EACH (known, paths)
        if (heights_path_equal(known, path))
            return true;
    return false;
}

// An `Input::Values` of the given values, in memory of its own.
static struct core_plan_heights_input heights_values(struct plan_value_bool_pair_list values) {
    return (struct core_plan_heights_input){.kind = CORE_PLAN_HEIGHTS_INPUT_VALUES, .values = BOX(values)};
}

static struct core_plan_heights_input heights_unknown(void) {
    return (struct core_plan_heights_input){.kind = CORE_PLAN_HEIGHTS_INPUT_UNKNOWN};
}

// `Return` and `StoreSlot`: the values of the popped input join the output. A body that writes a
// slot marks none of them as its initial values.
static bool heights_emit(struct heights_reads *self, const struct plan *p,
                         struct core_plan_heights_input_list *stack, struct u32_option writer,
                         struct plan_value_bool_pair_list *output) {
    struct core_plan_heights_input input;
    if (!heights_pop(stack, &input))
        return false;
    struct plan_value_bool_pair_list *values = heights_reads_resolve(self, p, input);
    if (!values || !heights_reads_charge(self, values->count))
        return false;
    EACH (pair, *values)
        PUSH(output,
             ((struct plan_value_bool_pair){plan_value_clone(&pair->first), !writer.some && pair->second}));
    return true;
}

// `Concat`: every text of the left operand joined to every text of the right one.
static bool heights_concat(struct heights_reads *self, const struct plan *p,
                           struct core_plan_heights_input_list *stack) {
    struct core_plan_heights_input input;
    if (!heights_pop(stack, &input))
        return false;
    struct plan_value_bool_pair_list *right = heights_reads_resolve(self, p, input);
    if (!right || !heights_pop(stack, &input))
        return false;
    struct plan_value_bool_pair_list *left = heights_reads_resolve(self, p, input);
    if (!left || !heights_reads_charge(self, left->count))
        return false;
    struct plan_value_bool_pair_list joined = {};
    EACH (a, *left)
        EACH (b, *right) {
            if (!heights_reads_charge(
                    self, 1 + (plan_value_text_len(&a->first) + plan_value_text_len(&b->first)) / 32))
                return false;
            struct plan_value v = plan_value_clone(&a->first);
            struct trap error = {};
            if (!expressions_join_text(&v, plan_value_clone(&b->first), 0, &error))
                return false;
            PUSH(&joined, ((struct plan_value_bool_pair){v, a->second && b->second}));
        }
    PUSH(stack, heights_values(joined));
    return true;
}

// `Neg` and `ToString` change every value of the popped input. A list with another owner is copied
// first, as `Rc::make_mut` does.
static bool heights_unary(struct heights_reads *self, const struct plan *p,
                          struct core_plan_heights_input_list *stack, enum opcode op) {
    struct core_plan_heights_input input;
    if (!heights_pop(stack, &input))
        return false;
    struct plan_value_bool_pair_list *values = heights_reads_resolve(self, p, input);
    if (!values || !heights_reads_charge(self, values->count))
        return false;
    OWN(&values, plan_value_bool_pair_list_clone(*values));
    EACH (pair, *values) {
        if (op == OPCODE_NEG) {
            struct f64_option number = plan_value_as_number(&pair->first);
            if (!number.some)
                return false;
            pair->first = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = -number.value};
        } else {
            struct plan_value_option text = calls_text_of(&pair->first);
            if (!text.some)
                return false;
            pair->first = text.value;
        }
    }
    PUSH(stack, ((struct core_plan_heights_input){.kind = CORE_PLAN_HEIGHTS_INPUT_VALUES, .values = values}));
    return true;
}

// One instruction on one path. False is the `None` of the Rust code: the body gives up.
static bool heights_step(struct heights_reads *self, const struct plan *p, enum opcode op, uint64_t arg,
                         struct u32_option writer, struct core_plan_heights_input_list *locals,
                         struct core_plan_heights_input_list *stack,
                         struct plan_value_bool_pair_list *output) {
    size_t id = arg;
    if (op == OPCODE_STR || op == OPCODE_NUMBER) {
        struct plan_value_option literal = domain_literal(p, op, arg);
        if (!literal.some || !heights_reads_charge(self, plan_value_text_len(&literal.value) / 32))
            return false;
        PUSH(stack, heights_values(LIST_OF(struct plan_value_bool_pair_list,
                                           (struct plan_value_bool_pair){literal.value, true})));
        return true;
    }
    if (op == OPCODE_LOAD_SLOT || op == OPCODE_LOAD_DERIVE) {
        PUSH(stack, ((struct core_plan_heights_input){.kind = CORE_PLAN_HEIGHTS_INPUT_LOAD,
                                                      .load = {op == OPCODE_LOAD_SLOT, (uint32_t)id}}));
        return true;
    }
    if (op == OPCODE_BIND_LOCAL) {
        struct core_plan_heights_input value;
        if (!heights_pop(stack, &value))
            return false;
        PUSH(locals, value);
        return true;
    }
    if (op == OPCODE_DROP_LOCAL)
        return heights_drop(locals);
    if (op == OPCODE_LOAD_LOCAL) {
        if (id >= locals->count)
            return false;
        PUSH(stack, core_plan_heights_input_clone(&locals->at[id]));
        return true;
    }
    if (op == OPCODE_NONE) {
        PUSH(stack, heights_values((struct plan_value_bool_pair_list){}));
        return true;
    }
    if (op == OPCODE_SOME || op == OPCODE_UNWRAP || op == OPCODE_JUMP_IF_NONE)
        return true;
    if (op == OPCODE_RETURN && writer.some)
        return true;
    if (op == OPCODE_STORE_SLOT && !(writer.some && writer.value == (uint32_t)id))
        return heights_drop(stack);
    if (op == OPCODE_POP || op == OPCODE_JUMP_IF_FALSE)
        return heights_drop(stack);
    if (op == OPCODE_RETURN || op == OPCODE_STORE_SLOT)
        return heights_emit(self, p, stack, writer, output);
    if (op == OPCODE_COMMAND || op == OPCODE_SEND || op == OPCODE_REFRESH || op == OPCODE_MORE_RESOURCE
        || op == OPCODE_RETRY_RESOURCE || op == OPCODE_CALL_ACTION_PROP) {
        stack->count = 0;
        return true;
    }
    if (op == OPCODE_CONCAT)
        return heights_concat(self, p, stack);
    if (op == OPCODE_NEG || (op == OPCODE_CALL && arg == STDLIB_TO_STRING))
        return heights_unary(self, p, stack, op);
    // Any other instruction pops its operands and pushes a value that is not known here.
    size_t n;
    switch (op) {
    case OPCODE_MAP:
    case OPCODE_FILTER:
        n = 1;
        break;
    case OPCODE_CALL: {
        struct stdlib_option callee = stdlib_from_wire((uint8_t)arg);
        if (!callee.some)
            return false;
        n = stdlib_arity(callee.value);
        break;
    }
    case OPCODE_RECORD:
        n = plan_type(p, (uint32_t)id)->fields.len;
        break;
    case OPCODE_LIST:
        n = id;
        break;
    case OPCODE_NATIVE_PROPS:
        if (id > SIZE_MAX / 2)
            return false;
        n = id * 2;
        break;
    default: {
        struct size_option fixed = core_eval_fixed_inputs(op);
        if (!fixed.some)
            return false;
        n = fixed.value;
        break;
    }
    }
    if (n > stack->count)
        return false;
    stack->count -= n;
    PUSH(stack, heights_unknown());
    return true;
}

// heights.rs:201-318
struct plan_value_bool_pair_list_option heights_reads_body(struct heights_reads *self, const struct plan *p,
                                                           struct plan_code code, struct u32_option writer) {
    if (!heights_reads_charge(self, code.len))
        return (struct plan_value_bool_pair_list_option){};
    struct bytes_reader reader = bytes_reader_new(plan_code_at(p, code));
    struct heights_path_list paths = {};
    PUSH(&paths, (struct heights_path){});
    struct heights_branches branches = {};
    struct plan_value_bool_pair_list output = {};
    while (!bytes_reader_is_empty(&reader)) {
        struct heights_path_list incoming = {};
        if (heights_branches_remove(&branches, bytes_reader_position(&reader), &incoming)) {
            EACH (path, incoming) {
                if (heights_paths_has(paths, path))
                    continue;
                if (paths.count >= MAX_CHOICE_DEPTH)
                    return (struct plan_value_bool_pair_list_option){};
                PUSH(&paths, *path);
            }
        }
        struct opcode_u64_x3_pair decoded;
        struct trap error = {};
        if (!steps_instruction(&reader, &decoded, &error))
            return (struct plan_value_bool_pair_list_option){};
        enum opcode op = decoded.first;
        uint64_t arg = decoded.second.at[0];
        size_t id = arg;
        if (op == OPCODE_JUMP) {
            EXTEND(heights_branches_entry(&branches, id, nullptr), paths);
            paths.count = 0;
            continue;
        }
        if (op == OPCODE_MAP || op == OPCODE_FILTER) {
            size_t position = bytes_reader_position(&reader);
            struct u8_list skipped = {};
            struct plan_error failure = {};
            if (id < position || !bytes_reader_bytes(&reader, id - position, &skipped, &failure))
                return (struct plan_value_bool_pair_list_option){};
        }
        EACH (path, paths)
            if (!heights_step(self, p, op, arg, writer, &path->locals, &path->stack, &output))
                return (struct plan_value_bool_pair_list_option){};
        if (op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE) {
            EACH (path, paths)
                if (!heights_reads_charge(self, path->stack.count + path->locals.count))
                    return (struct plan_value_bool_pair_list_option){};
            struct heights_path_list *target = heights_branches_entry(&branches, id, nullptr);
            EACH (path, paths)
                PUSH(target, heights_path_clone(path));
        }
    }
    return (struct plan_value_bool_pair_list_option){true, output};
}
