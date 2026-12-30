// apple/src/links.rs
#include "session-product.h"
#include "../base/host.h"

#if !EXACT_CORE_PRODUCT

// links.rs:31-36
struct links_registry links_registry_core(void) {
    return (struct links_registry){.open_at_creation = true};
}

// links.rs:38-40
void *links_registry_into_raw(struct links_registry self) {
    return hold(BOX(self));
}

// links.rs:44-50
struct links_registry links_registry_take(void *raw) {
#if EXACT_IOS
    // Fixed Swift links encode only when to open. The host profile selects list support.
    if (!raw || (uintptr_t)raw == 1) {
        struct links_registry links = links_registry_core();
        links.open_at_creation = !raw;
#if APPLE_SESSION_ROW_RECYCLE
        links_registry_select_seek(&links);
#endif
        return links;
    }
#else
    if (!raw)
        return links_registry_core();
#endif
    struct links_registry links = *(struct links_registry *)raw;
    let_go(raw);
    return links;
}
#endif

#if !EXACT_CORE_PRODUCT && !EXACT_ANDROID
// links.rs:64-75
void links_registry_configure(const struct links_registry *self, struct core_engine_core_engine *engine) {
    if (self->border_grid.some)
        core_engine_core_engine_set_border_grid(engine, self->border_grid.value);
    core_engine_core_engine_set_row_pairs(engine, self->row_pairs);
#if EXACT_APPLE
    if (self->settings)
        self->settings(engine);
#endif
}
#endif

#if !EXACT_CORE_PRODUCT
// links.rs:77-84
void links_registry_select_lists(struct links_registry *self) {
    self->lists = true;
    self->list_seek = false;
#if !EXACT_ANDROID
    self->row_pairs = (struct row_pair_config_option){true, apple_default_row_pairs()};
#endif
}

// links.rs:86-89
void links_registry_select_seek(struct links_registry *self) {
    links_registry_select_lists(self);
    self->list_seek = true;
}
#endif

#if !EXACT_CORE_PRODUCT && !EXACT_ANDROID
// links.rs:155-157
void exact_links_border_grid(void *raw, float scale) {
    HOST_CALL;
    struct links_registry *links = raw;
    links->border_grid = border_grid_new(scale);
}
#endif

#if !EXACT_CORE_PRODUCT
// links.rs:163-165
void *exact_links_create(void) {
    HOST_CALL;
    return links_registry_into_raw(links_registry_core());
}

// links.rs:171-175
void *exact_links_create_deferred(void) {
    HOST_CALL;
    struct links_registry links = links_registry_core();
    links.open_at_creation = false;
    return links_registry_into_raw(links);
}
#endif
