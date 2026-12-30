// engine/core-plan/src/state/boot.rs
#include "../core-plan.h"

// boot.rs:41-49
bool boot_launchable(double now_ms, struct core_plan_links links, struct slice *error) {
    if (!(now_ms >= 0. && now_ms <= MAX_CLOCK)) {
        *error = TEXT("launch clock must fit the exact nonnegative millisecond range");
        return false;
    }
    if (!links.style_column.some) {
        *error = TEXT("supply the host metric column before boot");
        return false;
    }
    return true;
}

// boot.rs:55-57
// A request session keeps the view for validation and projection.
// Products always mount their admitted scene.
bool core_plan_links_mounts_scene(const struct core_plan_links *self) {
#if EXACT_CORE_PRODUCT
    (void)self;
    return true;
#else
    return self->layout != nullptr;
#endif
}

// boot.rs:84-94
struct layout_reads layout_reads_of(struct slice_size_map used) {
    bool langs = slice_size_map_has(used, TEXT("stdlib.langOf"));
    bool any = langs;
    EACH (entry, used) {
        struct slice name;
        if (!any && slice_strip_prefix(entry->key, TEXT("stdlib."), &name)
            && slice_in(name, "frame", "measure", "rangeFrame", "scrollMetrics"))
            any = true;
    }
    return (struct layout_reads){
        .any = any,
        .langs = langs,
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
        .scrollers = slice_size_map_has(used, TEXT("stdlib.scrollMetrics")),
#endif
    };
}

// boot.rs:149-151
// The shared plan and the links that admitted it.
struct plan_shared_core_plan_links_pair boot_admitted_selection(const struct boot_admitted *self) {
    return (struct plan_shared_core_plan_links_pair){SHARE(self->plan), self->links};
}

// boot.rs:156-158
const struct core_plan_links *boot_admitted_links(const struct boot_admitted *self) {
    return &self->links;
}

// boot.rs:160-162
// The constructs admission counted.
struct slice_size_map boot_admitted_used(const struct boot_admitted *self) {
    return self->used;
}

// The arguments of `boot_admitted_boot_with_kept`, which the theme batch runs as its mount.
struct boot_with_kept_call {
    const struct boot_admitted *self;
    struct session_inputs id;
    struct constraints space;
    struct slice location;
    double now_ms;
    bool (*launch_rooted)(const struct plan *, struct slice, struct core_route_routes_plan_value_pair *out,
                          struct slice *error);
    struct viewport_geometry split_geom;
    struct host_facts_option host_facts;
    const struct kept_image *kept_seed;
};

static bool boot_with_kept_mount(void *context, struct state_session *out, struct slice *error) {
    const struct boot_with_kept_call *call = context;
    return mount_boot_admitted(call->self, call->id, call->space, call->location, call->now_ms,
                               call->launch_rooted, call->split_geom, call->host_facts, call->kept_seed,
                               nullptr, out, error);
}

// boot.rs:201-226
// Boot with an optional rooted secondary window, initial split geometry (LLP 1212.003 D1),
// host-owned facts and optional commit-0 kept answers (LLP 1240.002 D4).
bool boot_admitted_boot_with_kept(const struct boot_admitted *self, struct session_inputs id,
                                  struct constraints space, struct slice location, double now_ms,
                                  bool (*launch_rooted)(const struct plan *, struct slice,
                                                        struct core_route_routes_plan_value_pair *out,
                                                        struct slice *error),
                                  struct viewport_geometry split_geom, struct host_facts_option host_facts,
                                  const struct kept_image *kept_seed, struct state_session *out,
                                  struct slice *error) {
    struct boot_with_kept_call call = {self,          id,         space,      location, now_ms,
                                       launch_rooted, split_geom, host_facts, kept_seed};
    return theme_in_batch_state_session_slice_result(&self->links, self->plan, boot_with_kept_mount, &call,
                                                     out, error);
}
