// engine/core-regions/src/template/selectors.rs
#include "../core-regions.h"

// A load already followed: its code range and the frame depth it was followed at.
struct selects_seen {
    uint32_t offset, len;
    struct u32_option depth;
};

static int selects_seen_order(const void *a, const void *b) {
    const struct selects_seen *x = a, *y = b;
    if (x->offset != y->offset)
        return x->offset < y->offset ? -1 : 1;
    if (x->len != y->len)
        return x->len < y->len ? -1 : 1;
    return u32_option_compare(x->depth, y->depth);
}

SET(selects_seen_set, struct selects_seen, selects_seen_order);

// The state of one `selects` scan, shared by its check calls.
struct selects_scan {
    const struct plan *p;
    struct arms_range arms;
    size_t slot;
    struct bytecode_instruction_list key;
    struct selects_seen_set seen;
    struct plan_code_u32_option_pair_list pending;
    struct bytecode_instruction_list ops;
    struct u32_set props;
    bool found;
};

// Checks every code that can run for one read of the item, from `code` and the codes it reaches.
static bool selects_check(void *context, struct plan_code code, struct u32_option owner,
                          struct slice *error) {
    struct selects_scan *scan = context;
    PUSH(&scan->pending, {code, owner});
    for (struct plan_code_u32_option_pair *top; (top = POP(&scan->pending));) {
        struct plan_code_u32_option_pair next = *top;
        struct u32_option depth =
            plan_frame_cut(scan->p, next.second, (struct u32_option){true, scan->arms.start});
        if (!selects_seen_set_add(&scan->seen,
                                  (struct selects_seen){next.first.offset, next.first.len, depth}))
            continue;
        scan->ops.count = 0;
        struct bytecode_instruction_bytecode_decode_error_result_list decoded =
            bytecode_instructions_of(plan_code_at(scan->p, next.first));
        EACH (step, decoded) {
            if (!step->ok) {
                *error = (struct slice){};
                return false;
            }
            PUSH(&scan->ops, step->value);
        }
        for (uint32_t i = 0; i < scan->ops.count; i++) {
            const struct bytecode_instruction *op = &scan->ops.at[i];
            uint32_t id = (uint32_t)op->args.at[0];
            if (op->op == OPCODE_LOAD_DERIVE) {
                struct u32_u32_pair_option component = plan_component_prop(scan->p, id);
                if (component.some) {
                    u32_set_add(&scan->props, component.value.first);
                } else {
                    if (id >= scan->p->derives.count) {
                        *error = (struct slice){};
                        return false;
                    }
                    const struct derives_row *derive = &scan->p->derives.at[id];
                    PUSH(&scan->pending, {derive->body, derive->owner});
                }
            } else if (op->op == OPCODE_LOAD_SLOT && id == scan->slot) {
                if (!(depth.some && selectors_compared(scan->ops, i, scan->key, depth.value))) {
                    *error = (struct slice){};
                    return false;
                }
                scan->found = true;
            } else if (op->op == OPCODE_LOAD_SLOT || op->op == OPCODE_LOAD_ITEM || op->op == OPCODE_LOAD_INDEX
                       || op->op == OPCODE_LOAD_BOUND) {
                continue;
            } else if (selectors_jump(op->op) || delivered_pure(op->op, id)) {
                continue;
            } else {
                *error = (struct slice){};
                return false;
            }
        }
    }
    return true;
}

// selectors.rs:20-91
bool forest_selects(struct forest *self, const struct plan *p, uint32_t region, size_t slot) {
    const struct regions_row *r = plan_region(p, region);
    struct bytecode_instruction_bytecode_decode_error_result_list decoded =
        bytecode_instructions_of(plan_code_at(p, r->key));
    struct bytecode_instruction_list code = {};
    EACH (step, decoded) {
        if (!step->ok)
            return false;
        PUSH(&code, step->value);
    }
    if (code.count < 2)
        return false;
    struct bytecode_instruction ret = code.at[code.count - 1];
    struct bytecode_instruction_list key = SUBLIST(code, 0, code.count - 1);
    struct bytecode_instruction load = key.at[0];
    if (ret.op != OPCODE_RETURN || load.args.at[0] != 0
        || !(load.op == OPCODE_LOAD_ITEM || load.op == OPCODE_LOAD_INDEX))
        return false;
    for (uint32_t i = 1; i < key.count; i++)
        if (key.at[i].op != OPCODE_FIELD)
            return false;

    struct selectors_deferred late = {};
    struct selects_scan scan = {.p = p, .arms = r->arms, .slot = slot, .key = key};
    PUSH(&late.entered, r->arms.start);
    for (;;) {
        uint32_t *top = POP(&late.entered);
        if (!top)
            top = POP(&late.cold);
        if (!top)
            break;
        uint32_t arm = *top;
        struct slice error = {};
        if (!forest_check_group(self, p, (struct schedule_group){SCHEDULE_GROUP_ARM, .arm = arm}, 0, &late,
                                selects_check, &scan, &error))
            return false;
    }
    EACH (pending, late.args) {
        struct slice error = {};
        if (!selects_check(&scan, pending->first, pending->second, &error))
            return false;
    }
    // Only a call inside this loop proves what a lazy prop reads.
    if (!scan.found)
        return false;
    EACH (prop, scan.props)
        if (!u32_set_has(late.defs, *prop))
            return false;
    return true;
}

// selectors.rs:93-108
struct slice_list_option forest_selected_keys(struct forest *self, const struct plan *p, uint32_t region,
                                              struct core_eval_scope *scope) {
    struct bindings_source_plan_value_list_size_plan_value_map_pair_option changes =
        scope->slot_changes(scope->self);
    if (!changes.some)
        return (struct slice_list_option){};
    struct bindings_source_plan_value_list slots = changes.value.first;
    if (!self->selectors.some)
        self->selectors =
            (struct u32_size_pair_bool_map_box_option){true, NEW(struct u32_size_pair_bool_map)};
    struct u32_size_pair_bool_map *cache = self->selectors.value;
    struct slice_list keys = {};
    EACH (change, changes.value.second) {
        struct u32_size_pair key = {region, change->key};
        bool fresh = false;
        bool *safe = u32_size_pair_bool_map_entry(cache, key, &fresh);
        if (fresh)
            *safe = forest_selects(self, p, region, change->key);
        if (!*safe)
            return (struct slice_list_option){};
        struct slice_option before = core_regions_key_identity(&slots.at[change->key].value);
        if (!before.some)
            return (struct slice_list_option){};
        PUSH(&keys, before.value);
        struct slice_option after = core_regions_key_identity(&change->value);
        if (!after.some)
            return (struct slice_list_option){};
        PUSH(&keys, after.value);
    }
    return (struct slice_list_option){keys.count > 0, keys};
}

// selectors.rs:111-113
bool selectors_jump(enum opcode op) {
    return op == OPCODE_JUMP || op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE;
}

// The comparison of `key` with the value of a slot, at `start` where the key's first load sits and
// `operand` where the comparison's first operand sits.
static bool selectors_compared_at(struct bytecode_instruction_list ops, size_t start, size_t operand,
                                  struct bytecode_instruction_list key, uint32_t depth) {
    if (!key.count)
        return false;
    size_t end = start + key.count + 1;
    if (end >= ops.count)
        return false;
    const struct bytecode_instruction *eq = &ops.at[end];
    const struct bytecode_instruction *load = &ops.at[operand];
    if (!(eq->op == OPCODE_EQ || eq->op == OPCODE_NE) || load->op != key.at[0].op
        || load->args.at[0] != depth)
        return false;
    for (size_t k = 1; k < key.count; k++)
        if (ops.at[operand + k].op != key.at[k].op
            || !u64_x3_equal(&ops.at[operand + k].args, &key.at[k].args))
            return false;
    for (size_t i = 0; i < start; i++) {
        const struct bytecode_instruction *op = &ops.at[i];
        size_t target = op->args.at[0];
        if (selectors_jump(op->op) && target > ops.at[start].pc && target <= eq->pc)
            return false;
    }
    return true;
}

// selectors.rs:117-134
bool selectors_compared(struct bytecode_instruction_list ops, size_t slot,
                        struct bytecode_instruction_list key, uint32_t depth) {
    if (selectors_compared_at(ops, slot, slot + 1, key, depth))
        return true;
    return slot >= key.count && selectors_compared_at(ops, slot - key.count, slot - key.count, key, depth);
}
