// route/src/location.rs
#include "route.h"

// location.rs:16-22
struct slice location_canonical_cow(struct slice location) {
    if (url_is_canonical(location))
        return location;
    return url_canonical(location);
}

// location.rs:26-28
struct slice location_search_param(const struct route_entry *entry, struct slice name) {
    return url_search_param_url(entry->url, name);
}
