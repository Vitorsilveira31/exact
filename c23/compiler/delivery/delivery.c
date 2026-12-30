// delivery/src/lib.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "delivery.h"
#include "directory.h"
#include "trust.h"
#include "evolution.h"
#include "../base/outside.h"

struct slice delivery_hex(struct delivery_digest d) {
    static const char digits[] = "0123456789abcdef";
    char *bytes = allocate(64);
    for (size_t i = 0; i < 32; i++) {
        bytes[2 * i] = digits[d.bytes[i] >> 4];
        bytes[2 * i + 1] = digits[d.bytes[i] & 15];
    }
    return (struct slice){bytes, 64};
}

bool delivery_unhex(struct slice text, struct delivery_digest *out) {
    if (text.length != 64)
        return false;
    struct delivery_digest digest = {};
    for (size_t i = 0; i < 64; i++) {
        char c = text.at[i];
        uint8_t value;
        if (c >= '0' && c <= '9')
            value = c - '0';
        else if (c >= 'a' && c <= 'f')
            value = c - 'a' + 10;
        else
            return false;
        digest.bytes[i / 2] = (digest.bytes[i / 2] << 4) | value;
    }
    *out = digest;
    return true;
}

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

bool delivery_check_asset_path(struct slice name, struct slice *error) {
    uint32_t start = 0;
    for (uint32_t i = 0; i < name.length; i++) {
        uint8_t c = (uint8_t)name.at[i];
        if (c == '/') {
            if (slice_in(slice_range(name, start, i), "", ".", ".."))
                goto invalid;
            start = i + 1;
        }
        if (c < 32 || c == 127 || c == '\\' || c == ':'
            || (c == 0xc2 && i + 1 < name.length && (uint8_t)name.at[i + 1] < 0xa0))
            goto invalid;
    }
    if (!slice_in(slice_from(name, start), "", ".", ".."))
        return true;
invalid:
    return refuse(error,
                  format("asset path {:?} must use nonempty relative slash-separated components", name));
}

bool delivery_blob_index(struct delivery_blob_map assets, struct delivery_digest_map *out,
                         struct slice *error) {
    struct delivery_digest_map blobs = {};
    EACH (row, assets) {
        if (!delivery_check_asset_path(row->key, error))
            return false;
        bool fresh;
        struct delivery_blob *blob = delivery_digest_map_entry(&blobs, row->value.sha256, &fresh);
        if (!fresh && blob->bytes != row->value.bytes)
            return refuse(error, TEXT("conflicting sizes for one blob digest; correct the bundle receipt"));
        *blob = row->value;
    }
    *out = blobs;
    return true;
}

bool delivery_transfer_blob(int input, struct delivery_blob expected, int output, struct slice *error) {
    struct sha256 hash = sha256_start();
    char buffer[16384];
    uint64_t remaining = expected.bytes;
    // Probe exactly one byte beyond the signed length, even for empty blobs.
    for (;;) {
        size_t chunk = remaining ? (remaining > sizeof buffer ? sizeof buffer : (size_t)remaining) : 1;
        ssize_t n = read(input, buffer, chunk);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0)
            return delivery_io(error);
        if (!n && !remaining)
            break;
        if (!n || !remaining)
            return refuse(error, DELIVERY_BLOB_LENGTH);
        struct slice bytes = {buffer, (uint32_t)n};
        sha256_add(&hash, bytes);
        if (output >= 0 && !file_write_to(output, bytes, nullptr))
            return delivery_io(error);
        remaining -= (uint64_t)n;
    }
    struct u8_x32 digest = sha256_finish(&hash);
    return !memcmp(digest.at, expected.sha256.bytes, 32) || refuse(error, DELIVERY_BLOB_DIGEST);
}

bool delivery_verify_blob(int input, struct delivery_blob expected, struct slice *error) {
    return delivery_transfer_blob(input, expected, -1, error);
}

enum platform { IOS, MAC, ANDROID };
static enum platform platform_of(const struct delivery_envelope *e) {
    if (slice_set_has(e->linked_capabilities, TEXT("host.macos.v1")))
        return MAC;
    if (slice_set_has(e->linked_capabilities, TEXT("host.android.v1")))
        return ANDROID;
    return IOS;
}

bool delivery_starts_embedded(const struct delivery_envelope *e) {
    return platform_of(e) == ANDROID;
}

static bool envelope_error(struct slice *error, struct slice why) {
    return refuse(error, format("bundle {} is outside the binary envelope; publish for this binary", why));
}

bool delivery_check_needs(const struct delivery_manifest *m, const struct delivery_envelope *e,
                          struct slice *error) {
    if (!slice_equal(m->target, e->target))
        return envelope_error(error, format("manifest target {:?}", m->target));
    if (m->runtime_abi != e->runtime_abi)
        return envelope_error(error, format("runtime ABI {}", m->runtime_abi));
    if (m->plan_format != e->plan_format)
        return envelope_error(error, format("plan format {}", m->plan_format));
    EACH (grant, m->grants)
        if (!slice_set_has(e->grants, *grant))
            return envelope_error(error, format("grant {}", *grant));

    struct slice_set caps[2] = {m->linked_capabilities, e->linked_capabilities};
    struct slice first = {};
    for (int i = 0; i < 2; i++) {
        EACH (cap, caps[i]) {
            struct slice name;
            if (slice_strip_prefix(*cap, TEXT("host.ios.v1.widget:"), &name)
                && !slice_set_has(caps[1 - i], *cap) && (!first.at || slice_order(&name, &first) < 0))
                first = name;
        }
    }
    if (first.at) {
        struct slice kind = first;
        slice_split_once(first, TEXT("#"), &kind, nullptr);
        return envelope_error(error, format("widget {}, which only a new binary can change", kind));
    }
    enum platform platform = platform_of(e);
    struct slice host = platform == ANDROID ? TEXT("host.android.v1") : TEXT("host.macos.v1");
    struct slice plan = platform == ANDROID ? TEXT("host.android.v1.plan:") : TEXT("host.macos.v1.plan:");
    EACH (cap, m->linked_capabilities) {
        struct slice tail;
        if (!slice_set_has(e->linked_capabilities, *cap)
            && !(platform != IOS && slice_strip_prefix(*cap, plan, &tail)))
            return envelope_error(error, format("capability {}", *cap));
    }
    if (platform != IOS && !slice_set_has(m->linked_capabilities, host))
        return envelope_error(error, format("capability {}", host));
    if (m->schema.writes < e->min_schema_version || !delivery_schema_reads(m->schema, m->schema.writes))
        return refuse(error, TEXT("release cannot migrate persisted state: manifest must read its written "
                                  "version within the binary schema floor"));
    if (e->plan_format_contract) {
        if (!m->plan_requirements)
            return envelope_error(error,
                                  TEXT("missing Format-7 plan_requirements for contract-checked binary"));
        struct slice why;
        if (!delivery_check_plan_format(e->plan_format_contract, m->plan_requirements, &why))
            return envelope_error(error, why);
    }
    return true;
}

bool delivery_check_envelope(const struct delivery_manifest *m, const struct delivery_envelope *e,
                             struct slice *error) {
    if (!delivery_check_needs(m, e, error))
        return false;
    static const struct {
        enum platform platform;
        const char *feature, *asset;
        bool kept;
    } files[] = {
        {IOS, "host.ios.v1.vectors", "vectors.bin", true},
        {MAC, "host.macos.v1.vectors-file", "vectors.bin", true},
        {ANDROID, "host.android.v1", "app.plan", true},
        {ANDROID, "host.android.v1.app-sources", "app.ibc", true},
        {ANDROID, "host.android.v1.vectors", "vectors.bin", false},
    };
    enum platform platform = platform_of(e);
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        if (files[i].platform != platform)
            continue;
        struct slice feature = slice_of(files[i].feature), asset = slice_of(files[i].asset);
        bool kept = files[i].kept && slice_set_has(e->linked_capabilities, feature);
        if ((kept || slice_set_has(m->linked_capabilities, feature))
            && !delivery_blob_map_has(m->assets, asset))
            return envelope_error(error, format("capability {} without {}", feature, asset));
    }
    return true;
}

bool delivery_verify_head(const struct trust_verified_outcome *verified, struct slice bytes,
                          const struct delivery_envelope *e, struct delivery_id *id,
                          struct delivery_manifest *out, struct slice *error) {
    const struct trust_targets_metadata *targets = &verified->targets;
    if (targets->manifest_bytes != bytes.length)
        return refuse(error,
                      TEXT("manifest length differs from signed targets; republish the exact manifest"));
    if (!delivery_digest_equal(trust_sha256_bytes(bytes), targets->manifest_sha256))
        return refuse(error,
                      TEXT("manifest SHA-256 differs from signed targets; republish the exact manifest"));
    struct delivery_manifest m;
    if (!delivery_parse_manifest(bytes, &m, error))
        return false;
    if (!slice_equal(targets->target, e->target))
        return envelope_error(error, format("signed target {:?}", targets->target));
    struct delivery_digest_map index;
    if (!delivery_check_envelope(&m, e, error) || !delivery_blob_index(m.assets, &index, error))
        return false;
    *id = (struct delivery_id){targets->sequence, targets->manifest_sha256};
    *out = m;
    return true;
}
#endif
