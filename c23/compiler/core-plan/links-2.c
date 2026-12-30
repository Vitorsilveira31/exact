// engine/core-plan/src/links.rs
#include "core-plan.h"

// The router of `route_links_selected_false`: a value is committed when the routes admit it.
static bool route_links_selected_router(const struct plan *p, struct core_route_routes *routes,
                                        const struct plan_value *value) {
    (void)p;
    return core_route_routes_router(routes, value).some;
}

// links.rs:297-304
struct route_links route_links_selected_false(void) {
    return (struct route_links){
        .launch = core_route_routes_from_launch,
        .operations = route_ops_selected_false(),
        .router = route_links_selected_router,
        .location = nullptr,
    };
}
