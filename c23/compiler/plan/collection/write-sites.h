// plan/src/collection/write_sites.rs and account.rs
#ifndef COMPILER_PLAN_WRITE_SITES_H
#define COMPILER_PLAN_WRITE_SITES_H
#if PLAN_ACCOUNT_WORK
#include <stdatomic.h>

struct account_frame_work {
    size_t encodes, blocks, site_visits, frame_site_visits, payload_bytes, bytes;
};

// Clones own their rows and share the counters for this compilation.
struct write_site_work {
    atomic_size_t visits, encodes;
};

static inline size_t write_site_list_visits(struct write_site_list sites) {
    return sites.work ? atomic_load_explicit(&sites.work->visits, memory_order_relaxed) : 0;
}

// Reading the length alone never exposes a site.
static inline struct write_site_list write_site_list_read(struct write_site_list sites) {
    if (sites.work)
        atomic_fetch_add_explicit(&sites.work->visits, sites.count, memory_order_relaxed);
    return sites;
}
#else
#define write_site_list_read(sites) (sites)
#endif
#endif
