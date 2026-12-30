// delivery/src/lib.rs
#ifndef COMPILER_DELIVERY_H
#define COMPILER_DELIVERY_H
#include "../base/common.h"

struct delivery_digest {
    uint8_t bytes[32];
};
struct delivery_digest_option {
    bool some;
    struct delivery_digest value;
};
struct trust_verifier {
    void *context;
    bool (*verify)(void *context, const uint8_t key[32], struct slice payload, const uint8_t sig[64]);
};
struct trust_verifier trust_default_verifier(void);
struct trust_verified_outcome;
struct delivery_id {
    uint64_t sequence;
    struct delivery_digest manifest_sha256;
};
struct delivery_active {
    bool installed;
    struct delivery_id id;
};
struct delivery_schema {
    uint32_t min_read, max_read, writes;
};
struct delivery_blob {
    struct delivery_digest sha256;
    uint64_t bytes;
};
struct delivery_quarantined {
    struct delivery_id release;
    struct slice reason;
};
enum delivery_boot_stage { DELIVERY_PRE_FIRST_PIXEL, DELIVERY_POST_FIRST_PIXEL, DELIVERY_CLOSED };
enum delivery_termination { DELIVERY_UNKNOWN, DELIVERY_OS_TERMINATION, DELIVERY_CRASHED };
struct delivery_prior {
    enum delivery_termination kind;
    uint64_t boot_id, now_ms;
};
typedef uint64_t (*delivery_clock)(void);
static inline int delivery_digest_order(const void *a, const void *b) {
    return memcmp(a, b, 32);
}
static inline bool delivery_digest_equal(struct delivery_digest a, struct delivery_digest b) {
    return !delivery_digest_order(&a, &b);
}
static inline bool delivery_id_equal(struct delivery_id a, struct delivery_id b) {
    return a.sequence == b.sequence && delivery_digest_equal(a.manifest_sha256, b.manifest_sha256);
}
static inline bool delivery_active_equal(struct delivery_active a, struct delivery_active b) {
    return a.installed == b.installed && (!a.installed || delivery_id_equal(a.id, b.id));
}
static inline bool delivery_schema_reads(struct delivery_schema s, uint32_t version) {
    return version >= s.min_read && version <= s.max_read;
}
LIST(delivery_blob_list, struct delivery_blob);
LIST(delivery_quarantined_list, struct delivery_quarantined);
MAP(delivery_blob_map, struct slice, struct delivery_blob, slice_order);
MAP(delivery_digest_map, struct delivery_digest, struct delivery_blob, delivery_digest_order);
struct delivery_envelope {
    struct slice target;
    uint32_t runtime_abi, plan_format;
    struct slice_set grants, linked_capabilities;
    uint32_t min_schema_version;
    struct slice embedded_bundle_id;
    struct delivery_format *plan_format_contract;
};
struct delivery_embedded {
    struct slice directory;
    struct delivery_schema schema;
    struct delivery_blob_map assets;
};
struct delivery_manifest {
    struct slice target;
    uint32_t runtime_abi, plan_format;
    struct slice_set grants, linked_capabilities;
    struct delivery_schema schema;
    struct delivery_blob_map assets;
    struct delivery_format *plan_requirements;
};
struct delivery_update {
    struct u64_option now;
    struct slice_list root_chain;
    struct slice_option timestamp;
    struct slice targets, manifest;
};

#define DELIVERY_BLOB_LENGTH TEXT("blob length mismatch; download the declared blob again")
#define DELIVERY_BLOB_DIGEST TEXT("blob SHA-256 mismatch; download the declared blob again")
#define DELIVERY_METADATA_LIMIT (256u * 1024u)
#define DELIVERY_BUNDLE_LIMIT (64u * 1024u * 1024u)
#define DELIVERY_BOOTSTRAP_LIMIT (32u * 1024u)

struct slice delivery_hex(struct delivery_digest digest);
bool delivery_unhex(struct slice text, struct delivery_digest *out);
bool delivery_parse_json(struct slice text, struct json *out, struct slice *error);
bool delivery_parse_manifest(struct slice bytes, struct delivery_manifest *out, struct slice *error);
struct slice delivery_serialize_manifest(const struct delivery_manifest *manifest);
struct slice delivery_serialize_envelope(const struct delivery_envelope *envelope);
bool delivery_starts_embedded(const struct delivery_envelope *envelope);
bool delivery_check_needs(const struct delivery_manifest *, const struct delivery_envelope *,
                          struct slice *error);
bool delivery_check_envelope(const struct delivery_manifest *, const struct delivery_envelope *,
                             struct slice *error);
bool delivery_verify_head(const struct trust_verified_outcome *, struct slice bytes,
                          const struct delivery_envelope *, struct delivery_id *, struct delivery_manifest *,
                          struct slice *error);
bool delivery_check_asset_path(struct slice name, struct slice *error);
bool delivery_blob_index(struct delivery_blob_map assets, struct delivery_digest_map *out,
                         struct slice *error);
bool delivery_transfer_blob(int input, struct delivery_blob expected, int output, struct slice *error);
bool delivery_verify_blob(int input, struct delivery_blob expected, struct slice *error);
#endif
