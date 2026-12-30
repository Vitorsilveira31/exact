// grants/src/policy.rs
#include "grants.h"

static const struct carrier_budget_spec *resolved_policy_package_budget(const struct resolved_policy *self,
                                                                        struct slice principal,
                                                                        struct slice family);
static const struct carrier_budget_spec *resolved_policy_app_budget(const struct resolved_policy *self,
                                                                    struct slice family);
static void policy_hash_grant_set(struct grants_sha256 *h, const struct grant_set *set);
static void policy_hash_limits_map(struct grants_sha256 *h, struct slice_carrier_budget_spec_map limits);
// Defined in policy.c; no header declares it yet.
void carrier_budget_spec_hash_into(const struct carrier_budget_spec *self, struct grants_sha256 *h);
void policy_write_canonical_grant_label(struct builder *out, const struct grant *grant);

// policy.rs:402-410
// Optional package-level carrier budget for `(principal, family)`.
static const struct carrier_budget_spec *resolved_policy_package_budget(const struct resolved_policy *self,
                                                                        struct slice principal,
                                                                        struct slice family) {
    if (slice_equal(principal, APP_PRINCIPAL))
        return nullptr;
    const struct package_grant_config *cfg =
        slice_package_grant_config_map_get(self->policy.packages, principal);
    if (!cfg)
        return nullptr;
    return slice_carrier_budget_spec_map_get(cfg->limits, family);
}

// policy.rs:413-415
// Optional app-level carrier budget for `family`.
static const struct carrier_budget_spec *resolved_policy_app_budget(const struct resolved_policy *self,
                                                                    struct slice family) {
    return slice_carrier_budget_spec_map_get(self->policy.limits, family);
}

// policy.rs:418-421
const struct grant_set *policy_empty_grant_set(void) {
    static thread_local const struct grant_set *empty;
    if (!empty) {
        clear_at_end(&empty, sizeof empty);
        empty = BOX(grant_set_none());
    }
    return empty;
}

// policy.rs:512-534
bool approved_deploy_record_verify_module_load(const struct approved_deploy_record *self,
                                               struct u8_list ibc_bytes, const struct resolved_policy *policy,
                                               struct slice *error) {
    struct u8_x32 actual_ibc = grants_sha256_sha256(ibc_bytes);
    if (!u8_x32_equal(&actual_ibc, &self->ibc_sha256)) {
        *error = TEXT("Gate 1 refusal: .ibc digest does not match approved deploy record");
        return false;
    }
    if (!u8_x32_equal(&policy->compile_policy_digest, &self->compile_policy_digest)) {
        *error = TEXT("Gate 1 refusal: compile_policy_digest mismatch (policy change requires rebuild)");
        return false;
    }
    if (!u8_x32_equal(&policy->resolved_policy_digest, &self->resolved_policy_digest)) {
        *error = TEXT("Gate 1 refusal: resolved_policy_digest does not match approved deploy record");
        return false;
    }
    return true;
}

// policy.rs:912-921
bool policy_allow_importers_contains(struct slice_package_grant_config_map packages, struct slice pkg_id,
                                     struct slice importer) {
    const struct package_grant_config *cfg = slice_package_grant_config_map_get(packages, pkg_id);
    if (!cfg)
        return slice_equal(importer, APP_PRINCIPAL);
    return slice_set_has(cfg->allow_importers, importer);
}

// policy.rs:923-981
struct u8_x32 policy_compute_compile_policy_digest(const struct app_grant_policy *policy,
                                                   const struct module_graph_input *graph,
                                                   struct slice_slice_set_map allowed_imports,
                                                   struct slice_set privileged_packages) {
    struct grants_sha256 h = grants_sha256_new();
    grants_sha256_update_str(&h, TEXT("exact-grants:compile-policy:v1"));
    grants_sha256_update_u64(&h, policy->version);

    // App capability specifiers (not individual origins/methods/budgets)
    struct slice_set app_specs = grant_set_capability_specifiers(&policy->app);
    grants_sha256_update_u64(&h, app_specs.count);
    EACH (spec, app_specs)
        grants_sha256_update_str(&h, *spec);

    // Per-package compile-relevant configuration: allowImporters, injectGlobals, capability families
    grants_sha256_update_u64(&h, policy->packages.count);
    EACH (entry, policy->packages) {
        grants_sha256_update_str(&h, entry->key);
        const struct package_grant_config *cfg = &entry->value;
        grants_sha256_update_u64(&h, cfg->inject_globals.count);
        EACH (global, cfg->inject_globals)
            grants_sha256_update_str(&h, *global);
        grants_sha256_update_u64(&h, cfg->allow_importers.count);
        EACH (importer, cfg->allow_importers)
            grants_sha256_update_str(&h, *importer);
        struct slice_set specs = grant_set_capability_specifiers(&cfg->grants);
        grants_sha256_update_u64(&h, specs.count);
        EACH (spec, specs)
            grants_sha256_update_str(&h, *spec);
    }

    // Privileged package set and full module import graph edges / allowed_imports
    grants_sha256_update_u64(&h, privileged_packages.count);
    EACH (pkg, privileged_packages)
        grants_sha256_update_str(&h, *pkg);
    grants_sha256_update_u64(&h, graph->edges.count);
    EACH (edge, graph->edges) {
        grants_sha256_update_str(&h, edge->key);
        grants_sha256_update_u64(&h, edge->value.count);
        EACH (target, edge->value)
            grants_sha256_update_str(&h, *target);
    }
    grants_sha256_update_u64(&h, allowed_imports.count);
    EACH (edge, allowed_imports) {
        grants_sha256_update_str(&h, edge->key);
        grants_sha256_update_u64(&h, edge->value.count);
        EACH (target, edge->value)
            grants_sha256_update_str(&h, *target);
    }
    return grants_sha256_finalize(h);
}

// policy.rs:983-1024
struct u8_x32 policy_compute_resolved_policy_digest(const struct app_grant_policy *policy,
                                                    const struct u8_x32 *compile_digest,
                                                    struct slice_slice_map covered_package_hashes,
                                                    struct slice_slice_pair_set privileged_edges) {
    struct grants_sha256 h = grants_sha256_new();
    grants_sha256_update_str(&h, TEXT("exact-grants:resolved-policy:v1"));
    grants_sha256_update(&h, (struct u8_list){(uint8_t *)compile_digest->at, 32, 32});

    policy_hash_grant_set(&h, &policy->app);
    grants_sha256_update_u64(&h, policy->app_secret_presence.count);
    EACH (secret, policy->app_secret_presence) {
        grants_sha256_update_str(&h, secret->key);
        grants_sha256_update_str(&h, presence_line_words(&secret->value));
    }
    grants_sha256_update_u64(&h, policy->runner_entitlements.count);
    EACH (entitlement, policy->runner_entitlements) {
        grants_sha256_update_str(&h, entitlement->cap);
        grants_sha256_update_str(&h, entitlement->target);
    }
    policy_hash_limits_map(&h, policy->limits);

    grants_sha256_update_u64(&h, policy->packages.count);
    EACH (entry, policy->packages) {
        grants_sha256_update_str(&h, entry->key);
        policy_hash_grant_set(&h, &entry->value.grants);
        policy_hash_limits_map(&h, entry->value.limits);
    }

    grants_sha256_update_u64(&h, covered_package_hashes.count);
    EACH (covered, covered_package_hashes) {
        grants_sha256_update_str(&h, covered->key);
        grants_sha256_update_str(&h, covered->value);
    }
    grants_sha256_update_u64(&h, privileged_edges.count);
    EACH (edge, privileged_edges) {
        grants_sha256_update_str(&h, edge->first);
        grants_sha256_update_str(&h, edge->second);
    }
    return grants_sha256_finalize(h);
}

// policy.rs:1026-1037
static void policy_hash_grant_set(struct grants_sha256 *h, const struct grant_set *set) {
    grants_sha256_update_u64(h, set->grants.count);
    if (grant_set_is_empty(set))
        return;
    struct grant_ref_list grants = grant_set_iter(set);
    EACH (grant, grants) {
        struct builder scratch = {};
        policy_write_canonical_grant_label(&scratch, *grant);
        grants_sha256_update_str(h, built(&scratch));
    }
}

// policy.rs:1039-1045
static void policy_hash_limits_map(struct grants_sha256 *h, struct slice_carrier_budget_spec_map limits) {
    grants_sha256_update_u64(h, limits.count);
    EACH (entry, limits) {
        grants_sha256_update_str(h, entry->key);
        carrier_budget_spec_hash_into(&entry->value, h);
    }
}

// policy.rs:1047-1145
void policy_write_canonical_grant_label(struct builder *out, const struct grant *grant) {
    switch (grant->kind) {
    case GRANT_FETCH: {
        const struct grants_origin *o = &grant->fetch;
        put_format(out, "net.fetch origin={}://{}:{}", o->scheme, o->host, o->port);
        break;
    }
    case GRANT_FETCH_SUBDOMAINS: {
        const struct grants_origin *o = &grant->fetch_subdomains;
        put_format(out, "net.fetch subdomains={}://*.{}:{}", o->scheme, o->host, o->port);
        break;
    }
    case GRANT_FETCH_SCHEME:
        put_format(out, "net.fetch scheme={}:", grant->fetch_scheme);
        break;
    case GRANT_FETCH_LOCAL_NETWORK:
        put_format(out, "net.fetch local-network loopback={}", grant->fetch_local_network.loopback);
        break;
    case GRANT_FETCH_METHODS: {
        const struct fetch_target *target = &grant->fetch_methods.target;
        put(out, TEXT("net.fetch "));
        switch (target->kind) {
        case FETCH_TARGET_ORIGIN:
            put_format(out, "origin={}://{}:{}", target->origin.scheme, target->origin.host,
                       target->origin.port);
            break;
        case FETCH_TARGET_SUBDOMAINS:
            put_format(out, "subdomains={}://*.{}:{}", target->subdomains.scheme, target->subdomains.host,
                       target->subdomains.port);
            break;
        case FETCH_TARGET_SCHEME:
            put_format(out, "scheme={}:", target->scheme);
            break;
        case FETCH_TARGET_LOCAL_NETWORK:
            put_format(out, "local-network loopback={}", target->local_network.loopback);
            break;
        }
        put(out, TEXT(" methods=["));
        uint32_t index = 0;
        EACH (method, grant->fetch_methods.methods) {
            if (index > 0)
                put_byte(out, ',');
            put(out, http_method_as_str(*method));
            index++;
        }
        put_byte(out, ']');
        break;
    }
    case GRANT_WEB_SOCKET: {
        const struct grants_origin *o = &grant->web_socket;
        put_format(out, "net.websocket origin={}://{}:{}", o->scheme, o->host, o->port);
        break;
    }
    case GRANT_WEB_SOCKET_SUBDOMAINS: {
        const struct grants_origin *o = &grant->web_socket_subdomains;
        put_format(out, "net.websocket subdomains={}://*.{}:{}", o->scheme, o->host, o->port);
        break;
    }
    case GRANT_WEB_SOCKET_SCHEME:
        put_format(out, "net.websocket scheme={}:", grant->web_socket_scheme);
        break;
    case GRANT_WEB_SOCKET_LOCAL_NETWORK:
        put_format(out, "net.websocket local-network loopback={}", grant->web_socket_local_network.loopback);
        break;
    case GRANT_FS_READ:
        put_format(out, "fs.read {}", path_prefix_text(&grant->fs_read));
        break;
    case GRANT_FS_WRITE:
        put_format(out, "fs.write {}", path_prefix_text(&grant->fs_write));
        break;
    case GRANT_SQLITE_OPEN:
        put_format(out, "sqlite.open {}", path_prefix_text(&grant->sqlite_open));
        break;
    case GRANT_ENV_READ:
        put_format(out, "env.read {}", grant->env_read);
        break;
    case GRANT_SECRET_KEEP:
        put_format(out, "secret.keep {}", grant->secret_keep);
        break;
    case GRANT_STORAGE_KV:
        put_format(out, "storage.kv {}", grant->storage_kv);
        break;
    case GRANT_NATIVE_MODULE: {
        if (!grant->native_module.ops.some) {
            put_format(out, "native.module {} ops=*", grant->native_module.module);
            break;
        }
        put_format(out, "native.module {} ops=[", grant->native_module.module);
        uint32_t index = 0;
        EACH (op, grant->native_module.ops.value) {
            if (index > 0)
                put_byte(out, ',');
            put(out, *op);
            index++;
        }
        put_byte(out, ']');
        break;
    }
    }
}
