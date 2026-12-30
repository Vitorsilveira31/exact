// engine/core-plan/src/state/turns.rs
#include "../core-plan.h"

// The turn of a split: the column styles of the split panes, with the plan and the geometry they read.
struct split_turn {
    const struct plan *plan;
    struct state_state *state;
    struct viewport_geometry geom;
};

static bool split_turn_apply(void *context, struct core_turn *turn, struct core_fault *error) {
    struct split_turn *t = context;
    return splits_apply_column_styles(t->plan, t->state, nullptr, turn, t->geom, error);
}

static bool no_change(void *context, struct core_turn *turn, struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)error;
    return true;
}

// The caller's change, then the font viewport of the sample.
struct sample_change {
    bool (*change)(void *context, struct core_turn *, struct core_fault *error);
    void *context;
    struct f32_x2 points;
};

static bool sample_change_apply(void *context, struct core_turn *turn, struct core_fault *error) {
    struct sample_change *c = context;
    return c->change(c->context, turn, error) && core_turn_set_font_viewport(turn, c->points, error);
}

// `|sample| Sample { points, ..sample }`, with `points` the context.
static struct core_data_viewport_sample sample_with_points(void *context,
                                                           struct core_data_viewport_sample sample) {
    sample.points = *(const struct f32_x2 *)context;
    return sample;
}

// The sample and the layout environment of `resize_env_sample`.
struct env_change {
    struct core_data_viewport_sample sample;
    struct env_layout_env_option env;
};

static struct core_data_viewport_sample env_sample(void *context, struct core_data_viewport_sample sample) {
    (void)sample;
    return ((const struct env_change *)context)->sample;
}

static bool env_change_apply(void *context, struct core_turn *turn, struct core_fault *error) {
    const struct env_change *c = context;
    if (c->env.some)
        return core_turn_set_layout_env(turn, c->env.value, error);
    return core_turn_set_font_viewport(turn, c->sample.points, error);
}

static struct slot_id_option none_slot(void) {
    return (struct slot_id_option){};
}

#if CORE_PLAN_LOCALIZED
// turns.rs:21-45
struct u32_slice_pair_option_host_facts_option_pair state_state_stage_host_facts(
    struct state_state *self, const struct plan *plan, struct host_facts_option facts,
    const struct device *pending) {
    struct u32_slice_pair_option locale = {};
    if (plan->locale.some) {
        const struct device *device = pending ? pending : self->locale;
        if (device)
            locale = (struct u32_slice_pair_option){
                true, {plan->locale.value, plan_str(plan, device_table(device))}};
    }
    struct host_facts_option previous = {};
    struct book *data = self->data;
    if (data) {
        bool ready = true;
        if (locale.some) {
            ready = data->host_facts(data->self) != nullptr;
            if (ready) {
                if (!facts.some)
                    facts = (struct host_facts_option){true, host_facts_default()};
                facts.value.resolved_locale = locale.value.second;
            }
        }
        if (ready && facts.some)
            previous = data->replace_host_facts(data->self, facts.value);
    }
    return (struct u32_slice_pair_option_host_facts_option_pair){locale, previous};
}
#else
// turns.rs:21-45
// Without a locale table only the host facts are replaced.
struct u32_slice_pair_option_host_facts_option_pair state_state_stage_host_facts_true(
    struct state_state *self, [[maybe_unused]] const struct plan *plan, struct host_facts_option facts) {
    struct host_facts_option previous = {};
    struct book *data = self->data;
    if (data && facts.some)
        previous = data->replace_host_facts(data->self, facts.value);
    return (struct u32_slice_pair_option_host_facts_option_pair){{}, previous};
}
#endif

// turns.rs:48-53
struct action_intents turns_refresh_rows(struct size_list rows) {
    struct action_intents intents = {};
    EACH (row, rows)
        size_demand_map_put(&intents.demands, *row, DEMAND_REFRESH);
    return intents;
}

// turns.rs:58-58
struct pending_step state_session_take_layout_retirement(struct state_session *self) {
    return core_session_take_layout_retirement(&self->core);
}

// turns.rs:62-62
void state_session_set_native_button_sizing(struct state_session *self, bool enabled) {
    core_session_set_native_button_sizing(&self->core, enabled);
}

#if EXACT_BUTTON_METRICS
// turns.rs:67-70
bool state_session_replace_button_metrics(struct state_session *self, struct button_metrics *next,
                                          struct core_verdict *error) {
    return core_session_replace_button_metrics(&self->core, next, error);
}
#endif

// turns.rs:79-79
struct reader_projection state_session_reader(struct state_session *self) {
    return core_session_reader(&self->core);
}

// turns.rs:84-84
void state_session_release_records(struct state_session *self) {
    core_session_release_records(&self->core);
}

// turns.rs:87-89
const struct core_session *state_session_core(struct state_session *self) {
    return &self->core;
}

// turns.rs:105-146
struct slot_id_option state_session_height_owner(struct state_session *self, struct slot_id handle) {
    struct reader_projection reader = state_session_reader(self);
    struct text_node_option found = reader_projection_get(&reader, handle);
    if (!found.some)
        return none_slot();
    struct text_node row = found.value;
    struct set *columns = properties_properties_carried(&row.properties);
    if (!columns)
        return none_slot();
    const struct columns_value *name = columns->get(columns->self, GENERATED_PROP_ID_HEIGHT_DRAG_FOR);
    if (!name || name->kind != COLUMNS_VALUE_STR || name->str.value.length == 0)
        return none_slot();
    struct slot_id_option owner = {};
    for (;;) {
        if (!row.layout.some)
            return none_slot();
        struct layout_output layout = row.layout.value;
        struct bool_option disabled = properties_properties_flag(&row.properties, GENERATED_PROP_ID_DISABLED);
        if (layout.display == VALUE_DISPLAY_NONE || (disabled.some && disabled.value))
            return none_slot();
        if (!slot_id_equal(row.id, handle)
            && properties_properties_string_eq(&row.properties, STRING_PROPERTY_ID, name->str.value)) {
            if (owner.some)
                return none_slot();
            owner = (struct slot_id_option){true, row.id};
        }
        if (!layout.parent.some)
            break;
        found = reader_projection_get(&reader, layout.parent.value);
        if (!found.some)
            return none_slot();
        row = found.value;
    }
    if (!owner.some)
        return none_slot();
    const struct computed_style *style = core_session_computed_style(&self->core, owner.value);
    if (!style)
        return none_slot();
    float points;
    if (style->height.kind == VALUE_STYLE_VALUE_LENGTH)
        points = (float)style->height.length / 64.0f;
    else if (style->height.kind == VALUE_STYLE_VALUE_POINTS)
        points = bits_float(style->height.points);
    else
        return none_slot();
    bool accepted = style->border_box && isfinite(points) && points >= 0.0f;
    return accepted ? owner : none_slot();
}

// turns.rs:153-179
bool state_session_set_split_width(struct state_session *self, size_t index, uint32_t width, bool *out,
                                   struct core_verdict *error) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state) {
        *out = false;
        return true;
    }
    struct core_route_routes *routes = state_state_routes_mut(state);
    if (!routes) {
        *out = false;
        return true;
    }
    struct split_spec_list splits = core_route_routes_splits(routes);
    if (index >= splits.count) {
        *out = false;
        return true;
    }
    uint32_t old = splits.at[index].width;
    if (width == old) {
        *out = false;
        return true;
    }
    core_route_routes_choose_width(routes, index, width);
    struct pane_style_state snapshot = pane_style_state_clone(&state->split_saved_styles);
    struct viewport_geometry geom =
        state->split_geometry.some ? state->split_geometry.value : viewport_geometry_default();
    struct split_turn turn = {self->plan, state, geom};
    if (!core_session_turn_unit(&self->core, split_turn_apply, &turn, error)) {
        state->split_saved_styles = snapshot;
        core_route_routes_choose_width(state_state_routes_mut(state), index, old);
        return false;
    }
    *out = true;
    return true;
}

// turns.rs:186-240
bool state_session_set_modal_container_bounds(struct state_session *self, uint32_t modal_group,
                                              struct f32_f32_pair_option bounds, bool *out,
                                              struct core_verdict *error) {
    if (modal_group == 0 || !self->plan->router.some) {
        *out = false;
        return true;
    }
    struct i32_i32_pair_option next = {};
    if (bounds.some) {
        struct constraints_option c = constraints_from_points(bounds.value.first, bounds.value.second);
        if (!c.some || c.value.width <= 0 || c.value.height <= 0) {
            *error = (struct core_verdict){
                .kind = CORE_VERDICT_REFUSED,
                .refused = {.kind = REFUSAL_CAUSE_FAULT, .fault = {.kind = CORE_FAULT_INVALID_PLAN}}};
            return false;
        }
        next = (struct i32_i32_pair_option){true, {c.value.width, c.value.height}};
    }
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state) {
        *out = false;
        return true;
    }
    struct i32_i32_pair_option prev = {};
    struct i32_i32_pair *entry =
        u32_i32_i32_pair_map_get(state->split_saved_styles.modal_bounds, modal_group);
    if (entry)
        prev = (struct i32_i32_pair_option){true, *entry};
    if (i32_i32_pair_option_equal(prev, next)) {
        *out = false;
        return true;
    }
    struct pane_style_state snapshot = pane_style_state_clone(&state->split_saved_styles);
    if (next.some)
        u32_i32_i32_pair_map_put(&state->split_saved_styles.modal_bounds, modal_group, next.value);
    else
        u32_i32_i32_pair_map_remove(&state->split_saved_styles.modal_bounds, modal_group, nullptr);
    struct viewport_geometry geom =
        state->split_geometry.some ? state->split_geometry.value : viewport_geometry_default();
    struct split_turn turn = {self->plan, state, geom};
    if (!core_session_turn_unit(&self->core, split_turn_apply, &turn, error)) {
        state->split_saved_styles = snapshot;
        return false;
    }
    *out = true;
    return true;
}

// turns.rs:259-267
bool state_session_resize_sample(struct state_session *self, struct slot_id_list roots,
                                 struct constraints space, struct body_font body, struct f32_x2 points,
                                 struct action_fault_u32_event_error_trap *error) {
    return state_session_resize_sample_using(self, roots, space, body, points, no_change, nullptr, error);
}

// turns.rs:269-307
bool state_session_resize_sample_using(struct state_session *self, struct slot_id_list roots,
                                       struct constraints space, struct body_font host, struct f32_x2 points,
                                       bool (*change)(void *context, struct core_turn *,
                                                      struct core_fault *error),
                                       void *context, struct action_fault_u32_event_error_trap *error) {
    int32_t cells = space.width / 64;
    uint32_t width = cells > 0 ? (uint32_t)cells : 0;
    struct viewport_geometry_option split = {};
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (state && state->split_geometry.some) {
        struct viewport_geometry prev = state->split_geometry.value;
        struct viewport_geometry next =
            prev.hinge.some
                ? viewport_geometry_with_separating_hinge(width, prev.dual_screen, true,
                                                          prev.hinge.value.x_px, prev.hinge.value.width_px)
                : viewport_geometry_new(width, prev.dual_screen);
        next.compact_split = prev.compact_split;
        split = (struct viewport_geometry_option){true, next};
    }
    struct sample_change sample = {change, context, points};
    return state_session_resize_with(self, roots, space, host, split, sample_with_points, &points,
                                     sample_change_apply, &sample, error);
}

// turns.rs:312-335
bool state_session_resize_env_sample(struct state_session *self, struct slot_id_list roots,
                                     struct constraints space, struct body_font host,
                                     struct core_data_viewport_sample viewport_sample,
                                     struct env_layout_env_option env,
                                     struct viewport_geometry_option split_geom,
                                     struct action_fault_u32_event_error_trap *error) {
    struct env_change change = {viewport_sample, env};
    return state_session_resize_with(self, roots, space, host, split_geom, env_sample, &change,
                                     env_change_apply, &change, error);
}
