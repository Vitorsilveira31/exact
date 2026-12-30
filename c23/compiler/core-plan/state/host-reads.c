// engine/core-plan/src/state/host_reads.rs
#include "../core-plan.h"

// host_reads.rs:6-15
struct slice host_reads_layout_refusal(const struct core_session *core, const struct scene_names_names *names, enum layout_refusal_key key) {
    const struct slot_id_core_fault_slice_triple_keyed_row_option_pair *refused = nullptr;
    if (core->refused_box)
        refused = &core->refused_box->at[0];
    struct core_fault layout_refused = {.kind = CORE_FAULT_LAYOUT_REFUSED, .layout_refused = key};
    if (refused && !core_fault_equal(refused->first.second, layout_refused))
        refused = nullptr;
    struct bool_slice_option_pair_option role = {};
    if (refused) {
        role = scene_names_names_role(names, refused->first.first);
        if (!role.some && refused->second.some)
            role = keyed_row_text_role(&refused->second.value);
    }
    struct slice target = {};
    if (role.some && role.value.second.some)
        target = format(" on testId {:?}", role.value.second.value);
    struct slice why =
        refused && refused->first.third.length ? refused->first.third : layout_refusal_key_fix(key);
    return format("{}{}: {}", layout_refusal_key_key(key), target, why);
}

// host_reads.rs:48-55
struct core_plan_paint_reader state_session_style_reader(struct state_session *self) {
    return (struct core_plan_paint_reader){
        .windows = state_session_window_reader(self),
        .core = &self->core,
        .plan = self->plan,
        .paint = self->styles ? self->styles->paint(self->styles->self) : nullptr,
    };
}

// host_reads.rs:57-62
struct core_route_routes_ref_plan_value_ref_pair_option state_session_route(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return (struct core_route_routes_ref_plan_value_ref_pair_option){};
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (!routing.some || !self->plan->router.some)
        return (struct core_route_routes_ref_plan_value_ref_pair_option){};
    const struct plan_value *value = state_session_slot(self, self->plan->router.value);
    if (!value)
        return (struct core_route_routes_ref_plan_value_ref_pair_option){};
    return (struct core_route_routes_ref_plan_value_ref_pair_option){true, {routing.value.first, value}};
}

// host_reads.rs:80-94
const struct plan_value *state_session_slot(struct state_session *self, uint32_t id) {
    if (id >= self->plan->slots.count || self->plan->slots.at[id].owner.some)
        return nullptr;
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return nullptr;
    EACH (direct, state->pending_direct_slots) {
        if (direct->first == id)
            return &direct->second;
    }
    if (id >= state->graph.slots.count)
        return nullptr;
    return &state->graph.slots.at[id].value;
}

// host_reads.rs:95-103
const struct plan_value *state_session_derive(struct state_session *self, uint32_t id) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return nullptr;
    // Every bit of SELECT is set in this program, so the committed append rows are read.
    if (PAGINATED) {
        const struct plan_value *value = append_committed(self->plan, state, id);
        if (value)
            return value;
    }
    if (id >= state->derives.count || !state->derives.at[id].some)
        return nullptr;
    uint32_t slot = state->derives.at[id].value.slot;
    if (slot >= state->graph.slots.count)
        UNREACHABLE("index out of bounds");
    return &state->graph.slots.at[slot].value;
}

// host_reads.rs:104-106
struct slice state_session_layout_refusal(struct state_session *self, enum layout_refusal_key key) {
    return host_reads_layout_refusal(&self->core, &self->mounted.names, key);
}

// host_reads.rs:108-113
struct u32_option_slice_option_pair state_session_display_site(struct state_session *self,
                                                               struct slot_id id) {
    const struct keyed_row *row = core_session_repeated_row(&self->core, id);
    struct bool_slice_option_pair_option role = scene_names_names_role(&self->mounted.names, id);
    if (!role.some && row)
        role = keyed_row_text_role(row);
    struct slice_option name = {};
    if (role.some)
        name = role.value.second;
    struct u32_option declaration = row ? keyed_row_declaration(row) : (struct u32_option){};
    return (struct u32_option_slice_option_pair){declaration, name};
}

// host_reads.rs:114-130
struct bool_slice_option_pair_option state_session_role(struct state_session *self, struct slot_id id) {
    struct bool_slice_option_pair_option role = scene_names_names_role(&self->mounted.names, id);
    if (!role.some) {
        const struct keyed_row *row = core_session_repeated_row(&self->core, id);
        if (row)
            role = keyed_row_text_role(row);
    }
    struct state_state *state = mounted_state_as_ref(&self->state);
    bool has_live_time = state && state->live_times && live_times_has_text(state->live_times, id);
    if (role.some) {
        role.value.first = role.value.first || has_live_time;
        return role;
    }
    if (has_live_time)
        return (struct bool_slice_option_pair_option){true, {true, {}}};
    return (struct bool_slice_option_pair_option){};
}

// host_reads.rs:132-135
struct f64_slice_pair_option state_session_live_time(struct state_session *self, struct slot_id id) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->live_times)
        return (struct f64_slice_pair_option){};
    return live_times_shown(state->live_times, id);
}

// host_reads.rs:140-142
struct slice_list_option state_session_open_modals(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return (struct slice_list_option){};
    return (struct slice_list_option){true, modals_open(&state->modals)};
}

#if !EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
// host_reads.rs:145-147
bool state_session_stopped_key(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    return state && state->stopped_key;
}
#endif

// host_reads.rs:149-151
struct slice_plan_value_list_pair_list state_session_commands(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    return state ? state->commands : (struct slice_plan_value_list_pair_list){};
}

// host_reads.rs:153-157
struct slice_plan_value_list_pair_list state_session_drain_commands(struct state_session *self) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return (struct slice_plan_value_list_pair_list){};
    return TAKE(&state->commands);
}

// host_reads.rs:160-165
struct host_reads_name_filter {
    bool (*pred)(void *context, struct slice);
    void *context;
};

static bool host_reads_by_name(void *context, struct slice name, size_t) {
    struct host_reads_name_filter *filter = context;
    return filter->pred(filter->context, name);
}

struct slice_plan_value_list_pair_list state_session_drain_matching_commands(
    struct state_session *self, bool (*pred)(void *context, struct slice), void *context) {
    struct host_reads_name_filter filter = {pred, context};
    return state_session_drain_command_overloads(self, host_reads_by_name, &filter);
}

// host_reads.rs:168-179
struct slice_plan_value_list_pair_list state_session_drain_command_overloads(
    struct state_session *self, bool (*pred)(void *context, struct slice, size_t), void *context) {
    struct slice_plan_value_list_pair_list drained = {};
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return drained;
    struct slice_plan_value_list_pair_list kept = {};
    EACH (command, state->commands) {
        if (pred(context, command->first, command->second.count))
            PUSH(&drained, *command);
        else
            PUSH(&kept, *command);
    }
    state->commands = kept;
    return drained;
}

// host_reads.rs:182-187
void state_session_restore_commands(struct state_session *self,
                                    struct slice_plan_value_list_pair_list prior) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return;
    EXTEND(&prior, state->commands);
    state->commands = prior;
}

// host_reads.rs:190-195
static bool host_reads_is_named(void *context, struct slice name) {
    const struct slice *target = context;
    return slice_equal(name, *target);
}

struct plan_value_list_list state_session_drain_named_commands(struct state_session *self,
                                                               struct slice target) {
    struct slice_plan_value_list_pair_list drained =
        state_session_drain_matching_commands(self, host_reads_is_named, &target);
    struct plan_value_list_list args = {};
    EACH (command, drained) {
        PUSH(&args, command->second);
    }
    return args;
}

// host_reads.rs:197-206
void state_session_discard_launches(struct state_session *self) {
    if (ANDROID_URL_BRIDGE || NATIVE_SHARE) {
        struct state_state *state = mounted_state_as_mut(&self->state);
        if (state)
            RETAIN(command, &state->commands,
                   !((slice_is(command->first, "openURL") && command->second.count == 1)
                     || (NATIVE_SHARE && slice_is(command->first, "share"))));
    }
}

// host_reads.rs:209-217
void state_session_select_dialog_commands(struct state_session *self, const struct core_plan_links *links) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return;
    state->dialog_host = (struct admission_host_option){true, core_plan_links_admission_host(*links)};
    state->names_search = queries_names_search;
}

// host_reads.rs:219-223
bool state_session_take_did_reset(struct state_session *self) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    return state && TAKE(&state->last_turn_reset);
}

// host_reads.rs:226-241
enum tab_guard_verdict state_session_check_guards_all_tabs(struct state_session *self,
                                                           const struct router *router) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return TAB_GUARD_VERDICT_ALLOW;
    struct route_entry_ref_list visits = {};
    EACH (tab, router->tabs) {
        EACH (entry, tab->stack)
            PUSH(&visits, entry);
    }
    struct size_plan_value_map changes = {};
    enum tab_guard_verdict verdict =
        guards_check_visits(self->plan, state, changes, state->settled.resources, visits);
    // A place that waits for an answer can hold what the last person opened.
    if (verdict == TAB_GUARD_VERDICT_HOLD)
        state->settled.clean = (struct slice_set_option){true, {}};
    return verdict;
}

// host_reads.rs:253-261
struct native_measurement_call {
    struct slot_id id;
    struct f32_f32_pair_option size;
    struct f32_option baseline;
};

static bool host_reads_native_measurement(void *context, struct core_turn *turn, struct core_fault *error) {
    const struct native_measurement_call *call = context;
    return core_turn_set_native_measurement(turn, call->id, call->size, call->baseline, error);
}

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
bool state_session_set_native_measurement(struct state_session *self, struct slot_id id,
                                          struct f32_f32_pair_option size, struct f32_option baseline,
                                          struct core_verdict *error) {
    struct native_measurement_call call = {id, size, baseline};
    return core_session_turn_unit(&self->core, host_reads_native_measurement, &call, error);
}
#endif

// host_reads.rs:264-274
static bool host_reads_intrinsic_sizes(void *context, struct core_turn *turn, struct core_fault *error) {
    const struct slot_id_f32_f32_pair_option_pair_list *sizes = context;
    EACH (sized, *sizes) {
        if (!core_turn_set_intrinsic_size(turn, sized->first, sized->second, error))
            return false;
    }
    return true;
}

bool state_session_set_intrinsic_sizes(struct state_session *self,
                                       struct slot_id_f32_f32_pair_option_pair_list sizes,
                                       struct core_verdict *error) {
    return core_session_turn_unit(&self->core, host_reads_intrinsic_sizes, &sizes, error);
}

// host_reads.rs:276-283
bool state_session_set_covered_headers(struct state_session *self, struct slot_id_list leaving,
                                       struct slot_id_list entering, struct core_verdict *error) {
    bool changed = false;
    return state_session_set_navigation_coverage(
        self, leaving, entering, (struct slot_id_bool_option_slot_id_option_triple_list){}, &changed, error);
}

// host_reads.rs:285-288
bool state_session_close_modal(struct state_session *self, struct slice id) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    return state && modals_close(&state->modals, id);
}

#if !EXACT_CORE_PRODUCT
// host_reads.rs:292-295
struct closed_dialog_list state_session_take_closed_dialogs(struct state_session *self) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    return state ? modals_take_closed(&state->modals) : (struct closed_dialog_list){};
}
#endif
