// route/src/lib.rs
#include "route.h"

// lib.rs:262-272
struct slice route_entry_location(const struct route_entry *self) {
    if (!self->fragment.length)
        return self->url;
    return format("{}#{}", self->url, self->fragment);
}

// lib.rs:333-333
void route_refusal_put(struct builder *b, const struct route_refusal *self) {
    put(b, self->message);
}
