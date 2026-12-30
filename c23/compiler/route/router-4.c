// route/src/router.rs
#include "route.h"

// router.rs:258-260
struct router_route_refusal_option_pair router_launch_rooted(const struct route_table *table,
                                                             struct slice location) {
    // root(table, Router::default(), location): an empty chain refuses first, then a failed table
    // check refuses, and only then is the leaf minted.
    struct router r = {};
    struct route_destination_list chain = route_table_chain(table, location);
    if (!chain.count)
        return (struct router_route_refusal_option_pair){r, {true, router_no_match(location)}};
    struct route_destination leaf = route_destination_clone(LAST(chain));
    struct router out = {.tab = leaf.tab, .next = r.next};
    struct check_error check_error = {};
    if (!route_table_check(table, &check_error))
        return (struct router_route_refusal_option_pair){r, {true, router_refusal(check_error.message)}};
    struct route_entry entry = {};
    struct route_refusal error = {};
    if (!router_mint(&out.next, leaf, &entry, &error))
        return (struct router_route_refusal_option_pair){r, {true, error}};
    entry.fragment = url_fragment_of(location);
    struct tab tab = {.name = leaf.tab, .stack = LIST_OF(struct route_entry_list, entry)};
    PUSH(&out.tabs, tab);
    return (struct router_route_refusal_option_pair){out, {}};
}
