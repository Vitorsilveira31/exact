// delivery/src/record.rs
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "record-file.h"
#include "../base/json-reader.h"

static uint32_t member_count(const struct json *value) {
    uint32_t count = 0;
    if (value->kind == JSON_OBJECT) {
        count = value->object.count;
        EACH(member, value->object)
            count += member_count(&member->value);
    } else if (value->kind == JSON_ARRAY) {
        EACH(item, value->array)
            count += member_count(item);
    }
    return count;
}

bool delivery_parse_json(struct slice text, struct json *out, struct slice *error) {
    if (text.length && (!text.at || !valid_utf8(text.at, text.length))) {
        *error = TEXT("delivery JSON contains invalid UTF-8");
        return false;
    }
    struct json value;
    TRY(json_parse(text, &value, error));
    // The generic reader coalesces equivalent keys, including Unicode escapes.
    // A valid document has exactly one colon outside strings per object member.
    bool quoted = false;
    uint32_t members = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        if (quoted && c == '\\')
            i++;
        else if (c == '"')
            quoted = !quoted;
        else if (!quoted && c == ':')
            members++;
    }
    if (members != member_count(&value)) {
        *error = TEXT("delivery JSON contains a duplicate key");
        return false;
    }
    *out = value;
    return true;
}

bool delivery_release_equal(const struct delivery_release *a, const struct delivery_release *b) {
    return delivery_id_equal(a->id, b->id)
        && a->schema.min_read == b->schema.min_read && a->schema.max_read == b->schema.max_read
        && a->schema.writes == b->schema.writes && delivery_digest_equal(a->envelope_sha256, b->envelope_sha256)
        && a->envelope_bytes == b->envelope_bytes && a->manifest_bytes == b->manifest_bytes;
}

static bool same_attempt(const struct delivery_attempt *a, const struct delivery_attempt *b) {
    if (a->id != b->id || a->stage != b->stage)
        return false;
    switch (a->stage) {
    case DELIVERY_PRE_FIRST_PIXEL:
        return a->armed == b->armed && a->crashed == b->crashed;
    case DELIVERY_POST_FIRST_PIXEL:
        return a->first_pixel_ms == b->first_pixel_ms && a->crashed == b->crashed;
    case DELIVERY_CLOSED:
        return true;
    }
    return false;
}

bool delivery_same_recovery(const struct delivery_boot_record *a, const struct delivery_boot_record *b) {
    return a->activation == b->activation && a->stable == b->stable
        && a->active_some == b->active_some && (!a->active_some || delivery_release_equal(&a->active, &b->active))
        && a->healthy_some == b->healthy_some && (!a->healthy_some || delivery_release_equal(&a->healthy, &b->healthy));
}

bool delivery_boot_equal(const struct delivery_boot_record *a, const struct delivery_boot_record *b) {
    return delivery_same_recovery(a, b) && delivery_digest_equal(a->owner, b->owner)
        && delivery_digest_equal(a->binary, b->binary) && a->root_floor == b->root_floor
        && a->targets_floor == b->targets_floor && a->bootstrap_time_floor == b->bootstrap_time_floor
        && a->quarantine == b->quarantine && a->last_boot_id == b->last_boot_id
        && a->pending_some == b->pending_some && (!a->pending_some || same_attempt(&a->pending, &b->pending))
        && a->abnormal == b->abnormal && a->installed_stage == b->installed_stage
        && a->failed_recovery_some == b->failed_recovery_some
        && (!a->failed_recovery_some || a->failed_recovery == b->failed_recovery);
}

struct delivery_active delivery_selection(const struct delivery_boot_record *boot) {
    return boot->active_some ? (struct delivery_active){true, boot->active.id} : (struct delivery_active){};
}

uint64_t delivery_targets_floor(const struct delivery_boot_record *boot) {
    return boot->active_some && boot->active.id.sequence > boot->targets_floor
        ? boot->active.id.sequence : boot->targets_floor;
}

bool delivery_boot_next_activation(struct delivery_boot_record *boot, struct slice *error) {
    if (boot->activation == UINT64_MAX) {
        *error = DELIVERY_LAUNCH_RECORD;
        return false;
    }
    boot->activation++;
    boot->pending_some = false;
    boot->abnormal = 0;
    boot->failed_recovery_some = false;
    return true;
}

static bool u64(struct json obj, const char *key, uint64_t *out) {
    struct json value = json_member(&obj, slice_of(key));
    return json_is_u64(&value, out);
}

static bool boolean(struct json obj, const char *key, bool *out) {
    struct json value = json_member(&obj, slice_of(key));
    return json_is_bool(&value, out);
}

static bool text(struct json obj, const char *key, struct slice *out) {
    struct json value = json_member(&obj, slice_of(key));
    return json_is_text(&value, out);
}

static bool digest(struct json obj, const char *key, struct delivery_digest *out) {
    struct slice s;
    return text(obj, key, &s) && delivery_unhex(s, out);
}

static bool release_id(struct json value, struct delivery_id *out) {
    return u64(value, "sequence", &out->sequence) && digest(value, "manifest_sha256", &out->manifest_sha256);
}

static void put_id(struct builder *b, struct delivery_id id) {
    put(b, TEXT("{\"sequence\":"));
    put_unsigned(b, id.sequence);
    put(b, TEXT(",\"manifest_sha256\":"));
    json_put_string(b, delivery_hex(id.manifest_sha256));
    put_byte(b, '}');
}

static bool read_release(struct json value, bool *some, struct delivery_release *out) {
    *some = value.kind != JSON_NULL;
    if (!*some)
        return true;
    struct json schema = json_member(&value, TEXT("s"));
    if (schema.kind != JSON_ARRAY || schema.array.count != 3)
        return false;
    EACH(n, schema.array) {
        if (n->kind != JSON_UNSIGNED || n->whole > UINT32_MAX)
            return false;
    }
    out->schema = (struct delivery_schema){schema.array.at[0].whole, schema.array.at[1].whole,
                                           schema.array.at[2].whole};
    return u64(value, "i", &out->id.sequence) && digest(value, "d", &out->id.manifest_sha256)
        && digest(value, "e", &out->envelope_sha256) && u64(value, "el", &out->envelope_bytes)
        && u64(value, "ml", &out->manifest_bytes);
}

static bool read_attempt(struct json value, bool *some, struct delivery_attempt *out) {
    *some = value.kind != JSON_NULL;
    if (!*some)
        return true;
    TRY(u64(value, "id", &out->id));
    struct json stage = json_member(&value, TEXT("stage"));
    if (stage.kind == JSON_STRING && slice_is(stage.string, "Closed")) {
        out->stage = DELIVERY_CLOSED;
        return true;
    }
    if (stage.kind != JSON_OBJECT || stage.object.count != 1)
        return false;
    const struct slice_json_map_entry *entry = stage.object.at;
    TRY(boolean(entry->value, "crashed", &out->crashed));
    if (slice_is(entry->key, "PreFirstPixel")) {
        out->stage = DELIVERY_PRE_FIRST_PIXEL;
        return boolean(entry->value, "armed", &out->armed);
    }
    if (slice_is(entry->key, "PostFirstPixel")) {
        out->stage = DELIVERY_POST_FIRST_PIXEL;
        return u64(entry->value, "first_pixel_ms", &out->first_pixel_ms);
    }
    return false;
}

static bool parse_boot(struct json value, struct delivery_boot_record *b) {
    uint64_t n;
    TRY(digest(value, "o", &b->owner) && digest(value, "b", &b->binary));
    TRY(u64(value, "rv", &b->root_floor) && u64(value, "tv", &b->targets_floor));
    TRY(u64(value, "tf", &b->bootstrap_time_floor));
    TRY(read_release(json_member(&value, TEXT("a")), &b->active_some, &b->active));
    TRY(read_release(json_member(&value, TEXT("h")), &b->healthy_some, &b->healthy));
    TRY(u64(value, "q", &b->quarantine) && u64(value, "id", &b->last_boot_id));
    TRY(read_attempt(json_member(&value, TEXT("p")), &b->pending_some, &b->pending));
    TRY(u64(value, "n", &n) && n <= UINT8_MAX);
    b->abnormal = (uint8_t)n;
    TRY(boolean(value, "s", &b->stable) && u64(value, "st", &b->installed_stage));
    TRY(u64(value, "epoch", &b->activation));
    struct json recovery = json_member(&value, TEXT("fr"));
    b->failed_recovery_some = recovery.kind != JSON_NULL;
    return !b->failed_recovery_some || json_is_u64(&recovery, &b->failed_recovery);
}

bool delivery_read_boot(struct slice root, struct delivery_digest owner, struct delivery_boot_record *out,
                        bool *found, struct slice *error) {
    struct json value;
    TRY(delivery_read_bounded(path_join(root, TEXT("record.json")), DELIVERY_BOOT_BYTES, true, &value, found, error));
    if (!*found)
        return true;
    struct delivery_boot_record boot = {};
    if (!parse_boot(value, &boot)) {
        *error = DELIVERY_LAUNCH_RECORD;
        return false;
    }
    if (!delivery_digest_equal(boot.owner, owner)) {
        *error = TEXT("delivery store belongs to a different application or update stream");
        return false;
    }
    boot.targets_floor = delivery_targets_floor(&boot);
    *out = boot;
    return true;
}

static void put_release(struct builder *b, bool some, const struct delivery_release *r) {
    if (!some) {
        put(b, TEXT("null"));
        return;
    }
    put(b, TEXT("{\"i\":"));
    put_unsigned(b, r->id.sequence);
    put_format(b, ",\"d\":\"{}\",\"s\":[{},{},{}],\"e\":\"{}\",\"el\":{},\"ml\":{}",
               delivery_hex(r->id.manifest_sha256), r->schema.min_read, r->schema.max_read, r->schema.writes,
               delivery_hex(r->envelope_sha256), r->envelope_bytes, r->manifest_bytes);
    put_byte(b, '}');
}

static void put_attempt(struct builder *b, const struct delivery_attempt *p) {
    put(b, TEXT("{\"id\":"));
    put_unsigned(b, p->id);
    put(b, TEXT(",\"stage\":"));
    if (p->stage == DELIVERY_CLOSED) {
        put(b, TEXT("\"Closed\"}"));
        return;
    }
    if (p->stage == DELIVERY_PRE_FIRST_PIXEL) {
        put(b, TEXT("{\"PreFirstPixel\":{\"armed\":"));
        put(b, p->armed ? TEXT("true") : TEXT("false"));
    } else {
        put(b, TEXT("{\"PostFirstPixel\":{\"first_pixel_ms\":"));
        put_unsigned(b, p->first_pixel_ms);
    }
    put(b, p->crashed ? TEXT(",\"crashed\":true}}}") : TEXT(",\"crashed\":false}}}"));
}

bool delivery_write_boot(struct slice root, const struct delivery_boot_record *boot, struct slice *error) {
    struct builder b = {};
    put_byte(&b, '{');
    put_format(&b, "\"o\":\"{}\",\"b\":\"{}\",\"rv\":{},\"tv\":{},\"tf\":{},\"a\":",
               delivery_hex(boot->owner), delivery_hex(boot->binary), boot->root_floor,
               boot->targets_floor, boot->bootstrap_time_floor);
    put_release(&b, boot->active_some, &boot->active);
    put(&b, TEXT(",\"h\":"));
    put_release(&b, boot->healthy_some, &boot->healthy);
    put_format(&b, ",\"q\":{},\"id\":{},\"p\":", boot->quarantine, boot->last_boot_id);
    if (boot->pending_some)
        put_attempt(&b, &boot->pending);
    else
        put(&b, TEXT("null"));
    put_format(&b, ",\"n\":{},\"s\":{},\"st\":{},\"epoch\":{}", boot->abnormal, boot->stable,
               boot->installed_stage, boot->activation);
    if (boot->failed_recovery_some)
        put_format(&b, ",\"fr\":{}", boot->failed_recovery);
    put_byte(&b, '}');
    if (b.length > DELIVERY_BOOT_BYTES) {
        *error = DELIVERY_LAUNCH_RECORD;
        return false;
    }
    put_bytes(&b, ' ', DELIVERY_BOOT_BYTES - b.length);
    return delivery_write_bytes(path_join(root, TEXT("record.json")), built(&b), error);
}

bool delivery_read_quarantine(struct slice path, struct delivery_quarantined *out, bool *found,
                              struct slice *error) {
    struct json value;
    TRY(delivery_read_bounded(path, DELIVERY_QUARANTINE_BYTES, false, &value, found, error));
    if (!*found)
        return true;
    if (!release_id(json_member(&value, TEXT("release")), &out->release) || !text(value, "reason", &out->reason)) {
        *error = TEXT("invalid delivery quarantine record");
        return false;
    }
    return true;
}

bool delivery_write_quarantine(struct slice path, const struct delivery_quarantined *value, struct slice *error) {
    struct builder b = {};
    put(&b, TEXT("{\"release\":"));
    put_id(&b, value->release);
    put(&b, TEXT(",\"reason\":"));
    json_put_string(&b, value->reason);
    put_byte(&b, '}');
    return delivery_write_bytes(path, built(&b), error);
}

static bool parse_stage(struct json value, struct delivery_stage *header) {
    return u64(value, "epoch", &header->epoch)
        && release_id(json_member(&value, TEXT("id")), &header->id)
        && u64(value, "root_version", &header->root_version)
        && u64(value, "manifest_bytes", &header->manifest_bytes)
        && digest(value, "trust_sha256", &header->trust_sha256);
}

static bool parse_trust(struct json value, struct delivery_trust_checkpoint *header) {
    return digest(value, "owner", &header->owner) && digest(value, "digest", &header->digest)
        && u64(value, "root_version", &header->root_version)
        && u64(value, "targets_floor", &header->targets_floor)
        && u64(value, "time_floor", &header->time_floor);
}

static bool read_bytes(struct json value, struct slice *out) {
    if (value.kind != JSON_ARRAY)
        return false;
    uint32_t size = value.array.count;
    uint8_t *bytes = size ? allocate(size) : nullptr;
    for (uint32_t i = 0; i < size; i++) {
        struct json n = value.array.at[i];
        if (n.kind != JSON_UNSIGNED || n.whole > UINT8_MAX)
            return false;
        bytes[i] = (uint8_t)n.whole;
    }
    *out = (struct slice){(const char *)bytes, size};
    return true;
}

static bool read_hash(struct json value, struct delivery_digest *out) {
    struct slice bytes;
    TRY(value.kind == JSON_ARRAY && value.array.count == sizeof out->bytes);
    TRY(read_bytes(value, &bytes));
    memcpy(out->bytes, bytes.at, sizeof out->bytes);
    return true;
}

static bool parse_signed_stage(struct json value, struct delivery_signed_stage *out) {
    struct json stamp = json_member(&value, TEXT("timestamp"));
    struct delivery_signed_stage stage = {.timestamp_some = stamp.kind != JSON_NULL};
    if (stage.timestamp_some)
        TRY(read_bytes(stamp, &stage.timestamp));
    TRY(read_bytes(json_member(&value, TEXT("targets")), &stage.targets));
    *out = stage;
    return true;
}

static bool parse_trust_state(struct json value, struct trust_state *out) {
    struct trust_state state = {};
    TRY(text(value, "domain", &state.domain) && text(value, "channel", &state.channel));
    TRY(u64(value, "root_version", &state.root_version));
    TRY(read_bytes(json_member(&value, TEXT("root_bytes")), &state.root_bytes));
    TRY(u64(value, "timestamp_seq_floor", &state.timestamp_seq_floor));
    struct json hash = json_member(&value, TEXT("timestamp_sha256"));
    if (hash.kind != JSON_NULL) {
        state.timestamp_sha256.some = true;
        TRY(read_hash(hash, &state.timestamp_sha256.value));
    }
    struct json keys = json_member(&value, TEXT("timestamp_floor_keys"));
    if (keys.kind != JSON_NULL) {
        TRY(keys.kind == JSON_ARRAY);
        state.timestamp_floor_keys.some = true;
        EACH(item, keys.array) {
            TRY(item->kind == JSON_STRING);
            PUSH(&state.timestamp_floor_keys.value, item->string);
        }
    }
    TRY(u64(value, "targets_seq_floor", &state.targets_seq_floor));
    TRY(read_hash(json_member(&value, TEXT("targets_sha256")), &state.targets_sha256));
    TRY(u64(value, "time_floor", &state.time_floor));
    *out = state;
    return true;
}

static bool bad_checkpoint(struct slice *error) {
    *error = TEXT("invalid delivery checkpoint");
    return false;
}

bool delivery_read_trust(struct slice path, struct delivery_trust_checkpoint *header,
                         struct trust_state *body, bool *found, struct slice *error) {
    struct json pair;
    TRY(delivery_read_bounded(path, DELIVERY_TRUST_BYTES, false, &pair, found, error));
    if (!*found)
        return true;
    return (pair.kind == JSON_ARRAY && pair.array.count == 2
        && parse_trust(pair.array.at[0], header) && parse_trust_state(pair.array.at[1], body))
        || bad_checkpoint(error);
}

bool delivery_read_stage(struct slice path, struct delivery_stage *header,
                         struct delivery_signed_stage *body, bool *found, struct slice *error) {
    struct json pair;
    TRY(delivery_read_bounded(path, DELIVERY_STAGE_BYTES, false, &pair, found, error));
    if (!*found)
        return true;
    return (pair.kind == JSON_ARRAY && pair.array.count == 2
        && parse_stage(pair.array.at[0], header) && parse_signed_stage(pair.array.at[1], body))
        || bad_checkpoint(error);
}

bool delivery_read_trust_header(struct slice path, struct delivery_trust_checkpoint *header,
                                struct delivery_checkpoint *checkpoint, bool *found, struct slice *error) {
    struct json value;
    TRY(delivery_read_header(path, DELIVERY_TRUST_BYTES, &value, checkpoint, found, error));
    if (*found && !parse_trust(value, header)) {
        delivery_checkpoint_close(checkpoint);
        return bad_checkpoint(error);
    }
    return true;
}

bool delivery_read_stage_header(struct slice path, struct delivery_stage *header,
                                struct delivery_checkpoint *checkpoint, bool *found, struct slice *error) {
    struct json value;
    TRY(delivery_read_header(path, DELIVERY_STAGE_BYTES, &value, checkpoint, found, error));
    if (*found && !parse_stage(value, header)) {
        delivery_checkpoint_close(checkpoint);
        return bad_checkpoint(error);
    }
    return true;
}

static void put_array(struct builder *b, struct slice bytes) {
    put_byte(b, '[');
    for (uint32_t i = 0; i < bytes.length; i++) {
        if (i)
            put_byte(b, ',');
        put_unsigned(b, (uint8_t)bytes.at[i]);
    }
    put_byte(b, ']');
}

static void put_hash(struct builder *b, const struct delivery_digest *digest) {
    put_array(b, (struct slice){(const char *)digest->bytes, sizeof digest->bytes});
}

// The digest covers the serialized TrustRecord in declaration order, including null optionals.
struct slice delivery_serialize_trust(const struct trust_state *body) {
    struct builder b = {};
    put(&b, TEXT("{\"domain\":"));
    json_put_string(&b, body->domain);
    put(&b, TEXT(",\"channel\":"));
    json_put_string(&b, body->channel);
    put_format(&b, ",\"root_version\":{},\"root_bytes\":", body->root_version);
    put_array(&b, body->root_bytes);
    put_format(&b, ",\"timestamp_seq_floor\":{},\"timestamp_sha256\":", body->timestamp_seq_floor);
    if (body->timestamp_sha256.some)
        put_hash(&b, &body->timestamp_sha256.value);
    else
        put(&b, TEXT("null"));
    put(&b, TEXT(",\"timestamp_floor_keys\":"));
    if (body->timestamp_floor_keys.some) {
        put_byte(&b, '[');
        struct slice_list keys = body->timestamp_floor_keys.value;
        for (uint32_t i = 0; i < keys.count; i++) {
            if (i)
                put_byte(&b, ',');
            json_put_string(&b, keys.at[i]);
        }
        put_byte(&b, ']');
    } else {
        put(&b, TEXT("null"));
    }
    put_format(&b, ",\"targets_seq_floor\":{},\"targets_sha256\":", body->targets_seq_floor);
    put_hash(&b, &body->targets_sha256);
    put_format(&b, ",\"time_floor\":{}", body->time_floor);
    put_byte(&b, '}');
    return built(&b);
}

struct slice delivery_serialize_stage(const struct delivery_signed_stage *body) {
    struct builder b = {};
    put(&b, TEXT("{\"timestamp\":"));
    if (body->timestamp_some)
        put_array(&b, body->timestamp);
    else
        put(&b, TEXT("null"));
    put(&b, TEXT(",\"targets\":"));
    put_array(&b, body->targets);
    put_byte(&b, '}');
    return built(&b);
}

bool delivery_write_trust(struct slice path, const struct delivery_trust_checkpoint *h,
                          struct slice body, struct slice *error) {
    struct builder b = {};
    put_byte(&b, '{');
    put_format(&b, "\"owner\":\"{}\",\"digest\":\"{}\",\"root_version\":{},\"targets_floor\":{},\"time_floor\":{}",
               delivery_hex(h->owner), delivery_hex(h->digest), h->root_version, h->targets_floor, h->time_floor);
    put_byte(&b, '}');
    return delivery_write_checkpoint(path, built(&b), body, error);
}

bool delivery_write_stage(struct slice path, const struct delivery_stage *h, struct slice body,
                          struct slice *error) {
    struct builder b = {};
    put_byte(&b, '{');
    put_format(&b, "\"epoch\":{},\"id\":", h->epoch);
    put_id(&b, h->id);
    put_format(&b, ",\"root_version\":{},\"manifest_bytes\":{},\"trust_sha256\":\"{}\"",
               h->root_version, h->manifest_bytes, delivery_hex(h->trust_sha256));
    put_byte(&b, '}');
    return delivery_write_checkpoint(path, built(&b), body, error);
}
#endif
