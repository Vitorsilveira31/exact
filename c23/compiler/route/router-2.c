// route/src/router.rs
#include "route.h"

static struct router_route_refusal_option_pair router_push_resolved(struct router r, size_t index,
                                                                    struct route_destination d,
                                                                    struct slice fragment);
static bool router_same_entity(const struct route_entry *old, const struct route_destination *d,
                               struct slice_list identity_queries);
static bool router_open_chain_apply(const struct route_table *table, struct router *r, struct slice location,
                                    struct route_destination_list chain, bool check,
                                    const struct launch_index *launch, struct route_refusal *error);

// router.rs:423-507
struct router_route_refusal_option_pair router_open_chain(const struct route_table *table, struct router r,
                                                          struct slice location,
                                                          struct route_destination_list chain, bool check,
                                                          const struct launch_index *launch) {
    if (!chain.count)
        return (struct router_route_refusal_option_pair){r, {true, router_no_match(location)}};
    // Every refusal comes before the first write, so a refused router is `r` unchanged.
    struct router next_router = r;
    struct route_refusal error = {};
    if (router_open_chain_apply(table, &next_router, location, chain, check, launch, &error))
        return (struct router_route_refusal_option_pair){next_router, {}};
    return (struct router_route_refusal_option_pair){r, {true, error}};
}

// The body of the closure in `router_open_chain`: it writes `*r` only after its last refusal.
static bool router_open_chain_apply(const struct route_table *table, struct router *r, struct slice location,
                                    struct route_destination_list chain, bool check,
                                    const struct launch_index *launch, struct route_refusal *error) {
    struct slice target = chain.at[0].tab;
    uint64_t next = r->next;
    struct tab_list roots_to_seed = {};
    if (!r->tabs.count) {
        if (check) {
            struct check_error reject = {};
            if (!route_table_check(table, &reject)) {
                *error = router_refusal(reject.message);
                return false;
            }
        }
        struct size_list root_slice = launch ? launch->roots : route_table_roots(table);
        for (uint32_t root_pos = 0; root_pos < root_slice.count; root_pos++) {
            size_t root = root_slice.at[root_pos];
            const struct route_route *route = &table->routes.at[root];
            const struct route_destination *head = FIRST(chain);
            struct route_destination d = {};
            if (head && slice_equal(head->name, route->name)) {
                d = route_destination_clone(head);
            } else {
                d = (struct route_destination){
                    .name = route->name,
                    .url = launch ? launch->root_urls.at[root_pos] : url_canonical(route->pattern),
                    .tab = route->name,
                    .params = launch ? route_params_clone(&launch->params) : route_table_empty_params(table),
                };
            }
            struct route_entry entry = {};
            if (!router_mint(&next, d, &entry, error))
                return false;
            struct tab tab = {route->name, LIST_OF(struct route_entry_list, entry)};
            PUSH(&roots_to_seed, tab);
        }
    }
    struct tab_list *tabs = r->tabs.count ? &r->tabs : &roots_to_seed;
    struct size_tab_option_pair seat = {};
    if (!router_seat(table, *tabs, target, &next, &seat, error))
        return false;
    const struct tab *old = seat.second.some ? &seat.second.value : &tabs->at[seat.first];
    uint32_t leaf = chain.count - 1;
    struct route_entry_list entries = {};
    for (uint32_t position = 0; position < chain.count; position++) {
        struct route_destination d = chain.at[position];
        const struct route_entry *previous = position < old->stack.count ? &old->stack.at[position] : nullptr;
        struct route_entry entry = {};
        if (previous && slice_equal(previous->url, d.url)) {
            entry = (struct route_entry){
                .id = previous->id,
                .name = d.name,
                .url = d.url,
                .tab = d.tab,
                .params = d.params,
                .fragment = previous->fragment,
            };
        } else if (!router_mint(&next, d, &entry, error)) {
            return false;
        }
        if (position == leaf)
            entry.fragment = url_fragment_of(location);
        PUSH(&entries, entry);
    }
    if (seat.second.some)
        INSERT(tabs, seat.first, seat.second.value);
    tabs->at[seat.first].stack = entries;
    if (!r->tabs.count)
        r->tabs = roots_to_seed;
    r->next = next;
    r->tab = target;
    return true;
}

// router.rs:512-525
struct router_route_refusal_option_pair router_push(const struct route_table *table, struct router r,
                                                    struct slice location) {
    if (!r.tabs.count)
        return router_open(table, r, location);
    struct route_destination d = {};
    struct route_refusal err = {};
    if (!router_destination(table, &r, location, &d, &err))
        return (struct router_route_refusal_option_pair){r, {true, err}};
    size_t index = 0;
    if (!router_selected(&r, &index, &err))
        return (struct router_route_refusal_option_pair){r, {true, err}};
    return router_push_resolved(r, index, d, url_fragment_of(location));
}

// router.rs:527-553
static struct router_route_refusal_option_pair router_push_resolved(struct router r, size_t index,
                                                                    struct route_destination d,
                                                                    struct slice fragment) {
    // A push of the location already on top is no new visit: as HTML
    // replaces the entry for a same-URL navigation (LLP 1038), and
    // navigates within the document for a new fragment (LLP 1153 D5).
    struct route_entry *top = LAST(r.tabs.at[index].stack);
    if (top && slice_equal(top->url, d.url)) {
        top->fragment = fragment;
        return (struct router_route_refusal_option_pair){r, {}};
    }
    struct route_entry entry = {};
    struct route_refusal err = {};
    if (!router_mint(&r.next, d, &entry, &err))
        return (struct router_route_refusal_option_pair){r, {true, err}};
    entry.fragment = fragment;
    PUSH(&r.tabs.at[index].stack, entry);
    return (struct router_route_refusal_option_pair){r, {}};
}

// router.rs:567-617
struct router_route_refusal_option_pair router_replace_entity(const struct route_table *table,
                                                              struct router r, struct slice location,
                                                              struct slice_list identity_queries) {
    if (!r.tabs.count)
        return router_open(table, r, location);
    struct route_destination d = {};
    struct route_refusal err = {};
    if (!router_destination(table, &r, location, &d, &err))
        return (struct router_route_refusal_option_pair){r, {true, err}};
    size_t index = 0;
    if (!router_selected(&r, &index, &err))
        return (struct router_route_refusal_option_pair){r, {true, err}};
    struct route_entry_list *stack = &r.tabs.at[index].stack;
    if (stack->count == 1 && !slice_equal(d.name, stack->at[0].name))
        return (struct router_route_refusal_option_pair){
            r, {true, router_refusal(TEXT("replace cannot change the tab's root route"))}};
    if (!stack->count)
        return (struct router_route_refusal_option_pair){r,
                                                         {true, router_refusal(TEXT("router has no top"))}};
    const struct route_entry *old = &stack->at[stack->count - 1];
    bool same = router_same_entity(old, &d, identity_queries);
    uint64_t old_id = old->id;
    struct slice fragment = url_fragment_of(location);
    struct route_entry replacement = {};
    if (same) {
        replacement = (struct route_entry){
            .id = old_id,
            .name = d.name,
            .url = d.url,
            .tab = d.tab,
            .params = d.params,
            .fragment = fragment,
        };
    } else {
        if (!router_mint(&r.next, d, &replacement, &err))
            return (struct router_route_refusal_option_pair){r, {true, err}};
        replacement.fragment = fragment;
    }
    stack->at[stack->count - 1] = replacement;
    return (struct router_route_refusal_option_pair){r, {}};
}

// router.rs:622-634
struct router_route_refusal_option_pair router_reset(const struct route_table *table, struct router r,
                                                     struct slice location) {
    struct router fresh = {.next = r.next};
    struct router_route_refusal_option_pair opened = router_open(table, fresh, location);
    if (opened.second.some)
        return (struct router_route_refusal_option_pair){r, opened.second};
    return (struct router_route_refusal_option_pair){opened.first, {}};
}

// router.rs:637-644
struct router_route_refusal_option_pair router_back(const struct route_table *_table, struct router r) {
    (void)_table;
    size_t index = 0;
    struct route_refusal err = {};
    if (router_selected(&r, &index, &err) && r.tabs.at[index].stack.count > 1)
        r.tabs.at[index].stack.count--;
    return (struct router_route_refusal_option_pair){r, {}};
}

// router.rs:716-731
struct router_route_refusal_option_pair router_select(const struct route_table *table, struct router r,
                                                      struct slice name) {
    struct size_tab_option_pair seat = {};
    struct route_refusal err = {};
    if (!router_seat(table, r.tabs, name, &r.next, &seat, &err))
        return (struct router_route_refusal_option_pair){r, {true, err}};
    if (seat.second.some)
        INSERT(&r.tabs, seat.first, seat.second.value);
    if (slice_equal(r.tab, name)) {
        struct route_entry_list *stack = &r.tabs.at[seat.first].stack;
        if (stack->count > 1)
            stack->count = 1;
    } else {
        r.tab = name;
    }
    return (struct router_route_refusal_option_pair){r, {}};
}

// router.rs:737-790
struct router_route_refusal_option_pair router_go(const struct route_table *table, struct router r,
                                                  struct slice location) {
    struct slice url = location_canonical_cow(location);
    if (!route_table_matches_any_canonical(table, url))
        return (struct router_route_refusal_option_pair){r, {true, router_no_match(location)}};
    struct slice fragment = url_fragment_of(location);
    size_t index = 0;
    struct route_refusal err = {};
    if (router_selected(&r, &index, &err)) {
        struct route_entry_list *stack = &r.tabs.at[index].stack;
        struct route_entry *found = nullptr;
        EACH_BACK (entry, *stack) {
            if (slice_equal(entry->url, url)) {
                found = entry;
                break;
            }
        }
        if (found) {
            size_t position = found - stack->at;
            if (position + 1 == stack->count || fragment.length)
                found->fragment = fragment;
            stack->count = (uint32_t)(position + 1);
            return (struct router_route_refusal_option_pair){r, {}};
        }
    }
    EACH (t, r.tabs) {
        struct route_entry *top = LAST(t->stack);
        if (slice_equal(t->name, r.tab) || !top || !slice_equal(top->url, url))
            continue;
        if (fragment.length)
            top->fragment = fragment;
        r.tab = t->name;
        return (struct router_route_refusal_option_pair){r, {}};
    }
    if (!r.tabs.count)
        return router_open(table, r, location);
    if (!router_selected(&r, &index, &err))
        return (struct router_route_refusal_option_pair){r, {true, err}};
    struct size_route_params_pair_option matched = route_table_match_index(table, url);
    if (!matched.some)
        return (struct router_route_refusal_option_pair){r, {true, router_no_match(location)}};
    struct route_destination d = {
        .name = table->routes.at[matched.value.first].name,
        .url = url,
        .tab = r.tab,
        .params = matched.value.second,
    };
    return router_push_resolved(r, index, d, fragment);
}

// router.rs:792-801
bool router_destination(const struct route_table *table, const struct router *r, struct slice location,
                        struct route_destination *out, struct route_refusal *error) {
    struct slice url = location_canonical_cow(location);
    struct size_route_params_pair_option matched = route_table_match_index(table, url);
    if (!matched.some) {
        *error = router_no_match(location);
        return false;
    }
    *out = (struct route_destination){
        .name = table->routes.at[matched.value.first].name,
        .url = url,
        .tab = r->tab,
        .params = matched.value.second,
    };
    return true;
}

// router.rs:803-810
static bool router_same_entity(const struct route_entry *old, const struct route_destination *d,
                               struct slice_list identity_queries) {
    if (!slice_equal(old->name, d->name) || !route_params_equal(&old->params, &d->params))
        return false;
    EACH (query, identity_queries)
        if (!slice_equal(url_search_param_url(old->url, *query), url_search_param_url(d->url, *query)))
            return false;
    return true;
}

// router.rs:854-859
struct router_route_refusal_option_pair router_commit(struct router input,
                                                      struct router_route_refusal_result result) {
    if (result.ok)
        return (struct router_route_refusal_option_pair){result.value, {}};
    return (struct router_route_refusal_option_pair){input, {true, result.error}};
}
