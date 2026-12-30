// delivery/src/store.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "store-internal.h"

bool store_release_directory(const struct delivery_store *s, struct delivery_digest digest, int *out,
                             struct slice *error) {
    TRY(delivery_release_dir(s->root, digest, out, error));
    return *out >= 0 || store_fail(error, STORE_STALE);
}

static bool manifest_receipt(int dir, struct slice name, struct delivery_blob blob, bool compact,
                             struct delivery_manifest *out, struct slice *error) {
    struct u8_list bytes;
    struct slice why = {};
    if (!delivery_read_receipt(dir, name, blob, &bytes, &why)) {
        if (!slice_equal(why, DELIVERY_BLOB_LENGTH) && !slice_equal(why, DELIVERY_BLOB_DIGEST))
            return store_fail(error, why);
        if (compact)
            return store_fail(
                error, TEXT("compatibility receipt differs from the verified manifest; restage the release"));
        return store_fail(
            error, slice_equal(why, DELIVERY_BLOB_LENGTH)
                       ? STORE_MANIFEST_LENGTH
                       : TEXT("manifest SHA-256 differs from signed targets; republish the exact manifest"));
    }
    return delivery_parse_manifest((struct slice){(const char *)bytes.at, bytes.count}, out, error);
}
bool store_manifest_in(int dir, struct delivery_digest digest, uint64_t length, struct delivery_manifest *out,
                       struct slice *error) {
    return manifest_receipt(dir, TEXT("manifest.json"), (struct delivery_blob){digest, length}, false, out,
                            error);
}
bool store_compatibility_receipt(const struct delivery_store *s, struct delivery_id id,
                                 struct delivery_digest digest, uint64_t length,
                                 struct delivery_manifest *out, struct slice *error) {
    STORE_FD dir = -1;
    TRY(store_release_directory(s, id.manifest_sha256, &dir, error));
    return manifest_receipt(dir, TEXT("envelope.json"), (struct delivery_blob){digest, length}, true, out,
                            error);
}
static bool blob_present(const struct delivery_store *s, struct delivery_blob blob, bool *out,
                         struct slice *error) {
    STORE_FD fd = -1;
    TRY(delivery_open_blob(s->root, blob.sha256, &fd, error));
    struct slice why = {};
    *out = fd >= 0 && delivery_verify_blob(fd, blob, &why);
    return fd < 0 || *out || slice_equal(why, DELIVERY_BLOB_DIGEST) || slice_equal(why, DELIVERY_BLOB_LENGTH)
           || store_fail(error, why);
}
bool store_inspect_blobs(const struct delivery_store *s, const struct delivery_manifest *manifest,
                         struct delivery_blob_list *missing, struct slice *error) {
    struct delivery_digest_map blobs = {};
    TRY(delivery_blob_index(manifest->assets, &blobs, error));
    struct delivery_blob_list result = {};
    EACH (entry, blobs) {
        bool present;
        TRY(blob_present(s, entry->value, &present, error));
        if (!present)
            PUSH(&result, entry->value);
    }
    *missing = result;
    return true;
}
bool delivery_store_verify_recovery(const struct delivery_store *s, struct delivery_release release, int *pin,
                                    struct slice *error) {
    *pin = -1;
    STORE_FD dir = -1;
    STORE_LOCK lease = -1;
    struct delivery_manifest manifest;
    struct delivery_blob_list missing;
    TRY(store_release_directory(s, release.id.manifest_sha256, &dir, error));
    TRY(delivery_pin(dir, &lease, error));
    TRY(store_manifest_in(dir, release.id.manifest_sha256, release.manifest_bytes, &manifest, error));
    TRY(store_inspect_blobs(s, &manifest, &missing, error));
    if (missing.count)
        return store_fail(error, STORE_MISSING_BLOBS);
    *pin = store_take(&lease);
    return true;
}

static bool load_generation(const struct delivery_store *s, struct delivery_id id, uint64_t length, int dir,
                            int *pin, struct delivery_generation *out, struct slice *error) {
    struct delivery_manifest manifest;
    TRY(store_manifest_in(dir, id.manifest_sha256, length, &manifest, error));
    *out = delivery_generation_installed(s->root, manifest.assets, store_take(pin));
    return true;
}
bool delivery_store_preview(const struct delivery_store *s, const struct delivery_release *selected,
                            struct delivery_generation *out, struct slice *error) {
    if (!selected) {
        *out = delivery_generation_embedded(s->embedded_assets, s->embedded_directory);
        return true;
    }
    STORE_FD dir = -1;
    STORE_LOCK pin = -1;
    TRY(store_release_directory(s, selected->id.manifest_sha256, &dir, error));
    TRY(delivery_pin(dir, &pin, error));
    return load_generation(s, selected->id, selected->manifest_bytes, dir, &pin, out, error);
}
bool delivery_store_open_generation(struct delivery_store *s, struct delivery_active selection,
                                    struct delivery_generation *out, struct slice *error) {
    if (!selection.installed)
        return delivery_store_preview(s, nullptr, out, error);
    STORE_LOCK lock = -1;
    STORE_BINARY binary = {.recovery_pin = -1};
    struct delivery_boot_record boot;
    TRY(delivery_store_lock_selection(s, &lock, &boot, (struct u32_option){}, &binary, error));
    if (!boot.active_some
        || !delivery_active_equal(delivery_store_launch_selection(&boot, &binary), selection))
        return store_fail(error, STORE_STALE);
    STORE_FD dir = -1;
    STORE_LOCK pin = -1;
    TRY(store_release_directory(s, selection.id.manifest_sha256, &dir, error));
    TRY(delivery_pin(dir, &pin, error));
    store_unlock(&lock);
    [[gnu::cleanup(delivery_generation_drop)]] struct delivery_generation generation = {};
    TRY(load_generation(s, selection.id, boot.active.manifest_bytes, dir, &pin, &generation, error));
    STORE_BINARY after = {.recovery_pin = -1};
    struct delivery_boot_record current;
    TRY(delivery_store_lock_selection(s, &lock, &current, (struct u32_option){}, &after, error));
    if (current.activation != boot.activation
        || !delivery_active_equal(delivery_store_launch_selection(&current, &after), selection))
        return store_fail(error, STORE_STALE);
    *out = generation;
    generation.installed = false;
    return true;
}

struct blob_checkpoint {
    struct delivery_stage stage;
    struct delivery_trust_checkpoint trust;
    struct delivery_checkpoint stage_file, trust_file;
};
static void close_checkpoint(struct blob_checkpoint *c) {
    delivery_checkpoint_close(&c->stage_file);
    delivery_checkpoint_close(&c->trust_file);
}
#define BLOB_CHECKPOINT(name)                                                                                \
    [[gnu::cleanup(close_checkpoint)]] struct blob_checkpoint name = {.stage_file.fd = -1,                   \
                                                                      .trust_file.fd = -1}

static bool check_stage_trust(const struct delivery_store *s, const struct delivery_boot_record *boot,
                              const struct blob_checkpoint *c, struct slice *error) {
    const struct delivery_trust_checkpoint *t = &c->trust;
    if (!delivery_digest_equal(t->owner, s->owner))
        return store_fail(error, STORE_OWNER);
    if (!delivery_digest_equal(t->digest, c->stage.trust_sha256) || t->root_version < boot->root_floor
        || t->root_version < s->bootstrap.root_version || t->targets_floor < delivery_targets_floor(boot)
        || t->time_floor < boot->bootstrap_time_floor || t->time_floor < s->bootstrap.time_floor)
        return store_fail(error, STORE_TRUST);
    return true;
}

static bool checkpoint(const struct delivery_store *s, struct delivery_id id, struct blob_checkpoint *c,
                       struct slice *error) {
    struct delivery_boot_record boot;
    TRY(store_boot_record(s, &boot, error));
    bool found;
    TRY(delivery_read_trust_header(path_join(s->root, TEXT("trust.json")), &c->trust, &c->trust_file, &found,
                                   error));
    if (!found)
        return store_fail(error, STORE_MISSING_TRUST);
    TRY(delivery_read_stage_header(path_join(s->root, TEXT("stage.json")), &c->stage, &c->stage_file, &found,
                                   error));
    if (!found || !delivery_id_equal(c->stage.id, id) || c->stage.epoch == boot.installed_stage)
        return store_fail(error, STORE_STALE);
    return check_stage_trust(s, &boot, c, error);
}

bool store_stage_equal(const struct delivery_stage *a, const struct delivery_stage *b) {
    return a->epoch == b->epoch && delivery_id_equal(a->id, b->id) && a->root_version == b->root_version
           && a->manifest_bytes == b->manifest_bytes
           && delivery_digest_equal(a->trust_sha256, b->trust_sha256);
}
static bool unchanged(const struct delivery_store *s, const struct delivery_stage *stage,
                      struct slice *error) {
    BLOB_CHECKPOINT(next);
    TRY(checkpoint(s, stage->id, &next, error));
    return store_stage_equal(stage, &next.stage) || store_fail(error, STORE_STALE);
}

bool delivery_store_staged_asset(const struct delivery_store *s, struct delivery_id id, struct slice name,
                                 struct delivery_asset *out, struct slice *error) {
    BLOB_CHECKPOINT(before);
    TRY(checkpoint(s, id, &before, error));
    STORE_FD dir = -1;
    STORE_LOCK pin = -1;
    TRY(store_release_directory(s, id.manifest_sha256, &dir, error));
    TRY(delivery_pin(dir, &pin, error));
    [[gnu::cleanup(delivery_generation_drop)]] struct delivery_generation generation = {};
    TRY(load_generation(s, id, before.stage.manifest_bytes, dir, &pin, &generation, error));
    struct delivery_asset asset;
    TRY(delivery_open_asset(&generation, name, &asset, error));
    TRY(unchanged(s, &before.stage, error));
    *out = asset;
    return true;
}

bool delivery_store_missing_blobs(const struct delivery_store *s, struct delivery_id id,
                                  struct delivery_blob_list *out, struct slice *error) {
    BLOB_CHECKPOINT(before);
    TRY(checkpoint(s, id, &before, error));
    STORE_FD dir = -1;
    TRY(store_release_directory(s, id.manifest_sha256, &dir, error));
    struct delivery_manifest manifest;
    TRY(store_manifest_in(dir, id.manifest_sha256, before.stage.manifest_bytes, &manifest, error));
    struct delivery_blob_list missing;
    TRY(store_inspect_blobs(s, &manifest, &missing, error));
    TRY(unchanged(s, &before.stage, error));
    *out = missing;
    return true;
}

static bool prepare(const struct delivery_store *s, struct delivery_blob blob, int input,
                    const struct u8_list *bytes, struct delivery_transfer *out, struct slice *error) {
    if (bytes)
        return delivery_prepare_blob(s->root, blob, *bytes, out, error);
    if (input < 0)
        return store_fail(error, TEXT("Invalid delivery input"));
    return delivery_prepare_blob_fd(s->root, blob, input, out, error);
}
static bool stage_blob(struct delivery_store *s, struct delivery_id id, struct delivery_digest digest,
                       int input, const struct u8_list *bytes, struct slice *error) {
    BLOB_CHECKPOINT(c);
    TRY(checkpoint(s, id, &c, error));
    STORE_FD dir = -1;
    TRY(store_release_directory(s, id.manifest_sha256, &dir, error));
    struct u64_option length;
    TRY(delivery_recorded_length(dir, delivery_hex(digest), &length, error));
    if (!length.some)
        return store_fail(error, STORE_UNEXPECTED);
    struct delivery_blob blob = {digest, length.value};
    STORE_TRANSFER temp = STORE_EMPTY_TRANSFER;
    TRY(prepare(s, blob, input, bytes, &temp, error));
    bool valid;
    TRY(blob_present(s, blob, &valid, error));
    STORE_LOCK lock = -1;
    TRY(delivery_transaction(s->root, &lock, error));
    struct delivery_boot_record boot;
    TRY(store_boot_record(s, &boot, error));
    if (boot.installed_stage == c.stage.epoch)
        return store_fail(error, STORE_STALE);
    bool current;
    TRY(delivery_checkpoint_current(&c.stage_file, path_join(s->root, TEXT("stage.json")), &current, error));
    if (!current)
        return store_fail(error, STORE_STALE);
    TRY(delivery_checkpoint_current(&c.trust_file, path_join(s->root, TEXT("trust.json")), &current, error));
    if (!current)
        return store_fail(error, STORE_TRUST);
    TRY(check_stage_trust(s, &boot, &c, error));
    return valid || delivery_publish_blob(s->root, blob, &temp, error);
}
bool delivery_store_stage_blob(struct delivery_store *s, struct delivery_id id, struct delivery_digest digest,
                               int input, struct slice *error) {
    return stage_blob(s, id, digest, input, nullptr, error);
}
bool delivery_store_stage_bytes(struct delivery_store *s, struct delivery_id id,
                                struct delivery_digest digest, struct slice bytes, struct slice *error) {
    struct u8_list data = store_bytes(bytes);
    return stage_blob(s, id, digest, -1, &data, error);
}
static bool import_embedded(struct delivery_store *s, struct delivery_digest digest, int input,
                            const struct u8_list *bytes, struct slice *error) {
    EACH (entry, s->embedded_assets) {
        if (!delivery_digest_equal(entry->value.sha256, digest))
            continue;
        STORE_TRANSFER temp = STORE_EMPTY_TRANSFER;
        TRY(prepare(s, entry->value, input, bytes, &temp, error));
        bool valid;
        TRY(blob_present(s, entry->value, &valid, error));
        if (valid)
            return true;
        STORE_LOCK lock = -1;
        TRY(delivery_transaction(s->root, &lock, error));
        return delivery_publish_blob(s->root, entry->value, &temp, error);
    }
    return store_fail(error, STORE_UNEXPECTED);
}
bool delivery_store_import_embedded_blob(struct delivery_store *s, struct delivery_digest digest, int input,
                                         struct slice *error) {
    return import_embedded(s, digest, input, nullptr, error);
}
bool delivery_store_missing_blobs_importing_embedded(struct delivery_store *s, struct delivery_id id,
                                                     struct delivery_blob_list *out, struct slice *error) {
    struct delivery_blob_list missing, remaining = {};
    TRY(delivery_store_missing_blobs(s, id, &missing, error));
    struct delivery_generation embedded =
        delivery_generation_embedded(s->embedded_assets, s->embedded_directory);
    EACH (blob, missing) {
        bool imported = false;
        EACH (entry, s->embedded_assets) {
            if (blob->bytes != entry->value.bytes
                || !delivery_digest_equal(blob->sha256, entry->value.sha256))
                continue;
            struct u8_list bytes;
            struct slice ignored = {};
            imported = delivery_asset_bytes(&embedded, entry->key, &bytes, &ignored)
                       && import_embedded(s, blob->sha256, -1, &bytes, &ignored);
            break;
        }
        if (!imported)
            PUSH(&remaining, *blob);
    }
    *out = remaining;
    return true;
}
#endif
