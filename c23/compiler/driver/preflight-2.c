// contract/cli/src/preflight.rs
#include "driver.h"

MAP(known_settings_map, struct slice, struct slice_slice_set_map, slice_order);

static void preflight_check_legacy_config(struct issues *issues,
                                          struct slice_slice_legacy_setting_map_map config, struct slice name,
                                          const struct package_entry *entry, struct slice_list targets);
static bool module_requirements_operation_refused_on_all(const struct module_requirements *self,
                                                         struct slice package, struct slice op_name,
                                                         struct slice_list targets);

// preflight.rs:473-611
void preflight_check_packages(struct slice app, struct issues *issues, const struct manifest *manifest,
                              struct slice_option target, struct package_use_list used,
                              struct package_use_list saved, struct slice_set unused) {
    const struct json *json = &manifest->json;
    struct json packages_value = json_member(json, TEXT("packages"));
    struct slice_package_entry_map packages = preflight_roster(&packages_value);
    struct slice_list targets = preflight_selected_targets(json, target);
    struct slice_set names = {};
    EACH (package, used)
        slice_set_add(&names, package->name);
    EACH (package, saved)
        slice_set_add(&names, package->name);
    EACH (listed, packages) {
        if (slice_starts(listed->key, TEXT("local/"))) {
            struct slice slug;
            struct slice why;
            if (!local_slug(listed->key, &slug, &why))
                issues_named(issues, TEXT("contract-use-local"), listed->value.pointer, listed->key, why);
        } else if (slice_set_has(unused, listed->key)) {
            issues_named(issues, TEXT("manifest-package-unused"), listed->value.pointer, listed->key,
                         format("Remove `{}` or add a Contract use of it.", listed->key));
        }
    }
    EACH (name, names) {
        if (slice_package_entry_map_has(packages, *name))
            continue;
        const struct json *listed = json_get(json, TEXT("packages"));
        struct slice at = TEXT("/packages");
        if (listed && json_is_object(listed))
            at = format("/packages/{}", preflight_segment(*name));
        else if (listed && json_is_array(listed))
            at = TEXT("/packages/-");
        issues_named(issues, TEXT("manifest-package-unlisted"), at, *name,
                     format("Add `{}` to packages.", *name));
    }
    struct json config_value = json_member(json, TEXT("config"));
    const struct slice_json_map *config = json_is_object(&config_value);
    if (config) {
        EACH (entry, *config) {
            if (slice_set_has(names, entry->key) || slice_package_entry_map_has(packages, entry->key))
                continue;
            struct slice_list known = {};
            EACH (name, names)
                PUSH(&known, *name);
            EACH (listed, packages)
                PUSH(&known, listed->key);
            issues_unknown(issues, entry->key, known, TEXT("/config"));
        }
    }
    struct known_settings_map known_settings = {};
    for (uint32_t i = 0; i < used.count + saved.count; i++) {
        const struct package_use *package = i < used.count ? &used.at[i] : &saved.at[i - used.count];
        struct slice name = package->name;
        const struct package_entry *entry = slice_package_entry_map_get(packages, name);
        struct slice pointer = entry ? entry->pointer : TEXT("/packages");
        const struct package_requirements *metadata = package->metadata;
        if (metadata) {
            struct slice_slice_set_map *known = known_settings_map_entry(&known_settings, name, nullptr);
            struct slice_slice_legacy_setting_map_map config_rows = package_requirements_config(metadata);
            EACH (row, config_rows) {
                struct slice_set *fields = slice_slice_set_map_entry(known, row->key, nullptr);
                EACH (field, row->value)
                    slice_set_add(fields, field->key);
            }
            preflight_check_legacy_config(issues, config_rows, name, entry, targets);
            struct preflight_operation_ref_list operations = package_requirements_operations(metadata);
            EACH (operation, operations) {
                const struct preflight_operation *op = *operation;
                if (!slice_slice_syntax_span_pair_option_map_has(package->operations, op->name))
                    continue;
                if (metadata->kind == PACKAGE_REQUIREMENTS_MODULE
                    && module_requirements_operation_refused_on_all(&metadata->module, name, op->name,
                                                                    targets))
                    continue;
                struct slice_syntax_span_pair_option call =
                    *slice_slice_syntax_span_pair_option_map_get(package->operations, op->name);
                EACH (grant, op->grants)
                    preflight_check_grant(issues, name,
                                          (struct slice_slice_syntax_span_pair_option_pair){op->name, call},
                                          json, grant);
                bool granted = false;
                EACH (alternative, op->alternatives) {
                    granted = preflight_has_grant(json, *alternative);
                    if (granted)
                        break;
                }
                if (op->alternatives.count && !granted) {
                    struct slice_list quoted = {};
                    EACH (alternative, op->alternatives) {
                        struct slice text = format("`{}`", *alternative);
                        PUSH(&quoted, text);
                    }
                    issues_grant(
                        issues, TEXT("manifest-grant-missing"), call, op->alternatives.at[0],
                        format("Add one of {} to grants in app.json.", slice_join(quoted, TEXT(", "))));
                }
            }
        }
        if (metadata && metadata->kind == PACKAGE_REQUIREMENTS_MODULE)
            module_requirements_check(&metadata->module, app, issues, package, pointer, json, targets);
    }
    EACH (known_entry, known_settings) {
        const struct package_entry *entry = slice_package_entry_map_get(packages, known_entry->key);
        if (!entry || !entry->settings)
            continue;
        const struct slice_json_map *given = json_is_object(entry->settings);
        if (!given)
            continue;
        EACH (given_entry, *given) {
            struct slice at = format("{}/{}", entry->pointer, preflight_segment(given_entry->key));
            const struct slice_set *fields = slice_slice_set_map_get(known_entry->value, given_entry->key);
            const struct slice_json_map *settings = json_is_object(&given_entry->value);
            if (!settings)
                continue;
            EACH (setting, *settings) {
                if (fields && slice_set_has(*fields, setting->key))
                    continue;
                struct slice_list known_fields = {};
                if (fields)
                    EACH (field, *fields)
                        PUSH(&known_fields, *field);
                issues_unknown(issues, setting->key, known_fields, at);
            }
        }
    }
}

// preflight.rs:613-678
static void preflight_check_legacy_config(struct issues *issues,
                                          struct slice_slice_legacy_setting_map_map config, struct slice name,
                                          const struct package_entry *entry, struct slice_list targets) {
    const struct slice_json_map *given = entry && entry->settings ? json_is_object(entry->settings) : nullptr;
    if (given) {
        EACH (target, *given) {
            struct slice at = format("{}/{}", entry->pointer, preflight_segment(target->key));
            const struct slice_legacy_setting_map *fields =
                slice_slice_legacy_setting_map_map_get(config, target->key);
            const struct slice_json_map *settings = json_is_object(&target->value);
            if (!settings)
                continue;
            EACH (setting, *settings) {
                const struct legacy_setting *field =
                    fields ? slice_legacy_setting_map_get(*fields, setting->key) : nullptr;
                if (!field)
                    continue;
                if (!legacy_setting_accepts(field, &setting->value))
                    issues_named(issues, TEXT("manifest-value"),
                                 format("{}/{}", at, preflight_segment(setting->key)), setting->key,
                                 format("Set `{}` to a {}.", setting->key, field->kind));
            }
        }
    }
    EACH (target, config) {
        if (targets.count && !slice_list_has(targets, target->key))
            continue;
        EACH (key_field, target->value) {
            const struct legacy_setting *field = &key_field->value;
            bool required = false;
            if (!(json_is_bool(&field->required, &required) && required))
                continue;
            if (slice_is(field->kind, "env") && !slice_is(target->key, "web"))
                continue;
            const struct json *value =
                entry && entry->settings ? json_get(entry->settings, target->key) : nullptr;
            if (value)
                value = json_get(value, key_field->key);
            bool missing = !value || (value->kind == JSON_STRING && !value->string.length);
            if (!missing)
                continue;
            struct slice at = entry && entry->settings
                                  ? format("{}/{}/{}", entry->pointer, preflight_segment(target->key),
                                           preflight_segment(key_field->key))
                                  : TEXT("/packages");
            struct slice code = field->missing.some ? field->missing.value : TEXT("manifest-config-missing");
            struct slice expected = slice_is(field->kind, "env") ? TEXT("{\"env\": \"<VARIABLE>\"}")
                                                                 : format("a {}", field->kind);
            issues_named(issues, code, at, key_field->key,
                         format("Set packages[\"{}\"][\"{}\"][\"{}\"] to {}.", name, target->key,
                                key_field->key, expected));
        }
    }
}

// preflight.rs:681-687
struct slice_list module_requirements_web_config_keys(const struct module_requirements *self,
                                                      struct slice_set slices) {
    struct slice_list names = {};
    EACH (name, slices)
        PUSH(&names, *name);
    struct slice_list web = {};
    PUSH(&web, TEXT("web"));
    struct requirements_ref_list rows = module_requirements_rows(self, names, web);
    struct slice_list keys = {};
    EACH (row, rows)
        EXTEND(&keys, (*row)->required_config_keys);
    return keys;
}

// preflight.rs:689-700
struct requirements_ref_list module_requirements_rows(const struct module_requirements *self,
                                                      struct slice_list slices, struct slice_list targets) {
    struct requirements_ref_list out = {};
    EACH (name, slices) {
        struct requirements *row = slice_requirements_map_get(self->slices, *name);
        if (row)
            PUSH(&out, row);
    }
    EACH (entry, self->target_requirements)
        if (!targets.count || slice_list_has(targets, entry->key))
            PUSH(&out, &entry->value);
    return out;
}

// preflight.rs:702-717
static bool module_requirements_operation_refused_on_all(const struct module_requirements *self,
                                                         struct slice package, struct slice op_name,
                                                         struct slice_list targets) {
    if (!targets.count)
        return false;
    const struct module_operation *op = nullptr;
    EACH (candidate, self->operations) {
        if (slice_equal(candidate->operation.name, op_name)) {
            op = candidate;
            break;
        }
    }
    if (!op)
        return false;
    const struct requirements *row = slice_requirements_map_get(self->slices, op->slice);
    if (!row)
        return false;
    EACH (target, targets)
        if (!(slice_slice_map_has(self->target_refusals, *target)
              || slice_slice_map_has(row->target_refusals, *target)
              || refusals_call_refusal(package, op_name, *target).some))
            return false;
    return true;
}

// The first of `targets` that is not tvos and that `refused` does not name.
static struct slice_option on_other_platforms_supported(struct slice_list targets,
                                                        bool (*refused)(void *context, struct slice),
                                                        void *context) {
    EACH (target, targets)
        if (!slice_is(*target, "tvos") && !refused(context, *target))
            return (struct slice_option){true, *target};
    return (struct slice_option){};
}

// How an app keeps a call for the platforms that `refused` does not name. One that the app builds for is the example.
// preflight.rs:721-734
struct slice module_requirements_on_other_platforms(const struct json *manifest,
                                                    bool (*refused)(void *context, struct slice),
                                                    void *context) {
    struct slice_list declared = {};
    struct json host = json_member(manifest, TEXT("host"));
    EACH (target, MODULE_TARGETS)
        if (json_member(&host, *target).kind != JSON_NULL)
            PUSH(&declared, *target);
    struct slice_option supported = on_other_platforms_supported(declared, refused, context);
    if (!supported.some)
        supported = on_other_platforms_supported(MODULE_TARGETS, refused, context);
    if (!supported.some)
        return TEXT("");
    return format(" To keep it on other platforms, put the call or a component with it under `if "
                  "page.platform == \"{}\":` in Contract, where `page` is the resource `exactPage()`.",
                  supported.value);
}
