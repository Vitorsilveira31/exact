// delivery/src/store.rs (LLP 1172.014)
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "store-internal.h"

struct delivery_trust_checkpoint store_trust_checkpoint(const struct delivery_store *s,
                                                        const struct trust_state *t, struct slice body) {
    return (struct delivery_trust_checkpoint){s->owner, trust_sha256_bytes(body), t->root_version,
                                              t->targets_seq_floor, t->time_floor};
}

static bool write_trust(const struct delivery_store *s, const struct trust_state *trust,
                        struct slice *error) {
    struct slice body = delivery_serialize_trust(trust);
    struct delivery_trust_checkpoint header = store_trust_checkpoint(s, trust, body);
    return delivery_write_trust(path_join(s->root, TEXT("trust.json")), &header, body, error);
}

static bool stored_trust(const struct delivery_store *s, struct trust_state *t, bool *found,
                         struct slice *error) {
    struct delivery_trust_checkpoint header;
    TRY(delivery_read_trust(path_join(s->root, TEXT("trust.json")), &header, t, found, error));
    if (!*found)
        return true;
    if (!slice_equal(t->domain, s->bootstrap.domain) || !slice_equal(t->channel, s->bootstrap.channel))
        return store_fail(error, STORE_OWNER);
    struct delivery_trust_checkpoint expected = store_trust_checkpoint(s, t, delivery_serialize_trust(t));
    if (!delivery_digest_equal(header.owner, expected.owner)
        || !delivery_digest_equal(header.digest, expected.digest)
        || header.root_version != expected.root_version || header.targets_floor != expected.targets_floor
        || header.time_floor != expected.time_floor)
        return store_fail(error, STORE_TRUST);
    return true;
}

static bool upgrade_trust(const struct delivery_store *s, const struct delivery_boot_record *boot,
                          struct trust_state *t, struct slice *error) {
    const struct trust_state *base = &s->bootstrap;
    if (t->root_version < boot->root_floor && base->root_version < boot->root_floor)
        return store_fail(error, STORE_TRUST);
    bool upgrade_root = t->root_version < base->root_version;
    if (upgrade_root) {
        struct trust_root_metadata root;
        struct slice reason = {};
        if (!trust_parse_root(base->root_bytes, nullptr, &root, &reason))
            return store_trust_error(error, reason);
        if (!slice_equal(root.domain, t->domain) || !slice_equal(root.channel, t->channel))
            return store_fail(error, STORE_OWNER);
        if (root.version != base->root_version)
            return store_trust_error(
                error, format("VersionJump {{ expected: {}, got: {} }}", base->root_version, root.version));
        if (t->timestamp_floor_keys.some) {
            struct slice_set keys = {};
            EACH (key, t->timestamp_floor_keys.value)
                slice_set_add(&keys, *key);
            EACH (key, root.timestamp.keys)
                slice_set_add(&keys, key->key_id);
            if (keys.count > 4 * TRUST_MAX_ROLE_KEYS)
                t->timestamp_floor_keys = (struct slice_list_option){};
            else
                t->timestamp_floor_keys.value = (struct slice_list){keys.at, keys.count, keys.room};
        }
        t->root_version = base->root_version;
        t->root_bytes = base->root_bytes;
    }
    // A binary that starts embedded can retire every target through its floor.
    uint64_t floor = base->targets_seq_floor;
    bool upgrade_targets = floor && delivery_starts_embedded(&s->envelope) && t->targets_seq_floor <= floor
                           && (t->targets_seq_floor != floor
                               || !delivery_digest_equal(t->targets_sha256, (struct delivery_digest){}));
    if (upgrade_targets) {
        t->targets_seq_floor = floor;
        t->targets_sha256 = (struct delivery_digest){};
    }
    uint64_t time_floor =
        base->time_floor > boot->bootstrap_time_floor ? base->time_floor : boot->bootstrap_time_floor;
    if (upgrade_root || upgrade_targets || t->time_floor < time_floor) {
        if (time_floor > t->time_floor)
            t->time_floor = time_floor;
        TRY(write_trust(s, t, error));
    }
    return true;
}

bool store_read_trust(const struct delivery_store *s, const struct delivery_boot_record *boot,
                      struct trust_state *trust, struct slice *error) {
    bool found;
    TRY(stored_trust(s, trust, &found, error));
    if (!found)
        return store_fail(error, STORE_MISSING_TRUST);
    if (trust->targets_seq_floor < delivery_targets_floor(boot))
        return store_fail(error, STORE_TRUST);
    return upgrade_trust(s, boot, trust, error);
}

bool store_accept_trust(const struct delivery_store *s, struct delivery_boot_record *boot,
                        const struct trust_state *before, const struct trust_state *next,
                        struct slice *error) {
    if (!trust_state_equal(before, next))
        TRY(write_trust(s, next, error));
    if (boot->root_floor < next->root_version || boot->targets_floor < next->targets_seq_floor) {
        if (boot->root_floor < next->root_version)
            boot->root_floor = next->root_version;
        if (boot->targets_floor < next->targets_seq_floor)
            boot->targets_floor = next->targets_seq_floor;
        TRY(delivery_write_boot(s->root, boot, error));
    }
    return true;
}

static struct delivery_boot_record embedded_boot(const struct delivery_store *s) {
    return (struct delivery_boot_record){.owner = s->owner,
                                         .binary = s->binary,
                                         .root_floor = s->bootstrap.root_version,
                                         .targets_floor = s->bootstrap.targets_seq_floor,
                                         .bootstrap_time_floor = s->bootstrap.time_floor};
}

static bool check_embedded_path(const struct delivery_store *s, struct slice *error) {
    struct path_component_list root = path_components(s->root),
                               bundle = path_components(s->embedded_directory);
    if (bundle.count < root.count)
        return true;
    struct slice path = s->embedded_directory;
    if (bundle.count > root.count) {
        struct slice name = slice_ascii_lower(bundle.at[root.count].text);
        if (!slice_in(name, "releases", "blobs", "tmp", "initialized", "record.json", "stage.json", "crash",
                      "lock", "trust.json")
            && !slice_starts(name, TEXT(".tmp")) && !slice_starts(name, TEXT("launch-"))
            && !slice_starts(name, TEXT("quarantine-")))
            return true;
        bundle.count = root.count;
        path = path_of(bundle);
    }
    struct file_information a, b;
    struct file_error e;
    if (!file_status(path, &a, &e) || !file_status(s->root, &b, &e))
        return store_fail(error, e.text);
    return a.device != b.device || a.node != b.node
           || store_fail(
               error,
               TEXT("embedded bundle overlaps a reserved delivery store path; move it outside the store"));
}

static bool can_bootstrap(const struct delivery_store *s, bool *out, struct slice *error) {
    struct directory_entry_list entries;
    struct file_error e;
    if (!directory_entries(s->root, &entries, &e))
        return store_fail(error, e.text);
    *out = false;
    EACH (entry, entries) {
        if (slice_in(entry->name, "lock", "trust.json") || slice_starts(entry->name, TEXT(".tmp")))
            continue;
        if (entry->kind != FILE_DIRECTORY)
            return true;
        struct slice path;
        if (!path_canonical(entry->path, &path, &e))
            return store_fail(error, e.text);
        if (!slice_equal(path, s->embedded_directory))
            return true;
    }
    *out = true;
    return true;
}

bool store_commit_initialization(const struct delivery_store *s, struct slice *error) {
    struct slice path = path_join(s->root, TEXT("initialized"));
    struct file_information info;
    struct file_error e;
    if (file_link_status(path, &info, &e))
        return true;
    if (e.kind != FILE_NOT_FOUND)
        return store_fail(error, e.text);
    return delivery_write_bytes(path, TEXT(""), error);
}

static bool initialize(const struct delivery_store *s, struct delivery_boot_record *boot,
                       struct slice *error) {
    bool found;
    TRY(delivery_read_boot(s->root, s->owner, boot, &found, error));
    struct trust_state trust;
    if (found) {
        bool rise = boot->root_floor < s->bootstrap.root_version;
        if (rise || boot->bootstrap_time_floor < s->bootstrap.time_floor) {
            if (rise) {
                TRY(stored_trust(s, &trust, &found, error));
                if (found)
                    TRY(upgrade_trust(s, boot, &trust, error));
                boot->root_floor = found ? trust.root_version : s->bootstrap.root_version;
            }
            if (boot->bootstrap_time_floor < s->bootstrap.time_floor)
                boot->bootstrap_time_floor = s->bootstrap.time_floor;
            TRY(delivery_write_boot(s->root, boot, error));
        }
        return true;
    }
    *boot = embedded_boot(s);
    bool fresh;
    TRY(can_bootstrap(s, &fresh, error));
    if (!fresh)
        return true;
    TRY(stored_trust(s, &trust, &found, error));
    if (found && !trust_state_equal(&trust, &s->bootstrap))
        return true;
    if (!found)
        TRY(write_trust(s, &s->bootstrap, error));
    TRY(delivery_write_boot(s->root, boot, error));
    return store_commit_initialization(s, error);
}

bool delivery_store_open_locked(struct slice root, struct delivery_envelope envelope,
                                struct delivery_embedded embedded, struct trust_state bootstrap,
                                struct delivery_store *out, int *lock, struct delivery_boot_record *boot,
                                struct slice *error) {
    *lock = -1;
    if (!delivery_schema_reads(embedded.schema, envelope.min_schema_version)
        || !delivery_schema_reads(embedded.schema, embedded.schema.writes)
        || embedded.schema.writes < envelope.min_schema_version)
        return store_fail(error,
                          STORE_SCHEMA("embedded receipt must cover the binary schema and its writes"));
    if (!root.length || !embedded.directory.length || memchr(root.at, 0, root.length)
        || memchr(embedded.directory.at, 0, embedded.directory.length))
        return store_fail(error, TEXT("Invalid delivery directory"));
    struct slice owner = json_print(JSON_LIST(json_text(bootstrap.domain), json_text(bootstrap.channel)));
    struct slice binary = format("[{},{}]", delivery_serialize_envelope(&envelope), bootstrap.root_version);
    struct delivery_store s = {.owner = trust_sha256_bytes(owner),
                               .binary = trust_sha256_bytes(binary),
                               .envelope = envelope,
                               .embedded = embedded.schema,
                               .embedded_assets = embedded.assets,
                               .bootstrap = bootstrap};
    struct file_error e;
    if (!directory_make_all(root, &e) || !path_canonical(root, &s.root, &e)
        || !path_canonical(embedded.directory, &s.embedded_directory, &e))
        return store_fail(error, e.text);
    TRY(check_embedded_path(&s, error));
    STORE_LOCK lease = -1;
    TRY(delivery_transaction(s.root, &lease, error));
    TRY(initialize(&s, boot, error));
    *out = s;
    *lock = store_take(&lease);
    return true;
}

bool delivery_store_open(struct slice root, struct delivery_envelope envelope,
                         struct delivery_embedded embedded, struct trust_state bootstrap,
                         struct delivery_store *out, struct slice *error) {
    STORE_LOCK lock = -1;
    struct delivery_boot_record boot;
    return delivery_store_open_locked(root, envelope, embedded, bootstrap, out, &lock, &boot, error);
}
bool delivery_store_open_and_begin_launch(struct slice root, struct delivery_envelope envelope,
                                          struct delivery_embedded embedded, struct trust_state bootstrap,
                                          uint32_t version, struct delivery_prior prior,
                                          struct delivery_store *out, struct delivery_launch *launch,
                                          struct slice *error) {
    int lock;
    struct delivery_boot_record boot;
    TRY(delivery_store_open_locked(root, envelope, embedded, bootstrap, out, &lock, &boot, error));
    return delivery_begin_launch_locked(out, lock, boot, version, prior, launch, error);
}
bool delivery_store_transaction(const struct delivery_store *s, int *lock, struct slice *error) {
    return delivery_transaction(s->root, lock, error);
}
bool store_boot_record(const struct delivery_store *s, struct delivery_boot_record *boot,
                       struct slice *error) {
    bool found;
    TRY(delivery_read_boot(s->root, s->owner, boot, &found, error));
    return found || store_fail(error, STORE_RECORD);
}
bool delivery_store_write_boot(const struct delivery_store *s, const struct delivery_boot_record *boot,
                               struct slice *error) {
    return delivery_write_boot(s->root, boot, error);
}
bool delivery_store_lock_open_boot(const struct delivery_store *s, int *lock,
                                   struct delivery_boot_record *boot, struct slice *error) {
    *lock = -1;
    STORE_LOCK lease = -1;
    TRY(delivery_transaction(s->root, &lease, error));
    bool found;
    TRY(delivery_read_boot(s->root, s->owner, boot, &found, error));
    if (!found)
        *boot = embedded_boot(s);
    *lock = store_take(&lease);
    return true;
}
static bool release_receipt(const struct delivery_store *s, struct delivery_release r,
                            struct delivery_manifest *out, struct slice *error) {
    return store_compatibility_receipt(s, r.id, r.envelope_sha256, r.envelope_bytes, out, error);
}
static bool compatible(const struct delivery_store *s, struct delivery_release release,
                       const struct delivery_manifest *receipt, struct u32_option schema) {
    struct slice ignored = {};
    return (!schema.some || delivery_schema_reads(release.schema, schema.value))
           && delivery_check_needs(receipt, &s->envelope, &ignored);
}
bool delivery_store_check_binary(const struct delivery_store *s, int *lock, struct delivery_boot_record *boot,
                                 struct u32_option schema, struct delivery_binary *binary,
                                 struct slice *error) {
    STORE_LOCK lease = store_take(lock);
    *binary = (struct delivery_binary){.kind = DELIVERY_CURRENT, .recovery_pin = -1};
    if (delivery_digest_equal(boot->binary, s->binary)) {
        *lock = store_take(&lease);
        return true;
    }
    bool selected = boot->active_some || boot->healthy_some;
    binary->kind = DELIVERY_CHANGED;
    struct slice unreadable = STORE_SCHEMA("embedded bundle cannot read on-disk state");
    if (!selected || delivery_starts_embedded(&s->envelope)) {
        boot->binary = s->binary;
        if (selected) {
            if (schema.some && !delivery_schema_reads(s->embedded, schema.value))
                return store_fail(error, unreadable);
            boot->active_some = false;
            boot->healthy_some = false;
            boot->stable = false;
            TRY(delivery_boot_next_activation(boot, error));
        }
        *lock = store_take(&lease);
        return true;
    }
    store_unlock(&lease);
    struct delivery_boot_record before = *boot, current;
    struct delivery_manifest receipt;
    if (boot->active_some)
        TRY(release_receipt(s, boot->active, &receipt, error));
    bool older = boot->active_some && receipt.runtime_abi > s->envelope.runtime_abi;
    STORE_LOCK pin = -1;
    if (!older) {
        struct slice ignored = {};
        if (boot->healthy_some) {
            struct delivery_manifest healthy;
            boot->healthy_some = release_receipt(s, boot->healthy, &healthy, &ignored)
                                 && compatible(s, boot->healthy, &healthy, schema);
        }
        if (boot->active_some && !compatible(s, boot->active, &receipt, schema)) {
            boot->active_some =
                boot->healthy_some && delivery_store_verify_recovery(s, boot->healthy, &pin, &ignored);
            if (boot->active_some)
                boot->active = boot->healthy;
            else if (schema.some && !delivery_schema_reads(s->embedded, schema.value))
                return store_fail(error, unreadable);
            boot->healthy_some = false;
            boot->stable = boot->active_some;
            TRY(delivery_boot_next_activation(boot, error));
        }
    }
    TRY(delivery_transaction(s->root, &lease, error));
    TRY(store_boot_record(s, &current, error));
    if (!delivery_boot_equal(&current, &before))
        return store_fail(error, STORE_STALE);
    if (older)
        binary->kind = DELIVERY_EMBEDDED_ONLY;
    else
        boot->binary = s->binary;
    binary->recovery_pin = store_take(&pin);
    *lock = store_take(&lease);
    return true;
}

bool delivery_store_lock_selection(const struct delivery_store *s, int *lock,
                                   struct delivery_boot_record *boot, struct u32_option schema,
                                   struct delivery_binary *binary, struct slice *error) {
    *binary = (struct delivery_binary){.recovery_pin = -1};
    TRY(delivery_store_lock_open_boot(s, lock, boot, error));
    return delivery_store_check_binary(s, lock, boot, schema, binary, error);
}
bool delivery_store_lock_boot(const struct delivery_store *s, int *lock, struct delivery_boot_record *boot,
                              struct u32_option schema, struct delivery_binary *binary, struct slice *error) {
    *binary = (struct delivery_binary){.recovery_pin = -1};
    *lock = -1;
    STORE_LOCK lease = -1;
    TRY(delivery_transaction(s->root, &lease, error));
    TRY(store_boot_record(s, boot, error));
    TRY(delivery_store_check_binary(s, &lease, boot, schema, binary, error));
    if (binary->kind == DELIVERY_EMBEDDED_ONLY)
        return store_fail(error, STORE_STALE);
    *lock = store_take(&lease);
    return true;
}
struct delivery_active delivery_store_launch_selection(const struct delivery_boot_record *boot,
                                                       const struct delivery_binary *binary) {
    return binary->kind == DELIVERY_EMBEDDED_ONLY ? (struct delivery_active){} : delivery_selection(boot);
}
bool delivery_store_selection(const struct delivery_store *s, struct delivery_selection *out,
                              struct slice *error) {
    STORE_LOCK lease = -1;
    STORE_BINARY binary = {.recovery_pin = -1};
    struct delivery_boot_record boot;
    TRY(delivery_store_lock_selection(s, &lease, &boot, (struct u32_option){}, &binary, error));
    *out = (struct delivery_selection){delivery_store_launch_selection(&boot, &binary), boot.activation};
    return true;
}
bool delivery_store_select_launch(const struct delivery_store *s, struct delivery_active *out,
                                  struct slice *error) {
    struct delivery_selection selection;
    TRY(delivery_store_selection(s, &selection, error));
    *out = selection.release;
    return true;
}
struct slice delivery_store_quarantine_path(const struct delivery_store *s, uint64_t entry) {
    return path_join(s->root, format("quarantine-{}.json", entry));
}
#endif
