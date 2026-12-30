// grants/src/policy.rs
#include "grants.h"

// Defined in policy-2.c; no header declares them yet.
const struct grant_set *policy_empty_grant_set(void);
bool policy_allow_importers_contains(struct slice_package_grant_config_map packages, struct slice pkg_id,
                                     struct slice importer);
struct u8_x32 policy_compute_compile_policy_digest(const struct app_grant_policy *policy,
                                                   const struct module_graph_input *graph,
                                                   struct slice_slice_set_map allowed_imports,
                                                   struct slice_set privileged_packages);
struct u8_x32 policy_compute_resolved_policy_digest(const struct app_grant_policy *policy,
                                                    const struct u8_x32 *compile_digest,
                                                    struct slice_slice_map covered_package_hashes,
                                                    struct slice_slice_pair_set privileged_edges);

static const struct grant_set *resolved_policy_grants_for_principal(const struct resolved_policy *self,
                                                                    struct slice principal);

// policy.rs:41-55
bool carrier_budget_spec_validate_for(const struct carrier_budget_spec *self, struct slice family,
                                      struct slice *error) {
    if (slice_in(family, "net.fetch", "native.module"))
        return true;
    if (slice_in(family, "fs.read", "env.read")
        && (self->max_request_bytes.some || self->max_bytes_out.some)) {
        *error = format("{} has no outbound body to meter", family);
        return false;
    }
    if (slice_is(family, "fs.write") && self->max_response_bytes.some) {
        *error = TEXT("fs.write has no response body to meter");
        return false;
    }
    if (slice_in(family, "fs.read", "fs.write", "env.read"))
        return true;
    *error = format("no budgeted carrier for {}", family);
    return false;
}

// A cap `val` is within `ceil` when `ceil` has no cap, or `val` has one that is no larger.
static bool within_u64(struct u64_option val, struct u64_option ceil) {
    if (!ceil.some)
        return true;
    return val.some && val.value <= ceil.value;
}

static bool within_u32(struct u32_option val, struct u32_option ceil) {
    if (!ceil.some)
        return true;
    return val.some && val.value <= ceil.value;
}

// policy.rs:58-74
bool carrier_budget_spec_is_within_ceiling(const struct carrier_budget_spec *self,
                                           const struct carrier_budget_spec *ceiling) {
    return within_u64(self->max_calls, ceiling->max_calls)
           && within_u64(self->max_request_bytes, ceiling->max_request_bytes)
           && within_u64(self->max_response_bytes, ceiling->max_response_bytes)
           && within_u64(self->max_bytes_out, ceiling->max_bytes_out)
           && within_u32(self->max_concurrent, ceiling->max_concurrent);
}

static void hash_opt_u64(struct grants_sha256 *h, struct u64_option v) {
    if (!v.some) {
        grants_sha256_update(h, LIST_OF(struct u8_list, 0));
    } else {
        grants_sha256_update(h, LIST_OF(struct u8_list, 1));
        grants_sha256_update_u64(h, v.value);
    }
}

// policy.rs:76-89
void carrier_budget_spec_hash_into(const struct carrier_budget_spec *self, struct grants_sha256 *h) {
    hash_opt_u64(h, self->max_calls);
    hash_opt_u64(h, self->max_request_bytes);
    hash_opt_u64(h, self->max_response_bytes);
    hash_opt_u64(h, self->max_bytes_out);
    hash_opt_u64(h,
                 (struct u64_option){.some = self->max_concurrent.some, .value = self->max_concurrent.value});
}

// policy.rs:125-134
struct app_grant_policy app_grant_policy_empty(void) {
    return (struct app_grant_policy){
        .version = 1,
        .app = grant_set_none(),
    };
}

// policy.rs:148-321
bool app_grant_policy_resolve(const struct app_grant_policy *self, const struct module_graph_input *graph,
                              struct resolved_policy *out, struct slice_list *error) {
    struct slice_list errors = {};

    EACH (e, self->limits) {
        struct slice problem;
        if (!carrier_budget_spec_validate_for(&e->value, e->key, &problem))
            PUSH(&errors, problem);
    }
    EACH (pkg, self->packages) {
        EACH (e, pkg->value.limits) {
            struct slice problem;
            if (!carrier_budget_spec_validate_for(&e->value, e->key, &problem))
                PUSH(&errors, problem);
        }
    }

    // 1. Every declared package must exist in the resolved lockfile graph.
    EACH (pkg, self->packages) {
        if (!slice_slice_map_has(graph->packages, pkg->key))
            PUSH(&errors,
                 format("grants.json declares package `{}` which is absent from the module graph", pkg->key));
    }

    // 2. Ceiling check: every package grant and carrier limit must stay within `app`.
    EACH (pkg, self->packages) {
        if (!grant_set_subsumes(&self->app, &pkg->value.grants))
            PUSH(&errors, format("package `{}` grants exceed `app` authority ceiling", pkg->key));
        EACH (lim, self->limits) {
            const struct carrier_budget_spec *pkg_limit =
                slice_carrier_budget_spec_map_get(pkg->value.limits, lim->key);
            if (pkg_limit && !carrier_budget_spec_is_within_ceiling(pkg_limit, &lim->value))
                PUSH(&errors,
                     format("package `{}` limits.{} exceed `app` limits ceiling", pkg->key, lim->key));
        }
    }

    // 3. Inductive privileged-package closure (Ibex design record 0013.000 §3.2):
    //    Seed = every package with non-empty `grants`.
    //    Step = every non-"app" package listed in `allowImporters` of a privileged package.
    struct slice_list queue = {};
    EACH (pkg, self->packages) {
        if (!grant_set_is_empty(&pkg->value.grants))
            PUSH(&queue, pkg->key);
    }
    struct slice_set privileged_packages = {};
    EACH (pkg, queue)
        slice_set_add(&privileged_packages, *pkg);
    struct slice *front;
    while ((front = POP_FRONT(&queue))) {
        struct slice priv_pkg = *front;
        const struct package_grant_config *cfg = slice_package_grant_config_map_get(self->packages, priv_pkg);
        if (!cfg)
            continue;
        EACH (importer, cfg->allow_importers) {
            if (slice_equal(*importer, APP_PRINCIPAL))
                continue;
            if (!slice_slice_map_has(graph->packages, *importer)) {
                PUSH(&errors,
                     format("allowImporters on `{}` names unknown package `{}`", priv_pkg, *importer));
                continue;
            }
            if (slice_set_add(&privileged_packages, *importer))
                PUSH(&queue, *importer);
        }
    }

    // 4. Validate every graph import edge and derive `allowed_imports` + `privileged_edges`.
    struct slice_slice_set_map allowed_imports = {};
    struct slice_slice_pair_set privileged_edges = {};
    EACH (edge, graph->edges) {
        struct slice importer = edge->key;
        if (!slice_equal(importer, APP_PRINCIPAL) && !slice_slice_map_has(graph->packages, importer))
            PUSH(&errors, format("module graph edge importer `{}` is missing from graph.packages", importer));
        struct slice_set importer_allowed = {};
        EACH (target, edge->value) {
            if (!slice_equal(*target, APP_PRINCIPAL) && !slice_slice_map_has(graph->packages, *target)) {
                PUSH(&errors,
                     format("module graph edge target `{}` is missing from graph.packages", *target));
                continue;
            }
            if (slice_set_has(privileged_packages, *target)) {
                if (!policy_allow_importers_contains(self->packages, *target, importer)) {
                    PUSH(&errors, format("unauthorized import edge `{}` -> privileged package `{}` "
                                         "(not listed in allowImporters)",
                                         importer, *target));
                } else {
                    slice_slice_pair_set_add(&privileged_edges, (struct slice_slice_pair){importer, *target});
                    slice_set_add(&importer_allowed, *target);
                }
            } else {
                // Unprivileged target: auto-derived from lockfile graph.
                slice_set_add(&importer_allowed, *target);
            }
        }
        if (importer_allowed.count)
            slice_slice_set_map_put(&allowed_imports, importer, importer_allowed);
    }

    // 5. Collect integrity hashes for:
    //    - every privileged package
    //    - every non-"app" allowed importer appearing in privileged_edges
    //    - transitive dependency closure of every granted package
    struct slice_set covered_pkgs = {};
    EACH (pkg, privileged_packages)
        slice_set_add(&covered_pkgs, *pkg);
    EACH (edge, privileged_edges) {
        if (!slice_equal(edge->first, APP_PRINCIPAL))
            slice_set_add(&covered_pkgs, edge->first);
    }
    struct slice_list dep_queue = {};
    EACH (pkg, self->packages) {
        if (!grant_set_is_empty(&pkg->value.grants))
            PUSH(&dep_queue, pkg->key);
    }
    struct slice_set visited_deps = {};
    EACH (dep, dep_queue)
        slice_set_add(&visited_deps, *dep);
    while ((front = POP_FRONT(&dep_queue))) {
        struct slice pkg = *front;
        struct slice_set *deps = slice_slice_set_map_get(graph->edges, pkg);
        if (!deps)
            continue;
        EACH (dep, *deps) {
            if (!slice_equal(*dep, APP_PRINCIPAL) && slice_set_add(&visited_deps, *dep)) {
                slice_set_add(&covered_pkgs, *dep);
                PUSH(&dep_queue, *dep);
            }
        }
    }

    struct slice_slice_map covered_package_hashes = {};
    EACH (pkg, covered_pkgs) {
        const struct slice *hash = slice_slice_map_get(graph->packages, *pkg);
        if (hash && hash->length)
            slice_slice_map_put(&covered_package_hashes, *pkg, *hash);
        else
            PUSH(&errors, format("missing non-empty content integrity hash for covered package `{}`", *pkg));
    }

    if (errors.count) {
        *error = errors;
        return false;
    }

    struct u8_x32 compile_policy_digest =
        policy_compute_compile_policy_digest(self, graph, allowed_imports, privileged_packages);
    struct u8_x32 resolved_policy_digest = policy_compute_resolved_policy_digest(
        self, &compile_policy_digest, covered_package_hashes, privileged_edges);

    *out = (struct resolved_policy){
        .policy = app_grant_policy_clone(self),
        .privileged_packages = privileged_packages,
        .privileged_edges = privileged_edges,
        .allowed_imports = allowed_imports,
        .covered_package_hashes = covered_package_hashes,
        .compile_policy_digest = compile_policy_digest,
        .resolved_policy_digest = resolved_policy_digest,
    };
    return true;
}

// policy.rs:346-348
const struct app_grant_policy *resolved_policy_policy(const struct resolved_policy *self) {
    return &self->policy;
}

// policy.rs:355-363
// Static `GrantSet` for `principal` (`"app"` gets `policy.app`; unknown packages get empty `{}`).
static const struct grant_set *resolved_policy_grants_for_principal(const struct resolved_policy *self,
                                                                    struct slice principal) {
    if (slice_equal(principal, APP_PRINCIPAL))
        return &self->policy.app;
    const struct package_grant_config *cfg =
        slice_package_grant_config_map_get(self->policy.packages, principal);
    if (cfg)
        return &cfg->grants;
    return policy_empty_grant_set();
}

static bool grant_set_has_family(const struct grant_set *set, const char *family) {
    EACH (g, set->grants) {
        if (slice_is(grant_family_name(g), family))
            return true;
    }
    return false;
}

static bool grant_set_has_kind(const struct grant_set *set, enum grant_kind kind) {
    EACH (g, set->grants) {
        if (g->kind == kind)
            return true;
    }
    return false;
}

// policy.rs:368-399
bool resolved_policy_allows_capability_binding(const struct resolved_policy *self, struct slice principal,
                                               struct slice cap_spec) {
    const struct grant_set *grants = resolved_policy_grants_for_principal(self, principal);
    if (slice_is(cap_spec, "exact:http"))
        return grant_set_has_family(grants, "net.fetch");
    if (slice_is(cap_spec, "exact:ws"))
        return grant_set_has_family(grants, "net.websocket");
    if (slice_is(cap_spec, "exact:fs")) {
        EACH (g, grants->grants) {
            if (g->kind == GRANT_FS_READ || g->kind == GRANT_FS_WRITE)
                return true;
        }
        return false;
    }
    if (slice_is(cap_spec, "exact:sqlite"))
        return grant_set_has_kind(grants, GRANT_SQLITE_OPEN);
    if (slice_is(cap_spec, "exact:kv"))
        return grant_set_has_kind(grants, GRANT_STORAGE_KV);
    if (slice_is(cap_spec, "exact:secrets"))
        return grant_set_has_kind(grants, GRANT_SECRET_KEEP);
    if (slice_is(cap_spec, "exact:env"))
        return grant_set_has_kind(grants, GRANT_ENV_READ);
    struct slice module_name;
    if (slice_strip_prefix(cap_spec, TEXT("exact:mod/"), &module_name)) {
        EACH (g, grants->grants) {
            if (g->kind == GRANT_NATIVE_MODULE && slice_equal(g->native_module.module, module_name))
                return true;
        }
        return false;
    }
    return false;
}
