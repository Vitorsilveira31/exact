// modules/schema/src/local.rs
#include "modules.h"

#define REMINDER_PATH TEXT("tapUrl")

static const struct slice LOCAL_PROVIDER_NAMES_1[] = {
    MEDIA_PACKAGE_ID,         NOTIFICATIONS,       MAPS_PACKAGE_ID,
    WEBVIEW_PACKAGE_ID,       BROWSER_PACKAGE_ID,  CLIPBOARD_PACKAGE_ID,
    CONTACTS_PACKAGE_ID,      DEVICE_PACKAGE_ID,   LOCAL_AUTH_PACKAGE_ID,
    LOCAL_NETWORK_PACKAGE_ID, LOCATION_PACKAGE_ID, DICTIONARY_PACKAGE_ID,
    PASSKEYS_PACKAGE_ID,      SCANNER_PACKAGE_ID,  TRANSLATION_PACKAGE_ID,
};
static const struct slice_list LOCAL_PROVIDER_NAMES = {(void *)LOCAL_PROVIDER_NAMES_1, 15, 0};

// Whether a byte is one of the characters of `set`, a NUL-terminated list.
static bool vapid_byte_in(uint8_t byte, const char *set) {
    for (const char *p = set; *p; p++)
        if ((uint8_t)*p == byte)
            return true;
    return false;
}

// local.rs:442-498
bool workspace_visit(struct workspace *self, struct slice id, struct slice *error) {
    if (slice_local_interface_map_has(self->cache, id))
        return true;
    struct slice slug;
    if (!local_slug(id, &slug, error))
        return false;
    if (!local_listed(&self->manifest, id)) {
        *error = format("app.json: add {} to packages", id);
        return false;
    }
    if (slice_list_has(self->stack, id)) {
        *error = format("module import cycle: {} -> {}", slice_join(self->stack, TEXT(" -> ")), id);
        return false;
    }
    if (self->stack.count >= 64) {
        *error = TEXT("module type import depth exceeds 64");
        return false;
    }
    PUSH(&self->stack, id);
    struct slice root, file;
    if (!linked_module(self->app, slug, self->bound, &root, error))
        return false;
    if (!local_child(root, TEXT("module.contract"), &file, error))
        return false;
    slice_set_add(&self->consulted, file);
    struct slice text;
    struct file_error read_error;
    if (!file_read_text(file, &text, &read_error)) {
        *error = format("{}: {}", file, read_error.text);
        return false;
    }
    struct local_interface_use_decl_list_pair parsed = {};
    struct slice parse_error;
    if (!parse_read(text, id, &parsed, &parse_error)) {
        *error = format("{}: {}", file, parse_error);
        return false;
    }
    struct local_interface unit = parsed.first;
    EACH (import, parsed.second) {
        if (!workspace_visit(self, import->path, error))
            return false;
        const struct local_interface *other = slice_local_interface_map_get(self->cache, import->path);
        EACH (n, import->names) {
            if (n->alias.some) {
                *error = format("{}: use the original type name {}", file, n->name);
                return false;
            }
            struct slice shape_error;
            if (!local_import_shapes(&unit, other, n->name, &shape_error)) {
                *error = format("{}: {}", file, shape_error);
                return false;
            }
        }
    }
    EACH (target, MODULES_TARGET_ALL) {
        PUSH(&unit.schema.providers.at[0].targets, ((struct target_support){
                                                       .target = *target,
                                                       .supported = false,
                                                       .min_os = {},
                                                       .binding = {},
                                                       .refusal_reason = {true, TEXT("interface only")},
                                                       .predicates = {},
                                                       .receipt_class = RECEIPT_CLASS_UNATTENDED,
                                                   }));
    }
    struct schema_error_list errors = {};
    if (!module_schema_validate(&unit.schema, &errors)) {
        *error = format("{}: {}", file, schema_error_text(&errors.at[0]));
        return false;
    }
    POP(&self->stack);
    slice_local_interface_map_put(&self->cache, id, unit);
    return true;
}

// `object[key]` as serde_json's IndexMut gives it: a missing member is added as null, and a null
// becomes an object when it is indexed.
static struct json *index_mut(struct json *object, struct slice key) {
    struct json *found = json_get(object, key);
    if (!found) {
        json_set(object, key, json_null());
        found = json_get(object, key);
    }
    return found;
}

static struct json optional_u32(struct u32_option x) {
    return x.some ? json_u64(x.value) : json_null();
}

static struct json optional_i64(struct i64_option x) {
    return x.some ? json_i64(x.value) : json_null();
}

static struct json optional_f64(struct f64_option x) {
    return x.some ? json_f64(x.value) : json_null();
}

// The serde form of a `TypeRef`: the variant in kebab case under `kind`, then its fields. Fields
// keep their Rust names, and an absent option is null.
static struct json type_ref_json(const struct type_ref *t) {
    switch (t->kind) {
    case TYPE_REF_ID:
        return OBJECT({TEXT("kind"), json_text(TEXT("id"))}, {TEXT("entity"), json_text(t->id.entity)});
    case TYPE_REF_UNIT:
        return OBJECT({TEXT("kind"), json_text(TEXT("unit"))});
    case TYPE_REF_BOOL:
        return OBJECT({TEXT("kind"), json_text(TEXT("bool"))});
    case TYPE_REF_INT:
        return OBJECT({TEXT("kind"), json_text(TEXT("int"))}, {TEXT("min"), optional_i64(t->int_.min)},
                      {TEXT("max"), optional_i64(t->int_.max)});
    case TYPE_REF_FLOAT:
        return OBJECT({TEXT("kind"), json_text(TEXT("float"))}, {TEXT("min"), optional_f64(t->float_.min)},
                      {TEXT("max"), optional_f64(t->float_.max)});
    case TYPE_REF_STRING:
        return OBJECT({TEXT("kind"), json_text(TEXT("string"))},
                      {TEXT("max_bytes"), optional_u32(t->string.max_bytes)});
    case TYPE_REF_BYTES:
        return OBJECT({TEXT("kind"), json_text(TEXT("bytes"))},
                      {TEXT("max_bytes"), optional_u32(t->bytes.max_bytes)});
    case TYPE_REF_OPTION:
        return OBJECT({TEXT("kind"), json_text(TEXT("option"))},
                      {TEXT("inner"), type_ref_json(t->option.inner)});
    case TYPE_REF_LIST:
        return OBJECT({TEXT("kind"), json_text(TEXT("list"))}, {TEXT("item"), type_ref_json(t->list.item)},
                      {TEXT("max_len"), optional_u32(t->list.max_len)});
    case TYPE_REF_HANDLE:
        return OBJECT({TEXT("kind"), json_text(TEXT("handle"))},
                      {TEXT("handle_kind"), json_text(t->handle.handle_kind)},
                      {TEXT("borrowed"), json_bool(t->handle.borrowed)});
    case TYPE_REF_NAMED:
        return OBJECT({TEXT("kind"), json_text(TEXT("named"))}, {TEXT("name"), json_text(t->named.name)});
    }
    UNREACHABLE("every TypeRef kind is written");
}

static struct json published_value_json(const struct published_value_decl *v) {
    return OBJECT({TEXT("name"), json_text(v->name)}, {TEXT("slice"), json_text(v->slice)},
                  {TEXT("type"), type_ref_json(&v->ty)}, {TEXT("doc"), json_text(v->doc)});
}

static struct json origins_json(struct slice_slice_map origins) {
    struct json object = json_object();
    EACH (e, origins)
        json_set(&object, e->key, json_text(e->value));
    return object;
}

static struct json props_json(struct slice_json_map props) {
    struct json object = json_object();
    EACH (e, props)
        json_set(&object, e->key, e->value);
    return object;
}

// local.rs:507-522
bool local_declaration(struct slice app, struct slice package_id, struct slice *out, struct slice *error) {
    struct local_interface_slice_list_pair read = {};
    if (!workspace_read(app, package_id, &read, error))
        return false;
    struct local_interface *unit = &read.first;
    struct slice export_text;
    if (!export_declaration_json(&unit->schema, &export_text, error))
        return false;
    struct json doc = {};
    struct slice parse_error;
    if (!json_parse(export_text, &doc, &parse_error)) {
        *error = parse_error;
        return false;
    }
    json_set(&doc, TEXT("shapeOrigins"), origins_json(unit->origins));
    if (unit->push_line.some)
        json_set(&doc, TEXT("pushRequirementLine"), json_u64(unit->push_line.value));
    EACH (e, unit->defaults) {
        struct json *view = index_mut(index_mut(&doc, TEXT("views")), e->key);
        json_set(view, TEXT("defaults"), props_json(e->value));
    }
    EACH (v, unit->schema.published_values)
        json_set(index_mut(&doc, TEXT("publishedValues")), v->name, published_value_json(v));
    *out = json_print_pretty(doc);
    return true;
}

// local.rs:530-536
bool local_inputs_within(struct slice app, struct slice package_id, struct slice_option bound,
                         struct slice_list *out, struct slice *error) {
    struct local_interface_slice_list_pair read = {};
    if (!workspace_read_within(app, package_id, MODULES_TARGET_ALL, bound, &read, error))
        return false;
    *out = read.second;
    return true;
}

// local.rs:635-674
bool local_check_operation_modes(const struct plan *plan, const struct module_schema *schema, struct slice *error) {
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), schema->package_id))
            continue;
        struct slice name = plan_str(plan, row->declared);
        bool matched = false;
        if (row->live) {
            EACH (stream, schema->streams)
                matched |= slice_equal(stream->name, name);
        } else {
            if (row->send && slice_contains(name, TEXT(".")))
                continue;
            bool published = false;
            if (!row->send) {
                struct json metadata;
                if (!json_parse(plan_str(plan, row->substitute), &metadata, error)) {
                    *error = format("{}.{}: {}", schema->package_id, name, *error);
                    return false;
                }
                published = json_equal(json_member(&metadata, TEXT("publishedValue")), json_bool(true));
            }
            if (published) {
                EACH (value, schema->published_values)
                    matched |= slice_equal(value->name, name);
            } else {
                EACH (op, schema->operations)
                    matched |= slice_equal(op->name, name) && op->read_only != row->send;
            }
        }
        if (!matched) {
            *error = format("{}.{} is missing or has a different call mode. "
                            "Recompile the app with its current module.contract", schema->package_id, name);
            return false;
        }
    }
    return true;
}

// local.rs:682-689
bool local_vapid_encoding(struct slice key) {
    if (key.length != 87 || key.at[0] != 'B' || (uint8_t)key.at[1] < 'A' || (uint8_t)key.at[1] > 'P')
        return false;
    for (uint32_t i = 0; i < key.length; i++) {
        uint8_t byte = key.at[i];
        if (!is_ascii_alphanumeric(byte) && byte != '-' && byte != '_')
            return false;
    }
    return vapid_byte_in((uint8_t)key.at[86], "AEIMQUYcgkosw048");
}

// local.rs:702-709
bool local_records_presence(struct slice package, struct slice option) {
    if (slice_equal(package, CLIPBOARD_PACKAGE_ID))
        return slice_list_has(CLIPBOARD_OPTIONS, option);
    if (slice_equal(package, MEDIA_PACKAGE_ID))
        return slice_list_has(VIDEO_OPTIONS, option);
    if (slice_equal(package, NOTIFICATIONS))
        return slice_equal(option, REMINDER_PATH) || slice_list_has(REMINDER_TIMES, option);
    return false;
}

// local.rs:712-715
bool local_passes(struct slice substitute, struct slice option) {
    struct json value = {};
    struct slice error;
    if (!json_parse(substitute, &value, &error))
        return false;
    struct json declared = json_member(&value, TEXT("declared"));
    struct json flags = json_member(&declared, option);
    struct json *first = json_at(&flags, 0);
    bool passed = false;
    return first && json_is_bool(first, &passed) && passed;
}

// local.rs:719-729
struct slice local_without_clipboard_options(struct slice substitute) {
    struct json value = {};
    struct slice error;
    if (!json_parse(substitute, &value, &error))
        return substitute;
    struct slice parts[] = {TEXT("bounds"), TEXT("schemaWire")};
    for (size_t i = 0; i < 2; i++) {
        struct json *part = json_get(&value, parts[i]);
        struct slice_json_map *fields = part ? json_is_object(part) : nullptr;
        if (fields)
            RETAIN(entry, fields, !slice_list_has(CLIPBOARD_OPTIONS, entry->key));
    }
    return json_print(value);
}

// local.rs:732-737
bool local_reminds_with(const struct plan *plan, struct slice option) {
    EACH (m, plan->modules) {
        if (slice_equal(local_provider_interface(plan_str(plan, m->package)), NOTIFICATIONS)
            && local_passes(plan_str(plan, m->substitute), option))
            return true;
    }
    return false;
}

// local.rs:739-741
bool local_routed_reminders(const struct plan *plan) {
    return local_reminds_with(plan, REMINDER_PATH);
}

// local.rs:752-773
struct slice local_provider_interface(struct slice id) {
    struct slice name;
    if (!slice_strip_prefix(id, TEXT("local/"), &name))
        return id;
    return slice_list_has(LOCAL_PROVIDER_NAMES, name) ? name : id;
}

// local.rs:827-834
void local_bind_provider(struct module_decl *m) {
    // The host writes plain text itself. A plan keeps one package for each extension, so the
    // provider needs its own.
    if (slice_equal(m->package, CLIPBOARD_PACKAGE_ID))
        m->extension = TEXT("clipboard-calls");
    m->package = format("local/{}", m->package);
}

// local.rs:836-848
void local_bind_native_calls(struct ast_file *file, struct slice target) {
    EACH (m, file->modules) {
        struct slice_option request_slice = local_request_slice(m->request);
        // The compiler leaves a write of the text alone to the host.
        bool host_write = slice_equal(m->package, CLIPBOARD_PACKAGE_ID)
                          && slice_equal(m->declared, WRITE_TEXT) && m->options.count == 1;
        if (!host_write && request_slice.some
            && local_links_call(m->package, request_slice.value, m->declared, target))
            local_bind_provider(m);
    }
}

// local.rs:851-854
struct slice_option local_request_slice(struct slice request) {
    struct slice rest, name, digest;
    if (!slice_strip_prefix(request, TEXT("schema:"), &rest))
        return (struct slice_option){};
    if (!slice_split_once(rest, TEXT(":"), &name, &digest))
        return (struct slice_option){};
    return (struct slice_option){true, name};
}

// local.rs:862-908
bool local_links_call(struct slice package, struct slice slice, struct slice declared, struct slice target) {
    if (slice_equal(package, MEDIA_PACKAGE_ID)) {
        if (slice_equal(slice, VIDEO) && slice_equal(declared, MUTE_VIDEO))
            return slice_is(target, "ios");
        if (slice_equal(slice, VIDEO)
            && slice_list_has(LIST_OF(struct slice_list, START_VIDEO, STOP_VIDEO), declared))
            return slice_in(target, "ios", "android");
        if (slice_equal(slice, PLAYBACK) && slice_equal(declared, PLAYBACK_LEVEL))
            return slice_in(target, "ios", "android");
        if (slice_equal(slice, MODULES_MEDIA_AUDIO)
            && slice_list_has(LIST_OF(struct slice_list, MODULES_MEDIA_START, MEDIA_STOP, MEDIA_LEVEL),
                              declared))
            return slice_in(target, "ios", "macos", "android");
    }
    if (slice_equal(package, BROWSER_PACKAGE_ID) && slice_equal(slice, BROWSER_CORE)
        && slice_equal(declared, OPEN))
        return slice_in(target, "ios", "macos", "android");
    if (slice_equal(package, DEVICE_PACKAGE_ID) && slice_equal(slice, DEVICE_CORE))
        return slice_in(target, "ios", "macos", "android");
    if (slice_equal(package, LOCAL_AUTH_PACKAGE_ID) && slice_equal(slice, LOCAL_AUTH_CORE))
        return slice_in(target, "ios", "macos", "android");
    if (slice_equal(package, LOCAL_NETWORK_PACKAGE_ID) && slice_equal(slice, LOCAL_NETWORK_CORE))
        return slice_in(target, "ios", "macos", "android");
    if (slice_equal(package, PASSKEYS_PACKAGE_ID))
        return slice_in(target, "ios", "macos", "android");
    if (slice_equal(package, CONTACTS_PACKAGE_ID) && slice_equal(slice, CONTACTS_CORE)
        && slice_equal(declared, SELECT))
        return slice_in(target, "ios", "android");
    if (slice_equal(package, LOCATION_PACKAGE_ID) && slice_equal(slice, LOCATION_CORE)
        && (slice_equal(declared, POSITION) || slice_equal(declared, PERMISSION)))
        return slice_in(target, "ios", "android");
    if (slice_equal(package, CLIPBOARD_PACKAGE_ID)) {
        if (slice_equal(slice, CLIPBOARD_CORE) && slice_equal(declared, READ_TEXT))
            return slice_in(target, "ios", "macos", "android", "linux");
        if (slice_equal(slice, CLIPBOARD_CORE) && slice_equal(declared, WRITE_TEXT))
            return slice_is(target, "android");
        if (slice_equal(slice, CLIPBOARD_CORE) && slice_equal(declared, WRITE_HTML))
            return slice_in(target, "android", "linux");
        if (slice_equal(slice, CLIPBOARD_LINK) && slice_equal(declared, WRITE_URL))
            return slice_is(target, "linux");
        if (slice_equal(slice, CLIPBOARD_KINDS) && slice_equal(declared, CLIPBOARD_CHANGES))
            return slice_is(target, "linux");
        if (slice_equal(slice, DETECT))
            return slice_in(target, "ios", "macos");
    }
    if (slice_equal(package, WEBVIEW_PACKAGE_ID) && slice_equal(slice, BROWSER))
        return slice_is(target, "macos");
    if (slice_equal(package, SCANNER_PACKAGE_ID))
        return slice_in(target, "ios", "android", "web");
    if (slice_equal(package, DICTIONARY_PACKAGE_ID) || slice_equal(package, TRANSLATION_PACKAGE_ID))
        return slice_in(target, "ios", "macos");
    if (slice_equal(package, NOTIFICATIONS)) {
        if (slice_is(slice, "local") && slice_equal(declared, SCHEDULE))
            return slice_in(target, "ios", "macos", "android", "linux");
        if (slice_is(slice, "dismiss") && slice_equal(declared, CANCEL))
            return slice_in(target, "ios", "macos", "android", "linux");
        if (slice_is(slice, "push")
            && (slice_equal(declared, SUBSCRIBE) || slice_equal(declared, UNSUBSCRIBE)))
            return slice_in(target, "ios", "android");
        if (slice_equal(slice, BADGE.first) && slice_list_has(BADGE.second, declared))
            return slice_in(target, "ios", "macos");
    }
    return false;
}
