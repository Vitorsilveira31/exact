// engine/core-engine/src/routing.rs
#include "core-engine.h"

static uint32_t routing_round_u32(float v);

// Pixels of a fixed-point length in 1/64 px: `(v / 64).max(0)` as u32.
static uint32_t routing_px(int32_t v) {
    int32_t px = v / 64;
    return px > 0 ? (uint32_t)px : 0;
}

// The entry of `visit` in the rows; the Rust index panics when it is absent.
static struct scene_entry *routing_row(struct u64_scene_entry_slice_pair_map rows, uint64_t visit) {
    struct scene_entry_slice_pair *pair = u64_scene_entry_slice_pair_map_get(rows, visit);
    if (!pair)
        UNREACHABLE("routing row is absent");
    return &pair->first;
}

#if EXACT_NATIVE
// The index of the first entry of `at` with `id`, or `count` when none.
static uint32_t routing_position(const struct route_entry *at, uint32_t count, uint64_t id) {
    uint32_t i = 0;
    while (i < count && at[i].id != id)
        i++;
    return i;
}
#endif

// The first tab whose name is the router's selected tab.
static const struct tab *routing_selected_tab(const struct router *router) {
    EACH (t, router->tabs)
        if (slice_equal(t->name, router->tab))
            return t;
    return nullptr;
}

#if EXACT_NATIVE
// Whether a tab root of the plan named `name`: with tabs, any tab row; without, the first route.
static bool routing_declared(const struct plan *plan, bool has_tabs, struct slice name) {
    if (has_tabs) {
        EACH (r, plan->routes)
            if (r->tab && slice_equal(plan_str(plan, r->name), name))
                return true;
        return false;
    }
    return plan->routes.count && slice_equal(plan_str(plan, plan->routes.at[0].name), name);
}
#endif

// Whether a route inspector row of the plan has the route `route - 1`.
static bool routing_is_inspector(const struct plan *plan, uint32_t route) {
    EACH (r, plan->route_inspectors)
        if (r->route + 1 == route)
            return true;
    return false;
}

#if EXACT_NATIVE
// routing.rs:31-57
void routing_entries_project_search(struct routing_entries *self, struct visit_placement search,
                                    const struct router *router) {
    const struct tab *tab = routing_selected_tab(router);
    if (!tab)
        return;
    uint32_t start = routing_position(tab->stack.at, tab->stack.count, search.source);
    if (start == tab->stack.count)
        return;
    const struct route_entry *pages = tab->stack.at + start;
    uint32_t page_count = tab->stack.count - start;
    uint32_t end = routing_position(pages, page_count, search.visit);
    if (end == page_count)
        return;
    self->search = (struct visit_placement_option){true, search};
    // A page opened from the results stays in front. A sheet still covers both.
    if (routing_row(self->rows, search.visit)->column != 0
        || routing_row(self->rows, search.visit)->modal_group != 0)
        return;
    for (uint32_t i = end + 1; i < page_count; i++)
        if (routing_row(self->rows, pages[i].id)->modal_group == 0)
            return;
    uint32_t last = routing_row(self->rows, search.visit)->order;
    for (uint32_t i = 1; i <= end; i++)
        routing_row(self->rows, pages[i].id)->order -= 1;
    routing_row(self->rows, search.source)->order = last;
}
#endif

// routing.rs:59-70
void routing_entries_interaction(struct routing_entries *self, uint64_t visit, struct slot_id slot,
                                 bool live) {
    uint32_t group = routing_row(self->rows, visit)->modal_group;
    EACH (e, self->rows) {
        struct scene_entry *row = &e->value.first;
        if (row->modal_group == group)
            *row = scene_entry_with_presenter_live(*row, live);
    }
    RETAIN(e, &self->undimmed, e->first != visit);
    if (live)
        PUSH(&self->undimmed, {visit, slot});
}

// routing.rs:72-78
void routing_entries_attach(struct routing_entries *self, struct visit_placement inspector) {
    // The first three partitions belong to the route's split columns.
    struct scene_entry *row = routing_row(self->rows, inspector.visit);
    row->column = 3;
    row->modal_group = 0;
    self->inspector = (struct visit_placement_option){true, inspector};
}

// routing.rs:80-85
void routing_entries_detach(struct routing_entries *self, uint64_t visit) {
    self->inspector = (struct visit_placement_option){};
    struct scene_entry *row = routing_row(self->rows, visit);
    row->column = 0;
    uint64_t next = visit == UINT64_MAX ? visit : visit + 1;
    row->modal_group = next > UINT32_MAX ? UINT32_MAX : (uint32_t)next;
}

// routing.rs:88-104
struct u64_u64_pair_option routing_inspected_pair(const struct router *router,
                                                  const struct routing_entries *entries,
                                                  const struct plan *plan) {
    const struct tab *tab = routing_selected_tab(router);
    if (!tab || tab->stack.count < 2)
        return (struct u64_u64_pair_option){};
    const struct route_entry *detail = &tab->stack.at[tab->stack.count - 2];
    const struct route_entry *info = &tab->stack.at[tab->stack.count - 1];
    struct scene_entry_slice_pair *base = u64_scene_entry_slice_pair_map_get(entries->rows, detail->id);
    struct scene_entry_slice_pair *panel = u64_scene_entry_slice_pair_map_get(entries->rows, info->id);
    if (!base || !panel)
        return (struct u64_u64_pair_option){};
    bool inspector = base->first.modal_group == 0 && base->first.column > 0
                     && (panel->first.presentation == SCENE_PRESENTATION_SHEET
                         || panel->first.presentation == SCENE_PRESENTATION_INSPECTOR)
                     && routing_is_inspector(plan, panel->first.route);
    if (!inspector)
        return (struct u64_u64_pair_option){};
    return (struct u64_u64_pair_option){true, {detail->id, info->id}};
}

// The location table's spelling of a router's top visit, which an action may have written
// in another spelling: `None` when the table refuses it. A router write is admitted by
// this rule and a committed router's URL is spelled by it.
// routing.rs:109-130
struct slice_option routing_spelled(const struct plan *plan, const struct router *router) {
#if EXACT_NATIVE
    // The router's tabs must all be declared by the location table.
    bool has_tabs = false;
    EACH (r, plan->routes)
        has_tabs |= r->tab;
    EACH (tab, router->tabs)
        if (!routing_declared(plan, has_tabs, tab->name))
            return (struct slice_option){};
#endif
    const struct route_entry *top = router_top(router);
    if (!top)
        return (struct slice_option){};
    struct slice url = {};
    struct model_refusal refusal = {};
    if (!core_route_canonical_url(plan, (struct slice_option){true, route_entry_location(top)}, &url,
                                  &refusal))
        return (struct slice_option){};
    return (struct slice_option){true, url};
}

// routing.rs:132-157
struct viewport_geometry routing_viewport_geometry_from_fold(struct constraints viewport,
                                                             const struct env_viewport_fold *fold,
                                                             uint32_t preferences) {
    uint32_t width_px = routing_px(viewport.width);
    struct viewport_geometry geometry = viewport_geometry_for_split(width_px, fold->cols, preferences);
    if (!geometry.dual_screen)
        return geometry;
    float vp_width = (float)viewport.width / 64.0f;
    struct f32_f32_f32_triple_option bounds = env_viewport_fold_vertical_split_bounds(fold, vp_width);
    if (!bounds.some)
        return geometry;
    uint32_t hinge_x = routing_round_u32(bounds.value.first);
    uint32_t hinge_end = routing_round_u32(bounds.value.second);
    uint32_t hinge_w = hinge_end > hinge_x ? hinge_end - hinge_x : 0;
    return viewport_geometry_with_separating_hinge(width_px, true, fold->separating || hinge_w == 0, hinge_x,
                                                   hinge_w);
}

// routing.rs:160-170
static uint32_t routing_round_u32(float v) {
    if (!isfinite(v) || v <= 0.0f)
        return 0;
    double x = (double)v + 0.5;
    if (x >= (double)UINT32_MAX)
        return UINT32_MAX;
    return (uint32_t)x;
}

// routing.rs:172-175
enum width_class routing_width_class(struct constraints viewport) {
    return viewport_geometry_width_class(viewport_geometry_new(routing_px(viewport.width), false));
}

// The committed scene reader's outlet `(x_px, width_px, rtl)` and whether any
// `navigationSplit="placeholder"` box is mounted (`LLP 1212.003` D1).
// routing.rs:179-215
struct u32_u32_bool_bool_tuple routing_outlet_geometry(struct state_session *session,
                                                       uint32_t fallback_width) {
    struct reader_projection reader = state_session_reader(session);
    uint32_t outlet_x = 0;
    uint32_t outlet_w = fallback_width;
    bool rtl = false;
    bool found_outlet = false;
    bool has_placeholder = false;
    for (uint32_t i = 0; i < reader_projection_len(&reader); i++) {
        struct text_node_option node = reader_projection_node_at(&reader, i);
        if (!node.some)
            continue;
        if (!found_outlet
            && properties_properties_string(&node.value.properties, STRING_PROPERTY_NAVIGATION_BACK).some) {
            if (node.value.layout.some) {
                const struct layout_output *layout = &node.value.layout.value;
                uint32_t w = routing_px(layout->rect.width);
                uint32_t x = routing_px(layout->rect.x);
                if (w > 0) {
                    outlet_x = x;
                    outlet_w = w;
                }
                rtl = layout->direction == VALUE_DIRECTION_RTL;
                found_outlet = true;
            }
        }
        if (!has_placeholder && helpers_is_split_placeholder(&node.value))
            has_placeholder = true;
    }
    return (struct u32_u32_bool_bool_tuple){outlet_x, outlet_w, rtl, has_placeholder};
}

// True iff resizing between `old` and `next` crosses any `plan.route_splits` `min_width`
// threshold (`LLP 1212.000` D2; zero work when `route_splits` is empty).
// routing.rs:219-228
bool routing_split_thresholds_crossed(const struct plan *plan, struct constraints old,
                                      struct constraints next) {
    if (!plan->route_splits.count)
        return false;
    uint32_t old_px = routing_px(old.width);
    uint32_t next_px = routing_px(next.width);
    EACH (s, plan->route_splits)
        if ((old_px >= s->min_width) != (next_px >= s->min_width))
            return true;
    return false;
}

// routing.rs:230-236
enum scene_presentation routing_scene_presentation(enum stack_presentation p) {
    switch (p) {
    case STACK_PRESENTATION_PUSH:
        return SCENE_PRESENTATION_PUSH;
    case STACK_PRESENTATION_SHEET:
    case STACK_PRESENTATION_MODAL_ON_COMPACT:
        return SCENE_PRESENTATION_SHEET;
    case STACK_PRESENTATION_FULL_SCREEN:
        return SCENE_PRESENTATION_FULL_SCREEN;
    }
    UNREACHABLE("stack presentation");
}

static struct slice_option routing_spell_for_projection(void *context, const struct router *router) {
    return routing_spelled(context, router);
}

static struct stack_presentation_option routing_requested_presentation(void *context, uint64_t visit) {
    return state_session_presentation_request(context, visit);
}

// The visit at `index` over the stacks of all tabs, in tab order; null past the last.
static const struct route_entry *routing_visit_at(const struct router *router, uint32_t index) {
    uint32_t i = 0;
    EACH (t, router->tabs)
        EACH (visit, t->stack)
            if (i++ == index)
                return visit;
    return nullptr;
}

// The modal group number of a visit whose root has `group`: one more, saturated to u32.
static uint32_t routing_modal_number(uint64_t group) {
    uint64_t next = group == UINT64_MAX ? group : group + 1;
    return next > UINT32_MAX ? UINT32_MAX : (uint32_t)next;
}

// routing.rs:242-380
struct slice_routing_entries_pair_option routing_projection(const struct plan *plan,
                                                            struct state_session *session,
                                                            struct viewport_geometry geom) {
    struct core_route_routes_ref_plan_value_ref_pair_option route = state_session_route(session);
    if (!route.some)
        return (struct slice_routing_entries_pair_option){true, {TEXT("/"), {}}};
    struct core_route_routes *routes = route.value.first;
    const struct plan_value *value = route.value.second;
    struct router_option found = core_route_routes_router(routes, value);
    if (!found.some)
        UNREACHABLE("validated router");
    struct router router = found.value;
    geom = state_session_hide_panes(session, geom);
    struct slice_option_option spelled =
        core_route_routes_spelled(routes, value, routing_spell_for_projection, (void *)plan);
    if (!spelled.some || !spelled.value.some)
        return (struct slice_routing_entries_pair_option){};
    struct slice url = spelled.value.value;
    struct routing_entries entries = {};
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    bool historyswipe = false;
    EACH (h, plan->handlers)
        if (h->event == EVENT_KIND_HISTORYSWIPE) {
            historyswipe = true;
            break;
        }
    if (historyswipe)
        entries.history = BOX(history_new(&router));
#endif
#if EXACT_NATIVE
    bool selected = false;
    EACH (r, routes->tables->table.table.routes) {
        if (r->tab && slice_equal(r->name, router.tab)) {
            selected = true;
            break;
        }
    }
#endif
    struct stack_presentation_list presentations = core_route_routes_presentations(routes);
    struct projected_visit_list projected = project_stacks_with_presentation_requests(
        &routes->tables->table.table, &router, presentations, state_session_split_panes(session, routes),
        geom, routing_requested_presentation, session);
#if EXACT_NATIVE
    struct u32_u32_map modal_group_counts = {};
#endif
    for (uint32_t order = 0; order < projected.count; order++) {
        const struct projected_visit *item = &projected.at[order];
        const struct route_entry *visit = routing_visit_at(&router, order);
        if (!visit)
            break;
        uint32_t modal_group = item->modal_group.some ? routing_modal_number(item->modal_group.value) : 0;
        struct scene_entry row =
            scene_entry_new(item->visit_id, 0, 0, order, routing_scene_presentation(item->presentation),
                            item->route, modal_group, item->column);
        row.presented_stack = item->presented_stack;
#if EXACT_NATIVE
        if (selected)
            row.order = item->presented_stack != 0 ? item->order : 0;
        if (modal_group == 0) {
            if (selected ? item->order > 0 : order > 0)
                u64_set_add(&entries.pushed, item->visit_id);
        } else {
            uint32_t *count = u32_u32_map_entry(&modal_group_counts, modal_group, nullptr);
            if (*count > 0)
                u64_set_add(&entries.pushed, item->visit_id);
            *count += 1;
        }
#endif
        u64_scene_entry_slice_pair_map_put(&entries.rows, item->visit_id,
                                           (struct scene_entry_slice_pair){row, visit->url});
    }
    struct u64_u64_pair_option pair = {};
    if (plan->route_inspectors.count)
        pair = routing_inspected_pair(&router, &entries, plan);
    if (pair.some)
        routing_row(entries.rows, pair.value.second)->presentation = SCENE_PRESENTATION_INSPECTOR;
    // The placeholder starts its own column on the selected tab. Portable
    // entries count from the first tab, native entries from the selected root.
    if (plan->route_splits.count) {
        struct u32_u32_bool_bool_tuple outlet = routing_outlet_geometry(session, geom.width_px);
        bool has_placeholder = outlet.fourth;
        bool hiding = PANES && viewport_geometry_hidden_panes(geom) != 0;
        if (has_placeholder || hiding || (EXACT_HOST_APPKIT && pair.some)) {
            struct active_split_layout active =
                project_active_split_layout(&router, projected, state_session_split_panes(session, routes),
                                            geom, outlet.first, outlet.second, outlet.third, has_placeholder);
            if (hiding && active_split_layout_pane_hidden(&active)) {
                uint32_t tab = projected.at[active.active_start].presented_stack;
                EACH (e, entries.rows) {
                    struct scene_entry *row = &e->value.first;
                    if (row->modal_group == 0 && row->column == 0 && row->presented_stack == tab)
                        *row = scene_entry_with_presenter_live(*row, true);
                }
            }
#if EXACT_HOST_APPKIT
            if (pair.some) {
                uint32_t column = routing_row(entries.rows, pair.value.first)->column;
                entries.inspector_column = (struct column_rect_option){};
                EACH (c, active.columns)
                    if (c->column == column) {
                        entries.inspector_column = (struct column_rect_option){true, *c};
                        break;
                    }
            }
#endif
            if (active.placeholder.some) {
                uint64_t placeholder_visit = PLACEHOLDER_VISIT_BIT | active.placeholder.value.first;
                struct scene_entry row = scene_entry_new(
                    placeholder_visit, 0, 0, (uint32_t)active.active_start, SCENE_PRESENTATION_PUSH,
                    active.placeholder.value.first, 0, active.placeholder.value.second);
                row.presented_stack = projected.at[active.active_start].presented_stack;
#if EXACT_NATIVE
                if (selected)
                    row.order = 0;
#endif
                u64_scene_entry_slice_pair_map_put(&entries.rows, placeholder_visit,
                                                   (struct scene_entry_slice_pair){row, {}});
            }
        }
    }
    return (struct slice_routing_entries_pair_option){true, {url, entries}};
}
