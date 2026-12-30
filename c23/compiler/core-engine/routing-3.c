// engine/core-engine/src/routing.rs
#include "core-engine.h"
#include "publisher.h"

static struct visit_placement_option core_engine_core_engine_live_inspector(
    struct core_engine_core_engine *self);
static enum verdict core_engine_core_engine_commit_router(struct core_engine_core_engine *self,
                                                          struct plan_value value, struct f64_option sample,
                                                          struct api_write_list *writes, bool _forced);
struct u64_slice_pair_option core_engine_core_engine_tab_return(struct core_engine_core_engine *self);

// routing.rs:758-804
enum verdict core_engine_core_engine_attach_inspector(struct core_engine_core_engine *self, uint64_t visit,
                                                      struct content_owner_id owner, bool attached) {
    core_engine_core_engine_drain(self);
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, owner.node, owner.generation);
    if (!shown.some)
        return VERDICT_IDLE;
    struct state_session *session = shown.value.first;
    struct slot_id slot = shown.value.second;
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(session);
    if (!read.some)
        return VERDICT_IDLE;
    struct router_option router = core_route_routes_router(read.value.first, read.value.second);
    if (!router.some)
        return VERDICT_IDLE;
    struct u64_u64_pair_option inspected =
        routing_inspected_pair(&router.value, &self->view.entries, self->plan);
    if (!inspected.some)
        return VERDICT_IDLE;
    uint64_t detail = inspected.value.first, top = inspected.value.second;
#if EXACT_NATIVE
    const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *scene = publisher_snapshot(&self->view.scene);
#endif
    const struct scene_entry *row = snapshot_snapshot_entry(scene, visit);
    if (top != visit || !row || row->node != owner.node)
        return VERDICT_IDLE;
    struct visit_placement report = {visit, detail, slot};
    struct routing_entries *entries = &self->view.entries;
    bool was_attached = entries->inspector.some && visit_placement_equal(entries->inspector.value, report);
    if (attached == was_attached)
        return VERDICT_IDLE;
    if (attached)
        routing_entries_attach(entries, report);
    else
        routing_entries_detach(entries, visit);
    covered_covered_clear(&self->view.covered);
    host_publication_changed(&self->view.status, true);
    return VERDICT_ACCEPTED;
}

// routing.rs:806-810
static struct visit_placement_option core_engine_core_engine_live_inspector(
    struct core_engine_core_engine *self) {
    struct visit_placement_option none = {};
    if (!self->view.entries.inspector.some || !self->session.some)
        return none;
    struct visit_placement held = self->view.entries.inspector.value;
    struct reader_projection reader = state_session_reader(&self->session.value);
    if (!reader_projection_get(&reader, held.slot).some)
        return none;
    return (struct visit_placement_option){true, held};
}

// routing.rs:813-817
struct u64_option core_engine_core_engine_inspected_detail(struct core_engine_core_engine *self,
                                                           uint64_t top) {
    struct visit_placement_option live = core_engine_core_engine_live_inspector(self);
    if (live.some && live.value.visit == top)
        return (struct u64_option){true, live.value.source};
    return (struct u64_option){};
}

#if EXACT_NATIVE || EXACT_IOS
// The visit stops at the first pending item, so it reports whether any item is pending.
static bool routing_no_pending(void *context, struct pending_item item) {
    (void)context;
    (void)item;
    return false;
}

// The visits that a Back traversal may leave: those in the destination's outlet, column, modal
// group and presented stack, which are not back-guarded.
struct traverse_leave {
    const struct snapshot_snapshot *scene;
    uint32_t outlet;
    const struct scene_entry *target;
};

static bool traverse_can_leave(void *context, uint64_t id) {
    const struct traverse_leave *leave = context;
    const struct scene_entry *row = snapshot_snapshot_entry(leave->scene, id);
    return row && row->outlet == leave->outlet && row->column == leave->target->column
           && row->modal_group == leave->target->modal_group
           && row->presented_stack == leave->target->presented_stack && !scene_entry_back_guarded(row);
}

// routing.rs:820-874
enum verdict core_engine_core_engine_traverse(struct core_engine_core_engine *self,
                                              struct acknowledgement shown, uint32_t outlet, uint64_t source,
                                              uint64_t destination, struct api_write_list *writes) {
    if (outlet == 0 || host_publication_recovering(&self->view.status)
        || host_publication_routed(&self->view.status))
        return VERDICT_DROPPED;
    if (!self->session.some)
        return VERDICT_DROPPED;
    struct state_session *session = &self->session.value;
    // Two edits can cancel without publishing a revision. Check for an actual delta.
    const struct core_session *core = state_session_core(session);
    struct scene_base base = core_session_scene_base(core);
    uint64_t settled = base.frozen.some ? base.frozen.value : base.acknowledged;
    if (base.head != settled) {
        struct bool_option pending = core_session_visit_pending(core, routing_no_pending, nullptr);
        if (!pending.some || !pending.value)
            return VERDICT_DROPPED;
    }
    // The outlet can own a shared Back control outside every keyed page.
#if EXACT_NATIVE || !EXACT_CORE_PRODUCT
    if (self->view.sites.back_guards && core_engine_core_engine_find_active_back_guard(self).some)
        return VERDICT_DROPPED;
#endif
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(session);
    if (!read.some)
        return VERDICT_DROPPED;
    struct core_route_routes *routes = read.value.first;
    struct router_option found = core_route_routes_router(routes, read.value.second);
    if (!found.some)
        UNREACHABLE("settled router");
    struct router router = found.value;
    {
#if EXACT_NATIVE
        const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
#else
        const struct snapshot_snapshot *scene = publisher_snapshot(&self->view.scene);
#endif
        const struct scene_entry *target = snapshot_snapshot_entry(scene, destination);
        if (!target)
            return VERDICT_DROPPED;
        struct scene_header h = scene->header;
        struct traverse_leave leave = {scene, outlet, target};
        if (!acknowledgement_equal(shown, acknowledgement_new(h.session, h.revision, h.generation))
            || target->outlet != outlet
            || !router_traverse_back(&router, source, destination, traverse_can_leave, &leave))
            return VERDICT_DROPPED;
    }
    struct plan_value value = core_route_routes_value(routes, &router);
    struct f64_option sample = core_engine_core_engine_sample_turn_clock(self);
    return core_engine_core_engine_commit_router(self, value, sample, writes, false);
}
#endif

// What Back reads before it navigates: the live inspector, and the tab that returns to the first.
struct back_step_state {
    struct visit_placement_option inspector;
    struct u64_slice_pair_option tab;
};

static struct back_step_state routing_back_state(struct core_engine_core_engine *self) {
    struct back_step_state state = {};
    state.inspector = core_engine_core_engine_live_inspector(self);
    state.tab = core_engine_core_engine_tab_return(self);
    return state;
}

static struct router routing_back_with(const struct back_step_state *state, const struct route_table *table,
                                       struct router router) {
    if (state->inspector.some) {
        const struct route_entry *top = router_top(&router);
        if (top && top->id == state->inspector.value.visit)
            return router_dismiss_group(table, router, state->inspector.value.source).first;
    }
    if (state->tab.some)
        return router_select(table, router, state->tab.value.second).first;
    return router_back(table, router).first;
}

// routing.rs:886-902
struct router core_engine_core_engine_back_step(struct core_engine_core_engine *self,
                                                const struct route_table *arg1, struct router arg2) {
    struct back_step_state state = routing_back_state(self);
    return routing_back_with(&state, arg1, arg2);
}

// Back as a navigation step: the table is the one of the routes being read.
static struct router routing_back_navigate(void *context, struct core_route_routes *routes,
                                           struct router router) {
    return routing_back_with(context, checked_table_deref(&routes->tables->table), router);
}

// routing.rs:877-884
enum verdict core_engine_core_engine_back(struct core_engine_core_engine *self,
                                          struct api_write_list *writes) {
    struct back_step_state state = routing_back_state(self);
    return core_engine_core_engine_navigate(self, routing_back_navigate, &state, writes);
}

// The step that dismisses the modal group whose root visit is the context.
static struct router routing_dismiss_step(void *context, struct core_route_routes *routes,
                                          struct router router) {
    const uint64_t *visit = context;
    return router_dismiss_group(checked_table_deref(&routes->tables->table), router, *visit).first;
}

// routing.rs:913-922
enum verdict core_engine_core_engine_dismiss_modal_writes(struct core_engine_core_engine *self,
                                                          uint64_t modal_root_visit,
                                                          struct api_write_list *writes) {
    return core_engine_core_engine_navigate(self, routing_dismiss_step, &modal_root_visit, writes);
}

// routing.rs:955-975
// Apply the router's next value through the transactional route setter.
enum verdict core_engine_core_engine_navigate(struct core_engine_core_engine *self,
                                              struct router (*step)(void *context, struct core_route_routes *,
                                                                    struct router),
                                              void *context, struct api_write_list *writes) {
    struct f64_option sample = core_engine_core_engine_sample_turn_clock(self);
    if (!self->session.some)
        UNREACHABLE("open document");
    struct state_session *session = &self->session.value;
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(session);
    if (!read.some)
        return VERDICT_COMMIT_REFUSED;
    struct core_route_routes *routes = read.value.first;
    struct router_option found = core_route_routes_router(routes, read.value.second);
    if (!found.some)
        UNREACHABLE("settled router");
    struct router next = step(context, routes, found.value);
    struct plan_value value = core_route_routes_value(routes, &next);
    if (plan_value_equal(&value, read.value.second))
        return VERDICT_ACCEPTED;
    return core_engine_core_engine_commit_router(self, value, sample, writes, false);
}

// routing.rs:977-1003
static enum verdict core_engine_core_engine_commit_router(struct core_engine_core_engine *self,
                                                          struct plan_value value, struct f64_option sample,
                                                          struct api_write_list *writes, bool _forced) {
    (void)_forced;
    if (!self->session.some)
        UNREACHABLE("open document");
    struct state_session *session = &self->session.value;
    struct action_fault_u32_event_error_trap error = {};
    if (!state_session_set_route(session, value, sample, &error))
        return VERDICT_COMMIT_REFUSED;
    if (!self->plan->router.some)
        UNREACHABLE("router slot");
    uint32_t slot = self->plan->router.value;
    const struct plan_value *written = state_session_slot(session, slot);
    if (!written)
        UNREACHABLE("router slot value");
    PUSH(writes, journal_write(self->plan, slot, written));
    core_engine_core_engine_reproject(self, window_state_split_geometry(&self->window));
    host_publication_changed(&self->view.status, true);
    core_engine_core_engine_sync_window_target(self);
    return VERDICT_ACCEPTED;
}

// The step that puts a restored router in place of the current one.
static struct router routing_restored_step(void *context, struct core_route_routes *routes,
                                           struct router current) {
    (void)routes;
    (void)current;
    return *(const struct router *)context;
}

// routing.rs:1010-1025
// Replace the router with a validated restored snapshot (`LLP 1212.000` D4,
// `LLP 1212.001` D2). When `force_hold` is true, forces a `set_route` turn even
// if the restored router equals the current one so Phase 2 guard evaluation seats
// `@route_hold = true` atomically.
enum verdict core_engine_core_engine_apply_restored_router(struct core_engine_core_engine *self,
                                                           struct router router, bool force_hold) {
    struct api_write_list writes = {};
    enum verdict verdict;
    if (force_hold) {
        struct f64_option sample = core_engine_core_engine_sample_turn_clock(self);
        if (!self->session.some)
            UNREACHABLE("open document");
        struct core_route_routes_ref_plan_value_ref_pair_option read =
            state_session_route(&self->session.value);
        if (!read.some)
            return VERDICT_COMMIT_REFUSED;
        struct plan_value value = core_route_routes_value(read.value.first, &router);
        verdict = core_engine_core_engine_commit_router(self, value, sample, &writes, true);
    } else {
        verdict = core_engine_core_engine_navigate(self, routing_restored_step, &router, &writes);
    }
    core_engine_core_engine_record(self, (struct api_cause){.kind = API_CAUSE_OPEN, .open = self->url},
                                   verdict, writes);
    return verdict;
}

// routing.rs:1029-1031
// Apply a sibling auth-fence reset locally without re-broadcasting (`LLP 1212.000` D4).
enum verdict core_engine_core_engine_apply_local_fence_reset(struct core_engine_core_engine *self,
                                                             struct slice location) {
    return core_engine_core_engine_reset_to(self, location, false);
}

// routing.rs:1052-1058
struct u64_slice_pair_option core_engine_core_engine_tab_return(struct core_engine_core_engine *self) {
    if (!self->window.back_to_first_tab || self->window.rooted)
        return (struct u64_slice_pair_option){};
    if (!self->session.some)
        return (struct u64_slice_pair_option){};
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(&self->session.value);
    if (!read.some)
        return (struct u64_slice_pair_option){};
    return core_route_routes_tab_return(read.value.first, read.value.second);
}

// routing.rs:1173-1192
bool core_engine_core_engine_record_reset(struct core_engine_core_engine *self) {
    bool guarded = self->plan->route_guards.count != 0;
#if EXACT_DATA_ACTOR || !EXACT_CORE_PRODUCT
    if (!guarded || !self->window.app)
        self->window.navigation_epoch += 1;
#endif
    // Retire launches before a later timer in this wake can issue a new one.
    if (guarded)
        core_engine_core_engine_discard_window_launches(self);
    core_engine_core_engine_drop_kept(self);
    if (self->window.app) {
        uint64_t previous = __atomic_fetch_add(&self->window.app->resets, 1, __ATOMIC_ACQ_REL);
        self->window.seen_resets = 1 + previous;
    }
    return guarded;
}

// routing.rs:1196-1203
// A `reset` ends a person's use of the app, so the next launch starts without kept answers.
// The stored image can hold some that this window never had.
void core_engine_core_engine_drop_kept(struct core_engine_core_engine *self) {
    if (kept_has_kept_declared(self->plan)) {
        if (!self->kept)
            self->kept = NEW(struct kept_store);
        struct kept_store *store = self->kept;
        store->dirty = true;
        store->image.entries.count = 0;
        store->sizes.count = 0;
    }
}
