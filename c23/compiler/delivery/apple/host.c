// apple/delivery/src/lib.rs, LLP 1172.014
#include "../../base/flags.h"
#if defined(EXACT_DELIVERY) && EXACT_DELIVERY && EXACT_APPLE
#include "../../../../apple/delivery/include/exact_delivery.h"
#include "../../base/host.h"
#include "../host.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct apple_delivery {
    struct delivery_host *session;
    struct slice reply, error;
};

static bool read_bytes(const uint8_t *bytes, size_t length, struct slice *out, struct slice *error) {
    if (!bytes && length) {
        *error = TEXT("non-zero length paired with null pointer");
        return false;
    }
    if (length > UINT32_MAX) {
        *error = TEXT("delivery input exceeds the supported size");
        return false;
    }
    *out = length ? (struct slice){(const char *)bytes, (uint32_t)length} : TEXT("");
    return true;
}

static bool read_text(const uint8_t *bytes, size_t length, struct slice *out, struct slice *error) {
    TRY(read_bytes(bytes, length, out, error));
    if (!valid_utf8(out->at, out->length)) {
        *error = TEXT("input must be valid UTF-8");
        return false;
    }
    return true;
}

static bool required_json(const uint8_t *bytes, size_t length, struct slice empty, struct slice *out,
                          struct slice *error) {
    TRY(read_bytes(bytes, length, out, error));
    if (!length) {
        *error = empty;
        return false;
    }
    return true;
}

static bool path_ok(struct slice path, struct slice *error) {
    if (memchr(path.at, 0, path.length)) {
        *error = TEXT("file name contained an unexpected NUL byte");
        return false;
    }
    return true;
}

static bool finish(struct apple_delivery *host, bool success, struct slice error) {
    // A failed open also returns a handle. Its first diagnostic remains borrowed
    // until close, even after other calls with malformed input.
    if (!host || !host->session)
        return false;
    host->error = success ? TEXT("") : slice_copy(error);
    return success;
}

static bool reply(struct apple_delivery *host, bool success, struct slice value, struct slice error,
                  const uint8_t **out, size_t *len) {
    if (!finish(host, success, error)) {
        if (out)
            *out = nullptr;
        if (len)
            *len = 0;
        return false;
    }
    if (!out || !len)
        return finish(host, false, TEXT("output pointers must be non-null"));
    host->reply = value.length ? value : TEXT("");
    *out = (const uint8_t *)host->reply.at;
    *len = host->reply.length;
    return true;
}

const uint8_t *exact_delivery_error(void *raw, size_t *len) {
    HOST_CALL;
    const struct apple_delivery *host = raw;
    if (len)
        *len = host ? host->error.length : 0;
    return host ? (const uint8_t *)host->error.at : nullptr;
}

void exact_delivery_close(void *raw) {
    HOST_CALL;
    struct apple_delivery *host = raw;
    if (host) {
        if (host->session)
            delivery_host_close(host->session);
        let_go(host);
        collect_soon();
    }
}

void *exact_delivery_open(const uint8_t *config, size_t length) {
    return exact_delivery_open_with_prior(config, length, 0);
}

static void *opened(struct delivery_host *session, struct slice error) {
    struct apple_delivery *host = NEW(struct apple_delivery);
    host->session = session;
    host->error = session ? TEXT("") : slice_copy(error);
    return hold(host);
}

void *exact_delivery_open_with_prior(const uint8_t *config, size_t length, uint64_t prior_boot) {
    HOST_CALL;
    struct delivery_host *session = nullptr;
    struct slice json, error = {};
    bool ok = required_json(config, length, TEXT("delivery config JSON must be non-empty"), &json, &error)
              && delivery_host_launch_json(json, delivery_prior_from_boot_id(prior_boot), &session, &error);
    return opened(ok ? session : nullptr, error);
}

void *exact_delivery_open_bootstrap(const uint8_t *bootstrap, size_t bootstrap_len, const uint8_t *store_root,
                                    size_t store_len, const uint8_t *embedded_dir, size_t embedded_len,
                                    const uint8_t *embedded_assets, size_t assets_len, uint64_t prior_boot) {
    HOST_CALL;
    struct slice json, store, embedded, assets, error = {};
    if (!required_json(bootstrap, bootstrap_len, TEXT("delivery.json must be non-empty"), &json, &error)
        || !read_text(store_root, store_len, &store, &error)
        || !read_text(embedded_dir, embedded_len, &embedded, &error))
        return opened(nullptr, error);
    if (!store.length || !embedded.length)
        return opened(nullptr, TEXT("store_root and embedded_dir must be non-empty"));
    if (!path_ok(store, &error) || !path_ok(embedded, &error)
        || !read_bytes(embedded_assets, assets_len, &assets, &error))
        return opened(nullptr, error);
    struct delivery_host *session = nullptr;
    bool ok =
        delivery_host_launch_bootstrap_assets_json(json, store, embedded, assets_len ? assets : TEXT("{}"),
                                                   delivery_prior_from_boot_id(prior_boot), &session, &error);
    return opened(ok ? session : nullptr, error);
}

bool exact_delivery_status(void *raw, const uint8_t **out, size_t *len) {
    HOST_CALL;
    struct apple_delivery *host = raw;
    bool ok = host && host->session;
    struct slice value = ok ? delivery_host_status_json(host->session) : TEXT("");
    return reply(host, ok, value, TEXT(""), out, len);
}

bool exact_delivery_open_asset(void *raw, const uint8_t *name, size_t name_len, const uint8_t **out,
                               size_t *len) {
    HOST_CALL;
    struct apple_delivery *host = raw;
    struct slice key, error = {};
    struct u8_list asset = {};
    bool missing = false;
    bool ok = host && host->session && read_text(name, name_len, &key, &error)
              && delivery_host_open_asset(host->session, key, &asset, &missing, &error);
    struct slice value = {(const char *)asset.at, asset.count};
    return reply(host, ok, value, error, out, len);
}

static struct delivery_host *session_of(const void *raw) {
    const struct apple_delivery *host = raw;
    return host ? host->session : nullptr;
}

// Swift has copied the launch assets when it first presents or leaves the session.
// End the borrow before the operation, including on refusal.
static struct delivery_host *release_reply(struct apple_delivery *host) {
    if (!host)
        return nullptr;
    if (host->reply.length) {
        host->reply = (struct slice){};
        collect_soon();
    }
    return host->session;
}

bool exact_delivery_mark_first_pixel(void *raw, uint64_t now_ms) {
    HOST_CALL;
    struct delivery_host *session = release_reply(raw);
    struct slice error = {};
    bool ok = session && delivery_host_mark_first_pixel(session, now_ms, &error);
    return finish(raw, ok, error);
}

bool exact_delivery_mark_healthy(void *raw, uint64_t now_ms) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct slice error = {};
    bool ok = session && delivery_host_mark_healthy(session, now_ms, &error);
    return finish(raw, ok, error);
}

bool exact_delivery_mark_abnormal_exit(void *raw, uint64_t now_ms) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct slice error = {};
    bool ok = session && delivery_host_mark_abnormal_exit(session, now_ms, &error);
    return finish(raw, ok, error);
}

bool exact_delivery_mark_clean_exit(void *raw) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct slice error = {};
    bool ok = session && delivery_host_mark_clean_exit(session, &error);
    return finish(raw, ok, error);
}

void *exact_delivery_crash_marker_retain(void *raw) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    return session ? delivery_host_crash_marker_slot(session) : nullptr;
}

// The fault handler cannot enter the heap or borrow the session.
bool exact_delivery_crash_marker_mark(const void *marker, uint64_t now_ms) {
    return marker && delivery_marker_mark((struct delivery_marker_slot *)marker, now_ms);
}

void exact_delivery_crash_marker_release(void *marker) {
    if (marker)
        delivery_marker_release(marker);
}

bool exact_delivery_suspend(void *raw) {
    HOST_CALL;
    struct delivery_host *session = release_reply(raw);
    struct slice error = {};
    bool ok = session && delivery_host_suspend(session, &error);
    return finish(raw, ok, error);
}

bool exact_delivery_resume(void *raw) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct slice error = {};
    bool ok = session && delivery_host_resume(session, &error);
    return finish(raw, ok, error);
}

bool exact_delivery_abandon(void *raw) {
    HOST_CALL;
    struct delivery_host *session = release_reply(raw);
    if (session)
        delivery_host_abandon(session);
    return finish(raw, session != nullptr, TEXT(""));
}

bool exact_delivery_reject_launch(void *raw) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct delivery_active recovered;
    struct slice error = {};
    bool ok = session && delivery_host_reject_launch(session, &recovered, &error);
    return finish(raw, ok, error);
}

uint64_t exact_delivery_launch_sequence(const void *raw) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    if (!session)
        return 0;
    struct delivery_active active = delivery_host_active_release(session);
    return active.installed ? active.id.sequence : 0;
}

bool exact_delivery_is_staged(const void *raw) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    return session && delivery_host_active_release(session).installed;
}

bool exact_delivery_has_boot_attempt(const void *raw) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    return session && delivery_host_boot_id(session) != 0;
}

bool exact_delivery_report_unhealthy(void *raw, const uint8_t *reason, size_t reason_len, uint64_t now_ms,
                                     const uint8_t **out, size_t *len) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct delivery_active next;
    struct slice message, error = {};
    bool ok = session && read_text(reason, reason_len, &message, &error)
              && delivery_host_report_unhealthy(session, message, now_ms, &next, &error);
    struct slice value = ok ? delivery_host_active_release_json(next) : TEXT("");
    return reply(raw, ok, value, error, out, len);
}

bool exact_delivery_stage_metadata(void *raw, const uint8_t *metadata, size_t metadata_len, uint64_t now_secs,
                                   const uint8_t **out, size_t *len) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct slice json, value = {}, error = {};
    bool ok = session
              && required_json(metadata, metadata_len, TEXT("metadata JSON must be non-empty"), &json, &error)
              && delivery_host_stage_metadata_reply_json(session, json, now_secs, &value, &error);
    return reply(raw, ok, value, error, out, len);
}

static bool digest_from(const uint8_t *bytes, size_t len, struct slice invalid, struct delivery_digest *out,
                        struct slice *error) {
    struct slice hex;
    TRY(read_text(bytes, len, &hex, error));
    if (!delivery_unhex(hex, out)) {
        *error = invalid;
        return false;
    }
    return true;
}

bool exact_delivery_stage_blob_file(void *raw, uint64_t sequence, const uint8_t *manifest_hex,
                                    size_t manifest_len, const uint8_t *digest_hex, size_t digest_len,
                                    const uint8_t *path, size_t path_len) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    if (!session)
        return false;
    struct delivery_id id = {.sequence = sequence};
    struct delivery_digest digest;
    struct slice file, error = {};
    if (!digest_from(manifest_hex, manifest_len, TEXT("invalid manifest_sha256 hex"), &id.manifest_sha256,
                     &error)
        || !digest_from(digest_hex, digest_len, TEXT("invalid blob digest hex"), &digest, &error)
        || !read_text(path, path_len, &file, &error) || !path_ok(file, &error))
        return finish(raw, false, error);
    if (!file.length)
        return finish(raw, false, TEXT("blob file path must be non-empty"));
    const char *name = slice_c(file);
    int fd;
    do {
        fd = open(name, O_RDONLY | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        int cause = errno;
        return finish(raw, false,
                      format("open staged blob {}: {} (os error {})", file, strerror(cause), cause));
    }
    bool ok = delivery_host_stage_blob_reader(session, id, digest, fd, &error);
    close(fd);
    return finish(raw, ok, error);
}

// Sample the wall clock only after activation has verified the release and recovery.
static uint64_t host_clock(void) {
    time_t now = time(nullptr);
    return now > 0 ? (uint64_t)now : 0;
}

bool exact_delivery_activate(void *raw, uint64_t sequence, const uint8_t *manifest_hex, size_t manifest_len) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct delivery_id id = {.sequence = sequence};
    struct slice error = {};
    bool ok = session
              && digest_from(manifest_hex, manifest_len, TEXT("invalid manifest_sha256 hex"),
                             &id.manifest_sha256, &error)
              && delivery_host_activate(session, id, host_clock, &error);
    return finish(raw, ok, error);
}

bool exact_delivery_apply_update(void *raw, const uint8_t *bundle, size_t bundle_len, uint64_t now_secs) {
    HOST_CALL;
    struct delivery_host *session = session_of(raw);
    struct delivery_id selected;
    struct slice json, error = {};
    bool ok =
        session
        && required_json(bundle, bundle_len, TEXT("update bundle JSON must be non-empty"), &json, &error)
        && delivery_host_stage_and_activate_json(session, json, now_secs, host_clock, &selected, &error);
    return finish(raw, ok, error);
}
#endif
