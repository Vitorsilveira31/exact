// engine/core-plan/src/presentation.rs
#include "core-plan.h"

#define GESTURE TEXT("exact-gesture")
#define MARKDOWN_LINKS TEXT("markdown-links")

struct dataset_key_option presentation_dataset_key(const struct plan *plan,
                                                          const struct nodes_row *node, struct slice key,
                                                          struct slice_option expected);
static struct slice_list presentation_option_values(struct slice text, struct slice option);
static struct bytecode_instruction_list presentation_gesture_code(const struct plan *p,
                                                                  struct bindings_row b);
static struct slice_option presentation_whole_gesture(const struct plan *p, struct bindings_row b);
static struct dataset_key_option presentation_dataset_expression(const struct plan *plan,
                                                                 struct u32_option arm, struct plan_code code,
                                                                 struct slice key,
                                                                 struct slice_option expected);

// presentation.rs:885-894
bool presentation_scale_origin(const struct plan *plan, const struct nodes_row *node, struct bindings_row b) {
    if (!bindings_row_is_style(b, GENERATED_STYLE_ID_TRANSFORM_ORIGIN))
        return false;
    if (!bytecode_direct(plan_code_at(plan, b.expr), OPCODE_STR).some)
        return false;
    if (presentation_may_have_gesture(plan, node))
        return false;
    EACH (other, sites_node_bindings(plan, node)) {
        if (paint_rotates(*other) || bindings_row_is_style(*other, GENERATED_STYLE_ID_LAYOUT_TRANSITION)
            || (other->kind == BINDING_KIND_STYLE && paint_translate_kind(other->id).some))
            return false;
    }
    return true;
}

// presentation.rs:902-904
bool presentation_may_have_gesture(const struct plan *plan, const struct nodes_row *node) {
    struct dataset_key_option owner = presentation_gesture_owner(plan, node);
    return !(owner.some && owner.value == DATASET_KEY_ABSENT);
}

// presentation.rs:942-944
struct dataset_key_option presentation_gesture_owner(const struct plan *plan, const struct nodes_row *node) {
    return presentation_dataset_key(plan, node, GESTURE, (struct slice_option){});
}

// presentation.rs:967-989
struct dataset_key_option presentation_dataset_key(const struct plan *plan,
                                                          const struct nodes_row *node, struct slice key,
                                                          struct slice_option expected) {
    struct bindings_row *dataset = nullptr;
    EACH (b, sites_node_bindings(plan, node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_DATASET))
            continue;
        if (dataset)
            return (struct dataset_key_option){};
        dataset = b;
    }
    if (!dataset)
        return (struct dataset_key_option){true, DATASET_KEY_ABSENT};
    struct slice_option json = native_tables_literal_string(plan, dataset->expr);
    if (json.some) {
        struct slice_option value = native_props_string_property(json.value, key);
        bool present = value.some && (!expected.some || slice_equal(value.value, expected.value));
        return (struct dataset_key_option){true, present ? DATASET_KEY_PRESENT : DATASET_KEY_ABSENT};
    }
    return presentation_dataset_expression(plan, node->arm, dataset->expr, key, expected);
}

// presentation.rs:991-996
bool presentation_uses_native_panes(struct slice dataset) {
    struct slice_option layout = native_props_string_property(dataset, TEXT("pane-layout"));
    return !layout.some
           || slice_in(layout.value, "automatic", "split", "horizontal", "vertical", "vertical-fit",
                       "overlay");
}

// presentation.rs:998-1000
struct slice_option presentation_gesture_spec(struct slice dataset) {
    return native_props_string_property(dataset, GESTURE);
}

// presentation.rs:1003-1005
bool presentation_pan_off(struct slice dataset) {
    struct slice_option pan = native_props_string_property(dataset, TEXT("exact-pan"));
    return pan.some && slice_is(pan.value, "none");
}

// presentation.rs:1027-1032
// What follows each `option=` in `text`, a gesture or a piece of one.
static struct slice_list presentation_option_values(struct slice text, struct slice option) {
    struct slice_list parts = slice_split(text, option);
    struct slice_list values = {};
    for (uint32_t i = 1; i < parts.count; i++) {
        struct slice rest = slice_trim_start(parts.at[i]);
        if (rest.length && rest.at[0] == '=')
            PUSH(&values, slice_trim_start(slice_from(rest, 1)));
    }
    return values;
}

// presentation.rs:1035-1037
bool presentation_cancels_presses(struct slice text) {
    return presentation_option_values(text, TEXT("cancel-press")).count > 0;
}

// presentation.rs:1040-1042
bool presentation_swipe_haptic(struct slice text) {
    return presentation_option_values(text, TEXT("haptic")).count > 0;
}

#if !EXACT_CORE_PRODUCT
// presentation.rs:1046-1056
bool presentation_swipe_cue(struct slice text) {
    EACH (value, presentation_option_values(text, TEXT("haptic"))) {
        if (!slice_starts(*value, TEXT("none")))
            return true;
        // A piece can end here. What follows it can only end the word.
        struct slice rest = slice_trim_start(slice_from(*value, 4));
        if (rest.length && rest.at[0] != ',' && rest.at[0] != ')')
            return true;
    }
    return false;
}

// presentation.rs:1060-1068
// The code of a computed dataset after its gesture key.
static struct bytecode_instruction_list presentation_gesture_code(const struct plan *p,
                                                                  struct bindings_row b) {
    struct bytecode_instruction_list out = {};
    bool found = false;
    EACH (r, bytecode_instructions_of(plan_read_code_at(p, b.expr).first)) {
        if (!r->ok)
            continue;
        if (!found) {
            found = r->value.op == OPCODE_STR
                    && slice_equal(plan_str(p, (struct str_id){(uint32_t)r->value.args.at[0]}), GESTURE);
            continue;
        }
        PUSH(&out, r->value);
    }
    return out;
}

// presentation.rs:1073-1079
// The gesture in a computed dataset. One string, before the next key or the end of the record, is
// the whole gesture.
static struct slice_option presentation_whole_gesture(const struct plan *p, struct bindings_row b) {
    struct bytecode_instruction_list code = presentation_gesture_code(p, b);
    if (!code.count || code.at[0].op != OPCODE_STR)
        return (struct slice_option){};
    if (code.count < 2 || (code.at[1].op != OPCODE_STR && code.at[1].op != OPCODE_NATIVE_PROPS))
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(p, (struct str_id){(uint32_t)code.at[0].args.at[0]})};
}

// presentation.rs:1084-1109
bool presentation_may_drag_along(const struct plan *p, const struct nodes_row *node, bool x) {
    struct slice_option spec = {};
    EACH (b, sites_node_bindings(p, node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_DATASET))
            continue;
        struct slice_option json = native_tables_literal_string(p, b->expr);
        spec = json.some ? presentation_gesture_spec(json.value) : presentation_whole_gesture(p, *b);
        if (spec.some)
            break;
    }
    if (!presentation_may_have_gesture(p, node))
        return false;
    if (!spec.some)
        return true;
    struct gesture_dsl dsl = {};
    struct gesture_error error = {};
    if (!dsl_parse_gesture_dsl(spec.value, &dsl, &error))
        return true;
    EACH (clause, dsl.clauses) {
        if (clause->kind != GESTURE_CLAUSE_PROGRAM)
            continue;
        if (clause->program.kind == GESTURE_PROGRAM_TRANSFORM_PAIR)
            return true;
        struct single_program program = clause->program.single;
        if (program.property != PROPERTY_PROPERTY_TRANSLATE)
            continue;
        switch (program.channel) {
        case INPUT_CHANNEL_PAN_X:
            if (x)
                return true;
            break;
        case INPUT_CHANNEL_PAN_Y:
            if (!x)
                return true;
            break;
        default:
            return true;
        }
    }
    return false;
}
#endif

// Whether the gesture of binding `id` has the option. `reads` is set when the gesture is read from
// code rather than from text.
static bool presentation_site_held(const struct plan *p, bool (*has)(struct slice), uint32_t id,
                                   bool *reads) {
    struct bindings_row b = plan_binding(p, id);
    if (!bindings_row_is_prop(b, GENERATED_PROP_ID_DATASET))
        return false;
    struct slice_option json = native_tables_literal_string(p, b.expr);
    if (json.some) {
        struct slice_option spec = presentation_gesture_spec(json.value);
        return spec.some && has(spec.value);
    }
    struct slice_option whole = presentation_whole_gesture(p, b);
    if (whole.some)
        return has(whole.value);
    *reads = true;
    EACH (i, presentation_gesture_code(p, b)) {
        if (i->op == OPCODE_STR && has(plan_str(p, (struct str_id){(uint32_t)i->args.at[0]})))
            return true;
    }
    return false;
}

#if !EXACT_CORE_PRODUCT
// presentation.rs:1114-1152
void presentation_gesture_option_sites(const struct plan *p, bool (*has)(struct slice),
                                       void (*report)(void *context, struct admission_site_option),
                                       void *context) {
    bool any_string = false;
    EACH (s, p->strings) {
        if (has(*s)) {
            any_string = true;
            break;
        }
    }
    if (!any_string)
        return;
    bool named = false, reads = false;
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *node = &p->nodes.at[i];
        if (!presentation_may_have_gesture(p, node))
            continue;
        struct u32_list ids = bindings_range_iter(node->bindings);
        bool held = false;
        uint32_t held_id = 0;
        for (uint32_t j = 0; j < ids.count && !held; j++) {
            held_id = ids.at[j];
            held = presentation_site_held(p, has, held_id, &reads);
        }
        if (held) {
            named = true;
            report(context, (struct admission_site_option){
                                true, {.kind = ADMISSION_SITE_NODE_BINDING, .node_binding = {i, held_id}}});
        }
    }
    if (reads && !named)
        report(context, (struct admission_site_option){});
}
#endif

// presentation.rs:1160-1163
bool presentation_markdown_links(struct slice dataset) {
    struct slice_option value = native_props_string_property(dataset, MARKDOWN_LINKS);
    return value.some && slice_is(value.value, "true");
}

// A value on the stack of a dataset expression: a literal text, a value known to be present, or one
// that may be absent.
enum presentation_input_kind : uint8_t {
    PRESENTATION_INPUT_LITERAL,
    PRESENTATION_INPUT_PRESENT,
    PRESENTATION_INPUT_OPTIONAL,
};
struct presentation_input {
    enum presentation_input_kind kind;
    uint32_t literal;
};
LIST(presentation_input_list, struct presentation_input);
MAP(presentation_joins, size_t, struct presentation_input_list, size_order);

static bool presentation_input_same(struct presentation_input a, struct presentation_input b) {
    return a.kind == b.kind && (a.kind != PRESENTATION_INPUT_LITERAL || a.literal == b.literal);
}

// Two stacks that meet at a join: a value that differs becomes optional, or present when neither
// is optional. Stacks of another height cannot meet.
static bool presentation_merge(struct presentation_input_list *stack, struct presentation_input_list other) {
    if (stack->count != other.count)
        return false;
    for (uint32_t i = 0; i < stack->count; i++) {
        struct presentation_input *a = &stack->at[i];
        struct presentation_input b = other.at[i];
        if (presentation_input_same(*a, b))
            continue;
        bool optional = a->kind == PRESENTATION_INPUT_OPTIONAL || b.kind == PRESENTATION_INPUT_OPTIONAL;
        *a = (struct presentation_input){optional ? PRESENTATION_INPUT_OPTIONAL : PRESENTATION_INPUT_PRESENT};
    }
    return true;
}

// presentation.rs:1167-1297
// Dataset keys are unconditional literals. A branch may compute a value,
// but a key written on just one path cannot establish its presence.
static struct dataset_key_option presentation_dataset_expression(const struct plan *plan,
                                                                 struct u32_option arm, struct plan_code code,
                                                                 struct slice key,
                                                                 struct slice_option expected) {
    // The arm only feeds the presence checks, which this program leaves off.
    (void)arm;
    struct presentation_input_list stack = {};
    struct presentation_joins joins = {};
    size_t callback_end = 0;
    bool falls_through = true;
    struct bytecode_instruction_bytecode_decode_error_result_list ops =
        bytecode_instructions_of(plan_code_at(plan, code));
    uint32_t next = 0;
    while (next < ops.count) {
        struct bytecode_instruction_bytecode_decode_error_result *item = &ops.at[next++];
        if (!item->ok)
            return (struct dataset_key_option){};
        struct bytecode_instruction op = item->value;
        if (op.pc < callback_end)
            continue;
        struct presentation_input_list incoming = {};
        if (presentation_joins_remove(&joins, op.pc, &incoming)) {
            if (falls_through) {
                if (!presentation_merge(&stack, incoming))
                    return (struct dataset_key_option){};
            } else {
                stack = incoming;
                falls_through = true;
            }
        } else if (!falls_through) {
            continue;
        }
        size_t id = (size_t)op.args.at[0];
        size_t pop;
        switch (op.op) {
        case OPCODE_NATIVE_PROPS: {
            if (joins.count || stack.count != 2 * id)
                return (struct dataset_key_option){};
            if (next >= ops.count || !ops.at[next].ok || ops.at[next].value.op != OPCODE_RETURN)
                return (struct dataset_key_option){};
            next++;
            if (next < ops.count)
                return (struct dataset_key_option){};
            enum dataset_key found = DATASET_KEY_ABSENT;
            for (uint32_t i = 0; i < stack.count; i += 2) {
                struct presentation_input name = stack.at[i];
                struct presentation_input value = stack.at[i + 1];
                if (name.kind != PRESENTATION_INPUT_LITERAL)
                    return (struct dataset_key_option){};
                if (!slice_equal(plan_str(plan, (struct str_id){name.literal}), key)
                    || found == DATASET_KEY_PRESENT)
                    continue;
                if (expected.some && value.kind == PRESENTATION_INPUT_LITERAL
                    && !slice_equal(plan_str(plan, (struct str_id){value.literal}), expected.value))
                    continue;
                found =
                    value.kind == PRESENTATION_INPUT_OPTIONAL ? DATASET_KEY_OPTIONAL : DATASET_KEY_PRESENT;
            }
            return (struct dataset_key_option){true, found};
        }
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_JUMP_IF_NONE: {
            if (op.op == OPCODE_JUMP_IF_FALSE) {
                if (!stack.count)
                    return (struct dataset_key_option){};
                stack.count--;
            }
            struct presentation_input_list *waiting = presentation_joins_get(joins, id);
            if (waiting) {
                if (!presentation_merge(waiting, stack))
                    return (struct dataset_key_option){};
            } else {
                presentation_joins_put(&joins, id, COPY(stack));
            }
            falls_through = op.op != OPCODE_JUMP;
            continue;
        }
        case OPCODE_MAP:
        case OPCODE_FILTER:
            callback_end = id;
            pop = 1;
            break;
        case OPCODE_DROP_LOCAL:
            continue;
        case OPCODE_POP:
        case OPCODE_BIND_LOCAL:
            if (!stack.count)
                return (struct dataset_key_option){};
            stack.count--;
            continue;
        case OPCODE_CALL: {
            struct stdlib_option fn = stdlib_from_wire((uint8_t)id);
            if (!fn.some)
                return (struct dataset_key_option){};
            pop = stdlib_arity(fn.value);
            break;
        }
        case OPCODE_LIST:
            pop = id;
            break;
        case OPCODE_RECORD:
            pop = plan_type(plan, (uint32_t)id)->fields.len;
            break;
        case OPCODE_CALL_FN:
            if (id >= plan->functions.count)
                return (struct dataset_key_option){};
            pop = plan->functions.at[id].arity;
            break;
        default: {
            struct size_option fixed = core_eval_fixed_inputs(op.op);
            if (!fixed.some)
                return (struct dataset_key_option){};
            pop = fixed.value;
            break;
        }
        }
        if (pop > stack.count)
            return (struct dataset_key_option){};
        stack.count -= pop;
        struct presentation_input value = {PRESENTATION_INPUT_OPTIONAL};
        if (op.op == OPCODE_STR && joins.count == 0)
            value = (struct presentation_input){PRESENTATION_INPUT_LITERAL, (uint32_t)id};
        else if (op.op == OPCODE_STR || op.op == OPCODE_BOOL || op.op == OPCODE_NUMBER || op.op == OPCODE_SOME
                 || op.op == OPCODE_CONCAT)
            value.kind = PRESENTATION_INPUT_PRESENT;
        PUSH(&stack, value);
    }
    return (struct dataset_key_option){};
}
