// engine/core-plan/src/state/turns.rs
#include "../core-plan.h"

static bool state_session_stage_live_times(struct state_session *self, const struct time_context *next,
                                           bool *out, struct action_fault_u32_event_error_trap *error);

// The change of a resize turn, then the body font and the constraints of its roots.
struct resize_edit {
    bool (*change)(void *context, struct core_turn *, struct core_fault *error);
    void *change_context;
    struct slot_id_list roots;
    struct body_font body;
    struct constraints space;
};

static bool resize_edit_turn(void *context, struct core_turn *turn, struct core_fault *error) {
    const struct resize_edit *edit = context;
    if (!edit->change(edit->change_context, turn, error))
        return false;
    if (!core_turn_set_body_font(turn, edit->roots, edit->body, error))
        return false;
    EACH (id, edit->roots) {
        if (!core_turn_constrain_root(turn, *id, edit->space, error))
            return false;
    }
    return true;
}

static bool resize_edit_settled(void *context, struct core_turn *turn, struct state_state *state,
                                struct core_fault *error) {
    (void)state;
    return resize_edit_turn(context, turn, error);
}

static bool resize_sampled_rows(void *context, const struct plan *plan, struct state_state *state,
                                struct action_intents *out, struct action_fault_u32_event_error_trap *error) {
    (void)context;
    (void)plan;
    (void)error;
    if (!state->data)
        UNREACHABLE("viewport source");
    *out = turns_refresh_rows(state->data->sampled_rows(state->data->self));
    return true;
}

// The edit, then the column styles of the split panes when the turn changes the split geometry.
struct resize_apply {
    struct resize_edit edit;
    const struct plan *plan;
    struct state_state *state;
    bool split;
    struct viewport_geometry geom;
};

static bool resize_apply_turn(void *context, struct core_turn *turn, struct core_fault *error) {
    struct resize_apply *apply = context;
    if (!resize_edit_turn(&apply->edit, turn, error))
        return false;
    if (apply->split && apply->state)
        return splits_apply_column_styles(apply->plan, apply->state, nullptr, turn, apply->geom, error);
    return true;
}

static struct action_fault_u32_event_error_trap resize_core(struct core_verdict verdict) {
    return (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                                                      .core = verdict};
}

static struct unit_action_fault_u32_event_error_trap_result resize_unit(
    bool ok, struct action_fault_u32_event_error_trap fault) {
    if (ok)
        return (struct unit_action_fault_u32_event_error_trap_result){.ok = true};
    return (struct unit_action_fault_u32_event_error_trap_result){.ok = false, .error = fault};
}

// turns.rs:337-420
bool state_session_resize_with(
    struct state_session *self, struct slot_id_list roots, struct constraints space, struct body_font host,
    struct viewport_geometry_option split_geom,
    struct core_data_viewport_sample (*next_sample)(void *context, struct core_data_viewport_sample),
    void *next_sample_context, bool (*change)(void *context, struct core_turn *, struct core_fault *error),
    void *change_context, struct action_fault_u32_event_error_trap *error) {
    struct body_font body;
    if (!mounted_state_effective(&self->state, host, &body, error))
        return false;
    struct resize_edit edit = {change, change_context, roots, body, space};
    // The split geometry that the turn sets, and the one it replaces, which a refusal restores.
    bool split = false;
    struct viewport_geometry geom = {};
    struct viewport_geometry_option prev_split = {};
    if (self->plan->router.some && split_geom.some) {
        struct state_state *state = mounted_state_as_mut(&self->state);
        if (state) {
            prev_split = state->split_geometry;
            state->split_geometry = split_geom;
            geom = split_geom.value;
            split = true;
        }
    }
    struct core_data_viewport_sample_option previous = {};
    struct state_state *sampled = mounted_state_as_mut(&self->state);
    if (sampled && sampled->data) {
        struct core_data_viewport_sample *sample = sampled->data->viewport_sample_mut(sampled->data->self);
        if (sample) {
            struct core_data_viewport_sample replacement = next_sample(next_sample_context, *sample);
            previous = core_data_viewport_sample_resize(sample, replacement, body_font_points(host));
        }
    }
    if (!previous.some) {
        struct state_state *state_ref = mounted_state_as_mut(&self->state);
        struct pane_style_state_option pane_before = {};
        if (split && state_ref)
            pane_before = (struct pane_style_state_option){
                true, pane_style_state_clone(&state_ref->split_saved_styles)};
        struct resize_apply apply = {edit, self->plan, state_ref, split, geom};
        struct core_verdict verdict = {};
        bool ok = core_session_turn_unit(&self->core, resize_apply_turn, &apply, &verdict);
        struct action_fault_u32_event_error_trap fault = {};
        if (!ok) {
            fault = resize_core(verdict);
            if (split) {
                struct state_state *state = mounted_state_as_mut(&self->state);
                if (state) {
                    state->split_geometry = prev_split;
                    if (pane_before.some)
                        state->split_saved_styles = pane_before.value;
                }
            }
        }
        return mounted_state_resized(&self->state, host, resize_unit(ok, fault), error);
    }
    struct instances_context_plan_value context = instances_context_plan_value_default();
    struct u32_list settled = {};
    struct action_fault_u32_event_error_trap fault = {};
    bool ok = state_session_settle(self, &context, resize_sampled_rows, nullptr, resize_edit_settled, &edit,
                                   &settled, &fault);
    if (!ok) {
        struct state_state *state = mounted_state_as_mut(&self->state);
        if (!state)
            UNREACHABLE("sampled viewport");
        if (split)
            state->split_geometry = prev_split;
        struct core_data_viewport_sample *sample =
            state->data ? state->data->viewport_sample_mut(state->data->self) : nullptr;
        if (!sample)
            UNREACHABLE("viewport source");
        *sample = previous.value;
    }
    return mounted_state_resized(&self->state, host, resize_unit(ok, fault), error);
}

static bool settle_given_intents(void *context, const struct plan *plan, struct state_state *state,
                                 struct action_intents *out,
                                 struct action_fault_u32_event_error_trap *error) {
    (void)plan;
    (void)state;
    (void)error;
    const struct action_intents *given = context;
    *out = *given;
    return true;
}

static bool settle_nothing(void *context, struct core_turn *turn, struct state_state *state,
                           struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

// turns.rs:444-449
bool state_session_settle_intents(struct state_session *self, struct action_intents intents,
                                  struct u32_list *out, struct action_fault_u32_event_error_trap *error) {
    struct instances_context_plan_value context = instances_context_plan_value_default();
    return state_session_settle(self, &context, settle_given_intents, &intents, settle_nothing, nullptr, out,
                                error);
}

static bool ask_guards_asked(struct size_list asked, size_t resource) {
    EACH (r, asked) {
        if (*r == resource)
            return true;
    }
    return false;
}

// turns.rs:453-470
void state_session_ask_guards(struct state_session *self, bool reset, struct size_list asked) {
    struct book *data = state_session_data(self);
    bool sending = data && data->sending(data->self);
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state || !state->guards_ask || sending)
        return;
    state->guards_ask = false;
    struct action_intents intents = {};
    EACH (guard, state->route_guards) {
        EACH (resource, guard->resources) {
            if (!ask_guards_asked(asked, *resource) && !size_set_has(state->settled.resources, *resource))
                size_demand_map_put(&intents.demands, *resource, DEMAND_REFRESH);
        }
    }
    if (!intents.demands.count)
        return;
    // The turn that called `reset` has committed, so it does not fail with this one.
    struct u32_list settled = {};
    struct action_fault_u32_event_error_trap fault = {};
    state_session_settle_intents(self, intents, &settled, &fault);
    state = mounted_state_as_mut(&self->state);
    if (!state)
        UNREACHABLE("unwrap of no state");
    state->last_turn_reset = reset;
}

// turns.rs:498-500
const struct host_facts *state_session_host_facts(struct state_session *self) {
    struct book *data = state_session_data(self);
    return data ? data->host_facts(data->self) : nullptr;
}

// turns.rs:503-535
bool state_session_set_window_page(struct state_session *self, struct page_page page, bool *out,
                                   struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    struct book *data = state ? state->data : nullptr;
    if (!data) {
        *out = false;
        return true;
    }
    const struct host_facts *facts = data->host_facts(data->self);
    struct page_page current =
        facts && facts->window_page.some ? facts->window_page.value : page_page_default();
    if (page_page_equal(current, page)) {
        *out = false;
        return true;
    }
    struct action_intents intents = {};
    struct size_list rows = data->host_fact_rows(data->self);
    EACH (row_index, rows) {
        const struct resources_row *row = &self->plan->resources.at[*row_index];
        if (host_facts_reads_window(self->plan, row,
                                    (struct page_page_page_page_pair_option){true, {current, page}}))
            size_demand_map_put(&intents.demands, *row_index, DEMAND_REFRESH);
    }
    if (!intents.demands.count) {
        *out = false;
        return true;
    }
    struct page_page_option previous =
        data->replace_window_page(data->self, (struct page_page_option){true, page});
    struct u32_list settled = {};
    if (!state_session_settle_intents(self, intents, &settled, error)) {
        state = mounted_state_as_mut(&self->state);
        data = state ? state->data : nullptr;
        if (data)
            data->replace_window_page(data->self, previous);
        return false;
    }
    *out = true;
    return true;
}

#if CORE_PLAN_LOCALIZED
static bool update_host_facts_same_value(const struct plan_value *current, const struct plan_value *value) {
    return current && plan_value_equal(current, value);
}
#endif

// turns.rs:538-602
bool state_session_update_host_facts(struct state_session *self, struct host_facts next, bool *out,
                                     struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state) {
        *out = false;
        return true;
    }
    bool has_next_ctx = state->live_times != nullptr;
    struct time_context next_ctx = {};
    if (has_next_ctx)
        next_ctx = time_context_from_host_facts(&next);
#if CORE_PLAN_LOCALIZED
    struct device *device = device_sample(self->plan, &next, state->locale);
    struct u32_slice_pair_option_host_facts_option_pair staged =
        state_state_stage_host_facts(state, self->plan, (struct host_facts_option){true, next}, device);
#else
    struct u32_slice_pair_option_host_facts_option_pair staged =
        state_state_stage_host_facts_true(state, self->plan, (struct host_facts_option){true, next});
#endif
    struct u32_slice_pair_option locale = staged.first;
    struct host_facts_option previous = staged.second;
    struct action_intents intents = {};
    if (state->data && previous.some)
        intents = turns_refresh_rows(state->data->host_fact_rows(state->data->self));
    if (locale.some) {
        uint32_t slot = locale.value.first;
        struct slice table = locale.value.second;
#if CORE_PLAN_LOCALIZED
        if (device) {
            struct u32_plan_value_pair_option formatted = device_format(device, self->plan, table);
            if (formatted.some
                && !update_host_facts_same_value(state_session_slot(self, formatted.value.first),
                                                 &formatted.value.second))
                PUSH(&intents.writes, formatted.value);
        }
#endif
        const struct plan_value *current = state_session_slot(self, slot);
        struct slice_option text = current ? plan_value_as_str(current) : (struct slice_option){};
        if (!text.some || !slice_equal(text.value, table))
            PUSH(&intents.writes, {slot, plan_value_str(table)});
    }
    bool changed = false;
    if (!previous.some && !intents.writes.count) {
        if (has_next_ctx && !state_session_set_time_context(self, next_ctx, &changed, error))
            return false;
    } else {
        struct state_state *live = mounted_state_as_mut(&self->state);
        struct time_context *prev_ctx = nullptr;
        if (live && live->live_times && has_next_ctx) {
            struct live_times *times = live->live_times;
            times->context_changed = !time_context_equal(times->context, &next_ctx);
            prev_ctx = times->context;
            times->context = BOX(next_ctx);
        }
        struct u32_list settled = {};
        if (!state_session_settle_intents(self, intents, &settled, error)) {
            struct state_state *now = mounted_state_as_mut(&self->state);
            if (now) {
                if (now->data && previous.some)
                    now->data->replace_host_facts(now->data->self, previous.value);
                if (now->live_times && prev_ctx) {
                    now->live_times->context = prev_ctx;
                    now->live_times->context_changed = false;
                }
            }
            return false;
        }
        changed = true;
    }
#if CORE_PLAN_LOCALIZED
    if (device) {
        struct state_state *after = mounted_state_as_mut(&self->state);
        if (!after)
            UNREACHABLE("unwrap of no state");
        after->locale = device;
    }
#endif
    *out = changed;
    return true;
}

// turns.rs:605-607
bool state_session_set_time_context(struct state_session *self, struct time_context next_ctx, bool *out,
                                    struct action_fault_u32_event_error_trap *error) {
    return state_session_stage_live_times(self, &next_ctx, out, error);
}

// turns.rs:610-613
bool state_session_tick_live_times(struct state_session *self, struct u32_list *out,
                                   struct action_fault_u32_event_error_trap *error) {
    bool ignored = false;
    if (!state_session_stage_live_times(self, nullptr, &ignored, error))
        return false;
    *out = (struct u32_list){};
    return true;
}

struct stage_live_times_call {
    const struct live_times *times;
    struct scene_names_names *names;
    double now_ms;
    const struct time_context *context;
};

static bool stage_live_times_turn(void *context, struct core_turn *turn, struct live_times_bool_pair *out,
                                  struct core_fault *error) {
    const struct stage_live_times_call *call = context;
    return live_times_stage(call->times, turn, call->names, call->now_ms, call->context, out, error);
}

// turns.rs:615-632
static bool state_session_stage_live_times(struct state_session *self, const struct time_context *next,
                                           bool *out, struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    struct live_times *times = state ? state->live_times : nullptr;
    if (!times) {
        *out = false;
        return true;
    }
    if (next && time_context_equal(next, times->context)) {
        *out = false;
        return true;
    }
    const struct time_context *context = next ? next : times->context;
    struct scene_names_names names = scene_names_names_clone(&self->mounted.names);
    struct stage_live_times_call call = {times, &names, self->now_ms, context};
    struct live_times_bool_pair staged = {};
    struct core_verdict verdict = {};
    if (!core_session_turn_live_times_bool_pair(&self->core, stage_live_times_turn, &call, &staged,
                                                &verdict)) {
        *error = resize_core(verdict);
        return false;
    }
    self->mounted.names = names;
    *times = staged.first;
    *out = staged.second;
    return true;
}

// turns.rs:634-640
bool state_session_taken(struct state_session *self, struct host_publication *host,
                         struct u64_option revision, struct core_fault *error) {
    return host_publication_taken(host, &self->core, revision, error);
}

// turns.rs:642-649
bool state_session_settle_receipt(struct state_session *self, struct host_publication *host,
                                  uint64_t revision, bool present, struct core_fault *error) {
    return host_publication_settle(host, &self->core, revision, present, error);
}

// turns.rs:651-653
void state_session_push_log(struct state_session *self, struct slice line) {
    PUSH(&self->journal, line);
}

// turns.rs:657-659
void state_session_forget_outcomes(struct state_session *self) {
    core_session_forget_settled_outcomes(&self->core);
}
