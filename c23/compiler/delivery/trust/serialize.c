// trust/src/parse.rs
#include "../../base/flags.h"
#if EXACT_DELIVERY
#include "../trust.h"
#include "../../base/outside.h"

struct slice trust_encode_envelope(struct slice payload, struct trust_signatures signatures) {
    struct builder out = {};
    put(&out, payload);
    put(&out, TEXT("\n---\n"));
    EACH (entry, signatures)
        put_format(&out, "sig {} {}\n", entry->key_id, hex_text(entry->signature, sizeof entry->signature));
    return built(&out);
}

static void put_keys(struct builder *out, struct slice name, const struct trust_role_keys *role) {
    put_format(out, "\n{}_threshold {}\n{}_keys {}", name, role->threshold, name, role->keys.count);
    EACH (entry, role->keys)
        put_format(out, "\n{} {}", entry->key_id, hex_text(entry->public_key, sizeof entry->public_key));
}

struct slice trust_serialize_root(const struct trust_root_metadata *root) {
    struct builder out = {};
    put_format(&out, "exact-trust-v1:root\ndomain {}\nchannel {}\nversion {}", root->domain, root->channel,
               root->version);
    put_format(&out, "\nissued_at {}\nexpires_at {}", root->issued_at, root->expires_at);
    struct slice policy = root->freshness.kind == TRUST_AUTOMATED ? TEXT("automated") : TEXT("signed-head");
    put_format(&out, "\nfreshness {}:{}\nmax_targets_validity {}", policy, root->freshness.max_age_secs,
               root->max_targets_validity);
    put_keys(&out, TEXT("root"), &root->root);
    put_keys(&out, TEXT("targets"), &root->targets);
    put_keys(&out, TEXT("timestamp"), &root->timestamp);
    return built(&out);
}

struct slice trust_serialize_targets(const struct trust_targets_metadata *targets) {
    struct builder out = {};
    put_format(&out, "exact-trust-v1:targets\ndomain {}\nchannel {}\nsequence {}", targets->domain,
               targets->channel, targets->sequence);
    put_format(&out, "\nissued_at {}\nexpires_at {}\ntarget {}\ncommit {}", targets->issued_at, targets->expires_at,
               targets->target, targets->commit);
    put_format(&out, "\nmanifest_sha256 {}\nmanifest_bytes {}", hex_text(targets->manifest_sha256.bytes, 32),
               targets->manifest_bytes);
    if (targets->core_sha256.some)
        put_format(&out, "\ncore_sha256 {}", hex_text(targets->core_sha256.value.bytes, 32));
    if (targets->qualification_sha256.some)
        put_format(&out, "\nqualification_sha256 {}", hex_text(targets->qualification_sha256.value.bytes, 32));
    return built(&out);
}

struct slice trust_serialize_timestamp(const struct trust_timestamp_metadata *timestamp) {
    struct builder out = {};
    put_format(&out, "exact-trust-v1:timestamp\ndomain {}\nchannel {}\ntimestamp_seq {}", timestamp->domain,
               timestamp->channel, timestamp->timestamp_seq);
    put_format(&out, "\nissued_at {}\nexpires_at {}", timestamp->issued_at, timestamp->expires_at);
    put_format(&out, "\ntargets_sequence {}\ntargets_sha256 {}", timestamp->targets_sequence,
               hex_text(timestamp->targets_sha256.bytes, 32));
    return built(&out);
}
#endif
