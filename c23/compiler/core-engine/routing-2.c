// engine/core-engine/src/routing.rs
#include "core-engine.h"
#include "publisher.h"
#include "router-refusal.h"

static bool routing_live(struct state_session *session, struct slot_id slot) {
    struct reader_projection reader = state_session_reader(session);
    return reader_projection_get(&reader, slot).some;
}

static struct state_session *routing_mounted(struct core_engine_core_engine *self) {
    if (!self->session.some)
        UNREACHABLE("mounted target");
    return &self->session.value;
}

static struct slice_option routing_spell_location(void *context, const struct router *router) {
    return routing_spelled(context, router);
}

#if CORE_ENGINE_DEVELOPMENT
// A router check and the action refusal that consumes it run on the same thread.
static thread_local struct slice_option last_router_refusal;

struct slice_option routing_take_router_refusal(void) {
    return TAKE(&last_router_refusal);
}

static struct slice_option routing_refusal(const struct plan *plan, struct router_option router) {
    const struct route_entry *top = router.some ? router_top(&router.value) : nullptr;
    if (!top)
        return (struct slice_option){};
    struct slice url = route_entry_location(top);
    struct slice canonical;
    struct model_refusal refusal;
    if (core_route_canonical_url(plan, (struct slice_option){true, url}, &canonical, &refusal))
        return (struct slice_option){};
    return (struct slice_option){true, format("the location table refuses `{}` (route `{}`): {}",
                                              url, top->name, model_refusal_text(&refusal))};
}
#endif

static bool routing_location_checked(const struct plan *plan, struct core_route_routes *routes,
                                     const struct plan_value *value) {
    struct slice_option_option spelling =
        core_route_routes_spelled(routes, value, routing_spell_location, (void *)plan);
    bool ok = spelling.some && spelling.value.some;
#if CORE_ENGINE_DEVELOPMENT
    if (ok) {
        last_router_refusal = (struct slice_option){};
    } else {
        clear_at_end(&last_router_refusal, sizeof last_router_refusal);
        last_router_refusal = routing_refusal(plan, core_route_routes_router(routes, value));
    }
#endif
    return ok;
}

// The steps of the navigations that go and reset run: each reads the location through the context.
static struct router routing_step_go(void *context, struct core_route_routes *routes, struct router router) {
    const struct slice *location = context;
    return router_go(&routes->tables->table.table, router,
                     core_route_routes_resolve_redirect(routes, *location))
        .first;
}

static struct router routing_step_reset(void *context, struct core_route_routes *routes,
                                        struct router router) {
    const struct slice *location = context;
    return router_reset(&routes->tables->table.table, router,
                        core_route_routes_resolve_redirect(routes, *location))
        .first;
}

static bool routing_handles_navigate(void *context, struct slot_id id) {
    return state_session_handler(context, id, EVENT_KIND_NAVIGATE).some;
}

static struct u64_slot_id_pair *routing_first_gone(struct state_session *session,
                                                   struct u64_slot_id_pair_list *list) {
    for (uint32_t i = 0; i < list->count; i++)
        if (!routing_live(session, list->at[i].second))
            return &list->at[i];
    return nullptr;
}

static bool routing_has_sheet_option(const struct plan *plan, uint32_t route) {
    for (uint32_t i = 0; i < plan->route_sheet_options.count; i++) {
        const struct route_sheet_options_row *option = &plan->route_sheet_options.at[i];
        if (option->route + 1 == route && plan_str(plan, option->undimmed).length != 0)
            return true;
    }
    return false;
}

// Another visit of the same modal group that stands below the root in the stack.
static bool routing_modal_sibling_below(const struct routing_entries *entries, struct scene_entry root) {
    EACH (e, entries->rows) {
        if (e->value.first.modal_group == root.modal_group
            && scene_entry_stack_order(&e->value.first) < scene_entry_stack_order(&root))
            return true;
    }
    return false;
}

// routing.rs:436-439
void routing_link(struct core_plan_links *links) {
    if (links->routes.some)
        links->routes.value = routing_checked(links->routes.value);
}

// routing.rs:446-461
struct route_links routing_checked(struct route_links routes) {
    routes.location = routing_location_checked;
    return routes;
}

// routing.rs:468-471
bool core_engine_core_engine_requests_changed(struct core_engine_core_engine *self) {
    return self->session.some && state_session_pane_requests_changed(&self->session.value);
}

// The router of the session's committed route, as the closure `router()` of reproject reads it.
static struct router_option routing_current_router(struct state_session *session) {
    struct core_route_routes_ref_plan_value_ref_pair_option route = state_session_route(session);
    if (!route.some)
        return (struct router_option){};
    return core_route_routes_router(route.value.first, route.value.second);
}

// routing.rs:476-520
void core_engine_core_engine_reproject(struct core_engine_core_engine *self, struct viewport_geometry geom) {
    if (!self->session.some)
        UNREACHABLE("committed session");
    covered_covered_clear(&self->view.covered);
    struct state_session *session = &self->session.value;
    struct slice_routing_entries_pair_option projected = routing_projection(self->plan, session, geom);
    if (!projected.some)
        return;
    struct routing_entries *entries = &self->view.entries;
    struct routing_entries next = projected.value.second;
    EACH (held, entries->undimmed) {
        if (!routing_live(session, held->second))
            continue;
        struct scene_entry_slice_pair *now = u64_scene_entry_slice_pair_map_get(next.rows, held->first);
        if (!now || now->first.modal_group == 0)
            continue;
        struct scene_entry_slice_pair *before =
            u64_scene_entry_slice_pair_map_get(entries->rows, held->first);
        if (!before)
            UNREACHABLE("routing row is absent");
        if (now->first.route == before->first.route)
            routing_entries_interaction(&next, held->first, held->second, true);
    }
#if EXACT_NATIVE
    if (entries->search.some && routing_live(session, entries->search.value.slot)) {
        struct router_option current = routing_current_router(session);
        if (current.some)
            routing_entries_project_search(&next, entries->search.value, &current.value);
    }
#endif
    if (entries->inspector.some && routing_live(session, entries->inspector.value.slot)) {
        struct visit_placement held = entries->inspector.value;
        struct router_option current = routing_current_router(session);
        struct u64_u64_pair_option pair = {};
        if (current.some)
            pair = routing_inspected_pair(&current.value, &next, self->plan);
        if (pair.some && pair.value.first == held.source && pair.value.second == held.visit)
            routing_entries_attach(&next, held);
    }
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    // Rust takes the old history in every case, so the take runs before the test.
    struct history *before = entries->history;
    entries->history = nullptr;
    if (next.history && before)
        history_follow(next.history, *before);
#endif
    self->url = projected.value.first;
    self->view.entries = next;
    state_session_pane_requests_projected(session);
}

#if EXACT_NATIVE
static const struct slice PREVENT_DEFAULT = TEXT("preventDefault");

// routing.rs:525-538
struct verdict_option core_engine_core_engine_press_before_link(struct core_engine_core_engine *self,
                                                                struct slot_id id,
                                                                struct api_write_list *writes) {
    struct state_session *session = routing_mounted(self);
    if (!state_session_handler(session, id, EVENT_KIND_PRESS).some)
        return (struct verdict_option){};
    state_session_drain_named_commands(session, PREVENT_DEFAULT);
    enum verdict verdict = core_engine_core_engine_deliver_action(self, id, EVENT_KIND_PRESS,
                                                                  (struct plan_value_option){}, writes);
    session = routing_mounted(self);
    bool prevented = state_session_drain_named_commands(session, PREVENT_DEFAULT).count != 0;
    if (!(prevented || verdict != VERDICT_ACCEPTED))
        return (struct verdict_option){};
    return (struct verdict_option){true, verdict};
}
#endif

// routing.rs:540-562
enum verdict core_engine_core_engine_navigate_link(struct core_engine_core_engine *self, struct slot_id id,
                                                   struct slice value, struct slice_option link_target,
                                                   struct api_write_list *writes) {
    struct state_session *session = routing_mounted(self);
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option handler =
        reader_projection_ancestor(&reader, id, routing_handles_navigate, session);
    // A Mac window owns its route. Only local navigation goes to the source's router.
    if (link_target.some && (EXACT_HOST_APPKIT || !handler.some)) {
        struct verdict_option opened =
            core_engine_core_engine_open_link_target(self, value, link_target.value);
        if (opened.some)
            return opened.value;
    }
    if (handler.some)
        return core_engine_core_engine_deliver_action(self, handler.value, EVENT_KIND_NAVIGATE,
                                                      (struct plan_value_option){true, plan_value_str(value)},
                                                      writes);
    return core_engine_core_engine_go(self, value, writes);
}

// routing.rs:564-571
enum verdict core_engine_core_engine_go(struct core_engine_core_engine *self, struct slice location,
                                        struct api_write_list *writes) {
    return core_engine_core_engine_navigate(self, routing_step_go, &location, writes);
}

// routing.rs:604-618
enum verdict core_engine_core_engine_reset_to(struct core_engine_core_engine *self, struct slice location,
                                              bool broadcast) {
    struct api_write_list writes = {};
    enum verdict verdict = core_engine_core_engine_navigate(self, routing_step_reset, &location, &writes);
    if (broadcast && verdict == VERDICT_ACCEPTED && core_engine_core_engine_record_reset(self)) {
        if (!self->session.some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        state_session_discard_launches(&self->session.value);
        core_engine_core_engine_broadcast_auth_fence_if_attached(self);
    }
    core_engine_core_engine_record(self, (struct api_cause){API_CAUSE_OPEN, .open = self->url}, verdict,
                                   writes);
    return verdict;
}

// routing.rs:622-651
void core_engine_core_engine_expire_placements(struct core_engine_core_engine *self) {
    if (self->session.some) {
        struct state_session *session = &self->session.value;
        for (;;) {
            struct u64_slot_id_pair *gone = routing_first_gone(session, &self->view.entries.undimmed);
            if (!gone)
                break;
            uint64_t visit = gone->first;
            struct slot_id slot = gone->second;
            routing_entries_interaction(&self->view.entries, visit, slot, false);
            covered_covered_clear(&self->view.covered);
            host_publication_changed(&self->view.status, true);
        }
#if EXACT_NATIVE
        if (self->view.entries.search.some && !routing_live(session, self->view.entries.search.value.slot)) {
            core_engine_core_engine_reproject(self, window_state_split_geometry(&self->window));
            host_publication_changed(&self->view.status, true);
        }
#endif
    }
    if (!self->view.entries.inspector.some || !self->session.some)
        return;
    struct visit_placement held = self->view.entries.inspector.value;
    if (!routing_live(&self->session.value, held.slot)) {
        routing_entries_detach(&self->view.entries, held.visit);
        covered_covered_clear(&self->view.covered);
        host_publication_changed(&self->view.status, true);
    }
}

// routing.rs:660-696
enum verdict core_engine_core_engine_set_sheet_interaction(struct core_engine_core_engine *self,
                                                           uint64_t visit, struct content_owner_id owner,
                                                           bool live) {
    core_engine_core_engine_drain(self);
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, owner.node, owner.generation);
    if (!shown.some)
        return VERDICT_IDLE;
    struct slot_id slot = shown.value.second;
#if EXACT_NATIVE
    const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
#else
    const struct snapshot_snapshot *scene = publisher_snapshot(&self->view.scene);
#endif
    struct scene_entry_slice_pair *top =
        u64_scene_entry_slice_pair_map_get(scene_entry_of(&scene->sides), visit);
    if (!top)
        return VERDICT_IDLE;
    struct scene_entry root = top->first;
    struct scene_entry_slice_pair *held = u64_scene_entry_slice_pair_map_get(self->view.entries.rows, visit);
    if (root.node != owner.node || root.modal_group == 0
        || !(held && held->first.modal_group == root.modal_group && held->first.route == root.route
             && scene_entry_presenter_live(&held->first) != live)
        || !routing_has_sheet_option(self->plan, root.route)
        || routing_modal_sibling_below(&self->view.entries, root))
        return VERDICT_IDLE;
    routing_entries_interaction(&self->view.entries, visit, slot, live);
    covered_covered_clear(&self->view.covered);
    host_publication_changed(&self->view.status, true);
    return VERDICT_ACCEPTED;
}

// routing.rs:700-755
enum verdict core_engine_core_engine_set_search_selection(struct core_engine_core_engine *self,
                                                          uint64_t visit, struct content_owner_id field,
                                                          bool active) {
#if !EXACT_NATIVE
    (void)self;
    (void)visit;
    (void)field;
    (void)active;
    return VERDICT_IDLE;
#else
    core_engine_core_engine_drain(self);
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, field.node, field.generation);
    if (!shown.some)
        return VERDICT_IDLE;
    struct slot_id slot = shown.value.second;
    const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
    struct chrome_item_slice_pair *chrome =
        u64_chrome_item_slice_pair_map_get(chrome_item_of(&scene->sides), field.node);
    if (!chrome)
        return VERDICT_IDLE;
    const struct chrome_item *item = &chrome->first;
    struct u64_scene_entry_slice_pair_map rows = scene_entry_of(&scene->sides);
    const struct scene_entry *source = nullptr;
    EACH (e, rows) {
        if (e->value.first.node == item->route) {
            source = &e->value.first;
            break;
        }
    }
    if (!source)
        return VERDICT_IDLE;
    struct scene_entry_slice_pair *detail_pair = u64_scene_entry_slice_pair_map_get(rows, visit);
    if (!detail_pair)
        return VERDICT_IDLE;
    const struct scene_entry *detail = &detail_pair->first;
    struct visit_placement report = {.visit = visit, .source = source->visit, .slot = slot};
    struct visit_placement_option prior = self->view.entries.search;
    if (active == (prior.some && visit_placement_equal(prior.value, report)))
        return VERDICT_IDLE;
    if (active
        && ((item->flags & 4) == 0 || source->column != 0 || detail->column != 1
            || source->outlet != detail->outlet || source->modal_group != 0 || detail->modal_group != 0))
        return VERDICT_IDLE;
    self->view.entries.search =
        active ? (struct visit_placement_option){true, report} : (struct visit_placement_option){};
    if (detail->column != 0)
        return VERDICT_IDLE;
    core_engine_core_engine_reproject(self, window_state_split_geometry(&self->window));
    host_publication_changed(&self->view.status, true);
    return VERDICT_ACCEPTED;
#endif
}
