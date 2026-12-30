// Form controls selected by exact-core-link.
#include "queries.h"

bool select_button_value(const struct plan *plan) {
    return core_plan_button_value(plan);
}

static bool reads_composing(void *context, uint32_t id) {
    const struct plan *plan = context;
    const struct actions_row *action = plan_action(plan, id);
    uint32_t event = action->params.len - 1;
    bool loaded = false;
    EACH (step, bytecode_instructions_of(plan_code_at(plan, action->body))) {
        if (!step->ok)
            continue;
        struct bytecode_instruction op = step->value;
        // InputEvent.isComposing is field 8. Forwarding the record also reads it.
        if (loaded && (op.op != OPCODE_FIELD || (uint32_t)op.args.at[0] == 8))
            return true;
        loaded = op.op == OPCODE_LOAD_PARAM && (uint32_t)op.args.at[0] == event;
    }
    return loaded;
}

bool select_composition(const struct plan *plan) {
    struct handlers_row_ref_list input = {};
    EACH (handler, plan->handlers) {
        if (handler->event == EVENT_KIND_COMPOSITIONSTART || handler->event == EVENT_KIND_COMPOSITIONEND)
            return true;
        if (handler->event == EVENT_KIND_INPUT)
            PUSH(&input, handler);
    }
    return input.count && plan_takes_record(plan, input, 1, reads_composing, (void *)plan);
}

static bool picker(const struct plan *plan, bool include_date) {
    EACH (node, plan->nodes) {
        struct layout_kind_option kind = sites_form_control(plan, node);
        if (kind.some && (kind.value == LAYOUT_KIND_TIME || kind.value == LAYOUT_KIND_DATE_TIME_LOCAL
                          || (include_date && kind.value == LAYOUT_KIND_DATE)))
            return true;
    }
    return false;
}

bool select_date_picker(const struct plan *plan) {
    return picker(plan, true);
}

static bool changes(const struct plan *plan, const struct nodes_row *node, enum binding_kind kind, uint16_t id) {
    for (uint32_t i = 0; i < node->bindings.len; ++i) {
        struct bindings_row binding = plan_binding(plan, node->bindings.start + i);
        if (binding.kind == kind && binding.id == id && !bindings_row_direct_text(binding, plan).some)
            return true;
    }
    return false;
}

bool select_disclosures(const struct plan *plan) {
    for (uint32_t i = 0; i < plan->nodes.count; ++i) {
        const struct nodes_row *opener = &plan->nodes.at[i];
        if (!opener->parent.some || !changes(plan, opener, BINDING_KIND_PROP, GENERATED_PROP_ID_ACCESSIBILITY_EXPANDED))
            continue;
        // Only the first sibling after the opener can be its disclosure content.
        for (uint32_t j = i + 1; j < plan->nodes.count; ++j) {
            const struct nodes_row *sibling = &plan->nodes.at[j];
            if (!sibling->parent.some || sibling->parent.value != opener->parent.value)
                continue;
            if (changes(plan, sibling, BINDING_KIND_STYLE, GENERATED_STYLE_ID_DISPLAY))
                return true;
            break;
        }
    }
    return false;
}

static bool field_command(void *, struct slice name, uint64_t count) {
    return slice_in(name, "focus", "blur", "selectText", "setRangeText", "format")
        || (count == 3 && slice_is(name, "setSelectionRange"));
}

bool select_field_commands(const struct plan *plan) {
    for (uint32_t i = 0; i < plan->types.count; ++i)
        if (plan_is_text_range(plan, i))
            return true;
    return queries_any_command(plan, field_command, nullptr);
}

bool select_field_decorations(const struct plan *plan) {
    return core_plan_field_decorations(plan);
}

bool select_field_sizing(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (sites_site_growing_textarea(plan, node))
            return true;
    return false;
}

static bool any_action(void *, uint32_t) {
    return true;
}

bool select_focus_pairs(const struct plan *plan) {
    struct handlers_row_ref_list focus = {};
    EACH (handler, plan->handlers) {
        enum event_kind event = handler->event;
        if (event == EVENT_KIND_FOCUS || event == EVENT_KIND_BLUR ||
            event == EVENT_KIND_FOCUSIN || event == EVENT_KIND_FOCUSOUT)
            PUSH(&focus, handler);
    }
    return focus.count && plan_takes_record(plan, focus, 0, any_action, nullptr);
}

static bool press_action(void *context, const struct nodes_row *node) {
    return code_has_press_action(context, node);
}

bool select_inline_controls(const struct plan *plan) {
    return runs_any_run(plan, press_action, (void *)plan);
}

bool select_keyboard_dismissal(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT)
            return core_plan_binds_property(plan, GENERATED_PROP_ID_KEYBOARD_DISMISS_MODE);
    return false;
}

bool select_live_options(const struct plan *plan) {
    return regions_select_mounts(plan).count != 0;
}

bool select_option_groups(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_VIEW)
            continue;
        struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
        if (tag.some && slice_is(tag.value, "optgroup"))
            return true;
    }
    return false;
}

bool select_option_lines(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_TEXT || !regions_option(plan, node))
            continue;
        EACH (binding, sites_node_bindings(plan, node))
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ROWS))
                return true;
    }
    return false;
}

bool select_own_spinbutton(const struct plan *plan) {
    return sites_own_spinbutton(plan);
}

bool select_progress(const struct plan *plan) {
    return predicates_plan_uses_android_progress(plan);
}

bool select_select(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_CONTROL)
            continue;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE))
                continue;
            struct slice_option type = bindings_row_direct_text(*binding, plan);
            if (type.some && slice_is(type.value, "select"))
                return true;
        }
    }
    return false;
}

bool select_sizing_titles(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_TEXT_RESERVATION);
}

bool select_slider(const struct plan *plan) {
    return sites_needs_slider(plan);
}

bool select_swipe_toggles(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (sites_handles(plan, node, EVENT_KIND_TOGGLE) && swipes_has_swipe(plan, node))
            return true;
    return false;
}

bool select_time_picker(const struct plan *plan) {
    return picker(plan, false);
}

bool select_toggles(const struct plan *plan) {
    return sites_needs_toggle(plan);
}

bool select_vertical_input(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (sites_vertical_input(plan, node))
            return true;
    return false;
}
