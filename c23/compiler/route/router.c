// route/src/router.rs
#include "route.h"

static bool checked_table_with_work(struct route_table table, bool indexed, struct checked_table *out,
                                    struct check_error *error);
static struct router_route_refusal_option_pair checked_table_launch_with(const struct checked_table *self,
                                                                         struct slice location, bool rooted,
                                                                         void (*visit)(void *context),
                                                                         void *context);
static struct size_option checked_table_match_pattern_index_with(const struct checked_table *self,
                                                                 struct slice location,
                                                                 void (*visit)(void *context), void *context);
static struct match_option checked_table_match_canonical_with(const struct checked_table *self,
                                                              struct slice url, bool fallback,
                                                              void (*visit)(void *context), void *context);
static struct router_route_refusal_option_pair router_root_chain(struct router r, struct slice location,
                                                                 struct route_destination_list chain,
                                                                 const struct route_table *check);

static void visit_nothing(void *context) {
    (void)context;
}

// The position of `name` in `order`, or the list's length when absent.
static size_t tab_position(struct slice_list order, struct slice name) {
    for (uint32_t i = 0; i < order.count; i++)
        if (slice_equal(order.at[i], name))
            return i;
    return order.count;
}

// router.rs:61-68
bool checked_table_new(struct route_table table, bool indexed, struct checked_table *out,
                       struct check_error *error) {
    return checked_table_with_work(table, indexed, out, error);
}

// router.rs:76-99
static bool checked_table_with_work(struct route_table table, bool indexed, struct checked_table *out,
                                    struct check_error *error) {
    if (!route_table_check(&table, error))
        return false;
    struct launch_index_option index = {};
    if (indexed) {
        index.some = true;
        index.value = launch_index_new(&table, visit_nothing, nullptr);
    }
    *out = (struct checked_table){.table = table, .index = index};
    return true;
}

// router.rs:102-108
struct router_route_refusal_option_pair checked_table_launch(const struct checked_table *self,
                                                             struct slice location, bool rooted) {
    return checked_table_launch_with(self, location, rooted, visit_nothing, nullptr);
}

// router.rs:110-129
static struct router_route_refusal_option_pair checked_table_launch_with(const struct checked_table *self,
                                                                         struct slice location, bool rooted,
                                                                         void (*visit)(void *context),
                                                                         void *context) {
    const struct launch_index *index = self->index.some ? &self->index.value : nullptr;
    struct route_destination_list chain =
        route_table_chain_with(&self->table, location, index, visit, context);
    if (rooted)
        return router_root_chain((struct router){}, location, chain, nullptr);
    return router_open_chain(&self->table, (struct router){}, location, chain, false, index);
}

// router.rs:137-143
struct match_option checked_table_matches_canonical(const struct checked_table *self,
                                                    struct slice canonical_url) {
    return checked_table_match_canonical_with(self, canonical_url, true,
                                              visit_nothing, nullptr);
}

// router.rs:151-157
struct size_option checked_table_matches_pattern_index(const struct checked_table *self,
                                                       struct slice location) {
    return checked_table_match_pattern_index_with(self, location,
                                                  visit_nothing, nullptr);
}

// router.rs:159-168
static struct size_option checked_table_match_pattern_index_with(const struct checked_table *self,
                                                                 struct slice location,
                                                                 void (*visit)(void *context),
                                                                 void *context) {
    struct slice url = location_canonical_cow(location);
    if (self->index.some)
        return launch_index_match_pattern_index_only(&self->index.value, url, visit, context);
    struct size_route_params_pair_option found =
        route_table_match_pattern_index(&self->table, url, visit, context);
    if (!found.some)
        return (struct size_option){};
    return (struct size_option){true, found.value.first};
}

// router.rs:183-198
static struct match_option checked_table_match_canonical_with(const struct checked_table *self,
                                                              struct slice url, bool fallback,
                                                              void (*visit)(void *context), void *context) {
    struct size_route_params_pair_option found;
    if (self->index.some)
        found = launch_index_match_index(&self->index.value, url, fallback, visit, context);
    else if (fallback)
        found = route_table_match_index_with(&self->table, url, visit, context);
    else
        found = route_table_match_pattern_index(&self->table, url, visit, context);
    if (!found.some)
        return (struct match_option){};
    return (struct match_option){true, {self->table.routes.at[found.value.first].name, found.value.second}};
}

// router.rs:201-212
struct size_option checked_table_index_named(const struct checked_table *self, struct slice name) {
    if (self->index.some)
        return launch_index_named(&self->index.value, name);
    for (uint32_t i = 0; i < self->table.routes.count; i++)
        if (slice_equal(self->table.routes.at[i].name, name))
            return (struct size_option){true, i};
    return (struct size_option){};
}

// router.rs:218-220
const struct route_table *checked_table_deref(const struct checked_table *self) {
    return &self->table;
}

// router.rs:273-301
static struct router_route_refusal_option_pair router_root_chain(struct router r, struct slice location,
                                                                 struct route_destination_list chain,
                                                                 const struct route_table *check) {
    if (!chain.count)
        return (struct router_route_refusal_option_pair){r, {true, router_no_match(location)}};
    struct route_destination leaf = route_destination_clone(LAST(chain));
    struct router out = {.tab = leaf.tab, .next = r.next};
    struct check_error check_error = {};
    struct route_refusal error = {};
    bool ok = true;
    if (check && !route_table_check(check, &check_error)) {
        error = router_refusal(check_error.message);
        ok = false;
    }
    struct route_entry entry = {};
    if (ok)
        ok = router_mint(&out.next, leaf, &entry, &error);
    if (ok) {
        entry.fragment = url_fragment_of(location);
        struct tab tab = {.name = leaf.tab, .stack = LIST_OF(struct route_entry_list, entry)};
        PUSH(&out.tabs, tab);
    }
    struct router_route_refusal_result result = {.ok = ok};
    if (ok)
        result.value = out;
    else
        result.error = error;
    return router_commit(r, result);
}

// router.rs:305-350
// Locate a retained tab or prepare a missing tab in declaration order.
// The caller publishes it only after all visit IDs have been assigned.
bool router_seat(const struct route_table *table, struct tab_list tabs, struct slice name, uint64_t *next,
                 struct size_tab_option_pair *out, struct route_refusal *error) {
    struct route_refusal unknown = router_refusal(format("unknown tab {}", name));
    for (uint32_t i = 0; i < tabs.count; i++) {
        if (!slice_equal(tabs.at[i].name, name))
            continue;
        if (!tabs.at[i].stack.count) {
            *error = unknown;
            return false;
        }
        *out = (struct size_tab_option_pair){i, {}};
        return true;
    }
    if (!tabs.count) {
        *error = unknown;
        return false;
    }
    struct slice_list order = route_table_tab_names(table);
    size_t rank = tab_position(order, name);
    if (rank == order.count) {
        *error = unknown;
        return false;
    }
    const struct route_route *route = nullptr;
    EACH (candidate, table->routes) {
        if (slice_equal(candidate->name, name)) {
            route = candidate;
            break;
        }
    }
    if (!route) {
        *error = unknown;
        return false;
    }
    struct route_destination d = {
        .name = route->name,
        .url = url_canonical(route->pattern),
        .tab = route->name,
        .params = route_table_empty_params(table),
    };
    struct route_entry entry = {};
    if (!router_mint(next, d, &entry, error))
        return false;
    size_t index = tabs.count;
    for (uint32_t i = 0; i < tabs.count; i++) {
        size_t k = tab_position(order, tabs.at[i].name);
        if (k < order.count && k > rank) {
            index = i;
            break;
        }
    }
    struct tab tab = {.name = name, .stack = LIST_OF(struct route_entry_list, entry)};
    *out = (struct size_tab_option_pair){index, {true, tab}};
    return true;
}

// router.rs:353-359
struct route_entry_list router_stack(const struct router *r) {
    EACH (t, r->tabs) {
        if (slice_equal(t->name, r->tab))
            return t->stack;
    }
    return (struct route_entry_list){};
}

// router.rs:362-364
const struct route_entry *router_top(const struct router *r) {
    struct route_entry_list stack = router_stack(r);
    return LAST(stack);
}

// router.rs:367-369
size_t router_depth(const struct router *r) {
    return router_stack(r).count;
}

// router.rs:372-379
struct slice_list router_params(const struct router *r, struct slice name) {
    struct slice_list out = {};
    struct route_entry_list stack = router_stack(r);
    EACH (entry, stack) {
        struct slice_option value = route_params_get(&entry->params, name);
        if (value.some && value.value.length)
            PUSH(&out, value.value);
    }
    return out;
}

// router.rs:381-385
struct route_refusal router_refusal(struct slice message) {
    return (struct route_refusal){message};
}

// router.rs:387-389
struct route_refusal router_no_match(struct slice location) {
    return router_refusal(format("no route matches {}", url_canonical(location)));
}

// router.rs:391-396
bool router_selected(const struct router *r, size_t *out, struct route_refusal *error) {
    for (uint32_t i = 0; i < r->tabs.count; i++) {
        if (slice_equal(r->tabs.at[i].name, r->tab) && r->tabs.at[i].stack.count) {
            *out = i;
            return true;
        }
    }
    *error = router_refusal(TEXT("router has no selected stack"));
    return false;
}

// router.rs:398-414
bool router_mint(uint64_t *next, struct route_destination d, struct route_entry *out,
                 struct route_refusal *error) {
    uint64_t id = *next;
    // Values will also be JavaScript/plan numbers. Refuse before losing exact
    // integer identity; even the counter itself must cross that seam unchanged.
    if (id >= ((uint64_t)1 << 53) - 1) {
        *error = router_refusal(TEXT("router entry ids exhausted"));
        return false;
    }
    *next += 1;
    *out = (struct route_entry){
        .id = id,
        .name = d.name,
        .url = d.url,
        .tab = d.tab,
        .params = d.params,
    };
    return true;
}

// router.rs:419-421
struct router_route_refusal_option_pair router_open(const struct route_table *table, struct router r,
                                                    struct slice location) {
    return router_open_chain(table, r, location, route_table_chain(table, location), true, nullptr);
}
