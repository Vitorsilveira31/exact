// contract/cli/src/preflight.rs
#include "driver.h"

// preflight.rs:75-78
struct syntax_span_option preflight_diagnostic_source_span(const struct preflight_diagnostic *self) {
    if (!self->call || self->pointer.length)
        return (struct syntax_span_option){};
    return (struct syntax_span_option){true, self->call->second};
}

// preflight.rs:95-114
struct compile_error preflight_diagnostic_compile_error(struct preflight_diagnostic self) {
    if (self.call) {
        struct compile_error error = helpers_name_error(self.code, self.remedy, self.call->second);
        error.file = (struct slice_option){true, self.call->first};
        return error;
    }
    return (struct compile_error){
        .pass = TEXT("app"),
        .id = self.code,
        .message = self.pointer.length ? format("{}: {}", self.pointer, self.remedy) : self.remedy,
        .file = {true, self.file},
    };
}

// preflight.rs:122-132
struct preflight_diagnostic preflight_source_diagnostic(struct compile_error error, struct slice path) {
    struct slice file = error.file.some ? error.file.value : path;
    struct slice canonical = {};
    struct file_error ignored = {};
    if (path_canonical(file, &canonical, &ignored))
        file = canonical;
    return (struct preflight_diagnostic){.code = error.id, .file = file, .remedy = error.message};
}

// preflight.rs:206-219
bool legacy_setting_accepts(const struct legacy_setting *self, const struct json *value) {
    if (slice_is(self->kind, "string"))
        return value->kind == JSON_STRING;
    if (slice_is(self->kind, "number"))
        return value->kind == JSON_UNSIGNED || value->kind == JSON_SIGNED || value->kind == JSON_DOUBLE;
    if (slice_in(self->kind, "bool", "boolean"))
        return value->kind == JSON_BOOL;
    if (slice_is(self->kind, "integer"))
        return value->kind == JSON_UNSIGNED || value->kind == JSON_SIGNED;
    if (slice_is(self->kind, "object"))
        return value->kind == JSON_OBJECT;
    if (slice_is(self->kind, "array"))
        return value->kind == JSON_ARRAY;
    if (slice_is(self->kind, "env")) {
        struct json env = json_member(value, TEXT("env"));
        return value->kind == JSON_OBJECT && value->object.count == 1 && preflight_nonempty(&env).some;
    }
    return false;
}

// The name of a JSON value in serde's `invalid type` errors.
static struct slice requirements_unexpected(const struct json *value) {
    switch (value->kind) {
    case JSON_NULL:
        return TEXT("unit value");
    case JSON_BOOL:
        return format("boolean `{}`", value->boolean);
    case JSON_UNSIGNED:
        return format("integer `{}`", value->whole);
    case JSON_SIGNED:
        return format("integer `{}`", value->negative);
    case JSON_DOUBLE:
        return format("floating point `{}`", value->number);
    case JSON_STRING:
        return format("string {}", json_string(value->string));
    case JSON_ARRAY:
        return TEXT("sequence");
    case JSON_OBJECT:
        return TEXT("map");
    }
    UNREACHABLE("unknown JSON kind");
}

static bool requirements_invalid(const struct json *value, struct slice expected, struct slice *error) {
    *error = format("invalid type: {}, expected {}", requirements_unexpected(value), expected);
    return false;
}

static bool requirements_text(const struct json *value, struct slice *out, struct slice *error) {
    if (json_is_text(value, out))
        return true;
    return requirements_invalid(value, TEXT("a string"), error);
}

static bool requirements_optional_text(const struct json *value, struct slice_option *out,
                                       struct slice *error) {
    *out = (struct slice_option){};
    if (value->kind == JSON_NULL)
        return true;
    struct slice text = {};
    if (!requirements_text(value, &text, error))
        return false;
    *out = (struct slice_option){true, text};
    return true;
}

static bool requirements_texts(const struct json *value, struct slice_list *out, struct slice *error) {
    struct json_list *items = json_is_array(value);
    if (!items)
        return requirements_invalid(value, TEXT("a sequence"), error);
    struct json_list list = *items;
    EACH (item, list) {
        struct slice text = {};
        if (!requirements_text(item, &text, error))
            return false;
        PUSH(out, text);
    }
    return true;
}

static bool requirements_text_map(const struct json *value, struct slice_slice_map *out,
                                  struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("a map"), error);
    struct slice_json_map map = *members;
    EACH (member, map) {
        struct slice text = {};
        if (!requirements_text(&member->value, &text, error))
            return false;
        slice_slice_map_put(out, member->key, text);
    }
    return true;
}

static bool requirements_optional_u32(const struct json *value, struct u32_option *out, struct slice *error) {
    *out = (struct u32_option){};
    if (value->kind == JSON_NULL)
        return true;
    if (value->kind == JSON_UNSIGNED) {
        if (value->whole > UINT32_MAX) {
            *error = format("invalid value: integer `{}`, expected u32", value->whole);
            return false;
        }
        *out = (struct u32_option){true, (uint32_t)value->whole};
        return true;
    }
    if (value->kind == JSON_SIGNED) {
        *error = format("invalid value: integer `{}`, expected u32", value->negative);
        return false;
    }
    return requirements_invalid(value, TEXT("u32"), error);
}

// The fields of a struct of text, read as serde reads one: each entry in key order, then the first
// field that is missing, in declaration order.
static bool requirements_fields(const struct slice_json_map *members, const struct slice *names,
                                struct slice *values, uint32_t count, struct slice *error) {
    bool found[2] = {};
    struct slice_json_map map = *members;
    EACH (member, map)
        for (uint32_t i = 0; i < count; i++)
            if (slice_equal(member->key, names[i])) {
                if (!requirements_text(&member->value, &values[i], error))
                    return false;
                found[i] = true;
            }
    for (uint32_t i = 0; i < count; i++)
        if (!found[i]) {
            *error = format("missing field `{}`", names[i]);
            return false;
        }
    return true;
}

static bool requirements_operation(const struct json *value, struct preflight_operation *out,
                                   struct slice *error);

static bool requirements_grants(const struct json *value, struct grant_spec_list *out, struct slice *error);

// A `GrantSpec`, an internally tagged enum: `kind` names the variant, the other entries are its fields.
static bool requirements_grant(const struct json *value, struct grant_spec *out, struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("internally tagged enum GrantSpec"), error);
    struct json *tag = json_get(value, TEXT("kind"));
    if (!tag) {
        *error = TEXT("missing field `kind`");
        return false;
    }
    struct slice kind = {};
    if (!json_is_text(tag, &kind))
        return requirements_invalid(tag, TEXT("variant identifier"), error);
    struct slice values[2] = {};
    if (slice_is(kind, "capability")) {
        static const struct slice NAMES[] = {TEXT("name")};
        if (!requirements_fields(members, NAMES, values, 1, error))
            return false;
        *out = (struct grant_spec){.kind = GRANT_SPEC_CAPABILITY, .capability = {values[0]}};
        return true;
    }
    if (slice_is(kind, "path-prefix") || slice_is(kind, "url-origin")) {
        static const struct slice NAMES[] = {TEXT("capability"), TEXT("arg")};
        if (!requirements_fields(members, NAMES, values, 2, error))
            return false;
        if (slice_is(kind, "path-prefix"))
            *out = (struct grant_spec){.kind = GRANT_SPEC_PATH_PREFIX, .path_prefix = {values[0], values[1]}};
        else
            *out = (struct grant_spec){.kind = GRANT_SPEC_URL_ORIGIN, .url_origin = {values[0], values[1]}};
        return true;
    }
    *error = format("unknown variant `{}`, expected one of `capability`, `path-prefix`, `url-origin`", kind);
    return false;
}

static bool requirements_grants(const struct json *value, struct grant_spec_list *out, struct slice *error) {
    struct json_list *items = json_is_array(value);
    if (!items)
        return requirements_invalid(value, TEXT("a sequence"), error);
    struct json_list list = *items;
    EACH (item, list) {
        struct grant_spec grant = {};
        if (!requirements_grant(item, &grant, error))
            return false;
        PUSH(out, grant);
    }
    return true;
}

// An `Operation`: a name, and the grants it needs.
static bool requirements_operation(const struct json *value, struct preflight_operation *out,
                                   struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("struct Operation"), error);
    bool has_name = false;
    struct slice_json_map map = *members;
    EACH (member, map) {
        if (slice_is(member->key, "name")) {
            if (!requirements_text(&member->value, &out->name, error))
                return false;
            has_name = true;
        } else if (slice_is(member->key, "grants")) {
            if (!requirements_grants(&member->value, &out->grants, error))
                return false;
        }
    }
    if (!has_name) {
        *error = TEXT("missing field `name`");
        return false;
    }
    return true;
}

static bool requirements_operations(const struct json *value, struct preflight_operation_list *out,
                                    struct slice *error) {
    struct json_list *items = json_is_array(value);
    if (!items)
        return requirements_invalid(value, TEXT("a sequence"), error);
    struct json_list list = *items;
    EACH (item, list) {
        struct preflight_operation operation = {};
        if (!requirements_operation(item, &operation, error))
            return false;
        PUSH(out, operation);
    }
    return true;
}

// A `ModuleOperation`: an `Operation` and the slice it runs in.
static bool requirements_module_operation(const struct json *value, struct module_operation *out,
                                          struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("struct ModuleOperation"), error);
    bool has_slice = false;
    struct slice_json_map map = *members;
    EACH (member, map)
        if (slice_is(member->key, "slice")) {
            if (!requirements_text(&member->value, &out->slice, error))
                return false;
            has_slice = true;
        }
    if (!has_slice) {
        *error = TEXT("missing field `slice`");
        return false;
    }
    return requirements_operation(value, &out->operation, error);
}

static bool requirements_module_operations(const struct json *value, struct module_operation_list *out,
                                           struct slice *error) {
    struct json_list *items = json_is_array(value);
    if (!items)
        return requirements_invalid(value, TEXT("a sequence"), error);
    struct json_list list = *items;
    EACH (item, list) {
        struct module_operation operation = {};
        if (!requirements_module_operation(item, &operation, error))
            return false;
        PUSH(out, operation);
    }
    return true;
}

// A `LegacySetting`: its `type` is required; `required` takes any value.
static bool requirements_legacy_setting(const struct json *value, struct legacy_setting *out,
                                        struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("struct LegacySetting"), error);
    bool has_kind = false;
    struct slice_json_map map = *members;
    EACH (member, map) {
        if (slice_is(member->key, "required")) {
            out->required = json_clone(member->value);
        } else if (slice_is(member->key, "missing")) {
            if (!requirements_optional_text(&member->value, &out->missing, error))
                return false;
        } else if (slice_is(member->key, "type")) {
            if (!requirements_text(&member->value, &out->kind, error))
                return false;
            has_kind = true;
        }
    }
    if (!has_kind) {
        *error = TEXT("missing field `type`");
        return false;
    }
    return true;
}

static bool requirements_legacy_config(const struct json *value,
                                       struct slice_slice_legacy_setting_map_map *out, struct slice *error) {
    struct slice_json_map *packages = json_is_object(value);
    if (!packages)
        return requirements_invalid(value, TEXT("a map"), error);
    struct slice_json_map map = *packages;
    EACH (package, map) {
        struct slice_json_map *settings = json_is_object(&package->value);
        if (!settings)
            return requirements_invalid(&package->value, TEXT("a map"), error);
        struct slice_json_map setting_map = *settings;
        struct slice_legacy_setting_map by_name = {};
        EACH (entry, setting_map) {
            struct legacy_setting setting = {};
            if (!requirements_legacy_setting(&entry->value, &setting, error))
                return false;
            slice_legacy_setting_map_put(&by_name, entry->key, setting);
        }
        slice_slice_legacy_setting_map_map_put(out, package->key, by_name);
    }
    return true;
}

// A `Requirements`: every field has a default, so only the types are checked.
static bool requirements_requirements(const struct json *value, struct requirements *out,
                                      struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("struct Requirements"), error);
    struct slice_json_map map = *members;
    EACH (member, map) {
        if (slice_is(member->key, "grants")) {
            if (!requirements_grants(&member->value, &out->grants, error))
                return false;
        } else if (slice_is(member->key, "requiredConfigKeys")) {
            if (!requirements_texts(&member->value, &out->required_config_keys, error))
                return false;
        } else if (slice_is(member->key, "usageDescriptions")) {
            if (!requirements_texts(&member->value, &out->usage_descriptions, error))
                return false;
        } else if (slice_is(member->key, "androidPermissions")) {
            if (!requirements_texts(&member->value, &out->android_permissions, error))
                return false;
        } else if (slice_is(member->key, "targetRefusals")) {
            if (!requirements_text_map(&member->value, &out->target_refusals, error))
                return false;
        }
    }
    return true;
}

static bool requirements_requirements_map(const struct json *value, struct slice_requirements_map *out,
                                          struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("a map"), error);
    struct slice_json_map map = *members;
    EACH (member, map) {
        struct requirements entry = {};
        if (!requirements_requirements(&member->value, &entry, error))
            return false;
        slice_requirements_map_put(out, member->key, entry);
    }
    return true;
}

// An `InterfaceRequirements`: `config` and `operations` are optional.
static bool requirements_interface(const struct json *value, struct interface_requirements *out,
                                   struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("struct InterfaceRequirements"), error);
    struct slice_json_map map = *members;
    EACH (member, map) {
        if (slice_is(member->key, "config")) {
            if (!requirements_legacy_config(&member->value, &out->config, error))
                return false;
        } else if (slice_is(member->key, "operations")) {
            if (!requirements_operations(&member->value, &out->operations, error))
                return false;
        }
    }
    return true;
}

// A `ModuleRequirements`: `operations`, `slices` and `targetRefusals` are required.
static bool requirements_module(const struct json *value, struct module_requirements *out,
                                struct slice *error) {
    struct slice_json_map *members = json_is_object(value);
    if (!members)
        return requirements_invalid(value, TEXT("struct ModuleRequirements"), error);
    bool has_operations = false, has_slices = false, has_refusals = false;
    struct slice_json_map map = *members;
    EACH (member, map) {
        if (slice_is(member->key, "pushRequirementLine")) {
            if (!requirements_optional_u32(&member->value, &out->push_requirement_line, error))
                return false;
        } else if (slice_is(member->key, "operations")) {
            if (!requirements_module_operations(&member->value, &out->operations, error))
                return false;
            has_operations = true;
        } else if (slice_is(member->key, "config")) {
            if (!requirements_legacy_config(&member->value, &out->config, error))
                return false;
        } else if (slice_is(member->key, "slices")) {
            if (!requirements_requirements_map(&member->value, &out->slices, error))
                return false;
            has_slices = true;
        } else if (slice_is(member->key, "targetRefusals")) {
            if (!requirements_text_map(&member->value, &out->target_refusals, error))
                return false;
            has_refusals = true;
        } else if (slice_is(member->key, "targetRequirements")) {
            if (!requirements_requirements_map(&member->value, &out->target_requirements, error))
                return false;
        }
    }
    if (!has_operations) {
        *error = TEXT("missing field `operations`");
        return false;
    }
    if (!has_slices) {
        *error = TEXT("missing field `slices`");
        return false;
    }
    if (!has_refusals) {
        *error = TEXT("missing field `targetRefusals`");
        return false;
    }
    return true;
}

// The first of the entry's `source`, `send` and `event` that is text: the name of a requirement.
static bool requirements_entry_name(const struct json *entry, struct slice *name) {
    static const struct slice KINDS[] = {TEXT("source"), TEXT("send"), TEXT("event")};
    for (uint32_t i = 0; i < 3; i++) {
        struct json member = json_member(entry, KINDS[i]);
        if (json_is_text(&member, name))
            return true;
    }
    return false;
}

// The alternatives of an entry's unconditional grant: a text, an object's `line` unless it has a
// condition, or the texts of a list.
static struct slice_list requirements_alternatives(const struct json *unconditional) {
    struct slice_list out = {};
    struct slice text = {};
    if (json_is_text(unconditional, &text))
        PUSH(&out, text);
    struct slice_json_map *object = json_is_object(unconditional);
    if (object) {
        static const struct slice CONDITIONS[] = {TEXT("matches"), TEXT("when"), TEXT("omitted"),
                                                  TEXT("refuse")};
        bool conditional = false;
        for (uint32_t i = 0; i < 4; i++)
            conditional |= json_get(unconditional, CONDITIONS[i]) != nullptr;
        struct json *line = conditional ? nullptr : json_get(unconditional, TEXT("line"));
        if (line && json_is_text(line, &text))
            PUSH(&out, text);
    }
    struct json_list *items = json_is_array(unconditional);
    if (items) {
        struct json_list list = *items;
        EACH (item, list)
            if (json_is_text(item, &text))
                PUSH(&out, text);
    }
    return out;
}

// preflight.rs:223-272
bool package_requirements_interface(const struct json *declaration, struct package_requirements *out,
                                    struct slice *error) {
    struct interface_requirements requirements = {};
    struct slice detail = {};
    if (!requirements_interface(declaration, &requirements, &detail)) {
        *error = format("repair the interface requirements: {}", detail);
        return false;
    }
    struct json names_value = json_member(declaration, TEXT("names"));
    struct json_list *names = json_is_array(&names_value);
    if (names) {
        struct json_list list = *names;
        EACH (entry, list) {
            struct slice name = {};
            if (!requirements_entry_name(entry, &name))
                continue;
            // An entry without its own `grants` has the interface's; an explicit empty list opts out.
            struct json grants = json_member(declaration, TEXT("grants"));
            struct json *own = json_get(entry, TEXT("grants"));
            if (own)
                grants = *own;
            // Only an unqualified wildcard applies to every call.
            struct json wildcard = {};
            const struct json *unconditional = &grants;
            if (grants.kind == JSON_OBJECT) {
                wildcard = json_member(&grants, TEXT("*"));
                unconditional = &wildcard;
            }
            struct slice_list alternatives = requirements_alternatives(unconditional);
            if (alternatives.count)
                PUSH(&requirements.operations,
                     ((struct preflight_operation){.name = name, .alternatives = alternatives}));
        }
    }
    *out = (struct package_requirements){.kind = PACKAGE_REQUIREMENTS_INTERFACE, .interface = requirements};
    return true;
}

// preflight.rs:274-282
// A selected provider's requirements for the operations its interface
// reaches. Its settings are the interface's, which the packager passes.
bool package_requirements_provider(const struct json *declaration, struct package_requirements *out,
                                   struct slice *error) {
    if (!package_requirements_interface(declaration, out, error))
        return false;
    out->interface.config.count = 0;
    return true;
}

// preflight.rs:284-290
struct preflight_operation_ref_list package_requirements_operations(const struct package_requirements *self) {
    struct preflight_operation_ref_list out = {};
    if (self->kind == PACKAGE_REQUIREMENTS_MODULE) {
        for (uint32_t i = 0; i < self->module.operations.count; i++)
            PUSH(&out, &self->module.operations.at[i].operation);
    } else {
        for (uint32_t i = 0; i < self->interface.operations.count; i++)
            PUSH(&out, &self->interface.operations.at[i]);
    }
    return out;
}

// preflight.rs:293-300
bool package_requirements_refuses(const struct package_requirements *self, struct slice slice,
                                  struct slice target) {
    if (self->kind != PACKAGE_REQUIREMENTS_MODULE)
        return false;
    const struct module_requirements *module = &self->module;
    const struct requirements *entry = slice_requirements_map_get(module->slices, slice);
    return slice_slice_map_has(module->target_refusals, target)
           || (entry && slice_slice_map_has(entry->target_refusals, target));
}

// preflight.rs:302-307
struct slice_slice_legacy_setting_map_map package_requirements_config(
    const struct package_requirements *self) {
    return self->kind == PACKAGE_REQUIREMENTS_MODULE ? self->module.config : self->interface.config;
}

// preflight.rs:310-331
bool preflight_admits_source(struct slice package, struct slice group, struct slice name) {
    if (slice_starts(package, TEXT("local/")))
        return true;
    if (slice_equal(group, TEXT("views"))) {
        if (slice_equal(package, MAPS_PACKAGE_ID))
            return true;
        const struct standard_view *view = local_standard_view(package);
        if (view && slice_equal(view->name, name))
            return true;
    }
    if (slice_equal(package, SHADER_PACKAGE_ID) && slice_equal(group, TEXT("views"))
        && slice_equal(name, SURFACE))
        return true;
    if (!slice_equal(group, TEXT("streams")))
        return false;
    return (slice_equal(package, CLIPBOARD_PACKAGE_ID) && slice_equal(name, CLIPBOARD_CHANGES))
           || (slice_equal(package, DEVICE_PACKAGE_ID) && slice_equal(name, DEVICE_CHANGES))
           || (slice_equal(package, LOCAL_NETWORK_PACKAGE_ID) && slice_equal(name, NEARBY))
           || (slice_equal(package, MEDIA_PACKAGE_ID)
               && (slice_equal(name, MEDIA_LEVEL) || slice_equal(name, PLAYBACK_LEVEL)))
           || (slice_equal(package, NOTIFICATIONS) && slice_equal(name, PUSH_EVENTS));
}

// preflight.rs:334-348
bool module_requirements_read(const struct json *value, struct module_requirements *out,
                              struct slice *error) {
    struct slice detail = {};
    if (!requirements_module(value, out, &detail)) {
        *error = format("repair the module-schema admission metadata: {}", detail);
        return false;
    }
    struct json name_value = json_member(value, TEXT("name"));
    struct slice package = {};
    json_is_text(&name_value, &package);
    static const struct slice FIELDS[] = {TEXT("streams"), TEXT("publishedValues"), TEXT("views")};
    for (uint32_t i = 0; i < 3; i++) {
        struct json rows_value = json_member(value, FIELDS[i]);
        struct slice_json_map *rows = json_is_object(&rows_value);
        if (!rows)
            continue;
        struct slice_json_map map = *rows;
        EACH (row, map) {
            if (!preflight_admits_source(package, FIELDS[i], row->key))
                continue;
            struct module_operation operation = {};
            if (!requirements_module_operation(&row->value, &operation, &detail)) {
                *error = format("repair the module-schema admission metadata: {}", detail);
                return false;
            }
            PUSH(&out->operations, operation);
        }
    }
    return true;
}

// preflight.rs:351-383
struct preflight_diagnostic_list preflight_declaration_issues(struct slice path,
                                                              const struct json *declaration,
                                                              struct slice_option shape_error) {
    struct preflight_diagnostic_list diagnostics = {};
    struct issues issues = issues_new(path, &diagnostics);
    if (shape_error.some)
        issues_add(&issues, TEXT("contract-use-declaration"), TEXT("/shapes"), shape_error.value);
    struct json operations_value = json_member(declaration, TEXT("operations"));
    struct json_list *operations = json_is_array(&operations_value);
    struct json slices = json_member(declaration, TEXT("slices"));
    for (uint32_t index = 0; operations && index < operations->count; index++) {
        const struct json *operation = &operations->at[index];
        struct json slice_value = json_member(operation, TEXT("slice"));
        struct slice slice_name = {};
        if (json_is_text(&slice_value, &slice_name) && json_get(&slices, slice_name))
            continue;
        struct json name = json_member(operation, TEXT("name"));
        issues_add(&issues, TEXT("contract-use-declaration"), format("/operations/{}/slice", index),
                   format("Name a declared slice for operation {} instead of {}.", json_print(name),
                          json_print(slice_value)));
    }
    return diagnostics;
}

// preflight.rs:392-422
// A roster entry keeps its authored position even though both spellings
// mean a package name with per-target settings.
struct slice_package_entry_map preflight_roster(const struct json *packages) {
    struct slice_package_entry_map roster = {};
    struct json_list *names = json_is_array(packages);
    if (names) {
        for (uint32_t index = 0; index < names->count; index++) {
            struct slice name = {};
            if (json_is_text(&names->at[index], &name))
                slice_package_entry_map_put(&roster, name,
                                            (struct package_entry){format("/packages/{}", index), nullptr});
        }
        return roster;
    }
    struct slice_json_map *members = json_is_object(packages);
    if (members) {
        struct slice_json_map map = *members;
        for (uint32_t index = 0; index < map.count; index++) {
            struct slice name = map.at[index].key;
            slice_package_entry_map_put(
                &roster, name,
                (struct package_entry){format("/packages/{}", preflight_segment(name)),
                                       &map.at[index].value});
        }
    }
    return roster;
}

// preflight.rs:424-426
bool preflight_lists_package(const struct manifest *manifest, struct slice name) {
    struct json packages = json_member(&manifest->json, TEXT("packages"));
    return slice_package_entry_map_has(preflight_roster(&packages), name);
}

// preflight.rs:430-442
struct slice_list preflight_selected_targets(const struct json *manifest, struct slice_option target) {
    struct slice_list out = {};
    if (target.some) {
        PUSH(&out, target.value);
        return out;
    }
    struct json host = json_member(manifest, TEXT("host"));
    struct slice_json_map *hosts = json_is_object(&host);
    for (uint32_t i = 0; i < MODULE_TARGETS.count; i++)
        if (hosts && slice_json_map_has(*hosts, MODULE_TARGETS.at[i]))
            PUSH(&out, MODULE_TARGETS.at[i]);
    return out;
}

// preflight.rs:465-471
struct slice_set preflight_unused_packages(const struct manifest *manifest, struct slice_set used) {
    struct json packages = json_member(&manifest->json, TEXT("packages"));
    struct slice_package_entry_map roster = preflight_roster(&packages);
    struct slice_set unused = {};
    for (uint32_t i = 0; i < roster.count; i++) {
        struct slice name = roster.at[i].key;
        if (!slice_starts(name, TEXT("local/")) && !slice_set_has(used, name))
            slice_set_add(&unused, name);
    }
    return unused;
}
