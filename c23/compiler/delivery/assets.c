// delivery/src/assets.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "boot-io.h"
#include "evolution.h"
#include <sys/stat.h>
#include <time.h>

static struct slice raw(struct u8_list bytes) {
    return (struct slice){(const char *)bytes.at, bytes.count};
}

static bool subdirectory(struct slice root, struct slice name, int *out, struct slice *error) {
    STORE_FD parent = -1;
    TRY(delivery_dir_open(root, &parent, error));
    return delivery_dir_child(parent, name, out, error);
}

bool delivery_release_dir(struct slice root, struct delivery_digest digest, int *out, struct slice *error) {
    STORE_FD releases = -1;
    *out = -1;
    TRY(subdirectory(root, TEXT("releases"), &releases, error));
    return releases < 0 || delivery_dir_child(releases, delivery_hex(digest), out, error);
}

bool delivery_open_blob(struct slice root, struct delivery_digest digest, int *out, struct slice *error) {
    STORE_FD blobs = -1;
    *out = -1;
    TRY(subdirectory(root, TEXT("blobs"), &blobs, error));
    return blobs < 0 || delivery_dir_open_file(blobs, delivery_hex(digest), false, out, error);
}

void delivery_transfer_drop(struct delivery_transfer *t) {
    if (!t->name.length)
        return;
    struct slice ignored;
    if (t->dir >= 0)
        delivery_dir_clear(t->dir, &ignored);
    delivery_dir_remove_empty(t->parent, t->name, &ignored);
    store_close(&t->dir);
    store_close(&t->parent);
    store_unlock(&t->lease);
    t->name = (struct slice){};
}

bool delivery_transfer_new(struct slice root, struct delivery_transfer *out, struct slice *error) {
    STORE_LOCK lock = -1;
    STORE_FD directory = -1, parent = -1;
    TRY(delivery_transaction(root, &lock, error));
    TRY(delivery_dir_open(root, &directory, error));
    TRY(delivery_dir_ensure(directory, TEXT("tmp"), &parent, error));
    struct timespec now;
    uint64_t nonce = clock_gettime(CLOCK_REALTIME, &now) == 0 && now.tv_sec >= 0
                         ? (uint64_t)now.tv_sec * 1000000000 + (uint64_t)now.tv_nsec
                         : 0;
    for (unsigned attempt = 0; attempt < 64; ++attempt) {
        struct slice name = format("{}-{}-{}", (uint32_t)getpid(), nonce, attempt);
        if (delivery_dir_create(parent, name) < 0) {
            if (errno == EEXIST)
                continue;
            return delivery_io(error);
        }
        STORE_FD dir = -1;
        TRY(delivery_dir_child(parent, name, &dir, error));
        if (dir < 0)
            return store_fail(error, STORE_STALE);
        int pin, lease;
        TRY(delivery_dir_create_file(dir, DELIVERY_PIN, &pin, error));
        TRY(delivery_try_lock(pin, false, &lease, error));
        if (lease < 0)
            return store_fail(error, STORE_STALE);
        *out = (struct delivery_transfer){lease, store_take(&parent), store_take(&dir), name};
        return true;
    }
    return store_fail(error, TEXT("delivery I/O: delivery transfer names are busy"));
}

static bool write_all(int fd, struct u8_list bytes, struct slice *error) {
    while (bytes.count) {
        ssize_t n = write(fd, bytes.at, bytes.count > INT32_MAX ? INT32_MAX : bytes.count);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0)
            return delivery_io(error);
        if (!n)
            return store_fail(error, TEXT("delivery I/O: failed to write whole buffer"));
        bytes.at += n;
        bytes.count -= (uint32_t)n;
    }
    return true;
}

static bool sync_file(int fd, struct slice *error) {
    while (fsync(fd) < 0)
        if (errno != EINTR)
            return delivery_io(error);
    return true;
}

bool delivery_write_new(int dir, struct slice name, struct u8_list bytes, struct slice *error) {
    STORE_FD fd = -1;
    TRY(delivery_dir_create_file(dir, name, &fd, error));
    TRY(write_all(fd, bytes, error));
    return sync_file(fd, error);
}

static bool write_length(int dir, struct slice name, uint64_t length, struct slice *error) {
    uint8_t bytes[8];
    put_little_u64(bytes, length);
    return delivery_write_new(dir, name, (struct u8_list){.at = bytes, .count = sizeof bytes}, error);
}

bool delivery_prepare_release(struct slice root, const struct delivery_manifest *manifest,
                              struct u8_list signed_manifest, struct u8_list envelope,
                              struct delivery_transfer *out, struct slice *error) {
    STORE_TRANSFER temp = {};
    STORE_FD release = -1;
    TRY(delivery_transfer_new(root, &temp, error));
    TRY(delivery_dir_ensure(temp.dir, TEXT("release"), &release, error));
    TRY(write_length(release, DELIVERY_PIN, signed_manifest.count, error));
    TRY(delivery_write_new(release, TEXT("manifest.json"), signed_manifest, error));
    TRY(delivery_write_new(release, TEXT("envelope.json"), envelope, error));
    struct delivery_digest_map blobs = {};
    TRY(delivery_blob_index(manifest->assets, &blobs, error));
    EACH (entry, blobs)
        TRY(write_length(release, delivery_hex(entry->key), entry->value.bytes, error));
    TRY(delivery_dir_sync(release, error));
    *out = TAKE(&temp);
    return true;
}

static bool verify_bytes(struct u8_list bytes, struct delivery_blob blob, struct slice *error) {
    if (bytes.count != blob.bytes)
        return store_fail(error, DELIVERY_BLOB_LENGTH);
    return delivery_digest_equal(trust_sha256_bytes(raw(bytes)), blob.sha256)
           || store_fail(error, DELIVERY_BLOB_DIGEST);
}

static bool prepare(struct slice root, struct delivery_blob blob, int input, const struct u8_list *bytes,
                    struct delivery_transfer *out, struct slice *error) {
    STORE_TRANSFER temp = {};
    STORE_FD fd = -1;
    TRY(delivery_transfer_new(root, &temp, error));
    TRY(delivery_dir_create_file(temp.dir, TEXT("blob"), &fd, error));
    if (bytes) {
        TRY(verify_bytes(*bytes, blob, error));
        TRY(write_all(fd, *bytes, error));
    } else {
        TRY(delivery_transfer_blob(input, blob, fd, error));
    }
    TRY(sync_file(fd, error));
    *out = TAKE(&temp);
    return true;
}
bool delivery_prepare_blob_fd(struct slice root, struct delivery_blob blob, int fd,
                              struct delivery_transfer *out, struct slice *error) {
    return prepare(root, blob, fd, nullptr, out, error);
}
bool delivery_prepare_blob(struct slice root, struct delivery_blob blob, struct u8_list input,
                           struct delivery_transfer *out, struct slice *error) {
    return prepare(root, blob, -1, &input, out, error);
}
bool delivery_publish_blob(struct slice root, struct delivery_blob blob, const struct delivery_transfer *temp,
                           struct slice *error) {
    STORE_FD parent = -1, blobs = -1;
    TRY(delivery_dir_open(root, &parent, error));
    TRY(delivery_dir_ensure(parent, TEXT("blobs"), &blobs, error));
    TRY(delivery_dir_rename(temp->dir, TEXT("blob"), blobs, delivery_hex(blob.sha256), error));
    TRY(delivery_dir_sync(blobs, error));
    return delivery_dir_sync(parent, error);
}

static bool snapshot(int fd, struct delivery_blob blob, struct u8_list *out, struct slice *error) {
    struct stat st;
    if (fstat(fd, &st) < 0)
        return delivery_io(error);
    if (st.st_size < 0 || (uint64_t)st.st_size != blob.bytes || blob.bytes > UINT32_MAX)
        return store_fail(error, DELIVERY_BLOB_LENGTH);
    uint32_t length = (uint32_t)blob.bytes;
    struct u8_list bytes = {.at = length ? allocate(length) : nullptr, .count = length, .room = length};
    TRY(read_exact(fd, bytes.at, length, true, error));
    // A writer may have extended the file since fstat. Hash only the snapshot that we return.
    uint8_t extra;
    ssize_t n;
    do {
        n = read(fd, &extra, 1);
    } while (n < 0 && errno == EINTR);
    if (n < 0)
        return delivery_io(error);
    if (n > 0)
        return store_fail(error, DELIVERY_BLOB_LENGTH);
    TRY(verify_bytes(bytes, blob, error));
    *out = bytes;
    return true;
}

bool delivery_read_receipt(int dir, struct slice name, struct delivery_blob blob, struct u8_list *out,
                           struct slice *error) {
    STORE_FD fd = -1;
    TRY(delivery_dir_open_file(dir, name, false, &fd, error));
    return fd < 0 ? store_fail(error, STORE_STALE) : snapshot(fd, blob, out, error);
}

bool delivery_pin(int dir, int *out, struct slice *error) {
    int fd;
    TRY(delivery_dir_open_file(dir, DELIVERY_PIN, false, &fd, error));
    if (fd < 0)
        return store_fail(error, STORE_STALE);
    TRY(delivery_try_lock(fd, true, out, error));
    return *out >= 0 || store_fail(error, STORE_STALE);
}

bool delivery_recorded_length(int dir, struct slice name, struct u64_option *out, struct slice *error) {
    *out = (struct u64_option){};
    STORE_FD fd = -1;
    TRY(delivery_dir_open_file(dir, name, false, &fd, error));
    if (fd < 0)
        return true;
    struct stat st;
    if (fstat(fd, &st) < 0)
        return delivery_io(error);
    uint8_t bytes[8];
    if (st.st_size != sizeof bytes)
        return true;
    TRY(read_exact(fd, bytes, sizeof bytes, false, error));
    *out = (struct u64_option){true, little_u64(bytes)};
    return true;
}

struct delivery_generation delivery_generation_embedded(struct delivery_blob_map assets,
                                                        struct slice directory) {
    return (struct delivery_generation){.assets = assets, .root = directory, .pin = -1};
}
struct delivery_generation delivery_generation_installed(struct slice root, struct delivery_blob_map assets,
                                                         int pin) {
    return (struct delivery_generation){.assets = assets, .root = root, .pin = pin, .installed = true};
}
void delivery_generation_drop(struct delivery_generation *generation) {
    if (generation->installed)
        store_unlock(&generation->pin);
    *generation = (struct delivery_generation){.pin = -1};
}

static bool missing(struct slice name, struct slice *error) {
    return store_fail(error, format("asset {:?} is absent from the opened generation", name));
}
bool delivery_live_contract(const struct delivery_generation *generation, struct u8_list *out,
                            struct slice *error) {
    struct slice name = TEXT("evolution.json");
    const struct delivery_blob *blob = delivery_blob_map_get(generation->assets, name);
    if (!blob)
        return missing(name, error);
    if (blob->bytes > DELIVERY_METADATA_LIMIT)
        return store_fail(
            error, TEXT("release cannot migrate persisted state: live evolution evidence is too large"));
    struct u8_list bytes;
    TRY(delivery_asset_bytes(generation, name, &bytes, error));
    struct json input;
    struct delivery_evolution state;
    TRY(delivery_parse_json(raw(bytes), &input, error));
    TRY(delivery_parse_evolution(&input, &state, error));
    if (!delivery_check_beta_ota_evolution(&state, &state, error))
        return store_fail(error,
                          TEXT("release cannot migrate persisted state: invalid live evolution evidence"));
    *out = bytes;
    return true;
}

bool delivery_asset_bytes(const struct delivery_generation *generation, struct slice name,
                          struct u8_list *out, struct slice *error) {
    const struct delivery_blob *blob = delivery_blob_map_get(generation->assets, name);
    if (!blob)
        return missing(name, error);
    STORE_FD fd = -1;
    if (generation->installed) {
        TRY(delivery_open_blob(generation->root, blob->sha256, &fd, error));
    } else {
        TRY(delivery_check_asset_path(name, error));
        TRY(delivery_open(path_join(generation->root, name), &fd, error));
    }
    if (fd < 0)
        return store_fail(error, TEXT("delivery I/O: delivery asset file is missing"));
    return snapshot(fd, *blob, out, error);
}

bool delivery_open_asset(const struct delivery_generation *generation, struct slice name,
                         struct delivery_asset *out, struct slice *error) {
    struct u8_list bytes;
    TRY(delivery_asset_bytes(generation, name, &bytes, error));
    *out = (struct delivery_asset){.bytes = bytes};
    return true;
}
size_t delivery_asset_read(struct delivery_asset *asset, uint8_t *buffer, size_t length) {
    if (asset->position >= asset->bytes.count)
        return 0;
    size_t available = asset->bytes.count - asset->position;
    size_t n = length < available ? length : available;
    if (n)
        memcpy(buffer, asset->bytes.at + asset->position, n);
    asset->position += n;
    return n;
}
bool delivery_asset_seek(struct delivery_asset *asset, int whence, int64_t offset) {
    uint64_t base;
    switch (whence) {
    case SEEK_SET:
        base = 0;
        break;
    case SEEK_CUR:
        base = asset->position;
        break;
    case SEEK_END:
        base = asset->bytes.count;
        break;
    default:
        return false;
    }
    if (offset < 0 ? base < 0 - (uint64_t)offset : base > UINT64_MAX - (uint64_t)offset)
        return false;
    asset->position = base + (uint64_t)offset;
    return true;
}
#endif
