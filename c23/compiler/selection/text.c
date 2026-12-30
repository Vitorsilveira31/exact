// engine/core-link/src/bin/exact-core-link.rs and paint_values.rs
#include "queries.h"
#include "active.h"

bool select_access_actions(const struct plan *plan) {
    return core_plan_access_actions(plan);
}

static void set_role(void *context, struct slice roles) {
    bool *set = context;
    EACH (role, slice_split_ascii_whitespace(roles))
        *set |= slice_in(*role, "listbox", "tree", "grid", "treegrid");
}

bool select_access_sets(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (binding->kind != BINDING_KIND_PROP)
            continue;
        struct generated_prop_id_option prop = generated_prop_id_from_wire(binding->id);
        if (!prop.some)
            continue;
        if (generated_prop_id_widget_aria(prop.value))
            return true;
        if (prop.value == GENERATED_PROP_ID_ACCESSIBILITY_ROLE) {
            bool set = false;
            if (!code_closed_words(plan, *binding, set_role, &set) || set)
                return true;
        }
    }
    return false;
}

bool select_atom_faces(const struct plan *plan) {
    return core_plan_atom_faces(plan);
}

bool select_atom_press(const struct plan *plan) {
    return core_plan_atom_press(plan);
}

bool select_hit_slop(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        struct generated_style_id_option style = bindings_row_style_id(*binding);
        if (style.some && presentation_slop_edge(style.value).some)
            return true;
    }
    return false;
}

bool select_hover_look(const struct plan *plan) {
    return core_plan_hover_looks(plan);
}

bool select_markdown(const struct plan *plan) {
    return native_tables_node_has(plan, GENERATED_NODE_TYPE_TEXT, GENERATED_PROP_ID_MARKUP);
}

// A press samples the pointer if its action reads or forwards the final event parameter.
static bool reads_pointer(void *context, uint32_t id) {
    const struct plan *plan = context;
    const struct actions_row *action = plan_action(plan, id);
    uint32_t event = action->params.len - 1;
    EACH (step, bytecode_instructions_of(plan_code_at(plan, action->body)))
        if (step->ok && step->value.op == OPCODE_LOAD_PARAM && (uint32_t)step->value.args.at[0] == event)
            return true;
    return false;
}

bool select_press_detail(const struct plan *plan) {
    struct handlers_row_ref_list presses = {};
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_PRESS)
            PUSH(&presses, handler);
    return presses.count && plan_takes_record(plan, presses, 0, reads_pointer, (void *)plan);
}

static bool press_active(const struct plan *plan, struct bindings_row binding) {
    struct generated_style_id_option style = bindings_row_style_id(binding);
    if (!style.some)
        return false;
    enum generated_style_id id = style.value;
    if (id != GENERATED_STYLE_ID_PRESS_OPACITY && id != GENERATED_STYLE_ID_PRESS_OPACITY_TO
        && id != GENERATED_STYLE_ID_PRESS_SCALE && id != GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR)
        return false;
    if (paint_values_literal_none(plan, binding))
        return false;
    struct plan_value_option value = computed_literal_value(plan, binding);
    if (!value.some)
        return true;
    struct slice_option raw = plan_value_as_str(&value.value);
    if (id == GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR)
        return !raw.some || active_text(raw.value);
    struct f64_option number = plan_value_as_number(&value.value);
    if (!number.some) {
        if (!raw.some)
            return true;
        number = theme_fixed_number(plan, raw.value);
        if (!number.some && !slice_f64(slice_trim(raw.value), &number.value))
            return active_text(raw.value);
    }
    float v = (float)number.value;
    if (id == GENERATED_STYLE_ID_PRESS_OPACITY)
        return motion_press_opacity_active(v);
    if (id == GENERATED_STYLE_ID_PRESS_SCALE)
        return motion_press_scale_active(v);
    return isfinite(v);
}

bool select_press_feedback(const struct plan *plan) {
    EACH (binding, plan->bindings)
        if (press_active(plan, *binding))
            return true;
    return sites_pressed_rows(plan).count != 0;
}

bool select_text_box(const struct plan *plan) {
    EACH (binding, plan->bindings)
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_TEXT_BOX_TRIM))
            return true;
    return false;
}

bool select_text_groups(const struct plan *plan) {
    return style_selection_uses_selection_group(plan, false);
}

bool select_text_language(const struct plan *plan) {
    return core_plan_binds_property(plan, GENERATED_PROP_ID_LANG);
}

bool select_text_selection(const struct plan *plan) {
    return style_selection_uses_text_selection(plan);
}
