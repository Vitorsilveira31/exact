// trust/src/verify.rs (LLP 1193 D1)
#include "../../base/flags.h"
#if EXACT_DELIVERY
#include "../trust.h"

struct trust_policy trust_default_policy(void) {
    return (struct trust_policy){.max_sig_checks_per_role = TRUST_MAX_SIGS_PER_ROLE};
}

bool trust_state_equal(const struct trust_state *a, const struct trust_state *b) {
    return slice_equal(a->domain, b->domain) && slice_equal(a->channel, b->channel)
           && a->root_version == b->root_version && slice_equal(a->root_bytes, b->root_bytes)
           && a->timestamp_seq_floor == b->timestamp_seq_floor
           && a->timestamp_sha256.some == b->timestamp_sha256.some
           && (!a->timestamp_sha256.some || delivery_digest_equal(a->timestamp_sha256.value, b->timestamp_sha256.value))
           && slice_list_option_equal(a->timestamp_floor_keys, b->timestamp_floor_keys)
           && a->targets_seq_floor == b->targets_seq_floor
           && delivery_digest_equal(a->targets_sha256, b->targets_sha256) && a->time_floor == b->time_floor;
}

static bool bound_exceeded(size_t checks, size_t max, struct slice *error) {
    *error = format("WorkBoundExceeded {{ checks: {}, max: {} }}", checks, max);
    return false;
}

static bool verify_threshold(struct slice name, const struct trust_role_keys *role, const struct trust_envelope *env,
                             struct trust_verifier verifier, struct trust_policy policy,
                             size_t *checks, struct slice *error) {
    if (role->keys.count > TRUST_MAX_ROLE_KEYS || env->signatures.count > TRUST_MAX_SIGS_PER_ROLE
        || role->threshold == 0 || role->threshold > role->keys.count) {
        *error = TEXT("InvalidPolicy { detail: \"invalid role threshold or empty key set\" }");
        return false;
    }
    size_t cap = policy.max_sig_checks_per_role;
    if (cap > TRUST_MAX_SIGS_PER_ROLE)
        cap = TRUST_MAX_SIGS_PER_ROLE;
    // Each trusted key gets its first attempt before a second attempt at any key.
    struct attempts {
        uint8_t at[TRUST_MAX_SIGS_PER_ROLE], count;
        bool verified;
    } schedule[TRUST_MAX_ROLE_KEYS] = {};
    uint32_t rounds = 0;
    for (uint32_t key = 0; key < role->keys.count; ++key) {
        struct attempts *queue = &schedule[key];
        for (uint32_t i = 0; i < env->signatures.count; ++i) {
            const struct trust_signature_entry *sig = &env->signatures.at[i];
            if (!slice_equal(role->keys.at[key].key_id, sig->key_id))
                continue;
            bool duplicate = false;
            for (uint32_t j = 0; j < queue->count; ++j) {
                const struct trust_signature_entry *prior = &env->signatures.at[queue->at[j]];
                if (!memcmp(prior->signature, sig->signature, sizeof sig->signature)) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate)
                queue->at[queue->count++] = (uint8_t)i;
        }
        if (rounds < queue->count)
            rounds = queue->count;
    }
    size_t role_checks = 0, valid = 0;
    for (uint32_t round = 0; round < rounds; ++round) {
        for (uint32_t key = 0; key < role->keys.count; ++key) {
            struct attempts *queue = &schedule[key];
            if (queue->verified || round >= queue->count)
                continue;
            if (role_checks >= cap)
                return bound_exceeded(role_checks + 1, cap, error);
            role_checks++;
            (*checks)++;
            const struct trust_signature_entry *sig = &env->signatures.at[queue->at[round]];
            if (verifier.verify && verifier.verify(verifier.context, role->keys.at[key].public_key,
                                                  env->payload, sig->signature)) {
                queue->verified = true;
                if (++valid >= role->threshold)
                    return true;
            }
        }
    }
    *error = format("InsufficientSignatures {{ role: {:?}, valid: {}, required: {} }}", name, valid, role->threshold);
    return false;
}

static bool domain_channel(const struct trust_state *state, struct slice domain, struct slice channel,
                           struct slice *error) {
    if (!slice_equal(state->domain, domain)) {
        *error = format("DomainMismatch {{ expected: {:?}, got: {:?} }}", state->domain, domain);
        return false;
    }
    if (!slice_equal(state->channel, channel)) {
        *error = format("ChannelMismatch {{ expected: {:?}, got: {:?} }}", state->channel, channel);
        return false;
    }
    return true;
}

static bool outside_skew(uint64_t date, uint64_t now) {
    return date > now && date - now > TRUST_CLOCK_SKEW_SECS;
}

static bool check_clock(struct u64_option now, uint64_t floor, struct slice *error) {
    if (!now.some) {
        *error = TEXT("ClockUnavailable");
        return false;
    }
    if (outside_skew(floor, now.value)) {
        *error = format("ClockRollback {{ now: {}, time_floor: {} }}", now.value, floor);
        return false;
    }
    return true;
}

static bool check_issued(struct slice role, uint64_t issued_at, uint64_t now, struct slice *error) {
    if (outside_skew(issued_at, now)) {
        *error = format("FutureTimestamp {{ role: {:?}, issued_at: {}, now: {} }}", role, issued_at, now);
        return false;
    }
    return true;
}

static void advance_time_floor(struct trust_state *state, uint64_t issued_at, uint64_t now) {
    uint64_t verified = issued_at < now ? issued_at : now;
    if (verified > state->time_floor)
        state->time_floor = verified;
}

static bool check_root_expiry(const struct trust_root_metadata *root, uint64_t now, struct slice *error) {
    if (now >= root->expires_at) {
        *error = format("RootExpired {{ version: {}, expires_at: {}, now: {} }}", root->version, root->expires_at, now);
        return false;
    }
    return true;
}

static bool initial_root(struct slice bytes, struct u64_option at, struct trust_verifier verifier,
                         struct trust_policy policy, struct trust_root_metadata *out, struct slice *error) {
    struct trust_envelope env;
    struct trust_root_metadata root;
    TRY(trust_parse_root(bytes, &env, &root, error));
    uint64_t now = at.some ? at.value : root.issued_at;
    TRY(check_issued(TEXT("root"), root.issued_at, now, error));
    size_t checks = 0;
    TRY(verify_threshold(TEXT("root-self"), &root.root, &env, verifier, policy, &checks, error));
    TRY(check_root_expiry(&root, now, error));
    *out = root;
    return true;
}

bool trust_verify_root_self_signature(struct slice bytes, struct u64_option now, struct trust_verifier verifier,
                                      struct trust_policy policy, struct trust_root_metadata *out, struct slice *error) {
    TRY(check_clock(now, 0, error));
    return initial_root(bytes, now, verifier, policy, out, error);
}

bool trust_verify_embedded_root(struct slice bytes, struct trust_verifier verifier, struct trust_policy policy,
                                struct trust_root_metadata *out, struct slice *error) {
    return initial_root(bytes, (struct u64_option){}, verifier, policy, out, error);
}

static bool overlaps(struct slice_list epoch, struct trust_keys keys) {
    EACH (key, keys)
        if (slice_list_has(epoch, key->key_id))
            return true;
    return false;
}

// Preserve every key of the current epoch. When the history grows beyond the bound,
// unknown history prevents a future rotation from resetting the sequence floor.
static struct slice_list_option merge_epoch(struct slice_list previous, struct trust_keys keys) {
    struct slice_list list = {};
    EACH (id, previous)
        PUSH(&list, *id);
    EACH (key, keys)
        if (!slice_list_has(list, key->key_id))
            PUSH(&list, key->key_id);
    if (list.count > 4 * TRUST_MAX_ROLE_KEYS)
        return (struct slice_list_option){};
    SORT(&list, slice_order);
    return (struct slice_list_option){true, list};
}

static bool version_is(uint64_t expected, uint64_t got, struct slice *error) {
    if (expected == got)
        return true;
    *error = format("VersionJump {{ expected: {}, got: {} }}", expected, got);
    return false;
}

static bool rotate(struct trust_verified_root *current, struct slice bytes, uint64_t now,
                   struct trust_verifier verifier, struct trust_policy policy, struct slice *error) {
    struct trust_state *state = &current->next_state;
    struct trust_envelope env;
    struct trust_root_metadata next;
    TRY(trust_parse_root(bytes, &env, &next, error));
    TRY(domain_channel(state, next.domain, next.channel, error));
    if (state->root_version == UINT64_MAX) {
        *error = TEXT("InvalidPolicy { detail: \"root version overflow\" }");
        return false;
    }
    TRY(version_is(state->root_version + 1, next.version, error));
    TRY(check_issued(TEXT("root"), next.issued_at, now, error));
    size_t checks = 0;
    TRY(verify_threshold(TEXT("root-prev"), &current->root.root, &env, verifier, policy, &checks, error));
    TRY(verify_threshold(TEXT("root-next"), &next.root, &env, verifier, policy, &checks, error));
    struct trust_counts counts = current->counts;
    counts.root_steps++;
    counts.root_sig_checks += checks;
    counts.total_sig_checks += checks;
    size_t max = 2 * TRUST_MAX_SIGS_PER_ROLE * counts.root_steps;
    if (counts.root_sig_checks > max)
        return bound_exceeded(counts.root_sig_checks, max, error);
    advance_time_floor(state, next.issued_at, now);
    // A disjoint epoch can start only after a release verifies under the final root.
    if (state->timestamp_seq_floor && state->timestamp_floor_keys.some
        && overlaps(state->timestamp_floor_keys.value, next.timestamp.keys))
        state->timestamp_floor_keys = merge_epoch(state->timestamp_floor_keys.value, next.timestamp.keys);
    state->root_bytes = slice_copy(bytes);
    state->root_version = next.version;
    current->root = next;
    current->counts = counts;
    current->rotated = true;
    return true;
}

bool trust_verify_root_chain(const struct trust_state *state, struct u64_option now, struct slice_list chain,
                             struct trust_verifier verifier, struct trust_policy policy,
                             struct trust_verified_root *out, struct slice *error) {
    *out = (struct trust_verified_root){};
    TRY(check_clock(now, state->time_floor, error));
    if (chain.count > TRUST_MAX_ROOT_STEPS) {
        *error = format("ChainTooLong {{ steps: {}, max: {} }}", chain.count, TRUST_MAX_ROOT_STEPS);
        return false;
    }
    struct trust_root_metadata root;
    TRY(trust_parse_root(state->root_bytes, nullptr, &root, error));
    TRY(domain_channel(state, root.domain, root.channel, error));
    TRY(version_is(state->root_version, root.version, error));
    out->next_state = *state;
    out->root = root;
    // An expired installed root may authenticate its successor. Only the final root must be live.
    EACH (next, chain)
        TRY(rotate(out, *next, now.value, verifier, policy, error));
    return check_root_expiry(&out->root, now.value, error);
}

static bool check_span(struct slice role, uint64_t span, uint64_t max, struct slice *error) {
    if (span <= max)
        return true;
    *error = format("ValidityExceedsPolicy {{ role: {:?}, span: {}, max: {} }}", role, span, max);
    return false;
}

static bool immutable_conflict(uint64_t sequence, struct slice *error) {
    *error = format("ImmutableConflict {{ seq: {} }}", sequence);
    return false;
}

static bool verify_timestamp(struct trust_verified_outcome *release, uint64_t now, struct slice_option bytes,
                             struct trust_verifier verifier, struct trust_policy policy,
                             struct trust_timestamp_metadata *timestamp, struct slice *error) {
    if (!bytes.some) {
        *error = TEXT("TimestampRequired");
        return false;
    }
    struct trust_state *state = &release->next_state;
    const struct trust_root_metadata *root = &release->root;
    struct trust_envelope env;
    TRY(trust_parse_timestamp(bytes.value, &env, timestamp, error));
    TRY(domain_channel(state, timestamp->domain, timestamp->channel, error));
    TRY(check_issued(TEXT("timestamp"), timestamp->issued_at, now, error));
    TRY(check_span(TEXT("timestamp"), timestamp->expires_at - timestamp->issued_at,
                   root->freshness.max_age_secs, error));
    TRY(verify_threshold(TEXT("timestamp"), &root->timestamp, &env, verifier, policy,
                         &release->counts.total_sig_checks, error));
    if (now >= timestamp->expires_at) {
        *error = format("TimestampExpired {{ expires_at: {}, now: {} }}", timestamp->expires_at, now);
        return false;
    }
    struct slice_list_option epoch = state->timestamp_floor_keys;
    struct trust_keys keys = root->timestamp.keys;
    bool disjoint = state->timestamp_seq_floor && keys.count && epoch.some && epoch.value.count
                    && !overlaps(epoch.value, keys);
    uint64_t floor = disjoint ? 0 : state->timestamp_seq_floor;
    uint64_t sequence = timestamp->timestamp_seq;
    if (sequence < floor) {
        *error = format("TimestampRollback {{ seq: {}, floor: {} }}", sequence, floor);
        return false;
    }
    struct delivery_digest hash = trust_sha256_bytes(bytes.value);
    if (!disjoint && sequence == floor && state->timestamp_sha256.some
        && !delivery_digest_equal(state->timestamp_sha256.value, hash))
        return immutable_conflict(sequence, error);

    // The caller publishes this tentative state only after all targets checks succeed.
    if (disjoint || !state->timestamp_seq_floor)
        state->timestamp_floor_keys = merge_epoch((struct slice_list){}, keys);
    else if (epoch.some)
        state->timestamp_floor_keys = merge_epoch(epoch.value, keys);
    state->timestamp_seq_floor = sequence;
    state->timestamp_sha256 = (struct delivery_digest_option){true, hash};
    advance_time_floor(state, timestamp->issued_at, now);
    return true;
}

static bool check_binding(const struct trust_timestamp_metadata *timestamp, uint64_t sequence,
                          struct delivery_digest hash, struct slice *error) {
    if (sequence != timestamp->targets_sequence) {
        *error = TEXT("TimestampBindingMismatch { detail: \"timestamp targets_sequence disagrees with targets.sequence\" }");
        return false;
    }
    if (!delivery_digest_equal(hash, timestamp->targets_sha256)) {
        *error = TEXT("TimestampBindingMismatch { detail: \"timestamp targets_sha256 disagrees with targets envelope digest\" }");
        return false;
    }
    return true;
}

bool trust_verify_release(const struct trust_verified_root *verified, struct u64_option at,
                          struct slice_option timestamp_bytes, struct slice targets_bytes,
                          struct trust_verifier verifier, struct trust_policy policy,
                          struct trust_verified_outcome *out, struct slice *error) {
    const struct trust_root_metadata *root = &verified->root;
    TRY(check_clock(at, verified->next_state.time_floor, error));
    uint64_t now = at.value;
    TRY(check_root_expiry(root, now, error));
    struct trust_verified_outcome release = {
        .next_state = verified->next_state, .root = *root, .counts = verified->counts,
    };
    bool automated = root->freshness.kind == TRUST_AUTOMATED;
    struct trust_timestamp_metadata timestamp;
    if (automated)
        TRY(verify_timestamp(&release, now, timestamp_bytes, verifier, policy, &timestamp, error));

    struct trust_envelope env;
    struct trust_state *state = &release.next_state;
    struct trust_targets_metadata *targets = &release.targets;
    TRY(trust_parse_targets(targets_bytes, &env, targets, error));
    TRY(domain_channel(state, targets->domain, targets->channel, error));
    TRY(check_issued(TEXT("targets"), targets->issued_at, now, error));
    TRY(verify_threshold(TEXT("targets"), &root->targets, &env, verifier, policy,
                         &release.counts.total_sig_checks, error));
    uint64_t span = targets->expires_at - targets->issued_at;
    uint64_t max = root->max_targets_validity;
    if (!automated && root->freshness.max_age_secs < max)
        max = root->freshness.max_age_secs;
    TRY(check_span(TEXT("targets"), span, max, error));
    if (now >= targets->expires_at) {
        *error = format("TargetsExpired {{ expires_at: {}, now: {} }}", targets->expires_at, now);
        return false;
    }
    release.targets_sha256 = trust_sha256_bytes(targets_bytes);
    if (automated)
        TRY(check_binding(&timestamp, targets->sequence, release.targets_sha256, error));
    if (targets->sequence < state->targets_seq_floor) {
        *error = format("TargetsRollback {{ seq: {}, floor: {} }}", targets->sequence, state->targets_seq_floor);
        return false;
    }
    bool zero = delivery_digest_equal(state->targets_sha256, (struct delivery_digest){});
    if ((state->targets_seq_floor || !zero) && targets->sequence == state->targets_seq_floor
        && (zero || !delivery_digest_equal(state->targets_sha256, release.targets_sha256)))
        return immutable_conflict(targets->sequence, error);
    advance_time_floor(state, targets->issued_at, now);
    if (!automated && span > TRUST_DEFAULT_SIGNED_HEAD_MAX_AGE)
        PUSH(&release.warnings, TEXT("signed-head validity exceeds 30-day default window"));
    state->root_version = root->version;
    state->targets_seq_floor = targets->sequence;
    state->targets_sha256 = release.targets_sha256;
    *out = release;
    return true;
}

bool trust_verify_update(const struct trust_state *state, struct u64_option now, struct slice_list chain,
                         struct slice_option timestamp, struct slice targets, struct trust_verifier verifier,
                         struct trust_policy policy, struct trust_verified_outcome *out,
                         struct trust_state **rotated_root, struct slice *error) {
    struct trust_verified_root root;
    *rotated_root = nullptr;
    if (!trust_verify_root_chain(state, now, chain, verifier, policy, &root, error)
        || !trust_verify_release(&root, now, timestamp, targets, verifier, policy, out, error)) {
        if (root.rotated)
            *rotated_root = BOX(root.next_state);
        return false;
    }
    return true;
}
#endif
