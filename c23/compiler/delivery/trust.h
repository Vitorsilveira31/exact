// trust/src/lib.rs (LLP 1193 D1)
#ifndef EXACT_DELIVERY_TRUST_H
#define EXACT_DELIVERY_TRUST_H
#include "delivery.h"

enum {
    TRUST_ROOT_LIMIT = 8192,
    TRUST_TARGETS_LIMIT = 16384,
    TRUST_TIMESTAMP_LIMIT = 2048,
    TRUST_MAX_ROLE_KEYS = 8,
    TRUST_MAX_SIGS_PER_ROLE = 2 * TRUST_MAX_ROLE_KEYS,
    TRUST_MAX_ROOT_STEPS = 16,
    TRUST_CLOCK_SKEW_SECS = 300,
    TRUST_DEFAULT_AUTOMATED_MAX_AGE = 86400,
    TRUST_DEFAULT_SIGNED_HEAD_MAX_AGE = 30 * 86400,
    TRUST_MAX_SIGNED_HEAD_AGE = 90 * 86400,
};

struct trust_signature_entry {
    struct slice key_id;
    uint8_t signature[64];
};
LIST(trust_signatures, struct trust_signature_entry);
struct trust_envelope {
    // Borrow the exact signed bytes. Parsed metadata owns its strings separately.
    struct slice payload;
    struct trust_signatures signatures;
};
struct trust_public_key_entry {
    struct slice key_id;
    uint8_t public_key[32];
};
LIST(trust_keys, struct trust_public_key_entry);
struct trust_role_keys {
    uint8_t threshold;
    struct trust_keys keys;
};
enum trust_freshness_kind : uint8_t { TRUST_AUTOMATED, TRUST_SIGNED_HEAD };
struct trust_freshness {
    enum trust_freshness_kind kind;
    uint64_t max_age_secs;
};
struct trust_root_metadata {
    struct slice domain, channel;
    uint64_t version, issued_at, expires_at;
    struct trust_freshness freshness;
    uint64_t max_targets_validity;
    struct trust_role_keys root, targets, timestamp;
};
struct trust_targets_metadata {
    struct slice domain, channel;
    uint64_t sequence, issued_at, expires_at;
    struct slice target, commit;
    struct delivery_digest manifest_sha256;
    uint64_t manifest_bytes;
    struct delivery_digest_option core_sha256, qualification_sha256;
};
struct trust_timestamp_metadata {
    struct slice domain, channel;
    uint64_t timestamp_seq, issued_at, expires_at, targets_sequence;
    struct delivery_digest targets_sha256;
};

struct trust_state {
    struct slice domain, channel;
    uint64_t root_version;
    struct slice root_bytes;
    uint64_t timestamp_seq_floor;
    struct delivery_digest_option timestamp_sha256;
    struct slice_list_option timestamp_floor_keys;
    uint64_t targets_seq_floor;
    struct delivery_digest targets_sha256;
    uint64_t time_floor;
};
struct trust_policy {
    size_t max_sig_checks_per_role;
};
struct trust_counts {
    size_t root_steps, root_sig_checks, total_sig_checks;
};
struct trust_verified_root {
    struct trust_state next_state;
    struct trust_root_metadata root;
    bool rotated;
    struct trust_counts counts;
};
struct trust_verified_outcome {
    struct trust_state next_state;
    struct trust_root_metadata root;
    struct trust_targets_metadata targets;
    struct delivery_digest targets_sha256;
    struct trust_counts counts;
    struct slice_list warnings;
};

struct delivery_digest trust_sha256_bytes(struct slice bytes);
struct slice trust_sha256_hex(struct slice bytes);
struct slice trust_key_id(const uint8_t public_key[32]);
bool trust_valid_origin_url(struct slice origin, bool allow_loopback_http);
bool trust_parse_envelope(struct slice bytes, struct slice role, size_t limit, struct trust_envelope *out,
                          struct slice *error);
bool trust_parse_root(struct slice bytes, struct trust_envelope *env, struct trust_root_metadata *out,
                      struct slice *error);
bool trust_parse_targets(struct slice bytes, struct trust_envelope *env, struct trust_targets_metadata *out,
                         struct slice *error);
bool trust_parse_timestamp(struct slice bytes, struct trust_envelope *env, struct trust_timestamp_metadata *out,
                           struct slice *error);
struct slice trust_encode_envelope(struct slice payload, struct trust_signatures signatures);
struct slice trust_serialize_root(const struct trust_root_metadata *root);
struct slice trust_serialize_targets(const struct trust_targets_metadata *targets);
struct slice trust_serialize_timestamp(const struct trust_timestamp_metadata *timestamp);
struct trust_policy trust_default_policy(void);
bool trust_state_equal(const struct trust_state *a, const struct trust_state *b);

bool trust_verify_root_self_signature(struct slice bytes, struct u64_option now, struct trust_verifier verifier,
                                      struct trust_policy policy, struct trust_root_metadata *out,
                                      struct slice *error);
bool trust_verify_embedded_root(struct slice bytes, struct trust_verifier verifier, struct trust_policy policy,
                                struct trust_root_metadata *out, struct slice *error);
// Persist next_state before verifying a release whenever rotated is true, even on failure.
bool trust_verify_root_chain(const struct trust_state *state, struct u64_option now, struct slice_list chain,
                             struct trust_verifier verifier, struct trust_policy policy,
                             struct trust_verified_root *out, struct slice *error);
bool trust_verify_release(const struct trust_verified_root *root, struct u64_option now,
                          struct slice_option timestamp, struct slice targets, struct trust_verifier verifier,
                          struct trust_policy policy, struct trust_verified_outcome *out, struct slice *error);
bool trust_verify_update(const struct trust_state *state, struct u64_option now, struct slice_list chain,
                         struct slice_option timestamp, struct slice targets, struct trust_verifier verifier,
                         struct trust_policy policy, struct trust_verified_outcome *out,
                         struct trust_state **rotated_root, struct slice *error);
#endif
