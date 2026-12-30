// Compact receipts are hashed. Preserve field order and the omission of absent optional fields.
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "manifest.h"
#include "host.h"
#include "evolution.h"
#include "../base/json-reader.h"

#define FIELD(doc, key) json_get(doc, TEXT(key))
static bool invalid(struct slice *error) {
    *error = TEXT("delivery JSON: invalid or missing field");
    return false;
}

static bool text(const struct json *value, struct slice *out) {
    return value && json_is_text(value, out);
}
static bool number(const struct json *value, uint32_t *out) {
    if (!value || value->kind != JSON_UNSIGNED || value->whole > UINT32_MAX)
        return false;
    *out = (uint32_t)value->whole;
    return true;
}

static bool names(const struct json *array, bool optional, struct slice_set *out) {
    if (!array)
        return optional;
    if (array->kind != JSON_ARRAY)
        return false;
    EACH (item, array->array) {
        if (item->kind != JSON_STRING)
            return false;
        slice_set_add(out, item->string);
    }
    return true;
}
static bool read_schema(const struct json *doc, struct delivery_schema *out) {
    return doc && doc->kind == JSON_OBJECT && doc->object.count == 3
           && number(FIELD(doc, "min_read"), &out->min_read) && number(FIELD(doc, "max_read"), &out->max_read)
           && number(FIELD(doc, "writes"), &out->writes);
}

static bool read_assets(const struct json *doc, struct delivery_blob_map *out) {
    if (!doc || doc->kind != JSON_OBJECT)
        return false;
    EACH (row, doc->object) {
        const struct json *obj = &row->value;
        if (obj->kind != JSON_OBJECT || obj->object.count != 2)
            return false;
        const struct json *bytes = FIELD(obj, "bytes"), *digest = FIELD(obj, "sha256");
        if (!bytes || bytes->kind != JSON_UNSIGNED || !digest || digest->kind != JSON_ARRAY
            || digest->array.count != 32)
            return false;
        struct delivery_blob blob = {.bytes = bytes->whole};
        for (uint32_t i = 0; i < 32; i++) {
            const struct json *n = &digest->array.at[i];
            if (n->kind != JSON_UNSIGNED || n->whole > 255)
                return false;
            blob.sha256.bytes[i] = (uint8_t)n->whole;
        }
        delivery_blob_map_put(out, row->key, blob);
    }
    return true;
}

static bool read_format(const struct json *doc, bool host, struct delivery_format **out,
                        struct slice *error) {
    if (!doc || doc->kind == JSON_NULL)
        return true;
    *out = NEW(struct delivery_format);
    return delivery_parse_format(doc, host, *out, error);
}

bool delivery_parse_manifest(struct slice bytes, struct delivery_manifest *out, struct slice *error) {
    struct json doc;
    if (!delivery_parse_json(bytes, &doc, error))
        return false;
    struct delivery_manifest m = {};
    const struct json *requirements = FIELD(&doc, "plan_requirements");
    if (doc.kind != JSON_OBJECT || doc.object.count != 7u + (requirements != nullptr)
        || !text(FIELD(&doc, "target"), &m.target) || !number(FIELD(&doc, "runtime_abi"), &m.runtime_abi)
        || !number(FIELD(&doc, "plan_format"), &m.plan_format)
        || !names(FIELD(&doc, "grants"), false, &m.grants)
        || !names(FIELD(&doc, "linked_capabilities"), false, &m.linked_capabilities)
        || !read_schema(FIELD(&doc, "schema"), &m.schema) || !read_assets(FIELD(&doc, "assets"), &m.assets))
        return invalid(error);
    if (!read_format(requirements, false, &m.plan_requirements, error))
        return false;
    *out = m;
    return true;
}

static bool read_trust(const struct json *obj, struct trust_state *out) {
    if (!obj || obj->kind != JSON_OBJECT)
        return false;
    const struct json *root = FIELD(obj, "root_version");
    const struct json *floor = FIELD(obj, "targets_seq_floor"), *time = FIELD(obj, "time_floor");
    return text(FIELD(obj, "domain"), &out->domain) && text(FIELD(obj, "channel"), &out->channel) && root
           && json_is_u64(root, &out->root_version) && text(FIELD(obj, "root_text"), &out->root_bytes)
           && (!floor || json_is_u64(floor, &out->targets_seq_floor))
           && (!time || json_is_u64(time, &out->time_floor));
}

static bool read_binary(const struct json *obj, bool bootstrap, struct delivery_envelope *e) {
    return obj && text(FIELD(obj, "target"), &e->target) && number(FIELD(obj, "runtime_abi"), &e->runtime_abi)
           && number(FIELD(obj, "plan_format"), &e->plan_format)
           && names(FIELD(obj, "grants"), bootstrap, &e->grants)
           && names(FIELD(obj, "linked_capabilities"), bootstrap, &e->linked_capabilities);
}

bool delivery_read_config(struct slice config, struct delivery_config *out, struct slice *error) {
    struct json doc;
    // The native caller only lends the input buffer until launch returns.
    if (!delivery_parse_json(slice_copy(config), &doc, error))
        return false;
    struct delivery_config c = {};
    const struct json *binary = FIELD(&doc, "envelope"), *bootstrap = FIELD(&doc, "bootstrap");
    if (doc.kind != JSON_OBJECT || doc.object.count != 7 || !text(FIELD(&doc, "store_root"), &c.root)
        || !text(FIELD(&doc, "embedded_dir"), &c.embedded.directory)
        || !read_binary(binary, false, &c.envelope)
        || !number(FIELD(binary, "min_schema_version"), &c.envelope.min_schema_version)
        || !text(FIELD(binary, "embedded_bundle_id"), &c.envelope.embedded_bundle_id)
        || !read_schema(FIELD(&doc, "embedded_schema"), &c.embedded.schema)
        || !read_assets(FIELD(&doc, "embedded_assets"), &c.embedded.assets)
        || !read_trust(bootstrap, &c.bootstrap)
        || bootstrap->object.count
               != 4u + (FIELD(bootstrap, "targets_seq_floor") != nullptr)
                      + (FIELD(bootstrap, "time_floor") != nullptr)
        || !number(FIELD(&doc, "schema_version"), &c.schema_version))
        return invalid(error);
    if (!read_format(FIELD(binary, "plan_format_contract"), true, &c.envelope.plan_format_contract, error))
        return false;
    *out = c;
    return true;
}

static bool bootstrap_config(struct slice bytes, struct delivery_config *c, struct slice *error) {
    if (bytes.length > DELIVERY_BOOTSTRAP_LIMIT) {
        *error =
            format("invalid delivery bootstrap: delivery.json ({} bytes) exceeds 32768 bytes", bytes.length);
        return false;
    }
    struct json doc;
    if (!delivery_parse_json(slice_copy(bytes), &doc, error))
        return false;
    struct slice origin;
    if (!read_trust(&doc, &c->bootstrap) || !text(FIELD(&doc, "origin"), &origin)
        || !read_binary(&doc, true, &c->envelope)
        || !number(FIELD(&doc, "schema_version"), &c->schema_version))
        return invalid(error);
    EACH (row, doc.object)
        if (!slice_in(row->key, "domain", "channel", "origin", "root_version", "root_text",
                      "targets_seq_floor", "time_floor", "target", "runtime_abi", "plan_format",
                      "schema_version", "grants", "linked_capabilities", "min_schema_version",
                      "embedded_bundle_id"))
            return invalid(error);
    const struct json *minimum = FIELD(&doc, "min_schema_version"), *id = FIELD(&doc, "embedded_bundle_id");
    if (!minimum || minimum->kind == JSON_NULL)
        c->envelope.min_schema_version = c->schema_version;
    else if (!number(minimum, &c->envelope.min_schema_version))
        return invalid(error);
    if (!id || id->kind == JSON_NULL)
        c->envelope.embedded_bundle_id = format("{}:{}", c->bootstrap.domain, c->bootstrap.channel);
    else if (!text(id, &c->envelope.embedded_bundle_id))
        return invalid(error);
    if (!trust_valid_origin_url(origin, true)) {
        *error = TEXT("invalid delivery bootstrap: origin must be an HTTPS URL (or literal loopback HTTP for "
                      "local testing) without credentials, query, or fragment");
        return false;
    }
    return true;
}

bool delivery_bootstrap_stream(struct slice bootstrap, struct slice *domain, struct slice *channel,
                               struct slice *error) {
    struct delivery_config c = {};
    if (!bootstrap_config(bootstrap, &c, error))
        return false;
    *domain = c.bootstrap.domain;
    *channel = c.bootstrap.channel;
    return true;
}

bool delivery_read_bootstrap(struct slice bootstrap, struct slice assets, struct delivery_config *out,
                             struct slice *error) {
    struct delivery_config c = {};
    struct json doc;
    if (assets.length) {
        if (!delivery_parse_json(slice_copy(assets), &doc, error))
            return false;
        if (!read_assets(&doc, &c.embedded.assets))
            return invalid(error);
    }
    if (!bootstrap_config(bootstrap, &c, error))
        return false;
    struct trust_root_metadata root;
    if (!trust_verify_embedded_root(c.bootstrap.root_bytes, trust_default_verifier(), trust_default_policy(),
                                    &root, error))
        return false;
    if (root.version != c.bootstrap.root_version || !slice_equal(root.domain, c.bootstrap.domain)
        || !slice_equal(root.channel, c.bootstrap.channel)) {
        *error = TEXT(
            "invalid delivery bootstrap: domain, channel, or root_version disagrees with signed root_text");
        return false;
    }
    c.embedded.schema =
        (struct delivery_schema){c.envelope.min_schema_version, c.schema_version, c.schema_version};
    *out = c;
    return true;
}

static void put_names(struct builder *b, struct slice_set names) {
    put_byte(b, '[');
    EACH (name, names) {
        if (name != names.at)
            put_byte(b, ',');
        json_put_string(b, *name);
    }
    put_byte(b, ']');
}

static void put_format_contract(struct builder *b, const struct delivery_format *f, bool host) {
    if (!f)
        return;
    put(b, host ? TEXT(",\"plan_format_contract\":{") : TEXT(",\"plan_requirements\":{"));
    put_format(b, "\"format_version\":{},\"core_digest\":", f->format_version);
    json_put_string(b, f->core_digest);
    put(b, host ? TEXT(",\"admitted_tables_mask\":") : TEXT(",\"required_tables_mask\":"));
    json_put_string(b, f->mask);
    put(b, TEXT(",\"optional_table_digests\":{"));
    EACH (row, f->optional_table_digests) {
        if (row != f->optional_table_digests.at)
            put_byte(b, ',');
        json_put_string(b, row->key);
        put_byte(b, ':');
        json_put_string(b, row->value);
    }
    put(b, TEXT("}}"));
}

static void begin_receipt(struct builder *b, struct slice target, uint32_t abi, uint32_t format_version,
                          struct slice_set grants, struct slice_set capabilities) {
    put(b, TEXT("{\"target\":"));
    json_put_string(b, target);
    put_format(b, ",\"runtime_abi\":{},\"plan_format\":{},\"grants\":", abi, format_version);
    put_names(b, grants);
    put(b, TEXT(",\"linked_capabilities\":"));
    put_names(b, capabilities);
}

struct slice delivery_serialize_envelope(const struct delivery_envelope *e) {
    struct builder b = {};
    begin_receipt(&b, e->target, e->runtime_abi, e->plan_format, e->grants, e->linked_capabilities);
    put_format(&b, ",\"min_schema_version\":{},\"embedded_bundle_id\":", e->min_schema_version);
    json_put_string(&b, e->embedded_bundle_id);
    put_format_contract(&b, e->plan_format_contract, true);
    put_byte(&b, '}');
    return built(&b);
}

struct slice delivery_serialize_manifest(const struct delivery_manifest *m) {
    struct builder b = {};
    begin_receipt(&b, m->target, m->runtime_abi, m->plan_format, m->grants, m->linked_capabilities);
    put(&b, TEXT(",\"schema\":{"));
    put_format(&b, "\"min_read\":{},\"max_read\":{},\"writes\":{}", m->schema.min_read, m->schema.max_read,
               m->schema.writes);
    put(&b, TEXT("},\"assets\":{"));
    EACH (row, m->assets) {
        if (row != m->assets.at)
            put_byte(&b, ',');
        json_put_string(&b, row->key);
        put(&b, TEXT(":{\"sha256\":["));
        for (size_t i = 0; i < 32; i++) {
            if (i)
                put_byte(&b, ',');
            put_unsigned(&b, row->value.sha256.bytes[i]);
        }
        put_format(&b, "],\"bytes\":{}", row->value.bytes);
        put_byte(&b, '}');
    }
    put_byte(&b, '}');
    put_format_contract(&b, m->plan_requirements, false);
    put_byte(&b, '}');
    return built(&b);
}
#endif
