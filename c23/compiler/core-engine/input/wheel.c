// engine/core-engine/src/input/wheel.rs
#include "../core-engine.h"

#if EXACT_NATIVE && EXACT_HOST_APPKIT
static uint32_t core_engine_core_engine_history_directions(struct core_engine_core_engine *self);

static struct plan_value wheel_number(double n) {
    return (struct plan_value){PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value wheel_bool(bool b) {
    return (struct plan_value){PLAN_VALUE_BOOL, .bool_ = b};
}

static struct plan_value wheel_flag(uint8_t flags, unsigned bit) {
    return wheel_bool((flags & (1u << bit)) != 0);
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:13-19
struct plan_value_option wheel_record(struct slice value) {
    struct wheel_payload_option parsed = wheel_payload_parse(value);
    if (!parsed.some)
        return (struct plan_value_option){};
    const struct wheel_payload *w = &parsed.value;
    return (struct plan_value_option){
        true,
        plan_value_record(LIST_OF(struct plan_value_list, wheel_number(w->x), wheel_number(w->y),
                                  wheel_number(w->dx), wheel_number(w->dy), wheel_number(w->mode),
                                  wheel_flag(w->flags, 0), wheel_flag(w->flags, 1), wheel_flag(w->flags, 2),
                                  wheel_flag(w->flags, 3), plan_value_str(w->phase),
                                  wheel_bool(w->momentum))),
    };
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:21-24
struct plan_value wheel_swipe_record(const struct history_swipe_payload *s) {
    return plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(s->phase),
                                     plan_value_str(s->direction), wheel_number(s->amount),
                                     wheel_number(s->x), wheel_number(s->y)));
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:35-44
struct history history_new(const struct router *router) {
    struct route_entry_list entries = router_stack(router);
    struct history out = {};
    EACH (entry, entries) {
        PUSH(&out.stack, {entry->id, route_entry_location(entry)});
    }
    return out;
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// `before.ahead.last() == self.stack.last().map(|e| &e.1)`
static bool history_ahead_matches(const struct history *before, const struct history *self) {
    const struct slice *ahead = LAST(before->ahead);
    const struct u64_slice_pair *top = LAST(self->stack);
    if (!ahead)
        return !top;
    return top && slice_equal(*ahead, top->second);
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:46-69
void history_follow(struct history *self, struct history before) {
    size_t n = self->stack.count;
    size_t shared = n < before.stack.count ? n : before.stack.count;
    for (size_t i = 0; i < shared; i++) {
        if (self->stack.at[i].first != before.stack.at[i].first)
            return;
    }
    if (n == before.stack.count) {
        self->active = before.active;
    } else if (n < before.stack.count) {
        for (size_t i = before.stack.count; i > n; i--)
            PUSH(&before.ahead, before.stack.at[i - 1].second);
    } else if (n == before.stack.count + 1 && history_ahead_matches(&before, self)) {
        POP(&before.ahead);
    } else {
        return;
    }
    self->ahead = before.ahead;
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:71-73
struct u64_option history_visit(const struct history *self) {
    const struct u64_slice_pair *last = LAST(self->stack);
    return last ? (struct u64_option){true, last->first} : (struct u64_option){};
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:75-78
uint32_t history_offered(const struct history *self, uint32_t allowed) {
    uint32_t directions = (self->stack.count > 1 ? BACK : 0) | (self->ahead.count ? FORWARD : 0);
    return allowed & directions;
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// The directions that a navigation-history value of the root names.
static uint32_t history_word_directions(void *context, struct slice word) {
    (void)context;
    if (slice_is(word, "back"))
        return BACK;
    if (slice_is(word, "forward"))
        return FORWARD;
    if (slice_is(word, "back forward"))
        return BACK | FORWARD;
    return 0;
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:84-103
static uint32_t core_engine_core_engine_history_directions(struct core_engine_core_engine *self) {
    if (!self->view.sites.roots.count || !self->session.some)
        return 0;
    struct slot_id id = self->view.sites.roots.at[0];
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct text_node_option root = reader_projection_get(&reader, id);
    if (!root.some)
        return 0;
    struct set *columns = properties_properties_carried(&root.value.properties);
    const struct columns_value *value =
        columns ? columns->get(columns->self, GENERATED_PROP_ID_NAVIGATION_HISTORY) : nullptr;
    if (value && value->kind == COLUMNS_VALUE_STR)
        return scene_delta_text_with_str_u32(&value->str, history_word_directions, nullptr);
    return BACK | FORWARD;
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:105-107
bool core_engine_core_engine_back_withheld(struct core_engine_core_engine *self) {
    return (core_engine_core_engine_history_directions(self) & BACK) == 0;
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:109-145
void core_engine_core_engine_publish_history(struct core_engine_core_engine *self,
                                             struct scene_tables *tables,
                                             const struct node_numbers *numbers) {
    if (!self->view.sites.history_policy && !self->view.entries.history)
        return;
    uint32_t allowed = core_engine_core_engine_history_directions(self);
    if (self->view.sites.history_policy) {
        EACH (entry, tables->sides.entries) {
            entry->value.first.back_withheld = (uint32_t)((allowed & BACK) == 0);
        }
    }
    struct history *history = self->view.entries.history;
    if (!history || !tables->roots.count)
        return;
    struct slot_id_option id = node_numbers_id(numbers, tables->roots.at[0]);
    if (!id.some)
        return;
    struct pointer_target_slice_pair *pointer =
        u64_pointer_target_slice_pair_map_get(tables->sides.pointer_targets, tables->roots.at[0]);
    if (!pointer)
        return;
    if (!self->session.some)
        UNREACHABLE("mounted root");
    struct state_session *session = &self->session.value;
    bool follows_router = state_session_handler(session, id.value, EVENT_KIND_NAVIGATE).some;
    if (!follows_router) {
        EACH (entry, tables->sides.entries) {
            follows_router |= entry->value.first.outlet != 0;
        }
    }
    // A new guard can offer Back before the host acknowledges its mounts.
    // Gesture begin and release still require the acknowledged pair.
    if (follows_router && (allowed & BACK) != 0 && history->stack.count > 1) {
        struct back_guard_option guard = core_engine_core_engine_resolve_back_guard(self, false);
        if (guard.some && guard.value.kind == BACK_GUARD_DISABLED)
            allowed &= ~BACK;
    }
    pointer->first.history = history_offered(history, follows_router ? allowed : 0);
    struct u64_option visit = history_visit(history);
    pointer->first.history_visit = visit.some ? visit.value : 0;
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:147-153
void core_engine_core_engine_retire_swipe(struct core_engine_core_engine *self) {
    struct history *history = self->view.entries.history;
    if (!history || !history->active.some)
        return;
    struct scene_target target = history->active.value.first;
    if (!core_engine_core_engine_live_native_slot(self, target, true).some)
        history->active = (struct scene_target_u32_pair_option){};
}
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// wheel.rs:155-252
enum verdict core_engine_core_engine_history_swipe(struct core_engine_core_engine *self,
                                                   struct scene_target target, uint64_t visit,
                                                   struct slice value, struct api_write_list *writes) {
    enum event_kind event = EVENT_KIND_HISTORYSWIPE;
    struct history_swipe_payload_option parsed = history_swipe_payload_parse(value);
    if (!parsed.some)
        return VERDICT_APP_REFUSED;
    const struct history_swipe_payload *swipe = &parsed.value;
    struct slot_id_option found = core_engine_core_engine_live_native_slot(self, target, true);
    if (!found.some)
        return VERDICT_DROPPED;
    struct slot_id id = found.value;
    struct history *history = self->view.entries.history;
    if (!history)
        return VERDICT_DROPPED;
    if (!self->session.some)
        UNREACHABLE("mounted root");
    struct state_session *session = &self->session.value;
    struct u64_option now = history_visit(history);
    if (!state_session_handler(session, id, event).some || !now.some || now.value != visit)
        return VERDICT_DROPPED;
    bool back = slice_is(swipe->direction, "back");
    uint32_t direction = back ? BACK : FORWARD;
    struct slice phase = swipe->phase;
    // A surviving view can report the next phase on a newer revision.
    struct scene_target_u32_pair_option owner = {true, {{0, target.node, target.generation}, direction}};
    struct scene_target_u32_pair_option active = {};
    if (slice_is(phase, "began")) {
        active = owner;
    } else if (slice_is(phase, "changed") && scene_target_u32_pair_option_equal(history->active, owner)) {
        active = owner;
    } else if ((slice_is(phase, "cancelled") || slice_is(phase, "ended"))
               && scene_target_u32_pair_option_equal(history->active, owner)) {
        active = (struct scene_target_u32_pair_option){};
    } else {
        return VERDICT_DROPPED;
    }
    struct back_guard_option guard = {};
    if (slice_is(phase, "began") || slice_is(phase, "ended")) {
        if (back)
            guard = core_engine_core_engine_find_active_back_guard(self);
        if ((history_offered(history, core_engine_core_engine_history_directions(self)) & direction) == 0
            || (guard.some && guard.value.kind == BACK_GUARD_DISABLED)) {
            self->view.entries.history->active = (struct scene_target_u32_pair_option){};
            return VERDICT_DROPPED;
        }
    }
    struct plan_value record = wheel_swipe_record(swipe);
#if EXACT_INVOKERS
    bool open = false;
#endif
    enum verdict result;
    if (slice_is(phase, "ended")) {
        struct slice url = back ? history->stack.at[history->stack.count - 2].second : *LAST(history->ahead);
        struct history_step step = {};
        if (guard.some && guard.value.kind == BACK_GUARD_PRESS) {
            step.kind = HISTORY_STEP_GUARD;
            step.guard = guard.value.press;
        }
#if EXACT_INVOKERS
        else if (guard.some && guard.value.kind == BACK_GUARD_MODAL) {
            step.kind = HISTORY_STEP_MODAL;
            step.modal = &open;
        }
#endif
        else if (state_session_handler(session, id, EVENT_KIND_NAVIGATE).some) {
            step.kind = HISTORY_STEP_NAVIGATE;
            step.navigate = plan_value_str(url);
        } else {
            struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(session);
            if (!read.some)
                UNREACHABLE("route");
            struct core_route_routes *routes = read.value.first;
            struct router_option current = core_route_routes_router(routes, read.value.second);
            if (!current.some)
                UNREACHABLE("settled router");
            const struct route_table *table = checked_table_deref(&routes->tables->table);
            struct router next =
                back ? core_engine_core_engine_back_step(self, table, current.value)
                     : router_push(table, current.value, core_route_routes_resolve_redirect(routes, url))
                           .first;
            step.kind = HISTORY_STEP_ROUTE;
            step.route = core_route_routes_value(routes, &next);
        }
        struct f64_option sample = core_engine_core_engine_prepare_input(self);
        struct u32_list_action_fault_u32_event_error_trap_result dispatched = {};
        dispatched.ok = state_session_dispatch_history(&self->session.value, id, record, step, sample,
                                                       &dispatched.value, &dispatched.error);
        result =
            core_engine_core_engine_finish_input(self, id, event, (struct u32_option){}, dispatched, writes);
    } else {
        // A refused release can still be cancelled until the next begin, even when that replacement also fails.
        if (slice_is(phase, "began"))
            self->view.entries.history->active = (struct scene_target_u32_pair_option){};
        result = core_engine_core_engine_deliver_action_args(self, id, event,
                                                             LIST_OF(struct plan_value_list, record), writes);
    }
    if (self->view.entries.history) {
        struct history *current = self->view.entries.history;
        struct u64_option current_visit = history_visit(current);
        if (result == VERDICT_ACCEPTED && current_visit.some && current_visit.value == visit) {
            current->active = active;
#if EXACT_INVOKERS
            if (open && guard.some && guard.value.kind == BACK_GUARD_MODAL)
                dialog_state_queue_back(&self->view.dialogs, guard.value.modal.source,
                                        guard.value.modal.target);
#endif
        }
    }
    return result;
}
#endif
