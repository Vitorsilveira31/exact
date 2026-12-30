// apple/tool/src/selection/bars.rs
#include "ios-features.h"

static bool search_field(const struct plan *p, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
        return false;
    struct control_kind_option kind = control_kind_from_parts(
        GENERATED_NODE_TYPE_TEXT_INPUT, ios_literal(p, node, GENERATED_PROP_ID_TYPE),
        ios_literal(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE),
        ios_has_prop(p, node, GENERATED_PROP_ID_VALUE) || ios_has_prop(p, node, GENERATED_PROP_ID_START));
    if (kind.some && kind.value == CONTROL_KIND_COLOR)
        return false;
    EACH (b, sites_node_bindings(p, node)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_TYPE))
            continue;
        struct slice_option value = native_tables_literal_string(p, b->expr);
        if (!value.some || slice_is(value.value, "search"))
            return true;
    }
    return false;
}

static bool names_toolbar(const struct plan *p, struct plan_code code) {
    EACH (step, bytecode_instructions_of(plan_code_at(p, code))) {
        if (!step->ok)
            return true;
        struct bytecode_instruction ins = step->value;
        if (ins.op == OPCODE_STR) {
            struct slice word = plan_str(p, (struct str_id){(uint32_t)ins.args.at[0]});
            EACH (role, slice_split_ascii_whitespace(word))
                if (slice_equal_ignore_case(*role, TEXT("toolbar")))
                    return true;
        } else if (ins.op != OPCODE_NUMBER && ins.op != OPCODE_BOOL && ins.op != OPCODE_RETURN)
            return true;
    }
    return false;
}

static bool excludes_bottom(void *, struct plan_value value) {
    struct slice_option word = plan_value_as_str(&value);
    return word.some && !slice_is(word.value, "bottom");
}

static bool may_return_bottom(const struct plan *p, struct bindings_row b) {
    bool possible = true;
    struct size_set incoming = {};
    EACH (step, bytecode_instructions_of(plan_code_at(p, b.expr))) {
        if (!step->ok)
            return true;
        struct bytecode_instruction ins = step->value;
        possible |= size_set_remove(&incoming, ins.pc);
        if (ins.op == OPCODE_JUMP_IF_FALSE || ins.op == OPCODE_JUMP_IF_NONE || (ins.op == OPCODE_JUMP && possible))
            size_set_add(&incoming, ins.args.at[0]);
        if (ins.op == OPCODE_STR)
            possible = slice_is(plan_str(p, (struct str_id){(uint32_t)ins.args.at[0]}), "bottom");
        else if (ins.op != OPCODE_DROP_LOCAL && ins.op != OPCODE_RETURN)
            possible = true;
    }
    return possible && !code_binding_closed_values_with(UINT32_MAX, p, b, true, excludes_bottom, nullptr);
}

static bool toolbar(const struct plan *p, const struct nodes_row *node) {
    EACH_BACK (b, sites_node_bindings(p, node)) {
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_APPEARANCE)) {
            struct slice_option value = native_tables_literal_string(p, b->expr);
            if (value.some && slice_is(value.value, "none"))
                return false;
            break;
        }
    }
    struct bindings_row_option role = ios_last_prop(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    struct bindings_row_option place = ios_last_prop(p, node, GENERATED_PROP_ID_TOOLBAR_PLACEMENT);
    return role.some && place.some && names_toolbar(p, role.value.expr) && may_return_bottom(p, place.value);
}

static bool direct(void *, uint32_t, uint32_t, bool) {
    return true;
}

static bool search_in(const struct plan *p, bool bottom) {
    if (!p->router.some)
        return false;
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(p, &cache);
    EACH (node, p->nodes) {
        if (!search_field(p, node))
            continue;
        struct u32_list ancestors = bottom
            ? mounts_mounts_ancestors_until(UINT32_MAX, &mounts, node->parent, node->arm,
                                            nullptr, nullptr, direct, nullptr)
            : mounts_mounts_ancestors(&mounts, node);
        EACH (id, ancestors) {
            const struct nodes_row *parent = &p->nodes.at[*id];
            if (bottom) {
                if (toolbar(p, parent))
                    return true;
                continue;
            }
            EACH (b, sites_node_bindings(p, parent)) {
                if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_SEMANTIC_TAG))
                    continue;
                struct slice_option tag = native_tables_literal_string(p, b->expr);
                if (tag.some && slice_is(tag.value, "header"))
                    return true;
            }
        }
    }
    return false;
}

bool ios_header_search(const struct plan *plan) {
    return search_in(plan, false);
}

bool ios_uikit_search(const struct plan *plan) {
    return ios_header_search(plan) || search_in(plan, true);
}
