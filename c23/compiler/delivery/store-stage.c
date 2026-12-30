// delivery/src/store.rs (LLP 1172.014 E3, E4)
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "boot-io.h"
#include <time.h>

static bool scan_quarantine(const struct delivery_store *s, const struct delivery_id *id, uint64_t *count,
                            struct delivery_quarantined_list *list, struct slice *error) {
    struct delivery_boot_record boot;
    TRY(store_boot_record(s, &boot, error));
    *count = boot.quarantine;
    for (uint64_t i = 0; i < boot.quarantine; i++) {
        struct delivery_quarantined value;
        bool found;
        TRY(delivery_read_quarantine(delivery_store_quarantine_path(s, i + 1), &value, &found, error));
        if (!found)
            return store_fail(error, STORE_RECORD);
        if (id && delivery_id_equal(*id, value.release))
            return store_fail(error,
                              TEXT("release was quarantined; publish a corrected release at a new sequence"));
        if (list)
            PUSH(list, value);
    }
    return true;
}
bool delivery_store_quarantined(const struct delivery_store *s, struct delivery_quarantined_list *out,
                                struct slice *error) {
    uint64_t count;
    struct delivery_quarantined_list list = {};
    TRY(scan_quarantine(s, nullptr, &count, &list, error));
    *out = list;
    return true;
}

bool store_stage_for(const struct delivery_store *s, const struct delivery_boot_record *boot,
                     struct delivery_stage *stage, struct delivery_signed_stage *metadata, bool *found,
                     struct slice *error) {
    TRY(delivery_read_stage(path_join(s->root, TEXT("stage.json")), stage, metadata, found, error));
    if (*found && stage->epoch == boot->installed_stage)
        *found = false;
    return true;
}
static bool reads_both(struct delivery_schema schema, uint32_t current, uint32_t migrated) {
    return delivery_schema_reads(schema, current) && delivery_schema_reads(schema, migrated);
}
static bool check_migration(const struct delivery_store *s, const struct delivery_boot_record *boot,
                            struct delivery_schema candidate, uint32_t current,
                            struct delivery_release *fallback, int *pin, struct slice *error) {
    if (current < s->envelope.min_schema_version || !delivery_schema_reads(candidate, current)
        || candidate.writes < current)
        return store_fail(error,
                          STORE_SCHEMA("candidate must read current state and may not regress its schema"));
    const struct delivery_release *choices[2] = {boot->active_some && boot->stable ? &boot->active : nullptr,
                                                 boot->healthy_some ? &boot->healthy : nullptr};
    for (size_t i = 0; i < 2; i++) {
        const struct delivery_release *r = choices[i];
        struct slice ignored = {};
        if (r && reads_both(r->schema, current, candidate.writes)
            && delivery_store_verify_recovery(s, *r, pin, &ignored)) {
            *fallback = *r;
            return true;
        }
    }
    return reads_both(s->embedded, current, candidate.writes)
           || store_fail(error,
                         STORE_SCHEMA("install intact recovery that reads the current and migrated state"));
}
static bool staging_trust(const struct delivery_store *s, struct trust_state *trust, struct slice *error) {
    STORE_LOCK lock = -1;
    struct delivery_boot_record boot;
    TRY(delivery_transaction(s->root, &lock, error));
    TRY(store_boot_record(s, &boot, error));
    TRY(store_read_trust(s, &boot, trust, error));
    return store_commit_initialization(s, error);
}
static bool accept_staging(const struct delivery_store *s, const struct trust_state *before,
                           const struct trust_state *next, struct slice *error) {
    STORE_LOCK lock = -1;
    struct delivery_boot_record boot;
    struct trust_state current;
    TRY(delivery_transaction(s->root, &lock, error));
    TRY(store_boot_record(s, &boot, error));
    TRY(store_read_trust(s, &boot, &current, error));
    if (!trust_state_equal(&current, before))
        return store_fail(error, STORE_TRUST);
    return store_accept_trust(s, &boot, before, next, error);
}

// A publication may include consecutive old roots ending at the exact stored
// bytes. Only the suffix can supply a new root and must verify from that anchor.
static struct slice_list published_suffix(const struct trust_state *trust, struct slice_list roots) {
    if (roots.count > TRUST_MAX_ROOT_STEPS)
        return roots;
    for (uint32_t i = 0; i < roots.count; i++) {
        if (!slice_equal(roots.at[i], trust->root_bytes))
            continue;
        for (uint32_t back = 1; back <= i; back++) {
            struct trust_root_metadata earlier;
            struct slice ignored = {};
            if (back > trust->root_version
                || !trust_parse_root(roots.at[i - back], nullptr, &earlier, &ignored)
                || earlier.version != trust->root_version - back
                || !slice_equal(earlier.domain, trust->domain)
                || !slice_equal(earlier.channel, trust->channel))
                return roots;
        }
        return (struct slice_list){.at = roots.at + i + 1, .count = roots.count - i - 1};
    }
    return roots;
}
static bool verify_update(const struct delivery_store *s, struct delivery_update u, bool published,
                          struct trust_verified_outcome *out, struct slice *error) {
    struct trust_state trust;
    TRY(staging_trust(s, &trust, error));
    struct slice_list roots = published ? published_suffix(&trust, u.root_chain) : u.root_chain;
    struct trust_verified_root root = {};
    struct trust_verifier verifier = trust_default_verifier();
    struct trust_policy policy = trust_default_policy();
    struct slice why = {};
    bool ok = trust_verify_root_chain(&trust, u.now, roots, verifier, policy, &root, &why);
    // A valid rotation remains accepted if a later step in this chain fails.
    if (root.rotated)
        TRY(accept_staging(s, &trust, &root.next_state, error));
    if (!ok || !trust_verify_release(&root, u.now, u.timestamp, u.targets, verifier, policy, out, &why))
        return store_trust_error(error, why);
    return accept_staging(s, &root.next_state, &out->next_state, error);
}
static struct slice compact_receipt(struct delivery_manifest manifest) {
    manifest.assets = (struct delivery_blob_map){};
    return delivery_serialize_manifest(&manifest);
}
static bool repair_lengths(const struct delivery_store *s, int dir, const struct delivery_manifest *manifest,
                           struct delivery_transfer *transfer, struct slice_list *repairs,
                           struct slice *error) {
    struct delivery_digest_map index = {};
    TRY(delivery_blob_index(manifest->assets, &index, error));
    EACH (entry, index) {
        struct slice name = delivery_hex(entry->key), ignored = {};
        struct u64_option length;
        if (delivery_recorded_length(dir, name, &length, &ignored) && length.some
            && length.value == entry->value.bytes)
            continue;
        if (!repairs->count)
            TRY(delivery_transfer_new(s->root, transfer, error));
        uint8_t bytes[8];
        put_little_u64(bytes, entry->value.bytes);
        TRY(delivery_write_new(transfer->dir, name, (struct u8_list){bytes, 8, 8}, error));
        PUSH(repairs, name);
    }
    return true;
}
static bool publish_release(const struct delivery_store *s, int dir, int temp, struct slice_list repairs,
                            struct delivery_digest digest, struct slice *error) {
    if (dir >= 0) {
        EACH (name, repairs)
            TRY(delivery_dir_rename(temp, *name, dir, *name, error));
        return !repairs.count || delivery_dir_sync(dir, error);
    }
    STORE_FD root = -1, releases = -1, existing = -1;
    TRY(delivery_dir_open(s->root, &root, error));
    TRY(delivery_dir_ensure(root, TEXT("releases"), &releases, error));
    struct slice name = delivery_hex(digest);
    TRY(delivery_dir_child(releases, name, &existing, error));
    if (existing >= 0)
        return store_fail(error, STORE_STALE);
    TRY(delivery_dir_rename(temp, TEXT("release"), releases, name, error));
    TRY(delivery_dir_sync(releases, error));
    return delivery_dir_sync(root, error);
}

static bool stage(struct delivery_store *s, struct delivery_update u, uint32_t schema, bool published,
                  struct delivery_id *out, struct slice *error) {
    struct trust_verified_outcome verified;
    TRY(verify_update(s, u, published, &verified, error));
    struct delivery_id id;
    struct delivery_manifest manifest;
    TRY(delivery_verify_head(&verified, u.manifest, &s->envelope, &id, &manifest, error));
    struct slice envelope = compact_receipt(manifest);
    struct delivery_digest digest = trust_sha256_bytes(envelope);
    uint64_t count;
    TRY(scan_quarantine(s, &id, &count, nullptr, error));
    STORE_FD existing = -1;
    STORE_LOCK pin = -1;
    STORE_TRANSFER transfer = STORE_EMPTY_TRANSFER;
    struct slice_list repairs = {};
    TRY(delivery_release_dir(s->root, id.manifest_sha256, &existing, error));
    if (existing >= 0) {
        struct delivery_manifest receipt;
        TRY(delivery_pin(existing, &pin, error));
        TRY(store_manifest_in(existing, id.manifest_sha256, verified.targets.manifest_bytes, &receipt,
                              error));
        TRY(store_compatibility_receipt(s, id, digest, envelope.length, &receipt, error));
        TRY(repair_lengths(s, existing, &manifest, &transfer, &repairs, error));
    } else
        TRY(delivery_prepare_release(s->root, &manifest, store_bytes(u.manifest), store_bytes(envelope),
                                     &transfer, error));

    struct delivery_boot_record before, boot;
    struct u32_option version = {true, schema};
    {
        STORE_LOCK lock = -1;
        STORE_BINARY binary = {.recovery_pin = -1};
        TRY(delivery_store_lock_boot(s, &lock, &before, version, &binary, error));
    }
    STORE_LOCK recovery = -1;
    if (before.active_some && delivery_id_equal(before.active.id, id)) {
        if (existing < 0)
            return store_fail(error, STORE_STALE);
    } else {
        struct delivery_release fallback;
        TRY(check_migration(s, &before, manifest.schema, schema, &fallback, &recovery, error));
    }
    STORE_LOCK lock = -1;
    STORE_BINARY binary = {.recovery_pin = -1};
    TRY(delivery_store_lock_boot(s, &lock, &boot, version, &binary, error));
    if (boot.quarantine != count || !delivery_same_recovery(&boot, &before))
        return store_fail(error, STORE_STALE);
    struct trust_state current;
    TRY(store_read_trust(s, &boot, &current, error));
    if (!trust_state_equal(&current, &verified.next_state))
        return store_fail(error, STORE_TRUST);
    struct delivery_stage previous;
    struct delivery_signed_stage metadata;
    bool found;
    TRY(store_stage_for(s, &boot, &previous, &metadata, &found, error));
    uint64_t epoch = found && previous.epoch > boot.installed_stage ? previous.epoch : boot.installed_stage;
    if (epoch == UINT64_MAX)
        return store_fail(error, STORE_RECORD);
    TRY(publish_release(s, existing, transfer.dir, repairs, id.manifest_sha256, error));
    struct delivery_trust_checkpoint checkpoint =
        store_trust_checkpoint(s, &current, delivery_serialize_trust(&current));
    struct delivery_stage stage = {epoch + 1, id, current.root_version, verified.targets.manifest_bytes,
                                   checkpoint.digest};
    bool timestamp = verified.root.freshness.kind == TRUST_AUTOMATED && u.timestamp.some;
    struct delivery_signed_stage signed_stage = {timestamp, timestamp ? u.timestamp.value : (struct slice){},
                                                 u.targets};
    TRY(delivery_write_stage(path_join(s->root, TEXT("stage.json")), &stage,
                             delivery_serialize_stage(&signed_stage), error));
    *out = id;
    return true;
}

bool delivery_store_stage_published_update(struct delivery_store *s, struct delivery_update update,
                                           uint32_t schema, struct delivery_id *out, struct slice *error) {
    return stage(s, update, schema, true, out, error);
}
bool delivery_store_stage_update(struct delivery_store *s, struct delivery_update update, uint32_t schema,
                                 struct delivery_id *out, struct slice *error) {
    return stage(s, update, schema, false, out, error);
}

static bool sync_blobs(const struct delivery_store *s, struct slice *error) {
    STORE_FD root = -1, blobs = -1;
    TRY(delivery_dir_open(s->root, &root, error));
    TRY(delivery_dir_child(root, TEXT("blobs"), &blobs, error));
    return blobs < 0 || delivery_dir_sync(blobs, error);
}
static bool activate(struct delivery_store *s, struct delivery_id id, uint32_t schema,
                     const struct delivery_selection *expected, delivery_clock clock, struct slice *error) {
    uint64_t count;
    TRY(scan_quarantine(s, &id, &count, nullptr, error));
    struct delivery_stage stage, current;
    struct delivery_signed_stage metadata, check;
    struct delivery_boot_record before, boot;
    struct u32_option version = {true, schema};
    bool found;
    {
        STORE_LOCK lock = -1;
        STORE_BINARY binary = {.recovery_pin = -1};
        TRY(delivery_store_lock_boot(s, &lock, &before, version, &binary, error));
        if (expected
            && (expected->activation != before.activation
                || !delivery_active_equal(expected->release, delivery_selection(&before))))
            return store_fail(error, STORE_STALE);
        if (before.quarantine != count)
            return store_fail(error, STORE_STALE);
        TRY(store_stage_for(s, &before, &stage, &metadata, &found, error));
        if (!found || !delivery_id_equal(stage.id, id))
            return (before.active_some && delivery_id_equal(before.active.id, id))
                   || store_fail(error, STORE_STALE);
    }
    STORE_FD dir = -1;
    STORE_LOCK candidate = -1, recovery = -1;
    TRY(store_release_directory(s, id.manifest_sha256, &dir, error));
    TRY(delivery_pin(dir, &candidate, error));
    struct delivery_manifest manifest, receipt;
    TRY(store_manifest_in(dir, id.manifest_sha256, stage.manifest_bytes, &manifest, error));
    TRY(delivery_check_envelope(&manifest, &s->envelope, error));
    struct slice envelope = compact_receipt(manifest);
    struct delivery_digest digest = trust_sha256_bytes(envelope);
    TRY(store_compatibility_receipt(s, id, digest, envelope.length, &receipt, error));
    struct delivery_blob_list missing;
    TRY(store_inspect_blobs(s, &manifest, &missing, error));
    if (missing.count)
        return store_fail(error, STORE_MISSING_BLOBS);
    bool repair = before.active_some && delivery_id_equal(before.active.id, id);
    struct delivery_release fallback = {};
    if (!repair)
        TRY(check_migration(s, &before, manifest.schema, schema, &fallback, &recovery, error));

    STORE_LOCK lock = -1;
    STORE_BINARY binary = {.recovery_pin = -1};
    TRY(delivery_store_lock_boot(s, &lock, &boot, version, &binary, error));
    if (boot.quarantine != count || !delivery_same_recovery(&before, &boot))
        return store_fail(error, STORE_STALE);
    TRY(store_stage_for(s, &boot, &current, &check, &found, error));
    if (!found || !store_stage_equal(&current, &stage) || check.timestamp_some != metadata.timestamp_some
        || (check.timestamp_some && !slice_equal(check.timestamp, metadata.timestamp))
        || !slice_equal(check.targets, metadata.targets))
        return store_fail(error, STORE_STALE);
    struct trust_state trust;
    TRY(store_read_trust(s, &boot, &trust, error));
    if (trust.root_version != stage.root_version)
        return store_fail(error, STORE_TRUST);
    TRY(sync_blobs(s, error));
    uint64_t seconds = clock ? clock() : 0;
    struct u64_option now = {seconds != 0, seconds};
    struct trust_verifier verifier = trust_default_verifier();
    struct trust_policy policy = trust_default_policy();
    struct trust_verified_root root;
    struct trust_verified_outcome verified;
    struct slice_option timestamp = {metadata.timestamp_some, metadata.timestamp};
    struct slice why = {};
    if (!trust_verify_root_chain(&trust, now, (struct slice_list){}, verifier, policy, &root, &why)
        || !trust_verify_release(&root, now, timestamp, metadata.targets, verifier, policy, &verified, &why))
        return store_trust_error(error, why);
    if (!trust_state_equal(&trust, &verified.next_state))
        TRY(store_accept_trust(s, &boot, &trust, &verified.next_state, error));
    if (verified.targets.sequence != id.sequence
        || !delivery_digest_equal(verified.targets.manifest_sha256, id.manifest_sha256)
        || verified.targets.manifest_bytes != stage.manifest_bytes)
        return store_fail(error, STORE_TRUST);
    boot.installed_stage = stage.epoch;
    if (!repair) {
        boot.healthy_some = recovery >= 0;
        boot.healthy = fallback;
        boot.active_some = true;
        boot.active =
            (struct delivery_release){id, manifest.schema, digest, envelope.length, stage.manifest_bytes};
        boot.stable = false;
        TRY(delivery_boot_next_activation(&boot, error));
    }
    return delivery_write_boot(s->root, &boot, error);
}

bool delivery_store_activate_if_current_at(struct delivery_store *s, struct delivery_id id, uint32_t schema,
                                           struct delivery_selection expected, delivery_clock now,
                                           struct slice *error) {
    return activate(s, id, schema, &expected, now, error);
}
bool delivery_store_activate_at(struct delivery_store *s, struct delivery_id id, uint32_t schema,
                                delivery_clock now, struct slice *error) {
    return activate(s, id, schema, nullptr, now, error);
}
static uint64_t unix_seconds(void) {
    time_t now = time(nullptr);
    return now < 0 ? 0 : (uint64_t)now;
}
bool delivery_store_activate(struct delivery_store *s, struct delivery_id id, uint32_t schema,
                             struct slice *error) {
    return activate(s, id, schema, nullptr, unix_seconds, error);
}
#endif
