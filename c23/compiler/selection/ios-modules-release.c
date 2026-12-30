// modules/schema/src/local/release.rs and local/apple.rs (LLP 1172.008.003 D6)
#include "ios-modules-release.h"
#include "ios-providers.h"
#include "apk-implementation.h"
#include "apk-modules.h"
#include "apk-provider-schema.h"
#include "apk-resources.h"
#include "apk-surface.h"
#include "plist.h"
#include "../base/file.h"

struct approvals {
    struct json manifest, settings, permissions;
    struct slice_slice_map routes;
    struct slice_set selected;
    struct slice calls, speech;
    bool background_audio;
};

static bool fail(struct slice *error, struct slice reason) {
    *error = reason;
    return false;
}

static struct slice digest_of(struct json value) {
    struct u8_x32 hash = sha256(json_print(value));
    return hex_text(hash.at, sizeof hash.at);
}

static struct json texts(struct slice_set set) {
    return json_texts((struct slice_list){set.at, set.count, set.room});
}

static bool swift_pins(struct slice root, struct slice_slice_map *pins, struct slice *error) {
    if (!path_exists(path_join(root, TEXT("modules/Package.resolved"))))
        return true;
    struct slice path, bytes;
    TRY(local_child(path_join(root, TEXT("modules")), TEXT("Package.resolved"), &path, error));
    struct file_error io;
    if (!file_read_text(path, &bytes, &io))
        return fail(error, io.text);
    struct json document;
    if (!json_parse(bytes, &document, error))
        return fail(error, format("{}: {}", path, *error));
    struct json values = json_member(&document, TEXT("pins"));
    if (values.kind != JSON_ARRAY)
        return fail(error, TEXT("Package.resolved: expected SwiftPM v2 or v3 pins"));
    EACH (pin, values.array) {
        struct json id = json_member(pin, TEXT("identity"));
        if (id.kind != JSON_STRING)
            return fail(error, TEXT("missing Swift package identity"));
        struct slice name = slice_lower(id.string);
        if (slice_slice_map_get(*pins, name))
            return fail(error, format("duplicate Swift pin {}", id.string));
        slice_slice_map_put(pins, name, digest_of(*pin));
    }
    return true;
}

static bool passkey_domain(const struct json *manifest, struct slice *out, struct slice *error) {
    struct json config = json_member(manifest, TEXT("config"));
    struct json settings = json_member(&config, PASSKEYS_PACKAGE_ID);
    struct json domain = json_member(&settings, TEXT("passkeys.rpId"));
    struct slice value = domain.kind == JSON_STRING ? domain.string : TEXT("");
    bool valid = value.length <= 253 && slice_contains(value, TEXT("."));
    bool number = false;
    EACH (label, slice_split(value, TEXT("."))) {
        valid &= label->length && label->length <= 63 && label->at[0] != '-' && label->at[label->length - 1] != '-';
        number = true;
        for (uint32_t i = 0; i < label->length; ++i) {
            char c = label->at[i];
            number &= is_digit(c);
            valid &= is_digit(c) || (c >= 'a' && c <= 'z') || c == '-';
        }
    }
    if (!valid || number)
        return fail(error, TEXT("Set passkeys.rpId under config[\"@exact/passkeys\"] in app.json to your site's domain in lowercase, such as example.com, without https:// or a path"));
    *out = value;
    return true;
}

static bool container(const struct json *manifest, struct slice grant, struct slice *out, struct slice *error) {
    bool found = false;
    EACH (line, local_grant_lines(manifest)) {
        struct slice_list parts = slice_split_whitespace(*line);
        if (!parts.count || !slice_equal(parts.at[0], grant))
            continue;
        if (found || parts.count > 2)
            return fail(error, format("app.json grants: use a single {} grant with at most one container", grant));
        found = true;
        if (parts.count == 1)
            continue;
        struct slice id;
        if (!slice_strip_prefix(parts.at[1], TEXT("iCloud."), &id))
            return fail(error, format("app.json grants: use {} iCloud.<name>", grant));
        EACH (label, slice_split(id, TEXT("."))) {
            bool valid = label->length != 0;
            for (uint32_t i = 0; i < label->length; ++i)
                valid &= is_ascii_alphanumeric(label->at[i]) || label->at[i] == '-';
            if (!valid)
                return fail(error, format("app.json grants: use {} iCloud.<name>", grant));
        }
        *out = parts.at[1];
    }
    return true;
}

static bool approve(struct approvals *app, struct slice id, struct slice name, struct slice *error) {
    if (slice_in(name, "fs.read", "fs.write")) {
        if (!local_permits_temporary_files(&app->manifest, name))
            return fail(error, format("{} requires {} app:/tmp in app.json grants", id, name));
    } else if (!local_approves(&app->manifest, name)) {
        return fail(error, format("Add {} to app.json grants before selecting {}", name, id));
    }
    struct slice_option group = install_group_id(name);
    if (group.some) {
        struct json groups = json_member(&app->settings, TEXT("appGroups"));
        bool included = false;
        if (groups.kind == JSON_ARRAY)
            EACH (row, groups.array)
                included |= row->kind == JSON_STRING && slice_equal(group.value, row->string);
        if (!included)
            return fail(error, format("{} needs {}. Add {:?} to host.ios.appGroups in app.json.", id, name, group.value));
    }
    slice_set_add(&app->selected, name);
    return true;
}

static bool accept_callbacks(struct approvals *app, struct slice id, struct slice_set *schemes, struct slice *error) {
    struct json entries = json_member(&app->settings, TEXT("urlSchemes"));
    if (entries.kind != JSON_ARRAY || !entries.array.count)
        return fail(error, format("{} needs an app callback scheme in app.json host.ios.urlSchemes for auth.redirect", id));
    EACH (entry, entries.array) {
        struct slice scheme = entry->kind == JSON_STRING ? slice_ascii_lower(entry->string) : TEXT("");
        if (!apk_valid_scheme(scheme) || slice_in(scheme, "http", "https"))
            return fail(error, format("{} needs a custom callback scheme in app.json host.ios.urlSchemes for auth.redirect", id));
        slice_set_add(schemes, scheme);
        struct slice route;
        slice_slice_map_remove(&app->routes, scheme, &route);
    }
    return true;
}

static bool apple_access(struct approvals *app, struct slice id, struct grant_spec_list grants,
                         bool standard, struct json *access, struct slice *error) {
    TRY(apple_check_background_requirements(grants, MODULES_TARGET_IOS, error));
    struct slice_list names = {};
    struct slice_set schemes = {}, modes = {}, types = {};
    struct slice passkey = {}, cloud = {}, documents = {};
    struct json purposes = json_object();
    bool live = false;
    EACH (grant, grants) {
        if (grant->kind != GRANT_SPEC_CAPABILITY)
            return fail(error, format("{} requires an unsupported scoped grant", id));
        struct slice name = grant->capability.name;
        TRY(approve(app, id, name, error));
        PUSH(&names, name);
        struct slice_list keys = {};
        if (slice_is(name, "auth.redirect")) {
            TRY(accept_callbacks(app, id, &schemes, error));
        } else if (slice_is(name, "reminders.write")) {
            keys = TEXTS(TEXT("NSRemindersFullAccessUsageDescription"));
        } else if (slice_is(name, "geolocation")) {
            keys = TEXTS(TEXT("NSLocationWhenInUseUsageDescription"));
        } else if (slice_equal(name, LOCAL_NETWORK_GRANT)) {
            EACH (type, local_service_types(&app->manifest))
                slice_set_add(&types, *type);
            keys = TEXTS(TEXT("NSLocalNetworkUsageDescription"));
        } else if (slice_equal(name, PASSKEYS_GRANT)) {
            TRY(passkey_domain(&app->manifest, &passkey, error));
        } else if (slice_equal(name, CLOUDKIT) || slice_equal(name, ICLOUD_DOCUMENTS)) {
            TRY(container(&app->manifest, name, slice_equal(name, CLOUDKIT) ? &cloud : &documents, error));
        } else if (slice_is(name, "device.live-activities")) {
            live = true;
        } else if (slice_equal(name, RECORDING)) {
            slice_set_add(&modes, TEXT("location"));
        } else if (slice_in(name, "geolocation-background", "geolocation-always", "geolocation.background", "geolocation.always")) {
            return fail(error, format("{} cannot request {} on iOS. Use geolocation for When In Use location only.", id, name));
        } else {
            const struct device_device *row = apple_row(name);
            if (!row)
                continue;
            if (!row->ios_tasks.count)
                EACH (mode, row->ios_modes)
                    slice_set_add(&modes, *mode);
            keys = row->ios;
        }
        EACH (key, keys) {
            struct json value = json_member(&app->permissions, *key);
            if (value.kind != JSON_STRING || !slice_trim(value.string).length)
                return fail(error, format("{} requires a purpose for {} in app.json apple.permissions.{}", id, name, *key));
            json_set(&purposes, *key, json_text(slice_trim(value.string)));
        }
    }
    // Swift providers pin their source files separately from their fixed approvals.
    if (standard) {
        if (passkey.length)
            *access = json_text(passkey);
        else if (types.count)
            *access = JSON_LIST(purposes, texts(types));
        else
            *access = purposes;
        return true;
    }
    if (slice_list_has(names, APPLE_CALLS)) {
        if (app->calls.length)
            return fail(error, format("Both {} and {} require device.calls. Keep call handling in one iOS provider.", app->calls, id));
        app->calls = id;
    } else if (slice_list_has(names, TEXT("speech.recognize")) && slice_list_has(names, TEXT("media.microphone"))) {
        app->speech = id;
    }
    // Keep the declaration order of AppleAccess. Optional purposes and flags are not pinned.
    *access = json_object();
    apk_field(access, TEXT("names"), json_texts(names));
    apk_field(access, TEXT("purposes"), purposes);
    apk_field(access, TEXT("schemes"), texts(schemes));
    if (modes.count)
        apk_field(access, TEXT("background_modes"), texts(modes));
    if (live)
        apk_field(access, TEXT("live_activities"), json_bool(true));
    if (passkey.length)
        apk_field(access, TEXT("passkey_domain"), json_text(passkey));
    if (types.count)
        apk_field(access, TEXT("service_types"), texts(types));
    if (cloud.length)
        apk_field(access, TEXT("icloud_container"), json_text(cloud));
    if (documents.length)
        apk_field(access, TEXT("icloud_documents"), json_text(documents));
    return true;
}

static bool check_background(struct approvals *app, struct slice *error) {
    if (json_get(&app->permissions, TEXT("NSLocationAlwaysAndWhenInUseUsageDescription"))
        || json_get(&app->permissions, TEXT("NSLocationAlwaysUsageDescription")))
        return fail(error, TEXT("Use only NSLocationWhenInUseUsageDescription in apple.permissions for geolocation."));
    EACH (line, local_grant_lines(&app->manifest)) {
        struct slice_list words = slice_split_whitespace(*line);
        if (!words.count)
            continue;
        if (slice_equal(words.at[0], APPLE_PUSH))
            return fail(error, NO_PUSH);
        if (slice_equal(words.at[0], APPLE_CALLS)) {
            if (!slice_equal(*line, APPLE_CALLS))
                return fail(error, TEXT("Use device.calls without a purpose key. Explain microphone use in apple.permissions.NSMicrophoneUsageDescription."));
            if (app->background_audio)
                return fail(error, TEXT("Remove audio from host.ios.backgroundModes. The device.calls provider already supplies audio and voip."));
        }
        if ((slice_equal(*line, RECORDING) || slice_equal(*line, APPLE_LAUNCH) || slice_equal(*line, APPLE_CALLS))
            && !slice_set_has(app->selected, *line))
            return fail(error, format("Remove {} from app.json grants or select a provider that requires it.", *line));
    }
    return true;
}

static bool mapkit_schema(enum level level, struct module_schema *schema, struct slice *error) {
    TRY(apk_map_schema(level, schema, error));
    struct target_support support = {
        .target = MODULES_TARGET_IOS,
        .supported = true,
        .binding = {true, TEXT("MKMapView")},
        .receipt_class = RECEIPT_CLASS_UNATTENDED,
    };
    struct provider_decl mapkit = {
        .name = TEXT("mapkit"),
        .default_for_targets = LIST_OF(struct modules_target_list, MODULES_TARGET_IOS),
        .targets = LIST_OF(struct target_support_list, support),
    };
    schema->providers = LIST_OF(struct provider_decl_list, mapkit);
    return true;
}

static bool mapkit(const struct plan *plan, struct module_schema *linked, struct module_schema *release,
                   struct slice_slice_map *digests, struct slice *error) {
    static const char declaration[] = {
#embed "../../../modules/registry/declarations/maps.json"
    };
    bool layers = level_of(plan) >= LEVEL_LAYERS;
    struct slice expected = format("{}{}", layers ? OVERLAYS : CAMERA,
                                   apk_declaration_digest(APK_SOURCE(declaration)));
    uint32_t views = 0;
    EACH (view, plan->views) {
        if (!slice_equal(plan_str(plan, view->package), MAPS_PROVIDER))
            continue;
        ++views;
        if (!slice_equal(plan_str(plan, view->extension), expected))
            return fail(error, TEXT("Recompile @exact/maps with the installed camera schema"));
    }
    if (views != 1)
        return fail(error, TEXT("Recompile @exact/maps with the installed camera schema"));
    struct slice folder = path_join(ios_sdk_root(MAPS_PACKAGE_ID), TEXT("swift"));
    struct u8_list bytes;
    struct file_error io;
    if (!file_read(path_join(folder, TEXT("MapProvider.swift")), &bytes, &io)
        || !slice_equal(text_of_bytes(bytes), text_of_bytes(MAPS_SWIFT)))
        return fail(error, TEXT("@exact/maps needs the matching MapProvider.swift. Reinstall the Apple toolchain with the MapKit provider."));
    slice_slice_map_put(digests, MAPS_PACKAGE_ID, apk_declaration_digest(text_of_bytes(MAPS_SWIFT)));
    if (layers) {
        if (!file_read(path_join(folder, TEXT("MapLayers.swift")), &bytes, &io)
            || !slice_equal(text_of_bytes(bytes), text_of_bytes(MAPS_LAYERS)))
            return fail(error, TEXT("Reinstall @exact/maps with the matching MapLayers.swift."));
        slice_slice_map_put(digests, TEXT("@exact/maps/layers"), apk_declaration_digest(text_of_bytes(MAPS_LAYERS)));
    }
    // An update can drop overlays. Only the receipt always uses the full schema.
    TRY(mapkit_schema(LEVEL_LAYERS, release, error));
    if (layers)
        *linked = *release;
    else
        TRY(mapkit_schema(LEVEL_CAMERA, linked, error));
    return true;
}

static struct grant_spec_list provider_grants(const struct module_schema *schema) {
    struct grant_spec_list grants = {};
    EACH (part, schema->slices)
        EXTEND(&grants, part->grants);
    return grants;
}

bool ios_release_record(struct slice app, const struct plan *plan, struct slice_option *record,
                        struct module_schema_list *linked, struct builder *sdk_files, struct slice *error) {
    *record = (struct slice_option){};
    *linked = (struct module_schema_list){};
    struct approvals state = {};
    TRY(apk_module_manifest(app, &state.manifest, error));
    struct json host = json_member(&state.manifest, TEXT("host"));
    state.settings = json_member(&host, TEXT("ios"));
    struct json apple = json_member(&state.manifest, TEXT("apple"));
    state.permissions = json_member(&apple, TEXT("permissions"));
    struct json info;
    TRY(ios_info_keys(state.manifest, &info, error));
    TRY(apk_protocol_routes(&state.manifest, &state.routes, error));
    struct module_schema_list schemas = {}, providers = {};
    struct slice_slice_map digests = {}, pins = {};
    TRY(ios_linked_providers(app, plan, &providers, &digests, sdk_files, error));
    struct slice_set locals = {}, selected = {};
    struct slice_list order = {};
    EACH (package, apk_package_extensions(plan)) {
        if (!slice_starts(package->value, TEXT("local/")) || !slice_set_add(&selected, package->value))
            continue;
        if (slice_equal(package->value, MAPS_PROVIDER)) {
            struct module_schema active, receipt;
            TRY(mapkit(plan, &active, &receipt, &digests, error));
            PUSH(&schemas, receipt);
            PUSH(linked, active);
            continue;
        }
        struct slice provider = local_provider_interface(package->value);
        if (slice_starts(provider, TEXT("local/"))) {
            slice_set_add(&locals, package->value);
            PUSH(&order, package->value);
            continue;
        }
        const struct module_schema *schema = nullptr;
        EACH (candidate, providers)
            if (slice_equal(candidate->package_id, provider))
                schema = candidate;
        if (!schema)
            return fail(error, format("Select the Apple provider for {} before recording its calls", provider));
        struct json fixed;
        TRY(apple_access(&state, provider, provider_grants(schema), true, &fixed, error));
        slice_slice_map_put(&digests, provider, digest_of(fixed));
        PUSH(&schemas, *schema);
        PUSH(linked, *schema);
    }
    struct json modes = json_member(&state.settings, TEXT("backgroundModes"));
    if (modes.kind == JSON_ARRAY) {
        EACH (mode, modes.array) {
            if (mode->kind != JSON_STRING || !slice_is(mode->string, "audio"))
                return fail(error, TEXT("Only audio can be set in host.ios.backgroundModes. Declare scheduled work in background_tasks."));
            state.background_audio = true;
        }
    }
    if (state.background_audio && !locals.count) {
        bool media = json_get(&state.manifest, TEXT("controls"))
                     && slice_slice_map_get(digests, MEDIA_PACKAGE_ID);
        EACH (node, plan->nodes)
            media |= node->node_type == GENERATED_NODE_TYPE_VIDEO;
        if (!media)
            return fail(error, TEXT("Remove audio from host.ios.backgroundModes, link a local/ package that plays audio, or use audio or a video with audiovisualBackgroundPlaybackPolicy."));
    }
    if (!selected.count && !info.object.count && !state.routes.count && !state.background_audio)
        return check_background(&state, error);
    struct json identity = json_member(&state.manifest, TEXT("app"));
    struct json id = json_member(&identity, TEXT("id"));
    if (id.kind != JSON_STRING)
        id = json_member(&state.manifest, TEXT("id"));
    if (id.kind != JSON_STRING)
        return fail(error, TEXT("set app.id in app.json; a release record needs it"));
    struct slice root;
    struct file_error io;
    if (!path_canonical(app, &root, &io))
        return fail(error, io.text);
    bool sdk = false;
    // Sibling providers can import targets earlier in the plan.
    EACH (package, order) {
        struct local_interface unit;
        struct slice implementation;
        TRY(mobile_implementation(root, *package, plan, MODULES_TARGET_IOS, &unit, &implementation, &sdk, error));
        struct grant_spec_list grants = provider_grants(&unit.schema);
        if (grants.count) {
            struct json access;
            TRY(apple_access(&state, *package, grants, false, &access, error));
            implementation = digest_of(JSON_LIST(json_text(implementation), access));
        }
        slice_slice_map_put(&digests, *package, mobile_projection(implementation, &unit));
        PUSH(&schemas, unit.schema);
        PUSH(linked, unit.schema);
    }
    if (state.calls.length && state.speech.length)
        return fail(error, format("{} uses speech.recognize with the microphone and can replace the audio session for {}. Remove {} or the provider requiring device.calls.", state.speech, state.calls, state.speech));
    if (sdk)
        TRY(swift_pins(root, &pins, error));
    TRY(check_background(&state, error));
    struct json release;
    TRY(mobile_record(MODULES_TARGET_IOS, id.string, &state.manifest, schemas, locals, digests, pins,
                      state.routes, &release, error));
    if (state.background_audio)
        apk_field(&release, TEXT("background_audio"), json_bool(true));
    if (info.object.count)
        apk_field(&release, TEXT("info_keys"), info);
    *record = (struct slice_option){true, json_print_pretty(release)};
    return true;
}
