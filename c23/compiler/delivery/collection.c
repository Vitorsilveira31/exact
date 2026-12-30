// delivery/src/collection.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "store-internal.h"

struct retention {
    uint64_t activation;
    struct delivery_digest_map roots;
};

static bool add_root(struct retention *checkpoint, struct delivery_id id, uint64_t length,
                     struct slice *error) {
    struct delivery_blob *old = delivery_digest_map_get(checkpoint->roots, id.manifest_sha256);
    if (old)
        return old->bytes == length || store_fail(error, STORE_MANIFEST_LENGTH);
    delivery_digest_map_put(&checkpoint->roots, id.manifest_sha256,
                            (struct delivery_blob){id.manifest_sha256, length});
    return true;
}

// Maintenance retains the durable selections even when this host would launch embedded.
static bool retention_checkpoint(const struct delivery_store *s, struct retention *out, struct slice *error) {
    struct delivery_boot_record boot;
    TRY(store_boot_record(s, &boot, error));
    struct retention checkpoint = {.activation = boot.activation};
    if (boot.active_some)
        TRY(add_root(&checkpoint, boot.active.id, boot.active.manifest_bytes, error));
    if (boot.healthy_some)
        TRY(add_root(&checkpoint, boot.healthy.id, boot.healthy.manifest_bytes, error));
    bool found;
    struct delivery_stage stage;
    struct delivery_signed_stage metadata;
    TRY(store_stage_for(s, &boot, &stage, &metadata, &found, error));
    if (found)
        TRY(add_root(&checkpoint, stage.id, stage.manifest_bytes, error));
    *out = checkpoint;
    return true;
}
static bool check_retention(const struct delivery_store *s, const struct retention *before,
                            struct slice *error) {
    struct retention current;
    TRY(retention_checkpoint(s, &current, error));
    if (current.activation != before->activation || current.roots.count != before->roots.count)
        return store_fail(error, STORE_STALE);
    EACH (item, current.roots) {
        const struct delivery_blob *old = delivery_digest_map_get(before->roots, item->key);
        if (!old || old->bytes != item->value.bytes)
            return store_fail(error, STORE_STALE);
    }
    return true;
}
static bool retain_manifest(struct slice_set *keep, int dir, struct delivery_digest digest,
                            const uint64_t *signed_length, struct slice *error) {
    struct u64_option length;
    TRY(delivery_recorded_length(dir, DELIVERY_PIN, &length, error));
    if (!length.some || (signed_length ? length.value != *signed_length : length.value > 16 * 1024 * 1024))
        return store_fail(error, STORE_MANIFEST_LENGTH);
    struct delivery_manifest manifest;
    TRY(store_manifest_in(dir, digest, length.value, &manifest, error));
    EACH (asset, manifest.assets)
        slice_set_add(keep, delivery_hex(asset->value.sha256));
    return true;
}
static bool collect_temps(const struct delivery_store *s, const struct delivery_transfer *trash,
                          struct slice *error) {
    STORE_FD retired = -1;
    TRY(delivery_dir_ensure(trash->dir, TEXT("tmp"), &retired, error));
    struct slice_list names;
    TRY(delivery_dir_names(trash->parent, &names, error));
    EACH (name, names) {
        STORE_LOCK lock = -1, lease = -1;
        TRY(delivery_transaction(s->root, &lock, error));
        STORE_FD dir = -1;
        struct slice why = {};
        if (delivery_dir_child(trash->parent, *name, &dir, &why)) {
            if (dir < 0)
                continue;
            int fd;
            TRY(delivery_dir_open_file(dir, DELIVERY_PIN, true, &fd, error));
            if (fd >= 0) {
                TRY(delivery_try_lock(fd, false, &lease, error));
                if (lease < 0)
                    continue;
            }
        } else if (!delivery_is_leaf(errno))
            return store_fail(error, why);
        if (delivery_dir_rename(trash->parent, *name, retired, *name, &why))
            TRY(delivery_dir_sync(trash->parent, error));
        else if (errno != ENOENT)
            return store_fail(error, why);
    }
    return true;
}

static bool collect_releases(const struct delivery_store *s, const struct retention *before, int releases,
                             int trash, struct slice_set *keep, struct slice *error) {
    STORE_FD retired = -1;
    TRY(delivery_dir_ensure(trash, TEXT("releases"), &retired, error));
    struct slice_list names;
    TRY(delivery_dir_names(releases, &names, error));
    EACH (name, names) {
        struct delivery_digest digest;
        if (!delivery_unhex(*name, &digest) || delivery_digest_map_has(before->roots, digest))
            continue;
        STORE_LOCK lock = -1, pin = -1;
        TRY(delivery_transaction(s->root, &lock, error));
        TRY(check_retention(s, before, error));
        STORE_FD dir = -1;
        TRY(delivery_dir_child(releases, *name, &dir, error));
        if (dir < 0)
            return store_fail(error, STORE_STALE);
        int file;
        TRY(delivery_dir_open_file(dir, DELIVERY_PIN, true, &file, error));
        if (file < 0)
            return store_fail(error, STORE_STALE);
        TRY(delivery_try_lock(file, false, &pin, error));
        if (pin < 0) {
            TRY(retain_manifest(keep, dir, digest, nullptr, error));
            continue;
        }
        TRY(delivery_dir_rename(releases, *name, retired, *name, error));
        TRY(delivery_dir_sync(releases, error));
    }
    return true;
}

bool delivery_store_prune_unreferenced(struct delivery_store *s, size_t *removed, struct slice *error) {
    struct retention before;
    {
        STORE_LOCK lock = -1;
        TRY(delivery_transaction(s->root, &lock, error));
        TRY(retention_checkpoint(s, &before, error));
    }
    STORE_FD root = -1, releases = -1, blobs = -1;
    TRY(delivery_dir_open(s->root, &root, error));
    TRY(delivery_dir_child(root, TEXT("releases"), &releases, error));
    TRY(delivery_dir_child(root, TEXT("blobs"), &blobs, error));
    struct delivery_digest_map embedded = {};
    TRY(delivery_blob_index(s->embedded_assets, &embedded, error));
    struct slice_set keep = {};
    EACH (blob, embedded)
        slice_set_add(&keep, delivery_hex(blob->key));
    EACH (item, before.roots) {
        STORE_FD dir = -1;
        if (releases < 0)
            return store_fail(error, STORE_STALE);
        TRY(delivery_dir_child(releases, delivery_hex(item->key), &dir, error));
        if (dir < 0)
            return store_fail(error, STORE_STALE);
        TRY(retain_manifest(&keep, dir, item->key, &item->value.bytes, error));
    }
    STORE_TRANSFER trash = STORE_EMPTY_TRANSFER;
    TRY(delivery_transfer_new(s->root, &trash, error));
    TRY(collect_temps(s, &trash, error));
    if (releases >= 0)
        TRY(collect_releases(s, &before, releases, trash.dir, &keep, error));
    size_t count = 0;
    struct slice_list names = {};
    if (blobs >= 0)
        TRY(delivery_dir_names(blobs, &names, error));
    for (size_t at = 0; at < names.count; at += 32) {
        STORE_LOCK lock = -1;
        TRY(delivery_transaction(s->root, &lock, error));
        TRY(check_retention(s, &before, error));
        for (size_t i = at; i < at + 32 && i < names.count; i++) {
            struct slice name = names.at[i], why = {};
            struct delivery_digest digest;
            if (!delivery_unhex(name, &digest) || slice_set_has(keep, name))
                continue;
            if (delivery_dir_unlink_file(blobs, name, &why))
                count++;
            else if (errno != ENOENT)
                return store_fail(error, why);
        }
        TRY(delivery_dir_sync(blobs, error));
    }
    *removed = count;
    return true;
}
#endif
