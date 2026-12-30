// trust/src/parse.rs
#include "../../base/flags.h"
#if EXACT_DELIVERY
#include "../trust.h"
#include "../../base/outside.h"

struct delivery_digest trust_sha256_bytes(struct slice bytes) {
    struct u8_x32 hash = sha256(bytes);
    struct delivery_digest result;
    memcpy(result.bytes, hash.at, sizeof result.bytes);
    return result;
}

struct slice trust_sha256_hex(struct slice bytes) {
    struct u8_x32 hash = sha256(bytes);
    return hex_text(hash.at, sizeof hash.at);
}

struct slice trust_key_id(const uint8_t public_key[32]) {
    return trust_sha256_hex((struct slice){(const char *)public_key, 32});
}

static int nibble(char byte) {
    if (byte >= '0' && byte <= '9')
        return byte - '0';
    if (byte >= 'a' && byte <= 'f')
        return byte - 'a' + 10;
    return -1;
}

static bool decode_hex(struct slice text, uint8_t *out, uint32_t length) {
    if (text.length != 2 * length)
        return false;
    for (uint32_t i = 0; i < length; i++) {
        int hi = nibble(text.at[2 * i]);
        int lo = nibble(text.at[2 * i + 1]);
        if (hi < 0 || lo < 0)
            return false;
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return true;
}

static bool malformed(struct slice role, struct slice detail, struct slice *error) {
    *error = format("Malformed {{ role: {:?}, detail: {:?} }}", role, detail);
    return false;
}

static bool invalid_policy(struct slice detail, struct slice *error) {
    *error = format("InvalidPolicy {{ detail: {:?} }}", detail);
    return false;
}

bool trust_parse_envelope(struct slice bytes, struct slice role, size_t limit, struct trust_envelope *out,
                          struct slice *error) {
    if (bytes.length > limit) {
        *error = format("Oversized {{ role: {:?}, limit: {} }}", role, limit);
        return false;
    }
    if (!valid_utf8(bytes.at, bytes.length))
        return malformed(role, TEXT("invalid UTF-8"), error);
    if (slice_contains(bytes, TEXT("\r")))
        return malformed(role, TEXT("CR is forbidden; use LF"), error);
    struct trust_envelope env = {};
    struct slice block;
    if (!slice_split_once(bytes, TEXT("\n---\n"), &env.payload, &block))
        return malformed(role, TEXT("missing signature separator"), error);
    EACH (line, slice_lines(block)) {
        struct slice rest, hex;
        struct trust_signature_entry entry;
        if (!slice_strip_prefix(*line, TEXT("sig "), &rest))
            return malformed(role, TEXT("malformed signature line"), error);
        if (!slice_split_once(rest, TEXT(" "), &entry.key_id, &hex))
            return malformed(role, TEXT("signature missing fields"), error);
        uint8_t id[32];
        if (!decode_hex(entry.key_id, id, sizeof id))
            return malformed(role, TEXT("invalid key_id hex"), error);
        if (!decode_hex(hex, entry.signature, sizeof entry.signature))
            return malformed(role, TEXT("invalid sig hex"), error);
        if (env.signatures.count >= TRUST_MAX_SIGS_PER_ROLE)
            return malformed(role, TEXT("too many signature entries"), error);
        // Keep distinct attempts at the same key. Only a valid signature spends the key.
        entry.key_id = slice_copy(entry.key_id);
        PUSH(&env.signatures, entry);
    }
    if (!env.signatures.count)
        return malformed(role, TEXT("no signatures present"), error);
    *out = env;
    return true;
}

struct lines {
    struct slice role;
    struct slice_list lines;
    uint32_t next;
    struct slice *error;
};

static bool bad(struct lines *lines, struct slice reason) {
    return malformed(lines->role, reason, lines->error);
}

static bool field(struct lines *lines, const char *name, struct slice *value) {
    if (lines->next == lines->lines.count)
        return bad(lines, TEXT("truncated payload"));
    struct slice key, line = lines->lines.at[lines->next++];
    if (!slice_split_once(line, TEXT(" "), &key, value))
        return bad(lines, TEXT("missing field separator"));
    if (!slice_is(key, name) || !value->length)
        return bad(lines, TEXT("unexpected or empty field"));
    return true;
}

static bool number(struct lines *lines, const char *key, uint64_t *out) {
    struct slice value;
    TRY(field(lines, key, &value));
    return slice_u64(value, out) || bad(lines, TEXT("invalid u64"));
}

static bool digest(struct lines *lines, const char *key, struct delivery_digest *out) {
    struct slice value;
    TRY(field(lines, key, &value));
    return decode_hex(value, out->bytes, sizeof out->bytes) || bad(lines, TEXT("invalid sha256 hex"));
}

static bool valid_ident(struct slice text) {
    if (!text.length || text.length > 128)
        return false;
    for (uint32_t i = 0; i < text.length; ++i) {
        char c = text.at[i];
        if (!is_ascii_alphanumeric(c) && c != '.' && c != '-' && c != '_' && c != '/' && c != ':')
            return false;
    }
    return true;
}

static bool read_header(struct lines *lines, struct slice role, struct slice bytes, size_t limit,
                        struct trust_envelope *env, struct slice *domain, struct slice *channel,
                        struct slice *error) {
    TRY(trust_parse_envelope(bytes, role, limit, env, error));
    *lines = (struct lines){role, slice_lines(env->payload), 0, error};
    if (!lines->lines.count || !slice_equal(lines->lines.at[0], format("exact-trust-v1:{}", role)))
        return bad(lines, TEXT("header mismatch"));
    lines->next++;
    TRY(field(lines, "domain", domain));
    TRY(field(lines, "channel", channel));
    if (!valid_ident(*domain) || !valid_ident(*channel))
        return bad(lines, TEXT("invalid domain or channel"));
    *domain = slice_copy(*domain);
    *channel = slice_copy(*channel);
    return true;
}

static bool dates(struct lines *lines, uint64_t *issued, uint64_t *expires) {
    TRY(number(lines, "issued_at", issued));
    TRY(number(lines, "expires_at", expires));
    return *expires > *issued || bad(lines, TEXT("expires_at must exceed issued_at"));
}

static bool read_keys(struct lines *lines, const char *threshold, const char *keys, bool optional,
                      struct trust_role_keys *out) {
    struct slice value;
    TRY(field(lines, threshold, &value));
    if (!slice_u8(value, &out->threshold))
        return bad(lines, TEXT("invalid u8"));
    uint64_t count;
    TRY(number(lines, keys, &count));
    if (count > TRUST_MAX_ROLE_KEYS)
        return bad(lines, TEXT("key count exceeds MAX_ROLE_KEYS"));
    if ((!out->threshold && (!optional || count)) || out->threshold > count)
        return invalid_policy(optional ? TEXT("inconsistent optional role threshold")
                                       : TEXT("invalid role threshold or empty key set"), lines->error);
    for (uint32_t i = 0; i < count; ++i) {
        if (lines->next == lines->lines.count)
            return bad(lines, TEXT("truncated key list"));
        struct slice hex;
        struct trust_public_key_entry entry;
        if (!slice_split_once(lines->lines.at[lines->next++], TEXT(" "), &entry.key_id, &hex))
            return bad(lines, TEXT("malformed key entry"));
        if (!decode_hex(hex, entry.public_key, sizeof entry.public_key))
            return bad(lines, TEXT("invalid pubkey hex"));
        struct slice derived = trust_key_id(entry.public_key);
        if (!slice_equal(entry.key_id, derived))
            return bad(lines, TEXT("key_id does not match sha256(pubkey)"));
        entry.key_id = derived;
        if (i && slice_compare(out->keys.at[i - 1].key_id, entry.key_id) >= 0)
            return bad(lines, TEXT("keys must be strictly sorted and unique"));
        PUSH(&out->keys, entry);
    }
    return true;
}

static bool read_freshness(struct lines *lines, struct trust_freshness *out) {
    struct slice raw, seconds;
    TRY(field(lines, "freshness", &raw));
    if (slice_strip_prefix(raw, TEXT("automated:"), &seconds)) {
        out->kind = TRUST_AUTOMATED;
        if (!slice_u64(seconds, &out->max_age_secs))
            return bad(lines, TEXT("invalid automated max_age"));
        if (!out->max_age_secs || out->max_age_secs > TRUST_DEFAULT_AUTOMATED_MAX_AGE)
            return invalid_policy(TEXT("automated freshness max_age must be 1..=86400 seconds"), lines->error);
    } else if (slice_strip_prefix(raw, TEXT("signed-head:"), &seconds)) {
        out->kind = TRUST_SIGNED_HEAD;
        if (!slice_u64(seconds, &out->max_age_secs))
            return bad(lines, TEXT("invalid signed-head max_age"));
        if (!out->max_age_secs || out->max_age_secs > TRUST_MAX_SIGNED_HEAD_AGE)
            return invalid_policy(TEXT("signed-head max_age must be 1..=90 days"), lines->error);
    } else {
        return bad(lines, TEXT("unknown freshness policy"));
    }
    return true;
}

bool trust_parse_root(struct slice bytes, struct trust_envelope *env, struct trust_root_metadata *out,
                      struct slice *error) {
    struct trust_envelope envelope;
    struct trust_root_metadata root = {};
    struct lines lines;
    TRY(read_header(&lines, TEXT("root"), bytes, TRUST_ROOT_LIMIT, &envelope, &root.domain, &root.channel, error));
    TRY(number(&lines, "version", &root.version));
    if (!root.version)
        return bad(&lines, TEXT("root version must be >= 1"));
    TRY(dates(&lines, &root.issued_at, &root.expires_at));
    TRY(read_freshness(&lines, &root.freshness));
    TRY(number(&lines, "max_targets_validity", &root.max_targets_validity));
    if (!root.max_targets_validity || root.max_targets_validity > TRUST_MAX_SIGNED_HEAD_AGE)
        return invalid_policy(TEXT("max_targets_validity must be 1..=90 days"), error);
    TRY(read_keys(&lines, "root_threshold", "root_keys", false, &root.root));
    TRY(read_keys(&lines, "targets_threshold", "targets_keys", false, &root.targets));
    TRY(read_keys(&lines, "timestamp_threshold", "timestamp_keys", root.freshness.kind == TRUST_SIGNED_HEAD,
                  &root.timestamp));
    if (lines.next != lines.lines.count)
        return bad(&lines, TEXT("unexpected trailing field"));
    if (env)
        *env = envelope;
    *out = root;
    return true;
}

bool trust_parse_targets(struct slice bytes, struct trust_envelope *env, struct trust_targets_metadata *out,
                         struct slice *error) {
    struct trust_envelope envelope;
    struct trust_targets_metadata targets = {};
    struct lines lines;
    TRY(read_header(&lines, TEXT("targets"), bytes, TRUST_TARGETS_LIMIT, &envelope, &targets.domain,
                    &targets.channel, error));
    TRY(number(&lines, "sequence", &targets.sequence));
    TRY(dates(&lines, &targets.issued_at, &targets.expires_at));
    TRY(field(&lines, "target", &targets.target));
    TRY(field(&lines, "commit", &targets.commit));
    if (!valid_ident(targets.target) || !valid_ident(targets.commit))
        return bad(&lines, TEXT("invalid target or commit"));
    targets.target = slice_copy(targets.target);
    targets.commit = slice_copy(targets.commit);
    TRY(digest(&lines, "manifest_sha256", &targets.manifest_sha256));
    TRY(number(&lines, "manifest_bytes", &targets.manifest_bytes));
    while (lines.next < lines.lines.count) {
        struct slice value, line = lines.lines.at[lines.next++];
        if (slice_strip_prefix(line, TEXT("core_sha256 "), &value)) {
            if (targets.core_sha256.some || targets.qualification_sha256.some)
                return bad(&lines, TEXT("duplicate or misordered core_sha256"));
            if (!decode_hex(value, targets.core_sha256.value.bytes, 32))
                return bad(&lines, TEXT("bad core_sha256"));
            targets.core_sha256.some = true;
        } else if (slice_strip_prefix(line, TEXT("qualification_sha256 "), &value)) {
            if (targets.qualification_sha256.some)
                return bad(&lines, TEXT("duplicate qualification_sha256"));
            if (!decode_hex(value, targets.qualification_sha256.value.bytes, 32))
                return bad(&lines, TEXT("bad qualification_sha256"));
            targets.qualification_sha256.some = true;
        } else {
            return bad(&lines, TEXT("unknown critical field in targets"));
        }
    }
    if (env)
        *env = envelope;
    *out = targets;
    return true;
}

bool trust_parse_timestamp(struct slice bytes, struct trust_envelope *env, struct trust_timestamp_metadata *out,
                           struct slice *error) {
    struct trust_envelope envelope;
    struct trust_timestamp_metadata timestamp = {};
    struct lines lines;
    TRY(read_header(&lines, TEXT("timestamp"), bytes, TRUST_TIMESTAMP_LIMIT, &envelope, &timestamp.domain,
                    &timestamp.channel, error));
    TRY(number(&lines, "timestamp_seq", &timestamp.timestamp_seq));
    TRY(dates(&lines, &timestamp.issued_at, &timestamp.expires_at));
    TRY(number(&lines, "targets_sequence", &timestamp.targets_sequence));
    TRY(digest(&lines, "targets_sha256", &timestamp.targets_sha256));
    if (lines.next != lines.lines.count)
        return bad(&lines, TEXT("unexpected trailing field"));
    if (env)
        *env = envelope;
    *out = timestamp;
    return true;
}
#endif
