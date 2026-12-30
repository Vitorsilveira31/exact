// modules/schema/src/closure.rs for standalone Android and iOS executables.
#include "apk-surface.h"
#include "apk-modules.h"

struct surface_entry {
    struct slice package_id, provider, slice, symbol_kind;
    struct slice_list view_commands;
    struct slice symbol_name, target_schema_digest;
};

// The set compares the list of view commands before the symbol name (LLP 1172.008 E14).
static int entry_order(const void *left, const void *right) {
    const struct surface_entry *a = left, *b = right;
    int order = slice_compare(a->package_id, b->package_id);
    if (!order)
        order = slice_compare(a->provider, b->provider);
    if (!order)
        order = slice_compare(a->slice, b->slice);
    if (!order)
        order = slice_compare(a->symbol_kind, b->symbol_kind);
    if (!order)
        order = slice_list_compare(a->view_commands, b->view_commands);
    if (!order)
        order = slice_compare(a->symbol_name, b->symbol_name);
    return order ? order : slice_compare(a->target_schema_digest, b->target_schema_digest);
}
SET(surface_entries, struct surface_entry, entry_order);

static int closure_grant_order(const void *a, const void *b) {
    return grant_spec_compare(a, b);
}
SET(closure_grants, struct grant_spec, closure_grant_order);

static struct json entry_json(const struct surface_entry *entry) {
    struct json object = json_object();
    apk_field(&object, TEXT("package_id"), json_text(entry->package_id));
    apk_field(&object, TEXT("provider"), json_text(entry->provider));
    apk_field(&object, TEXT("slice"), json_text(entry->slice));
    apk_field(&object, TEXT("symbol_kind"), json_text(entry->symbol_kind));
    if (entry->view_commands.count)
        apk_field(&object, TEXT("view_commands"), json_texts(entry->view_commands));
    apk_field(&object, TEXT("symbol_name"), json_text(entry->symbol_name));
    apk_field(&object, TEXT("target_schema_digest"), json_text(entry->target_schema_digest));
    return object;
}

static struct json surface_json(struct slice app_id, struct surface_entries entries) {
    struct json_list list = {};
    EACH (entry, entries)
        PUSH(&list, entry_json(entry));
    struct json array = json_array(list);
    struct u8_x32 hash = sha256(json_print(array));
    struct json object = json_object();
    apk_field(&object, TEXT("artifact_kind"), json_text(TEXT("main-executable")));
    apk_field(&object, TEXT("artifact_id"), json_text(app_id));
    apk_field(&object, TEXT("entries"), array);
    apk_field(&object, TEXT("surface_digest"), json_text(hex_text(hash.at, sizeof hash.at)));
    return object;
}

static struct json grants_json(struct closure_grants grants, bool *process_run) {
    struct json_list list = {};
    *process_run = false;
    EACH (grant, grants) {
        struct json object = json_object();
        switch (grant->kind) {
        case GRANT_SPEC_CAPABILITY:
            apk_field(&object, TEXT("kind"), json_text(TEXT("capability")));
            apk_field(&object, TEXT("name"), json_text(grant->capability.name));
            *process_run |= slice_equal(grant->capability.name, PROCESS_RUN);
            break;
        case GRANT_SPEC_PATH_PREFIX:
            apk_field(&object, TEXT("kind"), json_text(TEXT("path-prefix")));
            apk_field(&object, TEXT("capability"), json_text(grant->path_prefix.capability));
            apk_field(&object, TEXT("arg"), json_text(grant->path_prefix.arg));
            break;
        case GRANT_SPEC_URL_ORIGIN:
            apk_field(&object, TEXT("kind"), json_text(TEXT("url-origin")));
            apk_field(&object, TEXT("capability"), json_text(grant->url_origin.capability));
            apk_field(&object, TEXT("arg"), json_text(grant->url_origin.arg));
            break;
        }
        PUSH(&list, object);
    }
    return json_array(list);
}

static bool refuse(struct slice *error, struct slice code, struct slice subject,
                   struct slice message, struct slice fix) {
    *error = format("[module.closure.{}] {}: {} (fix: {})", code, subject, message, fix);
    return false;
}

static bool direct_profile(const struct module_schema *schema, struct slice *error) {
    if (!schema->allowed_profiles.count)
        return true;
    static const struct slice names[] = {
        [DISTRIBUTION_PROFILE_DIRECT] = TEXT("direct"),
        [DISTRIBUTION_PROFILE_APP_STORE] = TEXT("app-store"),
        [DISTRIBUTION_PROFILE_PLAY] = TEXT("play"),
        [DISTRIBUTION_PROFILE_ENTERPRISE] = TEXT("enterprise"),
        [DISTRIBUTION_PROFILE_APP_DROP] = TEXT("app-drop"),
        [DISTRIBUTION_PROFILE_MICROSOFT_STORE] = TEXT("microsoft-store"),
        [DISTRIBUTION_PROFILE_FLATPAK] = TEXT("flatpak"),
    };
    struct slice_list allowed = {};
    EACH (profile, schema->allowed_profiles) {
        if (*profile == DISTRIBUTION_PROFILE_DIRECT)
            return true;
        PUSH(&allowed, names[*profile]);
    }
    return refuse(error, TEXT("profile-refused"), schema->package_id,
                  format("{} is refused under distribution profile direct; allowed: {}",
                         schema->package_id, slice_join(allowed, TEXT(", "))),
                  TEXT("switch distribution profile or remove this package from store-distributed builds"));
}

static bool mobile_support(enum modules_target target, struct slice package, const struct provider_decl *provider,
                            struct slice name, const struct target_support **out, struct slice *error) {
    if (!provider)
        return refuse(error, TEXT("no-provider"), package, TEXT("package declares no provider"),
                      TEXT("add a provider declaration"));
    EACH (support, provider->targets) {
        if (support->target != target)
            continue;
        if (target_support_refusal_for_slice(support, name).some) {
            struct slice reason = support->refusal_reason.some ? support->refusal_reason.value
                                                              : TEXT("unsupported");
            return refuse(error, TEXT("declared-refusal"), format("{}:{}:{}", package, provider->name, name),
                          format("provider {:?} refuses target {}: {}", provider->name, modules_target_as_str(target), reason),
                          TEXT("select a supported provider for this target or guard the call"));
        }
        *out = support;
        return true;
    }
    return refuse(error, TEXT("unhandled-target"), format("{}:{}:{}", package, provider->name, name),
                  format("provider {:?} does not declare target {}", provider->name, modules_target_as_str(target)),
                  TEXT("declare target support in the package schema"));
}

static bool required_keys(struct json config, struct slice package, struct slice provider, struct slice name,
                          struct slice_list keys, struct slice *error) {
    EACH (key, keys) {
        if (slice_equal(package, NOTIFICATIONS) && slice_equal(*key, WEB_VAPID))
            continue;
        struct json value = json_member(&config, *key);
        if (value.kind != JSON_STRING || !slice_trim(value.string).length)
            return refuse(error, TEXT("missing-config"), format("{}:{}:{}", package, provider, *key),
                          format("selected provider {:?} / slice {:?} requires non-empty config key {:?}",
                                 provider, name, *key),
                          format("provide {:?} in app.json for {}", *key, package));
    }
    return true;
}

static bool contributions_allowed(struct slice package, struct bundle_contribution_list contributions,
                                  struct slice *error) {
    EACH (item, contributions) {
        if (item->kind != BUNDLE_CONTRIBUTION_ENTITLEMENT || !item->entitlement.privileged)
            continue;
        struct slice key = item->entitlement.key;
        return refuse(error, TEXT("unacknowledged-privilege"), format("{}:{}", package, key),
                      format("privileged entitlement {:?} requires explicit acknowledgement in app.json "
                             "(LLP 1172.008 E10)", key),
                      format("add {:?} to app.json acknowledged_privileged", key));
    }
    return true;
}

static void add_symbols(struct surface_entries *entries, const struct slice_digest_inputs *inputs,
                        struct slice provider, struct slice digest) {
    struct surface_entry entry = {.package_id = inputs->package_id, .provider = provider,
                                  .slice = inputs->slice_decl->name, .target_schema_digest = digest};
    entry.symbol_kind = TEXT("operation");
    EACH (operation, inputs->operations) {
        entry.symbol_name = (*operation)->name;
        surface_entries_add(entries, entry);
    }
    entry.symbol_kind = TEXT("published-value");
    EACH (published, inputs->published_values) {
        entry.symbol_name = (*published)->name;
        surface_entries_add(entries, entry);
    }
    entry.symbol_kind = TEXT("stream");
    EACH (stream, inputs->streams) {
        entry.symbol_name = (*stream)->name;
        surface_entries_add(entries, entry);
    }
    entry.symbol_kind = TEXT("view");
    EACH (view, inputs->views) {
        entry.symbol_name = (*view)->name;
        entry.view_commands = (struct slice_list){};
        EACH (command, (*view)->commands)
            PUSH(&entry.view_commands, command->name);
        surface_entries_add(entries, entry);
    }
}

static bool link_slice(enum modules_target target, const struct module_schema *schema, const struct slice_decl *decl,
                       struct json config, struct surface_entries *entries, struct closure_grants *grants,
                       struct slice *error) {
    struct slice package = schema->package_id;
    const struct provider_decl *provider = module_schema_default_provider(schema, target);
    const struct target_support *support = nullptr;
    TRY(mobile_support(target, package, provider, decl->name, &support, error));
    struct slice_digest_inputs inputs = slice_digest_inputs_new(schema, decl);
    struct u8_list tail = {}, prefix = {};
    struct slice digest = {}, reason = {};
    if (!slice_digest_inputs_write_provider_tail(&inputs, provider, &tail, &reason)
        || !slice_digest_inputs_digest_with_tail(&inputs, provider, support, tail, &prefix, &digest, &reason))
        return refuse(error, TEXT("digest"), format("{}:{}", package, decl->name), reason,
                      TEXT("fix schema validation errors first"));

    TRY(required_keys(config, package, provider->name, decl->name, decl->required_config_keys, error));
    TRY(required_keys(config, package, provider->name, decl->name, provider->required_config_keys, error));
    TRY(contributions_allowed(package, decl->contributions, error));
    TRY(contributions_allowed(package, provider->contributions, error));
    EACH (grant, decl->grants)
        closure_grants_add(grants, *grant);
    add_symbols(entries, &inputs, provider->name, digest);
    return true;
}

static const struct slice_decl *find_slice(const struct module_schema *schema, struct slice name) {
    EACH (decl, schema->slices)
        if (slice_equal(decl->name, name))
            return decl;
    return nullptr;
}

bool mobile_closure(enum modules_target target, struct slice app_id, const struct json *manifest,
                    struct module_schema_list schemas, struct slice_set locals, struct json *surface,
                    struct json *grants, bool *process_run, struct slice *error) {
    // The selected providers link their complete slices. App-local packages contribute just core.
    struct slice_u32_map packages = {};
    struct slice_slice_pair_set selected = {};
    for (uint32_t i = 0; i < schemas.count; i++)
        slice_u32_map_put(&packages, schemas.at[i].package_id, i);
    EACH (schema, schemas) {
        struct slice id = schema->package_id;
        const struct module_schema *resolved = &schemas.at[*slice_u32_map_get(packages, id)];
        if (slice_set_has(locals, id)) {
            if (!find_slice(resolved, TEXT("core")))
                return refuse(error, TEXT("unknown-slice"), format("{}:core", id),
                              TEXT("link-ahead slice does not exist in package schema"),
                              TEXT("name a declared slice from [[slices]]"));
            slice_slice_pair_set_add(&selected, (struct slice_slice_pair){id, TEXT("core")});
            continue;
        }
        EACH (decl, schema->slices) {
            if (schema != resolved && !find_slice(resolved, decl->name))
                return refuse(error, TEXT("unknown-slice"), format("{}:{}", id, decl->name),
                              TEXT("link-ahead slice does not exist in package schema"),
                              TEXT("name a declared slice from [[slices]]"));
            slice_slice_pair_set_add(&selected, (struct slice_slice_pair){id, decl->name});
        }
    }
    struct surface_entries symbols = {};
    struct closure_grants required = {};
    struct json config = json_member(manifest, TEXT("config"));
    EACH (pair, selected) {
        const struct module_schema *schema = &schemas.at[*slice_u32_map_get(packages, pair->first)];
        const struct slice_decl *decl = find_slice(schema, pair->second);
        TRY(direct_profile(schema, error));
        struct json values = slice_set_has(locals, pair->first) ? json_null() : json_member(&config, pair->first);
        TRY(link_slice(target, schema, decl, values, &symbols, &required, error));
    }
    *surface = surface_json(app_id, symbols);
    *grants = grants_json(required, process_run);
    return true;
}
