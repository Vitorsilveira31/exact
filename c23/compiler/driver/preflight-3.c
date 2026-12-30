// contract/cli/src/preflight.rs
#include "driver.h"

#define MODULE_REQUIREMENT TEXT("contract-module-requirement-unsupported")

static void preflight_check_temporary_files(struct issues *issues, struct slice_syntax_span_pair_option call,
                                            const struct json *manifest, struct slice name);
static void preflight_check_contacts_access(struct issues *issues, const struct json *manifest);

// The value at `key` of an object, or null when `x` is null, not an object or lacks it.
static const struct json *member(const struct json *x, struct slice key) {
    return x ? json_get(x, key) : nullptr;
}

static bool has_member(const struct json *x, struct slice key) {
    return member(x, key) != nullptr;
}

static struct slice_syntax_span_pair *box_call(struct slice_syntax_span_pair_option call) {
    return call.some ? BOX(call.value) : nullptr;
}

// The state a refusal of a target is judged by: the module's own table, and a slice's when given.
struct refusal_scope {
    const struct module_requirements *self;
    const struct requirements *requirements;
};

static bool refused_by_scope(void *context, struct slice target) {
    const struct refusal_scope *scope = context;
    return slice_slice_map_has(scope->self->target_refusals, target)
           || (scope->requirements && slice_slice_map_has(scope->requirements->target_refusals, target));
}

static bool any_refuses_local_push(struct slice_list targets) {
    EACH (target, targets)
        if (local_refuses_local_push(*target))
            return true;
    return false;
}

// Whether the app's module can use the capability on this target: the web and iOS for files, macOS for reading.
static bool temporary_files_on(struct slice target, struct slice access) {
    return (slice_in(target, "web", "ios") && slice_in(access, "fs.read", "fs.write"))
           || (slice_is(target, "macos") && slice_is(access, "fs.read"));
}

static bool temporary_files_everywhere(struct slice_list targets, struct slice access) {
    if (!targets.count)
        return false;
    EACH (target, targets)
        if (!temporary_files_on(*target, access))
            return false;
    return true;
}

static struct slice trim_dots(struct slice text) {
    while (text.length && text.at[text.length - 1] == '.')
        text.length--;
    return text;
}

static struct slice_syntax_span_pair_option first_call(const struct package_use *package) {
    EACH (entry, package->operations)
        if (entry->value.some)
            return entry->value;
    return (struct slice_syntax_span_pair_option){};
}

static struct slice_list operation_names(const struct package_use *package) {
    struct slice_list names = {};
    EACH (entry, package->operations)
        PUSH(&names, entry->key);
    return names;
}

static void add_required_config_keys(struct slice_set *known, const struct requirements *row) {
    EACH (key, row->required_config_keys)
        slice_set_add(known, *key);
}

static bool place_before(const struct syntax_span *a, const struct syntax_span *b) {
    if (a->source_id != b->source_id)
        return a->source_id < b->source_id;
    if (a->line != b->line)
        return a->line < b->line;
    return a->col < b->col;
}

// A refusal of a contacts entry: the system picker needs no permission.
static void contacts_issue(struct issues *issues, struct slice pointer, struct slice name) {
    issues_named(
        issues, TEXT("manifest-value"), pointer, name,
        format("Remove `{}`. `{}` opens the system's picker, which gives the app only the contacts that a "
               "person chooses and needs no permission.",
               name, SELECT));
}

// preflight.rs:736-975
void module_requirements_check(const struct module_requirements *self, struct slice app,
                               struct issues *issues, const struct package_use *package, struct slice pointer,
                               const struct json *manifest, struct slice_list targets) {
    struct slice name = package->name;
    // A shared type's owner contributes its shape without a provider.
    struct slice slug;
    if (slice_strip_prefix(name, TEXT("local/"), &slug)) {
        if (!package->operations.count)
            return;
        if (self->push_requirement_line.some && any_refuses_local_push(targets)) {
            struct slice file =
                path_join(path_join(path_join(app, TEXT("modules")), slug), TEXT("module.contract"));
            struct syntax_span span =
                syntax_span_at(self->push_requirement_line.value, 3, 3 + PUSH_REQUIREMENT.length, 0);
            struct preflight_diagnostic diagnostic = {
                .code = MODULE_REQUIREMENT,
                .file = file,
                .remedy = PUSH_REFUSAL,
                .name = {true, name},
                .call = box_call((struct slice_syntax_span_pair_option){true, {file, span}}),
            };
            PUSH(issues->diagnostics, diagnostic);
            return;
        }
    }
    bool browser = slice_equal(name, WEBVIEW_PACKAGE_ID)
                   && slice_slice_syntax_span_pair_option_map_has(package->operations, WEBVIEW_VIEW);
    for (uint32_t t = 0; t < targets.count; t++) {
        struct slice target = targets.at[t];
        struct slice *reason = slice_slice_map_get(self->target_refusals, target);
        if (reason) {
            struct slice remedy;
            if (browser) {
                remedy = refusals_browser_refusal(target);
            } else if (slice_equal(name, MEDIA_PACKAGE_ID)
                       && slice_slice_syntax_span_pair_option_map_has(package->operations, MEDIA_LEVEL)) {
                remedy = format(
                    "`audioLevel` is unavailable on `{}`. Remove `{}` and its imports for this target or "
                    "use iOS, macOS, Android or the web.",
                    target, name);
            } else {
                struct slice usage = refusals_package_usage(name, operation_names(package));
                remedy = format("Remove {} for `{}` or choose a supported target. {}.", usage, target,
                                trim_dots(*reason));
            }
            struct refusal_scope scope = {.self = self};
            struct slice kept = module_requirements_on_other_platforms(manifest, refused_by_scope, &scope);
            remedy = format("{}{}", remedy, kept);
            issues_push(issues, TEXT("contract-module-target-unsupported"), pointer, remedy,
                        (struct slice_option){true, name});
            LAST(*issues->diagnostics)->call = box_call(first_call(package));
        }
        EACH (entry, package->operations) {
            struct slice_option refusal = refusals_call_refusal(name, entry->key, target);
            if (!refusal.some)
                continue;
            issues_push(issues, TEXT("contract-module-target-unsupported"), pointer, refusal.value,
                        (struct slice_option){true, name});
            LAST(*issues->diagnostics)->call = box_call(entry->value);
        }
    }
    struct slice_set reached = {};
    struct slice_set refused_slices = {};
    EACH (operation, self->operations) {
        struct slice_syntax_span_pair_option *found =
            slice_slice_syntax_span_pair_option_map_get(package->operations, operation->operation.name);
        if (!found)
            continue;
        struct slice_syntax_span_pair_option call = *found;
        struct slice slice_name = operation->slice;
        bool first_visit = slice_set_add(&reached, slice_name);
        const struct requirements *requirements = slice_requirements_map_get(self->slices, slice_name);
        if (requirements) {
            if (first_visit) {
                struct refusal_scope scope = {.self = self, .requirements = requirements};
                for (uint32_t t = 0; t < targets.count; t++) {
                    struct slice target = targets.at[t];
                    struct slice *reason = slice_slice_map_get(requirements->target_refusals, target);
                    if (!reason)
                        continue;
                    if (refusals_call_refusal(name, operation->operation.name, target).some)
                        continue;
                    struct slice kept =
                        module_requirements_on_other_platforms(manifest, refused_by_scope, &scope);
                    struct slice remedy;
                    if (browser && slice_equal(slice_name, BROWSER))
                        remedy = format("{}{}", refusals_browser_refusal(target), kept);
                    else
                        remedy = format("`{}` does not support the `{}` slice on `{}`. {}{}", name,
                                        slice_name, target, *reason, kept);
                    issues_push(issues, TEXT("contract-module-target-unsupported"), pointer, remedy,
                                (struct slice_option){true, name});
                    LAST(*issues->diagnostics)->call = box_call(call);
                }
                bool all_refused = targets.count > 0;
                for (uint32_t t = 0; t < targets.count && all_refused; t++)
                    all_refused = refused_by_scope(&scope, targets.at[t]);
                if (all_refused)
                    slice_set_add(&refused_slices, slice_name);
            }
            if (!slice_set_has(refused_slices, slice_name)) {
                EACH (grant, requirements->grants) {
                    if (grant->kind == GRANT_SPEC_CAPABILITY && slice_starts(name, TEXT("local/"))
                        && temporary_files_everywhere(targets, grant->capability.name))
                        preflight_check_temporary_files(issues, call, manifest, grant->capability.name);
                    else
                        preflight_check_grant(issues, name,
                                              (struct slice_slice_syntax_span_pair_option_pair){
                                                  .first = operation->operation.name, .second = call},
                                              manifest, grant);
                }
            }
        }
    }
    if (slice_equal(name, CONTACTS_PACKAGE_ID))
        preflight_check_contacts_access(issues, manifest);
    struct slice config_path = format("/config/{}", preflight_segment(name));
    struct json config = json_member(manifest, TEXT("config"));
    struct json package_config = json_member(&config, name);
    if (slice_equal(name, NOTIFICATIONS)) {
        struct slice key = WEB_VAPID;
        bool required = slice_list_has(targets, TEXT("web"))
                        && slice_list_has(module_requirements_web_config_keys(self, reached), key);
        const struct json *value = json_get(&package_config, key);
        struct slice_option error = {};
        struct slice text = {};
        if (value) {
            if (!(json_is_text(value, &text) && local_vapid_encoding(text)))
                error = (struct slice_option){true, TEXT("manifest-value")};
        } else if (required) {
            error = (struct slice_option){true, TEXT("manifest-config-missing")};
        }
        if (error.some)
            issues_named(issues, error.value, format("{}/{}", config_path, preflight_segment(key)), key,
                         format("Set config[\"{}\"][\"{}\"] to {}.", name, key, VAPID_FORMAT));
    }
    struct slice_json_map *members = json_is_object(&package_config);
    if (members) {
        struct slice_set known = {};
        EACH (entry, self->slices)
            add_required_config_keys(&known, &entry->value);
        EACH (entry, self->target_requirements)
            add_required_config_keys(&known, &entry->value);
        struct slice_list known_list = {};
        EACH (key, known)
            PUSH(&known_list, *key);
        EACH (entry, *members)
            if (!slice_set_has(known, entry->key))
                issues_unknown(issues, entry->key, known_list, config_path);
    }
    // A module without operations (views and shapes) is used whole.
    if (!reached.count && self->operations.count)
        return;
    struct slice_list active = {};
    EACH (reached_slice, reached)
        if (!slice_set_has(refused_slices, *reached_slice))
            PUSH(&active, *reached_slice);
    if (!active.count && refused_slices.count)
        return;
    bool apple = !targets.count;
    EACH (target, targets)
        apple |= slice_in(*target, "ios", "macos", "tvos");
    bool android = !targets.count || slice_list_has(targets, TEXT("android"));
    struct requirements_ref_list rows = module_requirements_rows(self, active, targets);
    EACH (found, rows) {
        const struct requirements *row = *found;
        EACH (key, row->required_config_keys) {
            if (slice_equal(name, NOTIFICATIONS) && slice_equal(*key, WEB_VAPID))
                continue;
            struct json value = json_member(&package_config, *key);
            if (!preflight_nonempty(&value).some)
                issues_named(issues, TEXT("manifest-config-missing"),
                             format("{}/{}", config_path, preflight_segment(*key)), *key,
                             format("Set `{}` for `{}` to a nonempty string.", *key, name));
        }
        if (apple) {
            EACH (permission, row->usage_descriptions) {
                struct json apple_section = json_member(manifest, TEXT("apple"));
                struct json apple_permissions = json_member(&apple_section, TEXT("permissions"));
                struct json value = json_member(&apple_permissions, *permission);
                if (!preflight_nonempty(&value).some)
                    issues_named(issues, TEXT("manifest-usage-description-missing"),
                                 format("/apple/permissions/{}", preflight_segment(*permission)), *permission,
                                 format("Write a nonempty usage description for `{}`.", *permission));
            }
        }
        if (android) {
            EACH (permission, row->android_permissions) {
                struct json permissions = json_member(manifest, TEXT("permissions"));
                struct json value = json_member(&permissions, *permission);
                if (!preflight_nonempty(&value).some)
                    issues_named(issues, TEXT("manifest-android-permission-missing"),
                                 format("/permissions/{}", preflight_segment(*permission)), *permission,
                                 format("Declare the Android permission `{}` in permissions.", *permission));
            }
        }
    }
}

// preflight.rs:978-992
static void preflight_check_temporary_files(struct issues *issues, struct slice_syntax_span_pair_option call,
                                            const struct json *manifest, struct slice name) {
    if (!local_permits_temporary_files(manifest, name))
        issues_grant(issues, TEXT("manifest-grant-missing"), call, name,
                     format("Add `{} app:/tmp` to grants in app.json.", name));
}

// preflight.rs:995-1026
// The system's picker needs no access to the address book. An app-owned module can need it.
static void preflight_check_contacts_access(struct issues *issues, const struct json *manifest) {
    struct json packages = json_member(manifest, TEXT("packages"));
    struct slice_package_entry_map roster = preflight_roster(&packages);
    EACH (entry, roster)
        if (slice_starts(entry->key, TEXT("local/")))
            return;
    if (has_member(member(member(manifest, TEXT("apple")), TEXT("permissions")),
                   TEXT("NSContactsUsageDescription")))
        contacts_issue(issues, TEXT("/apple/permissions/NSContactsUsageDescription"),
                       TEXT("NSContactsUsageDescription"));
    if (has_member(member(manifest, TEXT("permissions")), TEXT("android.permission.READ_CONTACTS")))
        contacts_issue(issues, TEXT("/permissions/android.permission.READ_CONTACTS"),
                       TEXT("android.permission.READ_CONTACTS"));
    const struct json *grants = member(manifest, TEXT("grants"));
    const struct json_list *list = grants ? json_is_array(grants) : nullptr;
    for (uint32_t index = 0; list && index < list->count; index++) {
        struct slice grant = {};
        if (!json_is_text(&list->at[index], &grant))
            continue;
        struct slice_list words = slice_split_whitespace(grant);
        struct slice *line = FIRST(words);
        if (!line)
            continue;
        if (slice_in(*line, "contacts", "device.contacts") || slice_starts(*line, TEXT("contacts.")))
            contacts_issue(issues, format("/grants/{}", index), grant);
    }
}

// preflight.rs:1028-1032
bool preflight_has_grant(const struct json *manifest, struct slice name) {
    const struct json *grants = member(manifest, TEXT("grants"));
    const struct json_list *list = grants ? json_is_array(grants) : nullptr;
    if (!list)
        return false;
    EACH (grant, *list) {
        struct slice text = {};
        if (json_is_text(grant, &text) && slice_equal(text, name))
            return true;
    }
    return false;
}

// preflight.rs:1034-1064
void preflight_check_grant(struct issues *issues, struct slice package,
                           struct slice_slice_syntax_span_pair_option_pair arg2, const struct json *manifest,
                           const struct grant_spec *grant) {
    struct slice called = arg2.first;
    struct slice_syntax_span_pair_option call = arg2.second;
    if (grant->kind == GRANT_SPEC_CAPABILITY) {
        struct slice name = grant->capability.name;
        // `modules::service_types` names the type that each search needs.
        if (!slice_equal(name, LOCAL_NETWORK_GRANT) && !local_approves(manifest, name)) {
            struct slice remedy =
                slice_equal(name, PROCESS_RUN)
                    ? format("Add `{}` and the programs that the app runs to grants in app.json, "
                             "as in `{} git node`.",
                             name, name)
                    : format("Add `{}` to grants in app.json.", name);
            issues_grant(issues, TEXT("manifest-grant-missing"), call, name, remedy);
        }
        return;
    }
    bool url_origin = grant->kind == GRANT_SPEC_URL_ORIGIN;
    struct slice capability = url_origin ? grant->url_origin.capability : grant->path_prefix.capability;
    struct slice arg = url_origin ? grant->url_origin.arg : grant->path_prefix.arg;
    struct slice scope = url_origin ? TEXT("origin") : TEXT("path prefix");
    issues_grant(
        issues, TEXT("manifest-grant-scope-owed"), call, capability,
        format("Remove `{}` from `{}`: it requires a `{}` grant scoped by {} for `{}`. Manifest syntax for "
               "this scope is owed.",
               called, package, capability, scope, arg));
}

// preflight.rs:1072-1074
struct issues issues_new(struct slice path, struct preflight_diagnostic_list *diagnostics) {
    return (struct issues){.path = path, .diagnostics = diagnostics};
}

// preflight.rs:1076-1083
void issues_add(struct issues *self, struct slice code, struct slice pointer, struct slice remedy) {
    issues_push(self, code, pointer, remedy, (struct slice_option){});
}

// preflight.rs:1085-1093
void issues_named(struct issues *self, struct slice code, struct slice pointer, struct slice name,
                  struct slice remedy) {
    issues_push(self, code, pointer, remedy, (struct slice_option){true, name});
}

// preflight.rs:1096-1110
void issues_grant(struct issues *self, struct slice code, struct slice_syntax_span_pair_option call,
                  struct slice name, struct slice remedy) {
    // A grant that app.json lacks, at the first call that needs it.
    struct slice grants_pointer = TEXT("/grants/-");
    struct slice_syntax_span_pair *new_call = box_call(call);
    struct preflight_diagnostic *reported = nullptr;
    EACH (d, *self->diagnostics)
        if (slice_equal(d->code, code) && slice_equal(d->pointer, grants_pointer)
            && slice_equal(d->remedy, remedy)) {
            reported = d;
            break;
        }
    if (!reported) {
        issues_named(self, code, grants_pointer, name, remedy);
        LAST(*self->diagnostics)->call = new_call;
        return;
    }
    // The earliest call in the source wins; the first of two equal ones stays.
    struct slice_syntax_span_pair *best = reported->call;
    if (new_call && (!best || place_before(&new_call->second, &best->second)))
        best = new_call;
    reported->call = best;
}

// preflight.rs:1112-1121
void issues_push(struct issues *self, struct slice code, struct slice pointer, struct slice remedy,
                 struct slice_option name) {
    struct preflight_diagnostic diagnostic = {
        .code = code,
        .file = self->path,
        .pointer = pointer,
        .remedy = remedy,
        .name = name,
    };
    PUSH(self->diagnostics, diagnostic);
}

// preflight.rs:1123-1140
void issues_unknown(struct issues *self, struct slice name, struct slice_list known, struct slice pointer) {
    struct slice_option nearest = spelling_suggestion(name, known);
    struct slice remedy =
        nearest.some ? format("Replace unknown key `{}` with `{}` or remove it.", name, nearest.value)
                     : format("Remove unknown key `{}`.", name);
    issues_named(self, TEXT("manifest-unknown-key"), format("{}/{}", pointer, preflight_segment(name)), name,
                 remedy);
}

// preflight.rs:1143-1145
struct slice_option preflight_nonempty(const struct json *value) {
    struct slice text = {};
    if (!json_is_text(value, &text) || !slice_trim(text).length)
        return (struct slice_option){};
    return (struct slice_option){true, text};
}

// preflight.rs:1147-1149
struct slice preflight_segment(struct slice key) {
    return slice_replace(slice_replace(key, TEXT("~"), TEXT("~0")), TEXT("/"), TEXT("~1"));
}
