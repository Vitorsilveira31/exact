// delivery/src/host.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "host-internal.h"
#include "../base/json-reader.h"
#include <stdlib.h>

MAP(inline_blobs, struct delivery_digest, struct slice, delivery_digest_order);

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool take(struct json_reader *r, char token) {
    if (json_skip(r) != token)
        return false;
    r->at++;
    return true;
}

static bool string(struct json_reader *r, struct slice *out) {
    return (take(r, '"') && json_read_string(r, out)) || json_refuse_next(r, "expected a delivery string");
}

// Decode inline byte arrays directly. A full JSON tree would allocate one value per byte.
static bool blob_bytes(struct json_reader *r, struct slice *out) {
    if (!take(r, '['))
        return json_refuse_next(r, "expected a byte array");
    struct builder bytes = {};
    if (!take(r, ']')) {
        do {
            int c = json_skip(r);
            if (c < '0' || c > '9')
                return json_refuse_next(r, "expected an unsigned byte");
            unsigned int n = c - '0';
            r->at++;
            if (n) {
                while ((c = json_peek(r)) >= '0' && c <= '9') {
                    n = n * 10 + (c - '0');
                    if (n > 255)
                        return json_refuse_next(r, "invalid byte");
                    r->at++;
                }
            }
            put_byte(&bytes, (uint8_t)n);
        } while (take(r, ','));
        if (!take(r, ']'))
            return json_refuse_next(r, "expected end of byte array");
    }
    *out = built(&bytes);
    return true;
}

static bool read_blobs(struct json_reader *r, struct inline_blobs *out) {
    if (!take(r, '{'))
        return json_refuse_next(r, "expected a delivery blob map");
    if (take(r, '}'))
        return true;
    do {
        struct slice key, bytes;
        struct delivery_digest digest;
        if (!string(r, &key) || !delivery_unhex(key, &digest))
            return refuse(r->error, DELIVERY_BLOB_DIGEST);
        if (!take(r, ':'))
            return json_refuse_next(r, "expected colon");
        if (!blob_bytes(r, &bytes))
            return false;
        PUSH(out, ((struct inline_blobs_entry){digest, bytes}));
    } while (take(r, ','));
    if (!take(r, '}'))
        return json_refuse_next(r, "expected end of blob map");
    // Build the sorted map once even when the sender lists digests in reverse order.
    qsort(out->at, out->count, sizeof *out->at, delivery_digest_order);
    for (uint32_t i = 1; i < out->count; i++)
        if (delivery_digest_equal(out->at[i - 1].key, out->at[i].key))
            return refuse(r->error, DELIVERY_BLOB_DIGEST);
    return true;
}

static bool read_chain(struct json_reader *r, struct slice_list *out) {
    if (!take(r, '['))
        return json_refuse_next(r, "expected a list of trust roots");
    if (take(r, ']'))
        return true;
    do {
        struct slice root;
        if (out->count >= TRUST_MAX_ROOT_STEPS)
            return json_refuse_next(r, "too many trust roots");
        if (!string(r, &root))
            return false;
        PUSH(out, root);
    } while (take(r, ','));
    return take(r, ']') || json_refuse_next(r, "expected end of trust roots");
}

static bool parse_update(struct slice text, uint64_t now, struct delivery_update *out,
                         struct inline_blobs *blobs, struct slice *error) {
    if (!now)
        return refuse(error,
                      TEXT("update trust refused; check the signed metadata and clock: ClockUnavailable"));
    uint32_t limit = blobs ? DELIVERY_BUNDLE_LIMIT : DELIVERY_METADATA_LIMIT;
    if (text.length > limit)
        return refuse(
            error, format("signed update metadata ({} bytes) exceeds limit ({} bytes)", text.length, limit));
    struct json_reader r = {.text = text, .bytes = true, .depth = JSON_DEPTH, .error = error};
    if (!take(&r, '{'))
        return json_refuse_next(&r, "expected a signed update");
    struct delivery_update update = {.now = {true, now}};
    struct slice_set seen = {};
    do {
        struct slice key;
        if (!string(&r, &key))
            return false;
        if (!take(&r, ':') || !slice_set_add(&seen, key))
            return json_refuse_next(&r, "invalid or duplicate metadata field");
        if (slice_equal(key, TEXT("root_chain"))) {
            if (!read_chain(&r, &update.root_chain))
                return false;
        } else if (slice_equal(key, TEXT("timestamp"))) {
            if (take(&r, 'n')) {
                if (!json_read_word(&r, "ull"))
                    return false;
            } else {
                update.timestamp.some = true;
                if (!string(&r, &update.timestamp.value))
                    return false;
            }
        } else if (slice_equal(key, TEXT("targets"))) {
            if (!string(&r, &update.targets))
                return false;
        } else if (slice_equal(key, TEXT("manifest"))) {
            if (!string(&r, &update.manifest))
                return false;
        } else if (blobs && slice_equal(key, TEXT("blobs"))) {
            if (!read_blobs(&r, blobs))
                return false;
        } else {
            return json_refuse_next(&r, "unknown signed metadata field");
        }
    } while (take(&r, ','));
    if (!take(&r, '}') || json_skip(&r) >= 0 || !slice_set_has(seen, TEXT("targets"))
        || !slice_set_has(seen, TEXT("manifest")))
        return json_refuse_next(&r, "expected complete signed metadata");
    *out = update;
    return true;
}

bool delivery_host_stage_metadata_json(struct delivery_host *h, struct slice metadata, uint64_t now,
                                       struct delivery_id *id, struct delivery_blob_list *missing,
                                       struct slice *error) {
    struct delivery_update update;
    return parse_update(metadata, now, &update, nullptr, error)
           && delivery_store_stage_published_update(&h->store, update, h->schema_version, id, error)
           && delivery_store_missing_blobs_importing_embedded(&h->store, *id, missing, error);
}

bool delivery_host_stage_metadata_reply_json(struct delivery_host *h, struct slice metadata, uint64_t now,
                                             struct slice *out, struct slice *error) {
    struct delivery_id id;
    struct delivery_blob_list missing = {};
    if (!delivery_host_stage_metadata_json(h, metadata, now, &id, &missing, error))
        return false;
    struct builder reply = {};
    put_format(&reply, "{{\"manifest_sha256\":\"{}\",\"missing_blobs\":[", delivery_hex(id.manifest_sha256));
    EACH (blob, missing) {
        if (blob != missing.at)
            put_byte(&reply, ',');
        put_format(&reply, "{{\"bytes\":{},\"sha256\":\"{}\"}}", blob->bytes, delivery_hex(blob->sha256));
    }
    put_format(&reply, "],\"sequence\":{}}}", id.sequence);
    *out = built(&reply);
    return true;
}

bool delivery_host_stage_blob_reader(struct delivery_host *h, struct delivery_id id,
                                     struct delivery_digest digest, int fd, struct slice *error) {
    return delivery_store_stage_blob(&h->store, id, digest, fd, error);
}

bool delivery_host_activate(struct delivery_host *h, struct delivery_id id, delivery_clock now,
                            struct slice *error) {
    if (!now)
        return refuse(error,
                      TEXT("update trust refused; check the signed metadata and clock: ClockUnavailable"));
    return delivery_store_activate_at(&h->store, id, h->schema_version, now, error);
}

bool delivery_host_stage_and_activate_json(struct delivery_host *h, struct slice bundle, uint64_t now,
                                           delivery_clock activate_now, struct delivery_id *out,
                                           struct slice *error) {
    struct delivery_update update;
    struct inline_blobs blobs = {};
    struct delivery_id id;
    if (!parse_update(bundle, now, &update, &blobs, error)
        || !delivery_store_stage_published_update(&h->store, update, h->schema_version, &id, error))
        return false;
    struct delivery_manifest manifest;
    struct delivery_digest_map declared;
    if (!delivery_parse_manifest(update.manifest, &manifest, error)
        || !delivery_blob_index(manifest.assets, &declared, error))
        return false;
    EACH (row, blobs)
        if (!delivery_digest_map_has(declared, row->key))
            return refuse(error, TEXT("blob is outside this staging or embedded receipt"));

    struct delivery_blob_list missing = {};
    if (!delivery_store_missing_blobs_importing_embedded(&h->store, id, &missing, error))
        return false;
    EACH (blob, missing) {
        const struct slice *bytes = inline_blobs_get(blobs, blob->sha256);
        if (!bytes)
            return refuse(error, TEXT("release still has missing blobs; resume staging before activation"));
        if (!delivery_store_stage_bytes(&h->store, id, blob->sha256, *bytes, error))
            return false;
    }
    if (!delivery_host_activate(h, id, activate_now, error))
        return false;
    if (out)
        *out = id;
    return true;
}
#endif
