// web/src/expr_finite.rs, admission.rs and props.rs
#include "choices.h"

struct web_choices {
    const struct plan *plan;
    struct plan_value_list leaves;
    struct u32_set slots, derives;
    const struct u32_set *writable;
};

static bool alternatives(struct web_choices *choices, struct plan_code code, uint32_t depth);
static bool slot_choices(struct web_choices *choices, uint32_t id, uint32_t depth);

static bool derive_choices(struct web_choices *choices, uint32_t id, uint32_t depth) {
    const struct plan *plan = choices->plan;
    struct u32_u32_pair_option prop = plan_component_prop(plan, id);
    if (!prop.some)
        return alternatives(choices, plan_derive(plan, id)->body, depth);
    bool supplied = false;
    EACH (use, plan->component_uses) {
        if (use->def != prop.value.first || prop.value.second >= use->args.len)
            continue;
        supplied = true;
        TRY(alternatives(choices, plan_arg(plan, use->args.start + prop.value.second)->expr, depth));
    }
    return supplied;
}

// Only follow predecessors that return or store the result. A conditional's test operands
// never become candidate values. Walk its joins backwards so nested choices share their tail.
static bool collect(struct web_choices *choices, struct bytecode_instruction_list ops, uint32_t end,
                    uint32_t depth) {
    const struct plan *plan = choices->plan;
    struct u32_set joins = {};
    u32_set_add(&joins, (uint32_t)ops.at[end].pc);
    for (uint32_t i = end; i > 0; --i) {
        struct bytecode_instruction op = ops.at[i - 1];
        if (op.op == OPCODE_JUMP && u32_set_has(joins, (uint32_t)op.args.at[0])) {
            u32_set_add(&joins, (uint32_t)op.pc);
            continue;
        }
        if (!u32_set_has(joins, (uint32_t)ops.at[i].pc))
            continue;
        if (op.op == OPCODE_DROP_LOCAL || op.op == OPCODE_SOME) {
            u32_set_add(&joins, (uint32_t)op.pc);
            continue;
        }
        uint32_t id = (uint32_t)op.args.at[0];
        if (op.op == OPCODE_LOAD_DERIVE) {
            if (u32_set_add(&choices->derives, id))
                TRY(derive_choices(choices, id, depth + 1));
            continue;
        }
        if (op.op == OPCODE_LOAD_SLOT) {
            if (u32_set_add(&choices->slots, id))
                TRY(slot_choices(choices, id, depth + 1));
            continue;
        }
        struct plan_value value;
        if (op.op == OPCODE_STR)
            value = (struct plan_value){PLAN_VALUE_STR, .str = plan_str(plan, (struct str_id){id})};
        else if (op.op == OPCODE_NUMBER)
            value = (struct plan_value){PLAN_VALUE_NUMBER, .number = op.number};
        else if (op.op == OPCODE_NONE)
            value = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        else
            return false;
        bool known = false;
        EACH (leaf, choices->leaves)
            if (plan_value_equal(leaf, &value))
                known = true;
        if (!known)
            PUSH(&choices->leaves, value);
    }
    return choices->leaves.count != 0;
}

static bool alternatives(struct web_choices *choices, struct plan_code code, uint32_t depth) {
    if (depth >= MAX_CALL_DEPTH)
        return false;
    struct bytecode_instruction_list ops = {};
    EACH (op, bytecode_instructions(plan_read_code_at(choices->plan, code).first)) {
        if (!op->ok)
            return false;
        PUSH(&ops, op->value);
    }
    return ops.count && ops.at[ops.count - 1].op == OPCODE_RETURN
           && collect(choices, ops, ops.count - 1, depth);
}

// The only values a plain slot may hold are its initial value and a value from a store.
static bool slot_choices(struct web_choices *choices, uint32_t id, uint32_t depth) {
    const struct plan *plan = choices->plan;
    const struct slots_row *slot = plan_slot(plan, id);
    if (slot->persist || slot->late || (plan->router.some && plan->router.value == id)
        || (plan->locale.some && plan->locale.value == id) || (plan->format.some && plan->format.value == id))
        return false;
    const struct types_row *type = plan_type(plan, slot->ty);
    if (type->kind == TYPE_KIND_STRING && type->fields.len) {
        for (uint32_t i = 0; i < type->fields.len; ++i) {
            const struct fields_row *field = plan_field(plan, type->fields.start + i);
            PUSH(&choices->leaves, plan_value_str(plan_str(plan, field->name)));
        }
        return true;
    }
    if (choices->writable)
        return !u32_set_has(*choices->writable, id) && alternatives(choices, slot->init, depth);
    TRY(alternatives(choices, slot->init, depth));
    EACH (action, plan->actions) {
        struct bytecode_instruction_list ops = {};
        EACH (step, bytecode_instructions(plan_code(plan, action->body))) {
            if (!step->ok)
                return false;
            PUSH(&ops, step->value);
            if (step->value.op == OPCODE_STORE_SLOT && step->value.args.at[0] == id)
                TRY(collect(choices, ops, ops.count - 1, depth));
        }
    }
    return true;
}

bool web_finite_choices(const struct plan *plan, struct plan_code code, struct plan_value_list *out) {
    return web_authored_choices(plan, code, nullptr, out);
}

// With a write set, changing state can select an authored branch but cannot supply its CSS text.
bool web_authored_choices(const struct plan *plan, struct plan_code code, const struct u32_set *writable,
                          struct plan_value_list *out) {
    struct web_choices choices = {.plan = plan, .writable = writable};
    TRY(alternatives(&choices, code, 0));
    *out = choices.leaves;
    return true;
}

// A constant type can be any type admitted by the element. A changing one must keep
// the field's text and selection intact when it reveals or conceals a password.
static bool fixed_type(const struct plan *plan, struct plan_code code) {
    EACH (step, bytecode_input_instructions(plan, plan_code(plan, code))) {
        if (!step->ok)
            return false;
        switch (step->value.op) {
        case OPCODE_STR:
        case OPCODE_NUMBER:
        case OPCODE_BOOL:
        case OPCODE_CALL:
        case OPCODE_RETURN:
        case OPCODE_BIND_LOCAL:
        case OPCODE_LOAD_LOCAL:
        case OPCODE_DROP_LOCAL:
            break;
        case OPCODE_LOAD_DERIVE:
            if (plan_derive(plan, step->value.args.at[0])->owner.some
                || plan_component_prop(plan, step->value.args.at[0]).some)
                return false;
            break;
        default:
            return false;
        }
    }
    return true;
}

bool web_input_types(const struct plan *plan, struct slice *error) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
            continue;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE) || fixed_type(plan, binding->expr))
                continue;
            struct plan_value_list values = {};
            bool accepted = web_finite_choices(plan, binding->expr, &values);
            EACH (value, values)
                accepted &= value->kind == PLAN_VALUE_STR && slice_in(value->str, "text", "password");
            if (!accepted) {
                *error = TEXT("a changing input type needs text or password in every arm");
                return false;
            }
        }
    }
    return true;
}
