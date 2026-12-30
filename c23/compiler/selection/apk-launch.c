// loader/src/exls.rs and android/tool/src/hybrid_verify.rs
#include "apk-launch.h"
#include "apk.h"
#include "launch.h"
#include "../base/file.h"

static uint16_t read16(const char *at) {
    return (uint8_t)at[0] | ((uint16_t)(uint8_t)at[1] << 8);
}

static bool read32(struct slice *bytes, uint32_t *out, struct slice *error) {
    if (bytes->length < 4) {
        *error = TEXT("exls.number: truncated");
        return false;
    }
    *out = read16(bytes->at) | ((uint32_t)read16(bytes->at + 2) << 16);
    *bytes = slice_from(*bytes, 4);
    return true;
}

static bool read_string(struct slice *bytes, struct slice *out, struct slice *error) {
    if (bytes->length < 2) {
        *error = TEXT("exls.str: truncated length");
        return false;
    }
    uint16_t length = read16(bytes->at);
    if (length > bytes->length - 2) {
        *error = TEXT("exls.str: truncated string");
        return false;
    }
    *out = slice_range(*bytes, 2, 2 + length);
    if (!valid_utf8(out->at, out->length)) {
        *error = TEXT("exls.str: invalid UTF-8");
        return false;
    }
    *bytes = slice_from(*bytes, 2 + length);
    return true;
}

static bool check_row(struct slice *bytes, bool limited, bool allow_cleartext, struct slice *error) {
    struct api_work_unit request = {};
    TRY(read_string(bytes, &request.method, error));
    TRY(read_string(bytes, &request.url, error));
    if (!bytes->length) {
        *error = TEXT("exls.headers: truncated count");
        return false;
    }
    uint8_t count = (uint8_t)bytes->at[0];
    *bytes = slice_from(*bytes, 1);
    if (count > EXLS_MAX_HEADERS) {
        *error = format("exls.headers: count {} exceeds cap {}", count, EXLS_MAX_HEADERS);
        return false;
    }
    struct slice_slice_pair headers[EXLS_MAX_HEADERS];
    request.headers = (struct slice_slice_pair_list){headers, count, EXLS_MAX_HEADERS};
    EACH (header, request.headers) {
        TRY(read_string(bytes, &header->first, error));
        TRY(read_string(bytes, &header->second, error));
    }
    uint32_t body;
    TRY(read32(bytes, &body, error));
    if (body > EXLS_MAX_BODY) {
        *error = format("exls.body: {} bytes exceeds cap {}", body, EXLS_MAX_BODY);
        return false;
    }
    if (body > bytes->length) {
        *error = TEXT("exls.body: truncated payload");
        return false;
    }
    request.body = bytes_of_text(slice_to(*bytes, body));
    *bytes = slice_from(*bytes, body);
    if (limited) {
        uint32_t timeout;
        TRY(read32(bytes, &timeout, error));
    }
    return exls_validate_request(&request, allow_cleartext, error);
}

static bool check_manifest(struct slice bytes, struct slice plan, bool allow_cleartext,
                           uint8_t *count, bool *dependent, struct slice *error) {
    if (bytes.length < EXLS_HEADER_BYTES) {
        *error = format("exls.header: manifest shorter than {}-byte header", EXLS_HEADER_BYTES);
        return false;
    }
    if (bytes.length > EXLS_MAX_BYTES) {
        *error = format("exls.size: {} bytes exceeds cap {}", bytes.length, EXLS_MAX_BYTES);
        return false;
    }
    if (!slice_starts(bytes, TEXT("EXLS"))) {
        *error = TEXT("exls.magic: invalid magic header (expected EXLS)");
        return false;
    }
    uint16_t version = read16(bytes.at + 4);
    if (version != EXLS_VERSION) {
        *error = format("exls.version: unsupported version {}", version);
        return false;
    }
    uint16_t flags = read16(bytes.at + 6);
    if (flags & ~(EXLS_HAS_ROUTE_GUARDS | EXLS_HAS_ROUTE_DEPENDENT | EXLS_HAS_LIMITS)) {
        *error = format("exls.flags: unknown flag bits 0x{:04x}", flags);
        return false;
    }
    struct u8_x32 digest = exls_sha256_bytes(bytes_of_text(plan));
    if (!slice_equal(slice_range(bytes, 8, 16), (struct slice){(const char *)digest.at, 8})) {
        *error = TEXT("exls.plan-digest: manifest does not match active plan");
        return false;
    }
    *count = (uint8_t)bytes.at[16];
    if (*count > LAUNCH_ROWS) {
        *error = format("exls.rows: {} exceeds cap {}", *count, LAUNCH_ROWS);
        return false;
    }
    *dependent = (flags & EXLS_HAS_ROUTE_DEPENDENT) != 0;
    bytes = slice_from(bytes, EXLS_HEADER_BYTES);
    for (uint32_t i = 0; i < *count; i++)
        TRY(check_row(&bytes, (flags & EXLS_HAS_LIMITS) != 0, allow_cleartext, error));
    if (bytes.length) {
        *error = format("exls.trailing: {} unexpected trailing bytes", bytes.length);
        return false;
    }
    return true;
}

bool apk_check_launch(const struct apk_expected *expected, struct slice *error) {
    uint32_t rows = launch_set_slice_derive(expected->plan).rows.count;
    const struct apk_entry *manifest = apk_find(expected->apk, TEXT("assets/launch.exls"));
    if (!manifest) {
        if (!rows)
            return true;
        *error = TEXT("missing assets/launch.exls. Rebuild the manifest for this plan.");
        return false;
    }
    // The archive check requires both entries to be stored. Bind to the exact plan bytes.
    const struct apk_entry *plan = apk_find(expected->apk, TEXT("assets/app.plan"));
    if (!plan || plan->method || manifest->method) {
        *error = TEXT("assets/app.plan and assets/launch.exls must be stored uncompressed");
        return false;
    }
    uint8_t count;
    bool dependent;
    if (!check_manifest(manifest->data, plan->data, expected->allow_cleartext, &count, &dependent, error)) {
        *error = format("assets/launch.exls validation failed: {}", *error);
        return false;
    }
    if (!rows || (!count && !dependent)) {
        *error = TEXT("assets/launch.exls has zero launch rows (violates P9 zero-cost isolation)");
        return false;
    }
    if (!dependent && count != rows) {
        *error = TEXT("assets/launch.exls is missing launch rows. Rebuild the manifest for this plan.");
        return false;
    }
    return true;
}
