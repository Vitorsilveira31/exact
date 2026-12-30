// engine/core-plan/src/state.rs
#include "core-plan.h"

// Keep ordinary trims in place. After a burst, stage room for the survivors alone.
// state.rs:46-48
bool state_compact_after_trim(size_t capacity, size_t len) {
    return len == 0 || (capacity > 64 && len * 4 < capacity);
}

// After a `reset` no screen starts with a kept answer, and none that is on its way is kept.
// The guards ask for their answers again.
// state.rs:207-211
void state_state_end_kept(struct state_state *self) {
    self->guards_ask = true;
    self->kept_seed = nullptr;
    self->kept_from = self->data ? self->data->next_ticket(self->data->self) : 0;
}

// state.rs:212-214
struct core_route_routes *state_state_routes_mut(struct state_state *self) {
    return self->routes.some ? self->routes.value.first : nullptr;
}

// state.rs:216-219
struct core_route_routes_ref_route_links_pair_option state_state_routing(struct state_state *self) {
    if (!self->routes.some)
        return (struct core_route_routes_ref_route_links_pair_option){};
    return (struct core_route_routes_ref_route_links_pair_option){
        true, {self->routes.value.first, self->routes.value.second}};
}

// A scalar such as `auto` can name a theme token. Let the publisher look it up.
// state.rs:222-225
struct style_value_reader state_state_row_literals(struct state_state *self) {
    if (!self->plan)
        return (struct style_value_reader){};
    struct style_value_reader literals = baked_row_literals();
    return self->plan->theme.count ? (struct style_value_reader){} : literals;
}

// state.rs:227-233
const struct column_link *state_state_columns(struct state_state *self) {
    return self->columns;
}

// state.rs:242-252
struct state_state *mounted_state_as_ref(const struct mounted_state *self) {
    // The same state, by the same downcast, as `parts_mut` gives; nothing is written.
    struct state_state_mut_root_font_mut_pair_option parts =
        mounted_state_parts_mut((struct mounted_state *)self);
    return parts.some ? parts.value.first : nullptr;
}

// state.rs:253-255
struct state_state *mounted_state_as_mut(struct mounted_state *self) {
    struct state_state_mut_root_font_mut_pair_option parts = mounted_state_parts_mut(self);
    return parts.some ? parts.value.first : nullptr;
}

// state.rs:308-310
struct region_position_option state_session_position(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->region.some)
        return (struct region_position_option){};
    return (struct region_position_option){true, state->region.value.position};
}

// state.rs:311-313
struct slot_id_option state_session_target(struct state_session *self, struct slice name) {
    return scene_names_names_target(&self->mounted.names, &self->core, state_session_position(self), name);
}

// Whether a window's own names are left to the windows, for the test identifiers of a region.
static bool state_omit_windowed(void *context, struct slot_id id) {
    const struct window_reader_option *skip = context;
    return skip->some && window_reader_total_count(skip->value, id).some;
}

// state.rs:314-327
void state_session_for_each_test_identifier(struct state_session *self,
                                            void (*f)(void *context, struct slot_id, struct slice),
                                            void *context) {
    struct slot_id_slice_bool_triple_list names = scene_names_names_iter(&self->mounted.names);
    EACH (e, names)
        f(context, e->first, e->second);
    struct region_position_option region = state_session_position(self);
    if (!region.some)
        return;
    struct window_reader_option skip = state_session_unnamed_windows(self);
    struct slot_id_slice_bool_triple_list rest =
        text_named_except(&self->core, region.value.parent, state_omit_windowed, &skip);
    EACH (e, rest)
        f(context, e->first, e->second);
}

// state.rs:328-330
struct u32_option state_session_handler(struct state_session *self, struct slot_id target,
                                        enum event_kind kind) {
    struct handlers_row_option row = state_session_handler_row(self, target, kind);
    return row.some ? (struct u32_option){true, row.value.action} : (struct u32_option){};
}

// state.rs:332-338
struct handlers_row_option state_session_handler_row(struct state_session *self, struct slot_id target,
                                                     enum event_kind kind) {
    const struct u32_instances_context_plan_value_pair *occurrence = state_session_occurrence(self, target);
    struct u32_option site = {};
    if (occurrence)
        site = (struct u32_option){true, occurrence->first};
    else
        site = core_session_declaration(&self->core, target);
    struct handlers_row row = {};
    struct event_error error = {};
    if (!mounted_sites_handler(&self->mounted, self->plan, target, site, kind, &row, &error))
        return (struct handlers_row_option){};
    return (struct handlers_row_option){true, row};
}

// Return the authored plan node ID mounted at `slot`, whether static or inside a region.
// state.rs:340-345
struct u32_option state_session_node_site(struct state_session *self, struct slot_id slot) {
    const struct u32_instances_context_plan_value_pair *occurrence = state_session_occurrence(self, slot);
    if (occurrence)
        return (struct u32_option){true, occurrence->first};
    struct u32_option node = mounted_sites_node(&self->mounted, slot);
    return node.some ? node : core_session_declaration(&self->core, slot);
}

// state.rs:347-354
const struct u32_instances_context_plan_value_pair *state_session_occurrence(struct state_session *self,
                                                                             struct slot_id id) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->region.some)
        return nullptr;
    struct mounted_region *region = &state->region.value;
    const struct keyed_row *row = core_session_repeated_row(&self->core, id);
    const struct keyed_scalar *key = row ? keyed_row_key(row, 0) : nullptr;
    if (!key || key->kind != KEYED_SCALAR_UTF8)
        return nullptr;
    return instances_instances_plan_value_site(state_session_instances(self, region, id), key->utf8);
}

// state.rs:355-359
const struct instances_instances_plan_value *state_session_instances(struct state_session *self,
                                                                     struct mounted_region *region,
                                                                     struct slot_id id) {
    const struct windows *windows = state_session_windows(self);
    const struct instances_instances_plan_value *found =
        windows ? windows_instances(windows, &self->core, id) : nullptr;
    return found ? found : &region->live;
}

// The payload of a press: the payload of the event, else the mouse's value, read when the action
// asks for it.
struct state_press_read {
    struct state_session *session;
    struct plan_value_option payload;
    struct plan_value (*mouse)(void *context, struct state_session *);
    void *mouse_context;
};

static struct plan_value_option state_press_value(void *context) {
    struct state_press_read *read = context;
    if (read->payload.some)
        return read->payload;
    if (!read->mouse)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, read->mouse(read->mouse_context, read->session)};
}

// The settlement of an event has no hook of its own.
static bool state_settled_without_hook(void *context, struct core_turn *turn, struct state_state *state,
                                       struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

// The event of one dispatch, with the reader of the mouse when a press has no payload.
struct state_dispatch {
    struct slot_id target;
    enum event_kind kind;
    struct plan_value_option payload;
    struct plan_value (*mouse)(void *context, struct state_session *);
    void *mouse_context;
    bool composing;
};

static struct action_fault_u32_event_error_trap state_event_fault(struct event_error event) {
    return (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT,
                                                      .event = event};
}

static struct action_fault_u32_event_error_trap state_missing_router(void) {
    return (struct action_fault_u32_event_error_trap){.kind =
                                                          ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
}

static bool state_dispatch_turn(void *context, struct state_session *s, struct u32_list *out,
                                struct action_fault_u32_event_error_trap *error) {
    struct state_dispatch *d = context;
    // Only the resolved action determines whether it takes a trailing record.
    bool input = d->payload.some && (d->kind == EVENT_KIND_INPUT || d->kind == EVENT_KIND_CHANGE);
    struct u32_plan_value_list_instances_context_plan_value_triple resolved = {};
    if (d->kind == EVENT_KIND_PRESS) {
        struct state_press_read read = {s, d->payload, d->mouse, d->mouse_context};
        if (!state_session_press_invocation(s, d->target, state_press_value, &read, &resolved, error))
            return false;
    } else if (!state_session_invocation(s, d->target, d->kind, d->payload, &resolved, error)) {
        return false;
    }
    uint32_t action = resolved.first;
    struct plan_value_list args = resolved.second;
    if (input && args.count + 1 == plan_action(s->plan, action)->params.len) {
        // A full value alone supplies neither a caret nor an insertion.
        struct plan_value *last = LAST(args);
        if (last && last->kind == PLAN_VALUE_STR) {
            struct plan_value record =
                core_plan_input_record(last, false, (struct size_x2){{0, 0}}, TEXT("none"), TEXT(""),
                                       (struct slice_option){}, d->composing);
            PUSH(&args, record);
        }
    }
    return state_session_invoke(s, action, args, resolved.third, state_settled_without_hook, nullptr, out,
                                error);
}

// state.rs:374-382
bool state_session_dispatch_at(struct state_session *self, struct slot_id target, enum event_kind kind,
                               struct plan_value_option payload, struct f64_option now, struct u32_list *out,
                               struct action_fault_u32_event_error_trap *error) {
    return state_session_dispatch_input(self, target, kind, payload, now, nullptr, nullptr, false, out,
                                        error);
}

// A value captured while the editor still had marked text.
// state.rs:385-392
bool state_session_dispatch_marked(struct state_session *self, struct slot_id target, struct plan_value value,
                                   struct f64_option now, struct u32_list *out,
                                   struct action_fault_u32_event_error_trap *error) {
    struct plan_value_option payload = {true, value};
    return state_session_dispatch_input(self, target, EVENT_KIND_INPUT, payload, now, nullptr, nullptr, true,
                                        out, error);
}

// state.rs:394-428
bool state_session_dispatch_input(struct state_session *self, struct slot_id target, enum event_kind kind,
                                  struct plan_value_option payload, struct f64_option now,
                                  struct plan_value (*mouse)(void *context, struct state_session *),
                                  void *context, bool composing, struct u32_list *out,
                                  struct action_fault_u32_event_error_trap *error) {
    struct state_dispatch turn = {target, kind, payload, mouse, context, composing};
    struct action_fault_u32_event_error_trap missing =
        state_event_fault((struct event_error){.kind = EVENT_ERROR_UNKNOWN_TARGET, .unknown_target = target});
    return state_session_sampled_u32_list(self, now, missing, state_dispatch_turn, &turn, out, error);
}

// The clock of a turn: `now` when it lies in [old, MAX_CLOCK], else `old`.
static double state_sampled_clock(struct f64_option now, double old) {
    return now.some && now.value >= old && now.value <= MAX_CLOCK ? now.value : old;
}

// Starts a turn at the sampled clock. Without a state the turn is refused with `missing`.
static bool state_sampled_begin(struct state_session *self, double sampled,
                                struct action_fault_u32_event_error_trap missing,
                                struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state) {
        *error = missing;
        return false;
    }
    state->now_ms = sampled;
    return true;
}

// Ends a turn: one that succeeds keeps the sampled clock, a refused one puts the old clock back.
static void state_sampled_end(struct state_session *self, bool ok, double sampled, double old) {
    if (ok) {
        self->now_ms = sampled;
        return;
    }
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        UNREACHABLE("a turn that began with a state still has one");
    state->now_ms = old;
}

// Run one turn at the sampled live time; a refused turn keeps the earlier time.
// state.rs:431-447
bool state_session_sampled_delivered(struct state_session *self, struct f64_option now,
                                     struct action_fault_u32_event_error_trap missing,
                                     bool (*turn)(void *context, struct state_session *,
                                                  struct delivered *out,
                                                  struct action_fault_u32_event_error_trap *error),
                                     void *context, struct delivered *out,
                                     struct action_fault_u32_event_error_trap *error) {
    double old = self->now_ms;
    double sampled = state_sampled_clock(now, old);
    if (!state_sampled_begin(self, sampled, missing, error))
        return false;
    bool ok = turn(context, self, out, error);
    state_sampled_end(self, ok, sampled, old);
    return ok;
}

// state.rs:431-447
bool state_session_sampled_u32_list(struct state_session *self, struct f64_option now,
                                    struct action_fault_u32_event_error_trap missing,
                                    bool (*turn)(void *context, struct state_session *, struct u32_list *out,
                                                 struct action_fault_u32_event_error_trap *error),
                                    void *context, struct u32_list *out,
                                    struct action_fault_u32_event_error_trap *error) {
    double old = self->now_ms;
    double sampled = state_sampled_clock(now, old);
    if (!state_sampled_begin(self, sampled, missing, error))
        return false;
    bool ok = turn(context, self, out, error);
    state_sampled_end(self, ok, sampled, old);
    return ok;
}

// state.rs:431-447
bool state_session_sampled_unit(struct state_session *self, struct f64_option now,
                                struct action_fault_u32_event_error_trap missing,
                                bool (*turn)(void *context, struct state_session *,
                                             struct action_fault_u32_event_error_trap *error),
                                void *context, struct action_fault_u32_event_error_trap *error) {
    double old = self->now_ms;
    double sampled = state_sampled_clock(now, old);
    if (!state_sampled_begin(self, sampled, missing, error))
        return false;
    bool ok = turn(context, self, error);
    state_sampled_end(self, ok, sampled, old);
    return ok;
}

// state.rs:431-447
bool state_session_sampled_window_feedback(struct state_session *self, struct f64_option now,
                                           struct action_fault_u32_event_error_trap missing,
                                           bool (*turn)(void *context, struct state_session *,
                                                        struct window_feedback *out,
                                                        struct action_fault_u32_event_error_trap *error),
                                           void *context, struct window_feedback *out,
                                           struct action_fault_u32_event_error_trap *error) {
    double old = self->now_ms;
    double sampled = state_sampled_clock(now, old);
    if (!state_sampled_begin(self, sampled, missing, error))
        return false;
    bool ok = turn(context, self, out, error);
    state_sampled_end(self, ok, sampled, old);
    return ok;
}

// state.rs:448-481
bool state_session_invocation(struct state_session *self, struct slot_id target, enum event_kind kind,
                              struct plan_value_option payload,
                              struct u32_plan_value_list_instances_context_plan_value_triple *out,
                              struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state) {
        *error = state_event_fault(
            (struct event_error){.kind = EVENT_ERROR_UNKNOWN_TARGET, .unknown_target = target});
        return false;
    }
    struct size_plan_value_map changes = {};
    // The snapshot is `Image::<DATA>`, whose SELECT is the default 0.
    struct image snapshot = image_new(0, state, changes);
    const struct u32_instances_context_plan_value_pair *occurrence = state_session_occurrence(self, target);
    struct u32_option site = {};
    if (occurrence) {
        snapshot.context = instances_context_plan_value_clone(&occurrence->second);
        site = (struct u32_option){true, occurrence->first};
    } else {
        site = core_session_declaration(&self->core, target);
    }
    struct core_eval_scope scope = image_as_core_eval_scope(0, &snapshot);
    struct u32_plan_value_list_pair found = {};
    struct event_error event = {};
    if (!mounted_sites_invocation(&self->mounted, self->plan, target, site, kind, payload, &scope, state->run,
                                  &found, &event)) {
        *error = state_event_fault(event);
        return false;
    }
    struct u32_plan_value_list_pair resolved = {};
    if (!actions_resolve_action_prop(0, self->plan, &snapshot, found.first, found.second, &resolved, error))
        return false;
    *out = (struct u32_plan_value_list_instances_context_plan_value_triple){resolved.first, resolved.second,
                                                                            snapshot.context};
    return true;
}

// The session clock, in milliseconds.
// state.rs:484-486
double state_session_now(struct state_session *self) {
    return self->now_ms;
}

// Set the explicit arrival key inherited by any `change(...)` timer opened during the
// current turn.
// state.rs:489-493
void state_session_set_change_key(struct state_session *self, struct f64_option key) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (state)
        state->change_key = key;
}

// Reschedule a repeating live timer or polled source after a live completion sample.
// A frame timer beats again after `frame_ms`, or at 60 Hz when it is zero.
// state.rs:496-529
void state_session_reschedule_live_due(struct state_session *self, struct due due, double nominal,
                                       double done, double cutoff, double frame_ms) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return;
    switch (due.kind) {
    case DUE_POLL:
        if (state->data)
            state->data->reschedule_poll(state->data->self, due.poll, nominal, done, cutoff);
        break;
    case DUE_TIMER: {
        size_t index = due.timer;
        if (index >= self->plan->timers.count)
            UNREACHABLE("a timer's index is a row of the plan");
        const struct timers_row *row = &self->plan->timers.at[index];
        if (index >= state->timers.count) {
            // Every instance of the row that fired live at `nominal` takes this sample.
            EACH (e, state->instance_timers) {
                if (e->key.first != index || !e->value.fired.some || e->value.fired.value != nominal)
                    continue;
                e->value.fired = (struct f64_option){};
                timers_reschedule_live(row, &e->value.slot, nominal, done, cutoff, frame_ms);
            }
        } else {
            timers_reschedule_live(row, &state->timers.at[index], nominal, done, cutoff, frame_ms);
        }
        break;
    }
    default:
        break;
    }
}

// The display presents a frame at `at`: a frame timer that beats within `reach` is due.
// state.rs:531-537
void state_session_meet_frame(struct state_session *self, double at, double reach) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (state)
        timers_meet_frame(state, self->plan, at, reach);
}

// Advance the session clock. Schedulers run current-time work through the data book.
// state.rs:539-552
bool state_session_advance(struct state_session *self, double delta,
                           struct action_fault_u32_event_error_trap *error) {
    if (!isfinite(delta)) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_CLOCK};
        return false;
    }
    double now = self->now_ms + fmax(delta, 0.);
    if (now > MAX_CLOCK) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CLOCK_OUT_OF_RANGE};
        return false;
    }
    self->now_ms = now;
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (state)
        state->now_ms = now;
    return true;
}

// Apply a host's next router value to the already mounted document, at the live time
// sampled when the turn began.
// state.rs:556-559
bool state_session_set_route(struct state_session *self, struct plan_value value, struct f64_option now,
                             struct action_fault_u32_event_error_trap *error) {
    if (!self->plan->router.some) {
        *error = state_missing_router();
        return false;
    }
    return state_session_write_slot(self, self->plan->router.value, value, now, error);
}

// The slot and value that one write turn stores.
struct state_write {
    uint32_t slot;
    struct plan_value value;
};

static bool state_write_slot_writes(void *context, const struct plan *plan, struct state_state *state,
                                    struct action_intents *out,
                                    struct action_fault_u32_event_error_trap *error) {
    (void)plan;
    (void)state;
    (void)error;
    struct state_write *write = context;
    *out = (struct action_intents){};
    PUSH(&out->writes, {write->slot, write->value});
    return true;
}

static bool state_write_slot_turn(void *context, struct state_session *s,
                                  struct action_fault_u32_event_error_trap *error) {
    struct state_write *write = context;
    struct instances_context_plan_value root = instances_context_plan_value_default();
    struct u32_list settled = {};
    return state_session_settle(s, &root, state_write_slot_writes, write, state_settled_without_hook, nullptr,
                                &settled, error);
}

// One turn that writes a slot for the host.
// state.rs:562-581
bool state_session_write_slot(struct state_session *self, uint32_t slot, struct plan_value value,
                              struct f64_option now, struct action_fault_u32_event_error_trap *error) {
    struct state_write write = {slot, value};
    return state_session_sampled_unit(self, now, state_missing_router(), state_write_slot_turn, &write,
                                      error);
}

// The rows a refreshed list stands for: those of its slots, once they are known.
static size_t state_refreshed_rows(const struct refreshed_plan_value *list) {
    return list->slots.some ? list->slots.value.count : 0;
}

static void state_count_refreshes(void *context, struct table_counters *count) {
    struct refreshed_plan_value_list *refreshed = context;
    EACH (list, *refreshed) {
        count->rows_visited += state_refreshed_rows(list);
        count->bindings_run += list->values.count;
    }
}

// Take the lists that `parts` refreshed, and count their work.
// state.rs:588-597
struct refreshed_plan_value_list state_refreshes(const struct core_turn *turn,
                                                 struct siblings_plan_value *parts) {
    struct refreshed_plan_value_list refreshed = {};
    if (parts)
        refreshed = siblings_plan_value_take_refreshed(parts);
    table_work_table_work_count(core_turn_table_work(turn), state_count_refreshes, &refreshed);
    return refreshed;
}

// Whether to render every part after a refusal. A refreshed list can charge the budget more
// than its text takes, so only a render of every part tells whether the budget is spent.
// state.rs:601-604
bool state_restarts(struct core_eval_scope *scope) {
    if (!REFRESHES)
        return false;
    struct siblings_plan_value_mut_size_set_mut_pair_option parts = scope->siblings(scope->self);
    return parts.some && siblings_plan_value_restart(parts.value.first, parts.value.second);
}

// state.rs:607-609
const struct windows *mounted_region_windows(struct mounted_region *self) {
    if (self->program.kind != ANY_FOREST_PAYLOAD)
        return nullptr;
    return &((struct forest_payload *)self->program.at)->windows;
}

// state.rs:611-618
struct any mounted_region_program(struct mounted_region *self) {
    if (self->program.kind == ANY_FOREST_PAYLOAD)
        return ((struct forest_payload *)self->program.at)->program;
    return self->program;
}
