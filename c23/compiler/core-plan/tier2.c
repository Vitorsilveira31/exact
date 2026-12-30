// engine/core-plan/src/tier2.rs
#include "core-plan.h"

static bool tier2_is_inline_box_edge_style(uint16_t id);
static bool tier2_pushes_str(const struct plan *plan, struct plan_code code, struct slice target);

// tier2.rs:20-28
static bool tier2_is_inline_box_edge_style(uint16_t id) {
    struct support_lower_option rule = support_binding(BINDING_KIND_STYLE, id);
    if (!rule.some)
        return false;
    struct style_prop_id_option p = support_lower_style(rule.value);
    if (!p.some)
        return false;
    return style_prop_id_padding_side(p.value).some || style_prop_id_margin_side(p.value).some
           || style_prop_id_border_width_side(p.value).some;
}

// tier2.rs:30-38
static bool tier2_pushes_str(const struct plan *plan, struct plan_code code, struct slice target) {
    struct bytecode_instruction_bytecode_decode_error_result_list ops =
        bytecode_instructions_of(plan_code_at(plan, code));
    EACH (entry, ops) {
        if (!entry->ok)
            continue;
        const struct bytecode_instruction *ins = &entry->value;
        struct generated_operand_list operands = opcode_operands(ins->op);
        for (uint32_t k = 0; k < operands.count && k < 3; k++)
            if (operands.at[k].kind == GENERATED_OPERAND_STR
                && slice_equal(plan_str(plan, (struct str_id){(uint32_t)ins->args.at[k]}), target))
                return true;
    }
    return false;
}

// tier2.rs:41-63
struct generated_style_id_slice_pair_list tier2_promotions(const struct plan *p,
                                                           const struct nodes_row *node) {
    struct generated_style_id_slice_pair_list out = {};
    bool input = node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT;
    struct generated_style_id_bindings_row_pair_list styles = sites_styles(p, node);
    bool is_inline = false;
    EACH (s, styles) {
        if (s->first == GENERATED_STYLE_ID_DISPLAY && tier2_pushes_str(p, s->second.expr, TEXT("inline"))) {
            is_inline = true;
            break;
        }
    }
    EACH (s, styles) {
        enum generated_style_id id = s->first;
        struct bindings_row b = s->second;
        struct slice_option text = bindings_row_direct_text(b, p);
        struct slice reason;
        if (id == GENERATED_STYLE_ID_OVERFLOW_WRAP && !input && text.some && slice_is(text.value, "anywhere"))
            reason = TEXT("CSS overflow-wrap: anywhere (min-content and line breaks)");
        else if (id == GENERATED_STYLE_ID_TEXT_WRAP_STYLE && !(text.some && slice_is(text.value, "auto")))
            reason = TEXT("CSS text-wrap: balance");
        else if (id == GENERATED_STYLE_ID_WRAP_FLOW)
            reason = TEXT("CSS exclusions wrap-flow");
        else if (id == GENERATED_STYLE_ID_SHAPE_OUTSIDE)
            reason = TEXT("CSS shapes shape-outside");
        else if (id == GENERATED_STYLE_ID_SHAPE_MARGIN)
            reason = TEXT("CSS shapes shape-margin");
        else if (id == GENERATED_STYLE_ID_TEXT_ALIGN && tier2_pushes_str(p, b.expr, TEXT("justify")))
            reason = TEXT("CSS text-align: justify");
        else if (is_inline && tier2_is_inline_box_edge_style(b.id))
            reason = TEXT("non-atomic inline box edges");
        else
            continue;
        struct generated_style_id_slice_pair pair = {id, reason};
        PUSH(&out, pair);
    }
    return out;
}

// tier2.rs:85-89
bool tier2_needs_tier2_text(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (tier2_promotions(plan, node).count)
            return true;
    return false;
}
