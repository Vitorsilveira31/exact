// delivery/src/boot.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "boot-io.h"

#define STALE_BOOT TEXT("boot attempt is stale; discard its late notification")
#define BOOT_STAGE TEXT("boot transition is incompatible with the current boot stage")
#define BOOT_TIME                                                                                            \
    TEXT("boot time is outside the interval for this transition; use the first-pixel monotonic clock")
#define EXHAUSTED TEXT("boot attempt identity exhausted")
#define LAUNCH_REFUSED TEXT("the selected release refused the launch input; check the requested destination")
#define SCHEMA(message) TEXT("release cannot migrate persisted state: " message)

static bool inside_window(uint64_t first, uint64_t now) {
    return now >= first && now - first < DELIVERY_STABILITY_MS;
}
static bool early(uint64_t first, uint64_t now) {
    return now < first || inside_window(first, now);
}

bool delivery_crash_mark(const struct delivery_crash_marker *marker, uint64_t now_ms) {
    if (marker->fd < 0
        || (marker->first_pixel_ms.some && !inside_window(marker->first_pixel_ms.value, now_ms)))
        return false;
    // The signal handler writes only to its pre-opened descriptor and preserves the interrupted errno.
    int saved = errno;
    uint8_t stamp[9];
    stamp[0] = 1;
    put_little_u64(stamp + 1, now_ms);
    ssize_t n;
    do {
        n = pwrite(marker->fd, stamp, sizeof stamp, 8);
    } while (n < 0 && errno == EINTR);
    errno = saved;
    return n == sizeof stamp;
}

void delivery_crash_marker_drop(struct delivery_crash_marker *marker) {
    store_close(&marker->fd);
}

static bool read_marker(const struct delivery_store *store, uint64_t id, bool *matches,
                        struct u64_option *time, struct slice *error) {
    *matches = false;
    *time = (struct u64_option){};
    STORE_FD fd = -1;
    TRY(delivery_open(path_join(store->root, TEXT("crash")), &fd, error));
    if (fd < 0)
        return true;
    uint8_t bytes[17];
    TRY(read_exact(fd, bytes, sizeof bytes, false, error));
    *matches = little_u64(bytes) == id;
    if (*matches && bytes[8] == 1)
        *time = (struct u64_option){true, little_u64(bytes + 9)};
    return true;
}
static bool marker_crashed(const struct delivery_store *store, uint64_t id, uint64_t first, bool *out,
                           struct slice *error) {
    bool matches;
    struct u64_option time;
    TRY(read_marker(store, id, &matches, &time, error));
    *out = time.some && early(first, time.value);
    return true;
}

static bool open_marker_file(const struct delivery_store *store, uint64_t id, struct u64_option first,
                             struct delivery_crash_marker *out, struct slice *error) {
    bool matches;
    struct u64_option time;
    TRY(read_marker(store, id, &matches, &time, error));
    struct slice path = path_join(store->root, TEXT("crash"));
    if (!matches) {
        uint8_t bytes[17] = {};
        put_little_u64(bytes, id);
        TRY(delivery_write_bytes(path, (struct slice){(const char *)bytes, sizeof bytes}, error));
    }
    int fd;
    TRY(delivery_open_existing(path, true, &fd, error));
    if (fd < 0)
        return store_fail(error, STALE_BOOT);
    *out = (struct delivery_crash_marker){fd, first};
    return true;
}

static bool abnormal(const struct delivery_store *store, const struct delivery_attempt *attempt,
                     struct delivery_prior prior, bool *out, struct slice *error) {
    *out = false;
    if (attempt->stage == DELIVERY_CLOSED)
        return true;
    bool matching = prior.boot_id == attempt->id;
    if (attempt->stage == DELIVERY_PRE_FIRST_PIXEL) {
        if (attempt->crashed || (attempt->armed && !(matching && prior.kind == DELIVERY_OS_TERMINATION))) {
            *out = true;
            return true;
        }
        bool matches;
        struct u64_option time;
        TRY(read_marker(store, attempt->id, &matches, &time, error));
        *out = time.some;
        return true;
    }
    uint64_t first = attempt->first_pixel_ms;
    if (attempt->crashed || (matching && prior.kind == DELIVERY_CRASHED && early(first, prior.now_ms))) {
        *out = true;
        return true;
    }
    return marker_crashed(store, attempt->id, first, out, error);
}

static bool demote(const struct delivery_store *store, struct delivery_boot_record *boot, struct slice reason,
                   uint32_t version, bool *changed, struct delivery_quarantined *out, struct slice *error) {
    *changed = false;
    if (!boot->active_some)
        return store_fail(error, BOOT_STAGE);
    struct delivery_id release = boot->active.id;
    struct slice ignored;
    STORE_LOCK pin = -1;
    bool fallback = boot->healthy_some && !delivery_id_equal(boot->healthy.id, release)
                    && delivery_schema_reads(boot->healthy.schema, version)
                    && delivery_store_verify_recovery(store, boot->healthy, &pin, &ignored);
    if (!fallback && !delivery_schema_reads(store->embedded, version))
        return true;
    if (boot->quarantine == UINT64_MAX)
        return store_fail(error, STORE_RECORD);
    ++boot->quarantine;
    boot->active_some = fallback;
    boot->active = fallback ? boot->healthy : (struct delivery_release){};
    boot->healthy_some = false;
    boot->healthy = (struct delivery_release){};
    boot->stable = fallback;
    TRY(delivery_boot_next_activation(boot, error));
    *out = (struct delivery_quarantined){.release = release, .reason = reason};
    *changed = true;
    return true;
}

static bool launch_lease(const struct delivery_store *store, uint64_t activation, int *out,
                         struct slice *error) {
    int fd;
    TRY(delivery_lock_file(path_join(store->root, format("launch-{}.lock", activation)), &fd, error));
    return delivery_try_lock(fd, false, out, error);
}
void delivery_release_owner(struct delivery_store *store) {
    if (store->launch_owner)
        store_unlock(&store->launch_owner->lease);
    store->launch_owner = nullptr;
}
static void claim(struct delivery_store *store, uint64_t activation, uint64_t id, int lease) {
    delivery_release_owner(store);
    store->launch_owner = BOX((struct delivery_launch_owner){activation, id, lease});
}
static bool preview(const struct delivery_store *store, const struct delivery_release *selected,
                    delivery_admit *admit, void *context) {
    struct delivery_generation *generation = NEW(struct delivery_generation);
    struct slice error = {};
    bool opened = delivery_store_preview(store, selected, generation, &error);
    return admit(context, opened ? generation : nullptr, error);
}
static bool readable(const struct delivery_store *store, const struct delivery_boot_record *boot,
                     uint32_t version, struct slice *error) {
    if (boot->active_some)
        return delivery_schema_reads(boot->active.schema, version)
               || store_fail(error, SCHEMA("selected release cannot read on-disk state"));
    return delivery_schema_reads(store->embedded, version)
           || store_fail(error, SCHEMA("embedded bundle cannot read on-disk state"));
}

bool delivery_begin_launch(struct delivery_store *store, uint32_t version, struct delivery_launch *out,
                           struct slice *error) {
    return delivery_begin_launch_with_termination(store, version, (struct delivery_prior){}, out, error);
}
bool delivery_begin_launch_with_termination(struct delivery_store *store, uint32_t version,
                                            struct delivery_prior prior, struct delivery_launch *out,
                                            struct slice *error) {
    int lock;
    struct delivery_boot_record before;
    TRY(delivery_store_lock_open_boot(store, &lock, &before, error));
    return delivery_begin_launch_locked(store, lock, before, version, prior, out, error);
}
bool delivery_begin_launch_locked(struct delivery_store *store, int lock, struct delivery_boot_record before,
                                  uint32_t version, struct delivery_prior prior, struct delivery_launch *out,
                                  struct slice *error) {
    return delivery_begin_checked(store, lock, before, version, prior, nullptr, nullptr, out, error);
}

bool delivery_begin_checked(struct delivery_store *store, int transaction, struct delivery_boot_record before,
                            uint32_t version, struct delivery_prior prior, delivery_admit *admit,
                            void *context, struct delivery_launch *out, struct slice *error) {
    STORE_LOCK lock = transaction;
    STORE_BINARY binary = {.recovery_pin = -1};
    struct delivery_boot_record boot = before;
    TRY(delivery_store_check_binary(store, &lock, &boot, (struct u32_option){true, version}, &binary, error));
    if (binary.kind == DELIVERY_EMBEDDED_ONLY) {
        if (!delivery_schema_reads(store->embedded, version))
            return store_fail(error, SCHEMA("embedded bundle cannot read on-disk state"));
        if (admit) {
            store_unlock(&lock);
            if (!preview(store, nullptr, admit, context))
                return store_fail(error, LAUNCH_REFUSED);
        }
        delivery_release_owner(store);
        *out = (struct delivery_launch){.activation_epoch = boot.activation};
        return true;
    }

    bool upgraded = binary.kind == DELIVERY_CHANGED;
    bool was_active = boot.active_some;
    STORE_LOCK lease = -1;
    struct delivery_launch_owner *owner = store->launch_owner;
    if (owner && owner->activation != boot.activation)
        owner = nullptr;
    if (was_active) {
        if (!owner)
            TRY(launch_lease(store, boot.activation, &lease, error));
        bool reuse = owner && boot.pending_some && boot.pending.id == owner->id
                     && boot.pending.stage != DELIVERY_CLOSED;
        if (reuse || (!owner && lease < 0)) {
            TRY(readable(store, &boot, version, error));
            if (upgraded)
                TRY(delivery_store_write_boot(store, &boot, error));
            if (!owner)
                delivery_release_owner(store);
            *out =
                (struct delivery_launch){delivery_selection(&boot), owner ? owner->id : 0, boot.activation};
            return true;
        }
    }
    if (boot.pending_some) {
        bool failed;
        TRY(abnormal(store, &boot.pending, prior, &failed, error));
        if (!failed)
            boot.abnormal = 0;
        else if (boot.abnormal < UINT8_MAX)
            ++boot.abnormal;
    }
    bool demoted = false;
    struct delivery_quarantined quarantine;
    if (boot.abnormal >= 2) {
        TRY(demote(store, &boot, TEXT("abnormal-exits"), version, &demoted, &quarantine, error));
        if (demoted) {
            owner = nullptr;
            store_unlock(&lease);
            if (boot.active_some) {
                TRY(launch_lease(store, boot.activation, &lease, error));
                if (lease < 0)
                    return store_fail(error, STALE_BOOT);
            }
        }
    }

    if (admit) {
        // The host can read assets while the lease is held. Recheck the record after taking the lock again.
        store_unlock(&lock);
        bool accepted = preview(store, boot.active_some ? &boot.active : nullptr, admit, context);
        struct delivery_boot_record current;
        TRY(delivery_store_lock_open_boot(store, &lock, &current, error));
        if (!delivery_boot_equal(&current, &before))
            return store_fail(error, STORE_STALE);
        if (!accepted)
            return store_fail(error, LAUNCH_REFUSED);
    }

    TRY(readable(store, &boot, version, error));
    uint64_t id = 0;
    if (boot.active_some) {
        if (boot.last_boot_id == UINT64_MAX)
            return store_fail(error, EXHAUSTED);
        id = ++boot.last_boot_id;
        if (boot.abnormal >= 2) {
            boot.failed_recovery_some = true;
            boot.failed_recovery = id;
            boot.abnormal = 0;
        }
        boot.pending_some = true;
        boot.pending = (struct delivery_attempt){.id = id, .stage = DELIVERY_PRE_FIRST_PIXEL, .armed = true};
    }
    if (demoted)
        TRY(delivery_write_quarantine(delivery_store_quarantine_path(store, boot.quarantine), &quarantine,
                                      error));
    if (was_active || upgraded)
        TRY(delivery_store_write_boot(store, &boot, error));
    if (!id)
        delivery_release_owner(store);
    else if (lease >= 0)
        claim(store, boot.activation, id, store_take(&lease));
    else if (owner)
        owner->id = id;
    *out = (struct delivery_launch){delivery_selection(&boot), id, boot.activation};
    return true;
}

bool delivery_live_selection(const struct delivery_store *store, struct delivery_active running,
                             struct delivery_active expected, uint32_t version, int *out,
                             struct delivery_boot_record *boot, struct slice *error) {
    STORE_LOCK lock = -1;
    STORE_BINARY binary = {.recovery_pin = -1};
    TRY(delivery_store_lock_boot(store, &lock, boot, (struct u32_option){true, version}, &binary, error));
    struct delivery_active fallback = {.installed = boot->healthy_some, .id = boot->healthy.id};
    if (!boot->active_some || binary.kind != DELIVERY_CURRENT
        || !delivery_active_equal(delivery_selection(boot), expected)
        || delivery_active_equal(running, expected) || !delivery_active_equal(fallback, running)
        || boot->stable || boot->pending_some || boot->abnormal)
        return store_fail(error, STORE_STALE);
    struct delivery_schema schema = boot->healthy_some ? boot->healthy.schema : store->embedded;
    struct delivery_schema selected = boot->active.schema;
    if (schema.min_read != selected.min_read || schema.max_read != selected.max_read
        || schema.writes != selected.writes || schema.writes != version)
        return store_fail(error, SCHEMA("live replacement requires the same on-disk schema"));
    *out = store_take(&lock);
    return true;
}
bool delivery_begin_live(struct delivery_store *store, struct delivery_active running,
                         struct delivery_active expected, uint32_t version, uint64_t epoch,
                         struct delivery_launch *out, struct delivery_crash_marker *marker,
                         struct slice *error) {
    STORE_LOCK lock = -1;
    struct delivery_boot_record boot;
    TRY(delivery_live_selection(store, running, expected, version, &lock, &boot, error));
    if (boot.activation != epoch)
        return store_fail(error, STORE_STALE);
    if (boot.last_boot_id == UINT64_MAX)
        return store_fail(error, EXHAUSTED);
    uint64_t id = boot.last_boot_id + 1;
    // Failure to open the marker must not leave a durable attempt without a live owner.
    [[gnu::cleanup(delivery_crash_marker_drop)]] struct delivery_crash_marker opened = {.fd = -1};
    TRY(open_marker_file(store, id, (struct u64_option){}, &opened, error));
    struct delivery_launch launch;
    TRY(delivery_begin_launch_locked(store, store_take(&lock), boot, version, (struct delivery_prior){},
                                     &launch, error));
    if (launch.boot_id != id || !delivery_active_equal(launch.active, expected))
        return store_fail(error, STALE_BOOT);
    *marker = opened;
    opened.fd = -1;
    *out = launch;
    return true;
}

static bool lock_owned(const struct delivery_store *store, uint64_t id, int *lock,
                       struct delivery_boot_record *boot, struct slice *error) {
    STORE_BINARY binary = {.recovery_pin = -1};
    TRY(delivery_store_lock_boot(store, lock, boot, (struct u32_option){}, &binary, error));
    const struct delivery_launch_owner *owner = store->launch_owner;
    if (!owner || owner->activation != boot->activation || owner->id != id || !boot->pending_some
        || boot->pending.id != id)
        return store_fail(error, STALE_BOOT);
    return true;
}
bool delivery_open_crash_marker_if_open(const struct delivery_store *store, uint64_t id,
                                        struct delivery_crash_marker *out, struct slice *error) {
    STORE_LOCK lock = -1;
    struct delivery_boot_record boot;
    TRY(lock_owned(store, id, &lock, &boot, error));
    if (boot.pending.stage == DELIVERY_CLOSED) {
        *out = (struct delivery_crash_marker){.fd = -1};
        return true;
    }
    struct u64_option first = {.some = boot.pending.stage == DELIVERY_POST_FIRST_PIXEL,
                               .value = boot.pending.first_pixel_ms};
    return open_marker_file(store, id, first, out, error);
}
bool delivery_get_crash_marker(const struct delivery_store *store, uint64_t id,
                               struct delivery_crash_marker *out, struct slice *error) {
    TRY(delivery_open_crash_marker_if_open(store, id, out, error));
    return out->fd >= 0 || store_fail(error, BOOT_STAGE);
}

enum transition { FIRST_PIXEL, ABNORMAL, CLEAN, BACKGROUND, HEALTHY };
static bool change_boot(struct delivery_store *store, uint64_t id, enum transition change, uint64_t now,
                        struct slice *error) {
    STORE_LOCK lock = -1;
    struct delivery_boot_record boot;
    TRY(lock_owned(store, id, &lock, &boot, error));
    struct delivery_attempt *attempt = &boot.pending;
    switch (change) {
    case FIRST_PIXEL:
        if (attempt->stage != DELIVERY_PRE_FIRST_PIXEL)
            return store_fail(error, BOOT_STAGE);
        attempt->stage = DELIVERY_POST_FIRST_PIXEL;
        attempt->first_pixel_ms = now;
        attempt->armed = false;
        break;
    case ABNORMAL:
        if (attempt->stage == DELIVERY_PRE_FIRST_PIXEL)
            attempt->crashed = true;
        else if (attempt->stage == DELIVERY_POST_FIRST_PIXEL) {
            if (now < attempt->first_pixel_ms)
                return store_fail(error, BOOT_TIME);
            attempt->crashed |= inside_window(attempt->first_pixel_ms, now);
        }
        break;
    case HEALTHY: {
        if (attempt->stage != DELIVERY_POST_FIRST_PIXEL || attempt->crashed)
            return store_fail(error, BOOT_STAGE);
        bool crashed;
        TRY(marker_crashed(store, id, attempt->first_pixel_ms, &crashed, error));
        if (crashed)
            return store_fail(error, BOOT_STAGE);
        if (early(attempt->first_pixel_ms, now))
            return store_fail(error, BOOT_TIME);
        boot.stable = true;
        [[fallthrough]];
    }
    case CLEAN:
        *attempt = (struct delivery_attempt){.id = id, .stage = DELIVERY_CLOSED};
        boot.abnormal = 0;
        break;
    case BACKGROUND:
        if (attempt->stage == DELIVERY_PRE_FIRST_PIXEL)
            attempt->armed = false;
        break;
    }
    TRY(delivery_store_write_boot(store, &boot, error));
    if (change == BACKGROUND || change == CLEAN)
        delivery_release_owner(store);
    return true;
}

bool delivery_mark_first_pixel(struct delivery_store *store, uint64_t id, uint64_t now_ms,
                               struct slice *error) {
    return change_boot(store, id, FIRST_PIXEL, now_ms, error);
}
bool delivery_mark_abnormal_exit(struct delivery_store *store, uint64_t id, uint64_t now_ms,
                                 struct slice *error) {
    return change_boot(store, id, ABNORMAL, now_ms, error);
}
bool delivery_mark_clean_exit(struct delivery_store *store, uint64_t id, struct slice *error) {
    return change_boot(store, id, CLEAN, 0, error);
}
bool delivery_mark_backgrounded(struct delivery_store *store, uint64_t id, struct slice *error) {
    return change_boot(store, id, BACKGROUND, 0, error);
}
bool delivery_mark_healthy(struct delivery_store *store, uint64_t id, uint64_t now_ms, struct slice *error) {
    return change_boot(store, id, HEALTHY, now_ms, error);
}

bool delivery_suspend(struct delivery_store *store, const struct delivery_launch *launch,
                      struct delivery_generation *generation, struct delivery_suspended_launch *out,
                      struct slice *error) {
    if (launch->boot_id)
        TRY(delivery_mark_backgrounded(store, launch->boot_id, error));
    delivery_generation_drop(generation);
    *out = (struct delivery_suspended_launch){store->root, *launch};
    return true;
}
void delivery_abandon_launch(struct delivery_store *store, const struct delivery_launch *launch,
                             struct delivery_generation *generation) {
    const struct delivery_launch_owner *owner = store->launch_owner;
    if (owner && owner->id == launch->boot_id && owner->activation == launch->activation_epoch)
        delivery_release_owner(store);
    delivery_generation_drop(generation);
}

bool delivery_resume(struct delivery_store *store, const struct delivery_suspended_launch *suspended,
                     uint32_t version, struct delivery_generation *out, struct slice *error) {
    if (!slice_equal(suspended->root, store->root))
        return store_fail(error, STORE_OWNER);
    const struct delivery_launch *launch = &suspended->launch;
    [[gnu::cleanup(delivery_generation_drop)]] struct delivery_generation generation = {.pin = -1};
    TRY(delivery_store_open_generation(store, launch->active, &generation, error));
    STORE_LOCK lock = -1;
    STORE_BINARY binary = {.recovery_pin = -1};
    struct delivery_boot_record boot;
    TRY(delivery_store_lock_selection(store, &lock, &boot, (struct u32_option){}, &binary, error));
    if (boot.activation != launch->activation_epoch
        || !delivery_active_equal(delivery_store_launch_selection(&boot, &binary), launch->active)
        || (launch->active.installed && !boot.active_some))
        return store_fail(error, STORE_STALE);
    struct delivery_schema schema = launch->active.installed ? boot.active.schema : store->embedded;
    if (!delivery_schema_reads(schema, version))
        return store_fail(error, SCHEMA("resumed release cannot read on-disk state"));
    if (launch->boot_id) {
        if (!boot.pending_some || boot.pending.id != launch->boot_id)
            return store_fail(error, STALE_BOOT);
        STORE_LOCK lease = -1;
        TRY(launch_lease(store, boot.activation, &lease, error));
        if (lease < 0)
            return store_fail(error, STALE_BOOT);
        if (boot.pending.stage == DELIVERY_PRE_FIRST_PIXEL) {
            boot.pending.armed = true;
            TRY(delivery_store_write_boot(store, &boot, error));
        }
        claim(store, boot.activation, launch->boot_id, store_take(&lease));
    }
    *out = TAKE(&generation);
    return true;
}

bool delivery_report_unhealthy_launch(struct delivery_store *store, uint64_t id, struct slice reason,
                                      uint32_t version, struct u64_option now_ms, bool live,
                                      struct delivery_launch *out, struct slice *error) {
    STORE_LOCK lock = -1;
    struct delivery_boot_record boot;
    TRY(lock_owned(store, id, &lock, &boot, error));
    const struct delivery_attempt *attempt = &boot.pending;
    if (attempt->stage == DELIVERY_POST_FIRST_PIXEL) {
        if (!now_ms.some)
            return store_fail(error, BOOT_STAGE);
        if (!inside_window(attempt->first_pixel_ms, now_ms.value))
            return store_fail(error, BOOT_TIME);
    } else if (attempt->stage != DELIVERY_PRE_FIRST_PIXEL || !attempt->armed || (!live && now_ms.some)) {
        return store_fail(error, BOOT_STAGE);
    }
    bool demoted;
    struct delivery_quarantined quarantine;
    TRY(demote(store, &boot, reason, version, &demoted, &quarantine, error));
    if (!demoted)
        return store_fail(error, SCHEMA("recovery cannot read on-disk state"));
    TRY(delivery_write_quarantine(delivery_store_quarantine_path(store, boot.quarantine), &quarantine,
                                  error));
    // A constructor refusal must give the staged fallback its own attempt before presenting it.
    if (!now_ms.some && boot.active_some)
        return delivery_begin_launch_locked(store, store_take(&lock), boot, version,
                                            (struct delivery_prior){}, out, error);
    TRY(delivery_store_write_boot(store, &boot, error));
    delivery_release_owner(store);
    *out = (struct delivery_launch){.active = delivery_selection(&boot), .activation_epoch = boot.activation};
    return true;
}

bool delivery_report_unhealthy(struct delivery_store *store, uint64_t id, struct slice reason,
                               uint32_t version, uint64_t now_ms, struct delivery_active *out,
                               struct slice *error) {
    struct delivery_launch launch;
    TRY(delivery_report_unhealthy_launch(store, id, reason, version, (struct u64_option){true, now_ms}, false,
                                         &launch, error));
    *out = launch.active;
    return true;
}
#endif
