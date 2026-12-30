// delivery/src/host.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "host-internal.h"
#include "manifest.h"
#include <stdatomic.h>
#include <stdlib.h>

// This slot outlives the session when a platform handler still holds it.
struct delivery_marker_slot {
    atomic_uint refs;
    atomic_flag busy;
    struct delivery_crash_marker marker;
};

static struct delivery_marker_slot *new_slot(struct slice *error) {
    struct delivery_marker_slot *slot = malloc(sizeof *slot);
    if (!slot) {
        *error = TEXT("cannot allocate a delivery crash marker");
        return nullptr;
    }
    *slot = (struct delivery_marker_slot){.refs = 1, .busy = ATOMIC_FLAG_INIT, .marker.fd = -1};
    return slot;
}

static void set_marker(struct delivery_marker_slot *slot, struct delivery_crash_marker marker) {
    while (atomic_flag_test_and_set_explicit(&slot->busy, memory_order_acquire)) {
    }
    struct delivery_crash_marker old = slot->marker;
    slot->marker = marker;
    atomic_flag_clear_explicit(&slot->busy, memory_order_release);
    delivery_crash_marker_drop(&old);
}

static void disarm(struct delivery_host *h) {
    set_marker(h->marker, (struct delivery_crash_marker){.fd = -1});
}

struct delivery_marker_slot *delivery_host_crash_marker_slot(const struct delivery_host *h) {
    atomic_fetch_add_explicit(&h->marker->refs, 1, memory_order_relaxed);
    return h->marker;
}

bool delivery_marker_mark(struct delivery_marker_slot *slot, uint64_t now_ms) {
    if (!slot || atomic_flag_test_and_set_explicit(&slot->busy, memory_order_acquire))
        return false;
    int saved = errno;
    bool marked = slot->marker.fd >= 0 && delivery_crash_mark(&slot->marker, now_ms);
    errno = saved;
    atomic_flag_clear_explicit(&slot->busy, memory_order_release);
    return marked;
}

bool delivery_marker_armed(struct delivery_marker_slot *slot) {
    if (!slot)
        return false;
    while (atomic_flag_test_and_set_explicit(&slot->busy, memory_order_acquire)) {
    }
    bool armed = slot->marker.fd >= 0;
    atomic_flag_clear_explicit(&slot->busy, memory_order_release);
    return armed;
}

void delivery_marker_release(struct delivery_marker_slot *slot) {
    if (slot && atomic_fetch_sub_explicit(&slot->refs, 1, memory_order_acq_rel) == 1) {
        delivery_crash_marker_drop(&slot->marker);
        free(slot);
    }
}

static bool arm(struct delivery_host *h, struct slice *error) {
    if (!h->launch.boot_id)
        return true;
    struct delivery_crash_marker marker;
    if (!delivery_get_crash_marker(&h->store, h->launch.boot_id, &marker, error))
        return false;
    set_marker(h->marker, marker);
    return true;
}

struct delivery_prior delivery_prior_from_boot_id(uint64_t id) {
    return (struct delivery_prior){id ? DELIVERY_OS_TERMINATION : DELIVERY_UNKNOWN, id, 0};
}

struct delivery_prior delivery_prior_crash(uint64_t id, uint64_t now_ms) {
    return id ? (struct delivery_prior){DELIVERY_CRASHED, id, now_ms} : (struct delivery_prior){};
}

void delivery_host_close(struct delivery_host *h) {
    if (!h)
        return;
    if (h->generation)
        delivery_generation_drop(h->generation);
    delivery_release_owner(&h->store);
    delivery_marker_release(h->marker);
    h->marker = nullptr;
    h->generation = nullptr;
}

static bool pin(struct delivery_host *h, struct slice *error) {
    struct delivery_generation *generation = NEW(struct delivery_generation);
    if (!delivery_store_open_generation(&h->store, h->launch.active, generation, error))
        return false;
    h->generation = generation;
    return true;
}

struct preview {
    delivery_accepts *accepts;
    void *context;
    struct delivery_host *host;
    bool called;
    struct slice error;
};

static bool inspect(void *context, struct delivery_generation *candidate, struct slice preview_error) {
    struct preview *p = context;
    p->called = true;
    p->host->generation = candidate;
    p->error = preview_error;
    // Only a refused input cancels the attempt. A broken asset still counts as a failed launch.
    return !candidate || p->accepts(p->context, candidate);
}

bool delivery_host_launch_admitting(const struct delivery_config *config, struct delivery_prior prior,
                                    delivery_accepts *accepts, void *context, struct delivery_host **out,
                                    struct slice *error) {
    struct delivery_config c = *config;
    struct delivery_host *h = NEW(struct delivery_host);
    h->schema_version = c.schema_version;
    h->marker = new_slot(error);
    if (!h->marker)
        return false;
    struct preview preview = {.accepts = accepts, .context = context, .host = h};
    struct delivery_boot_record before;
    int lock;
    if (!delivery_store_open_locked(c.root, c.envelope, c.embedded, c.bootstrap, &h->store, &lock, &before,
                                    error)
        || !delivery_begin_checked(&h->store, lock, before, c.schema_version, prior,
                                   accepts ? inspect : nullptr, &preview, &h->launch, error))
        goto fail;
    if (preview.called) {
        if (!h->generation) {
            *error = preview.error;
            goto fail;
        }
    } else {
        if (!pin(h, error))
            goto fail;
        if (accepts && !accepts(context, h->generation)) {
            *error = TEXT("the selected release refused the launch input; check the requested destination");
            goto fail;
        }
    }
    if (!arm(h, error))
        goto fail;
    *out = h;
    return true;
fail:
    delivery_host_close(h);
    return false;
}

bool delivery_host_launch_json_in(struct slice config, struct slice base, struct delivery_prior prior,
                                  struct delivery_host **out, struct slice *error) {
    struct delivery_config c;
    if (!delivery_read_config(config, &c, error))
        return false;
    if (base.length && (!c.root.length || c.root.at[0] != '/'))
        c.root = path_join(base, c.root);
    return delivery_host_launch_admitting(&c, prior, nullptr, nullptr, out, error);
}

bool delivery_host_launch_json(struct slice config, struct delivery_prior prior, struct delivery_host **out,
                               struct slice *error) {
    return delivery_host_launch_json_in(config, TEXT(""), prior, out, error);
}

bool delivery_host_launch_bootstrap_assets_json(struct slice bootstrap, struct slice root,
                                                struct slice embedded_dir, struct slice assets,
                                                struct delivery_prior prior, struct delivery_host **out,
                                                struct slice *error) {
    struct delivery_config c;
    if (!delivery_read_bootstrap(bootstrap, assets, &c, error))
        return false;
    c.root = slice_copy(root);
    c.embedded.directory = slice_copy(embedded_dir);
    return delivery_host_launch_admitting(&c, prior, nullptr, nullptr, out, error);
}

struct delivery_blob_map delivery_host_embedded_assets(const struct delivery_host *h) {
    return h->store.embedded_assets;
}

uint64_t delivery_host_boot_id(const struct delivery_host *h) {
    return h->launch.boot_id;
}

struct delivery_active delivery_host_active_release(const struct delivery_host *h) {
    return h->launch.active;
}

static bool stale(struct slice *error) {
    *error = TEXT("release is no longer staged; discard its late completion");
    return false;
}

bool delivery_host_open_asset(const struct delivery_host *h, struct slice name, struct u8_list *out,
                              bool *missing, struct slice *error) {
    if (missing)
        *missing = h->generation && !delivery_blob_map_has(h->generation->assets, name);
    if (!h->generation)
        return stale(error);
    return delivery_asset_bytes(h->generation, name, out, error);
}

bool delivery_host_mark_first_pixel(struct delivery_host *h, uint64_t now, struct slice *error) {
    if (h->launch.boot_id
        && (!delivery_mark_first_pixel(&h->store, h->launch.boot_id, now, error) || !arm(h, error)))
        return false;
    h->first_pixel_ms = (struct u64_option){true, now};
    return true;
}

bool delivery_host_mark_healthy(struct delivery_host *h, uint64_t now, struct slice *error) {
    if (h->launch.boot_id && !delivery_mark_healthy(&h->store, h->launch.boot_id, now, error))
        return false;
    h->healthy = true;
    disarm(h);
    return true;
}

bool delivery_host_mark_abnormal_exit(struct delivery_host *h, uint64_t now, struct slice *error) {
    return !h->launch.boot_id || delivery_mark_abnormal_exit(&h->store, h->launch.boot_id, now, error);
}

bool delivery_host_mark_clean_exit(struct delivery_host *h, struct slice *error) {
    if (h->launch.boot_id && !delivery_mark_clean_exit(&h->store, h->launch.boot_id, error))
        return false;
    disarm(h);
    return true;
}

static bool recover(struct delivery_host *h, struct slice reason, struct u64_option now,
                    struct delivery_active *out, struct slice *error) {
    uint64_t id = h->launch.boot_id;
    if (!id) {
        *error = TEXT("boot attempt is stale; discard its late notification");
        return false;
    }
    struct delivery_launch next;
    if (!delivery_report_unhealthy_launch(&h->store, id, reason, h->schema_version, now,
                                          id == h->live_attempt, &next, error))
        return false;
    h->live_attempt = 0;
    h->first_pixel_ms = (struct u64_option){};
    h->launch = next;
    h->healthy = false;
    disarm(h);
    // Once demoted, the old generation must never serve reads, even if opening recovery fails.
    if (h->generation)
        delivery_generation_drop(h->generation);
    h->generation = nullptr;
    if (!pin(h, error) || !arm(h, error))
        return false;
    if (out)
        *out = next.active;
    return true;
}

bool delivery_host_reject_launch(struct delivery_host *h, struct delivery_active *out, struct slice *error) {
    return recover(h, TEXT("session-creation"), (struct u64_option){}, out, error);
}

bool delivery_host_report_unhealthy(struct delivery_host *h, struct slice reason, uint64_t now,
                                    struct delivery_active *out, struct slice *error) {
    if (!h->launch.active.installed) {
        if (out)
            *out = h->launch.active;
        return true;
    }
    return recover(h, reason, (struct u64_option){true, now}, out, error);
}

bool delivery_host_suspend(struct delivery_host *h, struct slice *error) {
    if (!h->generation)
        return stale(error);
    struct delivery_suspended_launch *paused = NEW(struct delivery_suspended_launch);
    if (!delivery_suspend(&h->store, &h->launch, h->generation, paused, error))
        return false;
    h->generation = nullptr;
    disarm(h);
    h->suspended = paused;
    return true;
}

bool delivery_host_resume(struct delivery_host *h, struct slice *error) {
    if (!h->suspended)
        return stale(error);
    struct delivery_generation *generation = NEW(struct delivery_generation);
    if (!delivery_resume(&h->store, h->suspended, h->schema_version, generation, error))
        return false;
    struct delivery_crash_marker marker = {.fd = -1};
    if (h->launch.boot_id && !h->healthy
        && !delivery_open_crash_marker_if_open(&h->store, h->launch.boot_id, &marker, error)) {
        struct delivery_suspended_launch paused;
        struct slice ignored;
        if (delivery_suspend(&h->store, &h->launch, generation, &paused, &ignored))
            *h->suspended = paused;
        else
            delivery_abandon_launch(&h->store, &h->launch, generation);
        return false;
    }
    h->generation = generation;
    h->suspended = nullptr;
    set_marker(h->marker, marker);
    return true;
}

void delivery_host_abandon(struct delivery_host *h) {
    if (h->generation)
        delivery_abandon_launch(&h->store, &h->launch, h->generation);
    h->generation = nullptr;
    disarm(h);
}

struct slice delivery_host_active_release_json(struct delivery_active release) {
    if (!release.installed)
        return TEXT("{\"kind\":\"embedded\"}");
    return format("{{\"kind\":\"staged\",\"manifest_sha256\":\"{}\",\"sequence\":{}}}",
                  delivery_hex(release.id.manifest_sha256), release.id.sequence);
}

struct slice delivery_host_status_json(const struct delivery_host *h) {
    struct delivery_active active = h->launch.active;
    struct slice boot = h->launch.boot_id ? format("{}", h->launch.boot_id) : TEXT("null");
    struct slice pixel = h->first_pixel_ms.some ? format("{}", h->first_pixel_ms.value) : TEXT("null");
    struct slice kind = active.installed ? TEXT("staged") : TEXT("embedded");
    struct slice hash =
        active.installed ? format("\"{}\"", delivery_hex(active.id.manifest_sha256)) : TEXT("null");
    struct slice sequence = active.installed ? format("{}", active.id.sequence) : TEXT("null");
    return format("{{\"boot_id\":{},\"first_pixel_ms\":{},\"healthy\":{},\"kind\":\"{}\",\"manifest_sha256\":"
                  "{},\"sequence\":{}}}",
                  boot, pixel, h->healthy, kind, hash, sequence);
}
static bool live_candidate(struct delivery_host *h, struct delivery_active selected, bool offer,
                           struct delivery_generation **out, uint64_t *epoch, struct slice *error) {
    int lock;
    struct delivery_boot_record boot;
    struct slice problem = {};
    *out = nullptr;
    if (!delivery_live_selection(&h->store, h->launch.active, selected, h->schema_version, &lock, &boot,
                                 &problem)) {
        if (offer && slice_equal(problem, TEXT("release is no longer staged; discard its late completion")))
            return true;
        *error = problem;
        return false;
    }
    delivery_unlock(lock);
    *epoch = boot.activation;
    if (!h->generation)
        return stale(error);
    struct delivery_generation *candidate = NEW(struct delivery_generation);
    if (!delivery_store_open_generation(&h->store, selected, candidate, error))
        return false;
    struct u8_list old, next;
    if (!delivery_live_contract(h->generation, &old, error)
        || !delivery_live_contract(candidate, &next, error)) {
        delivery_generation_drop(candidate);
        return false;
    }
    if (old.count != next.count || (old.count && memcmp(old.at, next.at, old.count))) {
        delivery_generation_drop(candidate);
        if (offer)
            return true;
        *error = TEXT("release cannot migrate persisted state: live replacement changes persistent state");
        return false;
    }
    *out = candidate;
    return true;
}

bool delivery_host_live_offer(struct delivery_host *h, struct delivery_id *id,
                              struct delivery_generation **generation, struct slice *error) {
    *generation = nullptr;
    if (!h->healthy || !h->first_pixel_ms.some)
        return true;
    struct delivery_active selected;
    if (!delivery_store_select_launch(&h->store, &selected, error))
        return false;
    if (!selected.installed)
        return true;
    uint64_t epoch;
    if (!live_candidate(h, selected, true, generation, &epoch, error))
        return false;
    if (*generation)
        *id = selected.id;
    return true;
}

bool delivery_host_adopt_live(struct delivery_host *h, struct delivery_id expected, void **mounted,
                              delivery_prepare *prepare, delivery_discard *discard, void *context,
                              void **retired, struct delivery_generation **retired_pin, struct slice *error) {
    if (!h->healthy || !h->first_pixel_ms.some) {
        *error = TEXT("boot transition is incompatible with the current boot stage");
        return false;
    }
    struct delivery_active selected = {true, expected};
    struct delivery_generation *candidate;
    uint64_t epoch;
    if (!live_candidate(h, selected, false, &candidate, &epoch, error))
        return false;
    struct delivery_marker_slot *slot = new_slot(error);
    void *replacement;
    if (!slot || !prepare(context, candidate, *mounted, &replacement, error))
        goto fail;
    struct delivery_launch launch;
    struct delivery_crash_marker marker;
    // The selected release may have changed during preparation. Recheck its activation epoch.
    if (!delivery_begin_live(&h->store, h->launch.active, selected, h->schema_version, epoch, &launch,
                             &marker, error)) {
        discard(context, replacement);
        goto fail;
    }
    disarm(h);
    delivery_marker_release(h->marker);
    h->marker = slot;
    set_marker(slot, marker);
    h->live_attempt = launch.boot_id;
    h->launch = launch;
    if (retired_pin)
        *retired_pin = h->generation;
    else
        delivery_generation_drop(h->generation);
    h->generation = candidate;
    h->first_pixel_ms = (struct u64_option){};
    h->healthy = false;
    *retired = *mounted;
    *mounted = replacement;
    return true;
fail:
    delivery_marker_release(slot);
    delivery_generation_drop(candidate);
    return false;
}
#endif
