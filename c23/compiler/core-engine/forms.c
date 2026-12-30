// engine/core-engine/src/forms.rs
#include "core-engine.h"

// The node's properties, read when the control's arguments ask for them.
struct control_value_source {
    struct state_session *session;
    struct slot_id id;
};

static struct properties_properties_option control_value_properties(void *context) {
    const struct control_value_source *source = context;
    struct reader_projection reader = state_session_reader(source->session);
    struct text_node_option row = reader_projection_get(&reader, source->id);
    if (!row.some)
        return (struct properties_properties_option){};
    return (struct properties_properties_option){true, row.value.properties};
}

#if EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS
// forms.rs:7-17
struct plan_value_plan_value_pair_option core_engine_core_engine_control_value(
    struct core_engine_core_engine *self, struct slot_id id, struct slice value) {
    if (!self->session.some)
        return (struct plan_value_plan_value_pair_option){};
    struct state_session *session = &self->session.value;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    struct scene_kind_option node_kind = {};
    if (site.some)
        node_kind = (struct scene_kind_option){true, site.value.first};
    struct control_value_source source = {session, id};
    return controls_control_args(node_kind, value, control_value_properties, &source);
}

// forms.rs:526-566
struct form_state_option form_state_read(enum scene_kind kind,
                                         const struct properties_properties *properties) {
    switch (kind) {
    case SCENE_KIND_CHECKBOX:
    case SCENE_KIND_SWITCH: {
        struct set *set = properties_properties_carried(properties);
        const struct columns_value *checked = set ? set->get(set->self, GENERATED_PROP_ID_CHECKED) : nullptr;
        bool is_checked = checked && checked->kind == COLUMNS_VALUE_BOOL && checked->bool_;
        bool mixed = false;
        if (kind == SCENE_KIND_CHECKBOX && set) {
            const struct columns_value *state = set->get(set->self, GENERATED_PROP_ID_ACCESSIBILITY_CHECKED);
            mixed = state && state->kind == COLUMNS_VALUE_STR && slice_is(state->str.value, "mixed");
        }
        struct form_state toggle = {.kind = FORM_STATE_TOGGLE, .toggle = {is_checked, mixed}};
        return (struct form_state_option){true, toggle};
    }
    case SCENE_KIND_RANGE:
    case SCENE_KIND_STEPPER: {
        struct f64_f64_f64_option_triple bounds = ranges_range_bounds_from_props(properties);
        struct slice_option text = {};
        struct core_fault error = {};
        if (!properties_properties_owned(properties, STRING_PROPERTY_VALUE, &text, &error))
            text = (struct slice_option){};
        double shown = ranges_shown_range_value(bounds.first, bounds.second, bounds.third,
                                                text.some ? text.value : (struct slice){});
        struct form_state range = {
            .kind = FORM_STATE_RANGE,
            .range = {.value = shown, .min = bounds.first, .max = bounds.second, .step = bounds.third},
        };
        return (struct form_state_option){true, range};
    }
    default:
        return (struct form_state_option){};
    }
}
#endif
