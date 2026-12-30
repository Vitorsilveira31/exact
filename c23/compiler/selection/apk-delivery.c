// android/tool/src/delivery.rs and hybrid_verify/delivery.rs (LLP 1030.006)
#include "apk-delivery.h"
#include "apk.h"
#include "apk-manifest.h"
#include "apk-symbols.h"
#include "../base/command.h"

#define APPLICATION TEXT("exact.android.ExactDeliveryApplication")
#define NATIVE TEXT("exact.android.DeliveryNative")

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool signature(void *context, const uint8_t key[32], struct slice payload, const uint8_t sig[64]) {
    (void)context;
    return ed25519_verify(key, payload, sig);
}

struct trust_verifier trust_default_verifier(void) {
    return (struct trust_verifier){.verify = signature};
}

// Launch defaults the schema and bundle ID. Keep whether each was absent
// because the APK identity hashes the bootstrap before those defaults apply.
static bool decode(struct slice raw, struct slice assets, struct apk_delivery *out, struct slice *error) {
    struct apk_delivery value = {};
    TRY(delivery_read_bootstrap(raw, assets, &value.config, error));
    struct json doc;
    TRY(json_parse(raw, &doc, error));
    value.origin = json_member(&doc, TEXT("origin")).string;
    value.has_min_schema = json_member(&doc, TEXT("min_schema_version")).kind != JSON_NULL;
    value.has_embedded_id = json_member(&doc, TEXT("embedded_bundle_id")).kind != JSON_NULL;
    *out = value;
    return true;
}

bool apk_delivery_parse(struct slice raw, struct apk_delivery *out, struct slice *error) {
    return decode(raw, (struct slice){}, out, error);
}

bool apk_delivery_read(struct slice path, struct apk_delivery *out, struct slice *error) {
    struct file_error io;
    struct u8_list bytes;
    if (!file_read(path, &bytes, &io))
        return refuse(error, format("read {}: {}; supply a readable delivery.json", path, io.text));
    struct slice why;
    struct trust_root_metadata root;
    int64_t now = clock_now() / 1000000000;
    struct u64_option clock = {now > 0, now > 0 ? (uint64_t)now : 0};
    if (!apk_delivery_parse(text_of_bytes(bytes), out, &why) ||
        !trust_verify_root_self_signature(out->config.bootstrap.root_bytes, clock,
                                          trust_default_verifier(), trust_default_policy(), &root, &why))
        return refuse(error, format("invalid {}: {}; fix the signed root or delivery.json fields", path, why));
    return true;
}

static void names(struct builder *out, struct slice_set set) {
    put_byte(out, '[');
    EACH (name, set) {
        if (name != set.at)
            put_byte(out, ',');
        json_put(out, json_text(*name));
    }
    put_byte(out, ']');
}

// DeliveryBootstrap serializes fields in declaration order. The sets are
// sorted by UTF-8 bytes, independent of their order in the input JSON.
struct slice apk_delivery_encode(const struct apk_delivery *bootstrap, bool include_id) {
    const struct trust_state *root = &bootstrap->config.bootstrap;
    const struct delivery_envelope *binary = &bootstrap->config.envelope;
    struct builder out = {};
    put(&out, TEXT("{\"domain\":"));
    json_put(&out, json_text(root->domain));
    put(&out, TEXT(",\"channel\":"));
    json_put(&out, json_text(root->channel));
    put(&out, TEXT(",\"origin\":"));
    json_put(&out, json_text(bootstrap->origin));
    put_format(&out, ",\"root_version\":{},\"root_text\":", root->root_version);
    json_put(&out, json_text(root->root_bytes));
    put_format(&out, ",\"targets_seq_floor\":{},\"time_floor\":{},\"target\":",
               root->targets_seq_floor, root->time_floor);
    json_put(&out, json_text(binary->target));
    put_format(&out, ",\"runtime_abi\":{},\"plan_format\":{},\"schema_version\":{},\"grants\":",
               binary->runtime_abi, binary->plan_format, bootstrap->config.schema_version);
    names(&out, binary->grants);
    put(&out, TEXT(",\"linked_capabilities\":"));
    names(&out, binary->linked_capabilities);
    put(&out, TEXT(",\"min_schema_version\":"));
    json_put(&out, bootstrap->has_min_schema ? json_u64(binary->min_schema_version) : json_null());
    put(&out, TEXT(",\"embedded_bundle_id\":"));
    json_put(&out, include_id && bootstrap->has_embedded_id ? json_text(binary->embedded_bundle_id)
                                                           : json_null());
    put_byte(&out, '}');
    return built(&out);
}

struct delivery_blob apk_delivery_blob(struct slice bytes) {
    return (struct delivery_blob){.sha256 = trust_sha256_bytes(bytes), .bytes = bytes.length};
}

struct slice_set apk_delivery_plan_files(struct delivery_blob_map assets) {
    struct slice_set features = {};
    EACH (name, APK_DELIVERY_FILES) {
        const struct delivery_blob *blob = delivery_blob_map_get(assets, *name);
        if (!blob)
            continue;
        struct slice prefix = slice_is(*name, "app.plan") ? TEXT("") : format("{}#", *name);
        slice_set_add(&features, format("{}.plan:{}{}", APK_DELIVERY_HOST, prefix, delivery_hex(blob->sha256)));
    }
    return features;
}

struct slice apk_delivery_id(const struct apk_delivery *bootstrap, struct delivery_blob_map files) {
    struct sha256 digest = sha256_start();
    sha256_add(&digest, apk_delivery_encode(bootstrap, false));
    EACH (row, files) {
        struct slice name = row->key;
        if (slice_equal(name, APK_DELIVERY_BOOTSTRAP) || slice_equal(name, APK_DELIVERY_EMBEDDED))
            continue;
        if (!slice_starts(name, TEXT("assets/")) && !slice_starts(name, TEXT("lib/")) &&
            !slice_starts(name, TEXT("classes")))
            continue;
        sha256_add(&digest, name);
        sha256_add(&digest, TEXT("\0"));
        sha256_add(&digest, (struct slice){(const char *)row->value.sha256.bytes, sizeof row->value.sha256.bytes});
    }
    struct u8_x32 hash = sha256_finish(&digest);
    return hex_text(hash.at, sizeof hash.at);
}

static bool required(const struct apk_archive *apk, struct slice name, struct slice *bytes, struct slice *error) {
    const struct apk_entry *entry = apk_find(apk, name);
    if (!entry)
        return refuse(error, format("signed updates need {}; rebuild the APK", name));
    *bytes = entry->data;
    return true;
}

// Compute each digest over the extracted bytes. A compressed resource's
// buffer can be released before inflating the next one.
static bool contents(const struct apk_archive *apk, struct delivery_blob_map *files, struct slice *error) {
    struct arena scratch = {};
    EACH (entry, *apk) {
        struct slice bytes, why;
        arena_open(&scratch);
        if (!apk_extract(entry, &bytes, &why)) {
            arena_leave(&scratch);
            *error = slice_copy(why);
            arena_free(&scratch);
            return false;
        }
        struct delivery_blob blob = apk_delivery_blob(bytes);
        arena_close(&scratch);
        delivery_blob_map_put(files, entry->name, blob);
    }
    arena_free(&scratch);
    return true;
}

static bool subset(struct slice_set required_names, struct slice_set linked) {
    EACH (name, required_names)
        if (!slice_set_has(linked, *name))
            return false;
    return true;
}

static bool same_assets(struct delivery_blob_map embedded, struct delivery_blob_map files) {
    uint32_t count = 0;
    EACH (name, APK_DELIVERY_FILES) {
        const struct delivery_blob *file = delivery_blob_map_get(files, format("assets/{}", *name));
        if (!file)
            continue;
        const struct delivery_blob *found = delivery_blob_map_get(embedded, *name);
        if (!found || file->bytes != found->bytes || !delivery_digest_equal(file->sha256, found->sha256))
            return false;
        ++count;
    }
    return count == embedded.count;
}

static bool check_assets(const struct apk_delivery *bootstrap, struct delivery_blob_map files,
                         struct slice *error) {
    struct delivery_blob_map embedded = bootstrap->config.embedded.assets;
    if (!same_assets(embedded, files))
        return refuse(error, format("{} does not name the packaged plan files; rebuild the APK",
                                    APK_DELIVERY_EMBEDDED));
    const struct delivery_envelope *binary = &bootstrap->config.envelope;
    if (!slice_set_has(binary->linked_capabilities, APK_DELIVERY_HOST) ||
        !subset(apk_delivery_plan_files(embedded), binary->linked_capabilities))
        return refuse(error, format("{} does not list the host features of the packaged plan; rebuild the APK",
                                    APK_DELIVERY_BOOTSTRAP));
    if (!bootstrap->has_embedded_id || !slice_equal(binary->embedded_bundle_id, apk_delivery_id(bootstrap, files)))
        return refuse(error, format("{} does not identify the packaged APK; rebuild it", APK_DELIVERY_BOOTSTRAP));
    return true;
}

static bool check_source(struct slice app, const struct apk_delivery *bootstrap, struct slice *error) {
    struct apk_delivery source;
    TRY(apk_delivery_read(path_join(app, TEXT("delivery.json")), &source, error));
    const struct delivery_envelope *binary = &bootstrap->config.envelope;
    if (!subset(source.config.envelope.linked_capabilities, binary->linked_capabilities))
        return refuse(error, format("{} lacks a capability that the app's delivery.json declares; rebuild the APK",
                                    APK_DELIVERY_BOOTSTRAP));
    source.config.envelope.linked_capabilities = binary->linked_capabilities;
    if (!slice_equal(apk_delivery_encode(&source, false), apk_delivery_encode(bootstrap, false)))
        return refuse(error, format("{} is not the app's delivery.json; rebuild the APK", APK_DELIVERY_BOOTSTRAP));
    return true;
}

bool apk_check_delivery(const struct apk_options *options, const struct apk_expected *expected,
                        struct slice tree, struct slice *error) {
    struct slice_list_option application =
        apk_attribute(tree, TEXT("      E: application "), TEXT("name(0x01010003)"));
    bool runs = false;
    if (application.some)
        EACH (attribute, application.value) {
            struct slice_option name = apk_quoted(*attribute);
            runs |= name.some && slice_equal(name.value, APPLICATION);
        }
    const struct slice_list classes = TEXTS(NATIVE, APPLICATION);
    if (!options->expect_delivery) {
        EACH (name, classes)
            if (slice_set_has(expected->dex, *name))
                return refuse(error, format("APK without delivery.json has {} (violates P9)", *name));
        if (runs)
            return refuse(error, format("APK without delivery.json has {} (violates P9)", APPLICATION));
        return true;
    }
    if (!runs)
        return refuse(error, format("AndroidManifest.xml must name {} for signed updates", APPLICATION));
    EACH (name, classes)
        if (!slice_set_has(expected->dex, *name))
            return refuse(error, format("signed updates need DEX class {}", *name));
    const struct slice *symbols = slice_slice_map_get(expected->exports, APK_DELIVERY_LIB);
    if (!apk_find(expected->apk, APK_DELIVERY_LIB) || !symbols)
        return refuse(error, format("signed updates need {}; rebuild the APK", APK_DELIVERY_LIB));
    struct slice_list methods = TEXTS(TEXT("activate"), TEXT("blob"), TEXT("boot"), TEXT("crashed"),
                                      TEXT("files"), TEXT("healthy"), TEXT("open"), TEXT("refuse"),
                                      TEXT("shown"), TEXT("stage"), TEXT("status"));
    TRY(apk_check_host_exports(APK_DELIVERY_LIB, TEXT("DeliveryNative"), methods, *symbols, error));
    struct slice raw, assets, why;
    TRY(required(expected->apk, APK_DELIVERY_BOOTSTRAP, &raw, error));
    TRY(required(expected->apk, APK_DELIVERY_EMBEDDED, &assets, error));
    struct apk_delivery bootstrap;
    if (!decode(raw, assets, &bootstrap, &why)) {
        struct slice issue;
        if (!apk_delivery_parse(raw, &bootstrap, &issue))
            return refuse(error, format("{}: {}", APK_DELIVERY_BOOTSTRAP, issue));
        return refuse(error, format("{}: {}", APK_DELIVERY_EMBEDDED, why));
    }
    if (!expected->allow_cleartext && !slice_starts(bootstrap.origin, TEXT("https:")))
        return refuse(error, format("release hybrid APK takes updates from {}; use https", bootstrap.origin));
    struct delivery_blob_map files = {};
    TRY(contents(expected->apk, &files, error));
    TRY(check_assets(&bootstrap, files, error));
    return !options->app_dir.length || check_source(options->app_dir, &bootstrap, error);
}
