// engine/core-plan/src/state/guards.rs
#include "../shared.h"

bool guards_committed_reset(struct core_route_routes *routes, const struct plan_value *previous,
                            const struct plan_value *next);
bool guards_prepare_windows(struct core_route_routes *routes,
                            struct slice_plan_value_list_pair_list *commands,
                            struct action_fault_u32_event_error_trap *error);
bool guards_lower_guards(const struct plan *p, struct state_state *state,
                         bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error),
                         struct size_set *out, struct slice *error);
struct slice guards_guard_redirect_url(const struct plan *plan, const struct route_entry *asked,
                                       size_t target_idx);
struct single_verdict guards_eval_route_rules(const struct plan *plan, struct state_state *state,
                                              struct size_plan_value_map changes, struct size_set settled,
                                              struct image_option *scope, size_t route_idx);
struct slice_set_option guards_still_clean(const struct plan *plan, struct state_state *state,
                                           struct size_plan_value_map changes,
                                           const struct guards_settled *arg3, const struct router *router);
struct size_option guards_route_index(struct core_route_routes *routes, struct slice name);
struct slice_option guards_tab_root_name(const struct route_table *table, size_t idx);
bool guards_same_place(const struct router *a, const struct router *b);
struct guard_writes_option guards_evaluate_active_and_tabs(const struct plan *plan, struct state_state *state,
                                                           struct size_plan_value_map changes,
                                                           struct guards_settled *settled, bool boot);

// The guards answer for the route table of the routes value, which the link supplies (LLP 1212.001).
static bool guards_mount(bool (*launch)(const struct plan *, struct slice,
                                        struct core_route_routes_plan_value_pair *out, struct slice *error),
                         const struct plan *p, struct slice location,
                         struct core_route_routes_mut_plan_value_pair *out, struct slice *error) {
    struct core_route_routes_plan_value_pair launched = {};
    if (!launch(p, location, &launched, error))
        return false;
    *out = (struct core_route_routes_mut_plan_value_pair){BOX(launched.first), launched.second};
    return true;
}

// guards.rs:44-63
const struct route_ops ROUTE_OPS = {
    .mount = guards_mount,
#if !EXACT_CORE_PRODUCT
    .reload_value = core_route_routes_value,
#endif
    .lower = guards_lower_guards,
    .guards = guards_evaluate_active_and_tabs,
    .reset = guards_committed_reset,
    .windows = guards_prepare_windows,
    // The members of VISITS.
    .visits = {core_route_routes_top_visit, core_route_routes_top_entry, core_route_routes_visit_pairs},
    .columns = splits_route_columns,
    .stage_columns = splits_stage_columns,
};

const struct route_ops *route_ops_selected(void) {
    return &ROUTE_OPS;
}

// guards.rs:67-77
bool guards_committed_reset(struct core_route_routes *routes, const struct plan_value *previous,
                            const struct plan_value *next) {
    struct router_option old = core_route_routes_router(routes, previous);
    struct router_option now = core_route_routes_router(routes, next);
    if (!old.some || !now.some)
        return false;
    if (!(now.value.next > old.value.next))
        return false;
    EACH (tab, now.value.tabs)
        EACH (entry, tab->stack)
            if (entry->id < old.value.next)
                return false;
    return true;
}

// guards.rs:79-96
bool guards_prepare_windows(struct core_route_routes *routes,
                            struct slice_plan_value_list_pair_list *commands,
                            struct action_fault_u32_event_error_trap *error) {
    EACH (command, *commands) {
        if (!slice_is(command->first, "openWindow"))
            continue;
        const struct plan_value *first = FIRST(command->second);
        struct slice_option raw = first ? plan_value_as_str(first) : (struct slice_option){};
        if (!raw.some) {
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED};
            return false;
        }
        struct slice canon = {};
        struct slice refusal = {};
        if (!core_route_routes_canonical_url(routes, raw.value, &canon, &refusal)) {
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED};
            return false;
        }
        command->second.at[0] = plan_value_str(canon);
    }
    return true;
}

// guards.rs:117-120
void guards_settled_end_answers(struct guards_settled *self, const struct plan *plan) {
    // A new set: other copies of the settled state may share the memory of this one.
    struct size_set kept = {};
    EACH (r, self->resources)
        if (sources_host_owned_source(plan_str(plan, plan->resources.at[*r].source)))
            size_set_add(&kept, *r);
    self->resources = kept;
}

// guards.rs:138-160
bool guards_lower_guards(const struct plan *p, struct state_state *state,
                         bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error),
                         struct size_set *out, struct slice *error) {
    struct size_set all = {};
    EACH (g, p->route_guards) {
        struct core_eval_step_list steps = {};
        if (!lower(plan_code_at(p, g->predicate), &steps, error))
            return false;
        struct size_list resources = {};
        struct u32_list ids = plan_route_guard_resources(p, g);
        EACH (id, ids) {
            size_set_add(&all, *id);
            PUSH(&resources, *id);
        }
        PUSH(&state->route_guards,
             ((struct route_guard_spec){
                 .route = g->route, .steps = steps, .redirect_to = g->redirect_to, .resources = resources}));
    }
    *out = all;
    return true;
}

// guards.rs:163-185
// Every hop answers the original request, including its fragment (LLP 1212.001 D1).
struct slice guards_guard_redirect_url(const struct plan *plan, const struct route_entry *asked,
                                       size_t target_idx) {
    const struct routes_row *target = &plan->routes.at[target_idx];
    struct slice target_name = plan_str(plan, target->name);
    struct builder url = {};
    put(&url, plan_str(plan, target->pattern));
    if (slice_equal(asked->name, target_name))
        return built(&url);
    bool accepts_next = false;
    EACH (rp, plan->route_params)
        if (rp->route == target_idx && rp->is_query && slice_is(plan_str(plan, rp->name), "next"))
            accepts_next = true;
    if (!accepts_next)
        EACH (q, plan->query_params)
            if (slice_is(plan_str(plan, q->name), "next"))
                accepts_next = true;
    if (accepts_next && !slice_contains(built(&url), TEXT("next="))) {
        struct builder full = {};
        put(&full, asked->url);
        if (asked->fragment.length && !slice_contains(asked->url, TEXT("#"))) {
            put_byte(&full, '#');
            put(&full, asked->fragment);
        }
        put_byte(&url, slice_contains(built(&url), TEXT("?")) ? '&' : '?');
        put(&url, TEXT("next="));
        put(&url, url_encode_uri_component(built(&full)));
    }
    return built(&url);
}

// guards.rs:195-216
// Evaluate all guards on `route_idx` outermost-to-innermost, short-circuiting on first `Hold` or
// `Redirect`. Fails closed on any non-`Bool(true)` or trap (`LLP 1212.001` D1/D2).
struct single_verdict guards_eval_route_rules(const struct plan *plan, struct state_state *state,
                                              struct size_plan_value_map changes, struct size_set settled,
                                              struct image_option *scope, size_t route_idx) {
    if (!state->run)
        return (struct single_verdict){.kind = SINGLE_VERDICT_ALLOW};
    EACH (g, state->route_guards) {
        if (g->route != route_idx)
            continue;
        EACH (r, g->resources)
            if (!size_set_has(settled, *r))
                return (struct single_verdict){.kind = SINGLE_VERDICT_HOLD};
        if (!scope->some)
            *scope = (struct image_option){true, image_new(UINT32_MAX, state, changes)};
        struct core_eval_scope eval = image_as_core_eval_scope(UINT32_MAX, &scope->value);
        struct plan_value value = {};
        struct trap trap = {};
        bool ran = state_eval(state->run, g->steps, plan, &eval, &value, &trap);
        if (!ran || value.kind != PLAN_VALUE_BOOL || !value.bool_)
            return (struct single_verdict){.kind = SINGLE_VERDICT_REDIRECT, .redirect = g->redirect_to};
    }
    return (struct single_verdict){.kind = SINGLE_VERDICT_ALLOW};
}

// guards.rs:236-238
struct size_option guards_route_index(struct core_route_routes *routes, struct slice name) {
    const struct route_route_list *rows = &routes->tables->table.table.routes;
    for (uint32_t i = 0; i < rows->count; i++)
        if (slice_equal(rows->at[i].name, name))
            return (struct size_option){true, i};
    return (struct size_option){};
}

// guards.rs:242-268
// Check every one of `visits` (bottom to top, outermost to innermost guards; `LLP 1212.001` D1/D2).
enum tab_guard_verdict guards_check_visits(const struct plan *plan, struct state_state *state,
                                           struct size_plan_value_map changes, struct size_set settled,
                                           struct route_entry_ref_list visits) {
    if (!state->route_guards.count)
        return TAB_GUARD_VERDICT_ALLOW;
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (!routing.some)
        return TAB_GUARD_VERDICT_ALLOW;
    struct core_route_routes *routes = routing.value.first;
    enum tab_guard_verdict verdict = TAB_GUARD_VERDICT_ALLOW;
    struct image_option scope = {};
    EACH (entry, visits) {
        struct size_option ridx = guards_route_index(routes, (*entry)->name);
        if (!ridx.some)
            continue;
        struct single_verdict found =
            guards_eval_route_rules(plan, state, changes, settled, &scope, ridx.value);
        if (found.kind == SINGLE_VERDICT_REDIRECT)
            return TAB_GUARD_VERDICT_REDIRECT;
        if (found.kind == SINGLE_VERDICT_HOLD)
            verdict = TAB_GUARD_VERDICT_HOLD;
    }
    return verdict;
}

// guards.rs:219-234
// The tabs of `clean` that no guard lets anyone into and that hold only the tab's own address.
struct slice_set_option guards_still_clean(const struct plan *plan, struct state_state *state,
                                           struct size_plan_value_map changes,
                                           const struct guards_settled *arg3, const struct router *router) {
    struct slice_set names = {};
    EACH (tab, router->tabs) {
        if (tab->stack.count != 1)
            continue;
        const struct route_entry *root = &tab->stack.at[0];
        bool bare = slice_equal(root->name, root->tab) && !root->fragment.length
                    && !slice_contains(root->url, TEXT("?"));
        if (!bare)
            continue;
        if (arg3->clean.some && !slice_set_has(arg3->clean.value, tab->name))
            continue;
        struct route_entry_ref_list refs = {};
        EACH (entry, tab->stack)
            PUSH(&refs, entry);
        if (guards_check_visits(plan, state, changes, arg3->resources, refs) == TAB_GUARD_VERDICT_ALLOW)
            continue;
        slice_set_add(&names, tab->name);
    }
    return (struct slice_set_option){true, names};
}

// guards.rs:270-278
struct slice_option guards_tab_root_name(const struct route_table *table, size_t idx) {
    for (;;) {
        if (idx >= table->routes.count)
            return (struct slice_option){};
        const struct route_route *r = &table->routes.at[idx];
        if (r->tab)
            return (struct slice_option){true, r->name};
        if (!r->parent.some)
            return (struct slice_option){};
        idx = r->parent.value;
    }
}

// guards.rs:281-292
// A reset mints fresh ids. Compare the places those visits would occupy.
bool guards_same_place(const struct router *a, const struct router *b) {
    if (!slice_equal(a->tab, b->tab) || a->tabs.count != b->tabs.count)
        return false;
    for (uint32_t i = 0; i < a->tabs.count; i++) {
        const struct tab *x = &a->tabs.at[i], *y = &b->tabs.at[i];
        if (!slice_equal(x->name, y->name) || x->stack.count != y->stack.count)
            return false;
        for (uint32_t j = 0; j < x->stack.count; j++) {
            const struct route_entry *p = &x->stack.at[j], *q = &y->stack.at[j];
            if (!slice_equal(p->name, q->name) || !slice_equal(p->url, q->url)
                || !slice_equal(p->fragment, q->fragment))
                return false;
        }
    }
    return true;
}

// The first visit of a stack that a guard holds or redirects, with the verdict.
struct guard_block {
    bool some;
    size_t pos;
    struct single_verdict verdict;
};

// The `blocked` closure of the evaluation: the first visit of `stack` that a guard holds or redirects.
static struct guard_block guards_blocked(const struct plan *plan, struct state_state *state,
                                         struct size_plan_value_map changes, struct size_set resources,
                                         struct image_option *scope, struct core_route_routes *routes,
                                         struct route_entry_list stack, bool shown) {
    // The page under a single visit that opens over the first page of the app.
    struct size_option over = {};
    if (shown && stack.count == 2)
        over = guards_route_index(routes, stack.at[1].name);
    for (uint32_t pos = 0; pos < stack.count; pos++) {
        struct size_option first = guards_route_index(routes, stack.at[pos].name);
        if (!first.some)
            continue;
        size_t index = first.value, target = 0;
        bool redirected = false;
        // The page that a guard names can be refused too.
        for (size_t hop = 0; hop <= plan->routes.count; hop++) {
            struct single_verdict verdict =
                guards_eval_route_rules(plan, state, changes, resources, scope, index);
            if (verdict.kind == SINGLE_VERDICT_ALLOW)
                break;
            if (verdict.kind == SINGLE_VERDICT_HOLD)
                return (struct guard_block){true, pos, verdict};
            index = verdict.redirect;
            target = verdict.redirect;
            redirected = true;
        }
        if (!redirected)
            continue;
        if (!(pos > 0 || !over.some || over.value != target))
            continue;
        return (struct guard_block){true, pos, {.kind = SINGLE_VERDICT_REDIRECT, .redirect = target}};
    }
    return (struct guard_block){};
}

// The places a guard decision writes: the redirect, and the hold flag where it applies.
struct guard_writer {
    size_t slot;
    struct size_option hold;
    bool boot;
    bool was_holding;
};

static struct guard_writes_option guard_writer_write(const struct guard_writer *w,
                                                     struct plan_value_option redirect, bool held,
                                                     bool reset) {
    struct size_plan_value_pair_option_x2 slots = {};
    if (redirect.some)
        slots.at[0] = (struct size_plan_value_pair_option){true, {w->slot, redirect.value}};
    if (w->hold.some && (w->boot || held || w->was_holding))
        slots.at[1] = (struct size_plan_value_pair_option){
            true, {w->hold.value, {.kind = PLAN_VALUE_BOOL, .bool_ = held}}};
    return (struct guard_writes_option){true, {slots, reset}};
}

// The value of a state slot: the change made in this turn, else the committed value.
static const struct plan_value *guards_current(const struct state_state *state,
                                               struct size_plan_value_map changes, size_t i) {
    const struct plan_value *value = size_plan_value_map_get(changes, i);
    if (value)
        return value;
    if (i < state->graph.slots.count)
        return &state->graph.slots.at[i].value;
    return nullptr;
}

// The first tab of the router whose name is the selected tab's.
static struct tab *guards_selected_tab(struct router *router) {
    EACH (tab, router->tabs)
        if (slice_equal(tab->name, router->tab))
            return tab;
    return nullptr;
}

// guards.rs:297-445
// Evaluate route guards for active and background tabs in a bounded DAG fixpoint (`<=
// routes.len()` hops), preserving original `?next=` across hops, handling depth-1 `Hold ->
// Redirect` safely, and failing closed on any redirect refusal (`LLP 1212.001` D1/D2).
struct guard_writes_option guards_evaluate_active_and_tabs(const struct plan *plan, struct state_state *state,
                                                           struct size_plan_value_map changes,
                                                           struct guards_settled *settled, bool boot) {
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (!routing.some)
        return (struct guard_writes_option){};
    struct core_route_routes *routes = routing.value.first;
    const struct route_links *link = &routing.value.second;
    if (!plan->router.some)
        return (struct guard_writes_option){};
    size_t slot = plan->router.value;
    struct u32_option hold_slot = plan_route_hold_slot(plan);
    struct size_option hold = {hold_slot.some, hold_slot.value};
    bool was_holding = false;
    if (!boot && hold.some) {
        const struct plan_value *held_now = guards_current(state, changes, hold.value);
        was_holding = held_now && held_now->kind == PLAN_VALUE_BOOL && held_now->bool_;
    }
    struct guard_writer writer = {slot, hold, boot, was_holding};
    const struct plan_value *current_router = guards_current(state, changes, slot);
    if (!current_router)
        return (struct guard_writes_option){};
    struct router_option found = core_route_routes_router(routes, current_router);
    if (!found.some)
        return guard_writer_write(&writer, (struct plan_value_option){}, false, false);
    struct router router = router_clone(&found.value);
    if (!router_top(&router))
        return guard_writer_write(&writer, (struct plan_value_option){}, false, false);
    struct route_entry_option orig = {};
    // Asks about every tab first: what follows can return before the last one.
    settled->clean = guards_still_clean(plan, state, changes, settled, &router);
    struct size_set resources = settled->resources;
    struct image_option scope = {};
    const struct route_table *table = &routes->tables->table.table;
    size_t max_hops = plan->routes.count > 1 ? plan->routes.count : 1;
    bool redirected_any = false;
    bool is_reset = false;

    for (size_t hop = 0; hop < max_hops; hop++) {
        struct tab *tab = guards_selected_tab(&router);
        if (!tab)
            break;
        struct guard_block block =
            guards_blocked(plan, state, changes, resources, &scope, routes, tab->stack, true);
        if (!block.some || block.verdict.kind == SINGLE_VERDICT_ALLOW)
            break;
        if (block.verdict.kind == SINGLE_VERDICT_HOLD)
            return guard_writer_write(&writer, (struct plan_value_option){}, true, false);
        const struct route_entry *top = LAST(tab->stack);
        if (!top)
            return (struct guard_writes_option){};
        if (!orig.some)
            orig = (struct route_entry_option){true, route_entry_clone(top)};
        size_t target_idx = block.verdict.redirect;
        struct slice target_url = guards_guard_redirect_url(plan, &orig.value, target_idx);
        struct slice_option target_tab = guards_tab_root_name(table, target_idx);
        bool same_tab = !target_tab.some || slice_equal(target_tab.value, router.tab);
        // The pages under a refused top visit stay for Back.
        struct router_route_refusal_option_pair moved;
        if (block.pos > 0 && block.pos + 1 == tab->stack.count && same_tab) {
            struct router under = router_back(table, router).first;
            moved = router_go(table, under, target_url);
        } else {
            moved = router_open(table, router, target_url);
        }
        if (moved.second.some)
            return (struct guard_writes_option){};
        router = moved.first;
        redirected_any = true;
    }

    // Truncate a background stack before its first forbidden visit. A forbidden root requires a
    // reset. Hold lifted resources until the remaining tabs settle.
    struct size_option bg_reset = {};
    bool bg_hold = false;
    for (uint32_t i = 0; i < router.tabs.count; i++) {
        struct tab *tab = &router.tabs.at[i];
        if (slice_equal(tab->name, router.tab))
            continue;
        struct guard_block block =
            guards_blocked(plan, state, changes, resources, &scope, routes, tab->stack, false);
        if (!block.some || block.verdict.kind == SINGLE_VERDICT_ALLOW)
            continue;
        if (block.verdict.kind == SINGLE_VERDICT_HOLD) {
            bg_hold = true;
            continue;
        }
        if (block.pos == 0) {
            if (settled->clean.some && slice_set_has(settled->clean.value, tab->name))
                continue;
            bg_reset = (struct size_option){true, block.verdict.redirect};
            break;
        }
        tab->stack.count = block.pos;
        redirected_any = true;
    }
    if (bg_reset.some) {
        const struct route_entry *top = router_top(&router);
        if (!top)
            return (struct guard_writes_option){};
        const struct route_entry *asked = orig.some ? &orig.value : top;
        struct slice target_url = guards_guard_redirect_url(plan, asked, bg_reset.value);
        struct router fresh = {.next = router.next};
        struct router_route_refusal_option_pair reset = router_reset(table, fresh, target_url);
        if (reset.second.some)
            return (struct guard_writes_option){};
        if (redirected_any || !guards_same_place(&router, &reset.first)) {
            router = reset.first;
            redirected_any = true;
            is_reset = true;
            settled->clean = (struct slice_set_option){};
        }
    } else if (bg_hold && !redirected_any) {
        return guard_writer_write(&writer, (struct plan_value_option){}, true, false);
    }

    struct plan_value_option redirect = {};
    if (redirected_any)
        redirect = (struct plan_value_option){true, core_route_routes_value(routes, &router)};
    if (redirect.some) {
        if (!boot && !route_links_admits(link, plan, routes, &redirect.value))
            return (struct guard_writes_option){};
        // A guard can read the page that the redirect opens.
        struct size_plan_value_map next_changes = size_plan_value_map_clone(changes);
        size_plan_value_map_put(&next_changes, slot, plan_value_clone(&redirect.value));
        settled->clean = guards_still_clean(plan, state, next_changes, settled, &router);
    }
    return guard_writer_write(&writer, redirect, false, is_reset);
}
