// contract/cli/src/manifest.rs
#include "manifest-stream.h"

static struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_inspect_in(
    struct slice app_dir, struct active_policy *policy);
static struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_inspect_bytes(
    struct slice app_dir, struct slice path, struct u8_list_option_slice_result input);
static bool manifest_check_mail_client(const struct manifest *self, struct slice *error);
static bool manifest_generated_matches(struct u8_list_option authored, struct u8_list_option record);

// `value[key]`: the member, or null when `value` is not an object or lacks the key.
static struct json manifest_member(struct json value, struct slice key) {
    return json_member(&value, key);
}

// `read` of `Manifest::read_manifest`, as a result: `ok` holds the bytes or the absence.
static struct u8_list_option_slice_result manifest_read_result(struct active_policy *policy,
                                                               struct slice root, struct slice path) {
    struct u8_list_option_slice_result result = {};
    result.ok = manifest_read_manifest(policy, root, path, &result.value, &result.error);
    return result;
}

// Records a refusal of the part `at`, unless a diagnostic already points into that part.
static void manifest_record(struct issues *issues, struct slice at, bool ok, struct slice message) {
    if (ok)
        return;
    for (uint32_t i = 0; i < issues->diagnostics->count; i++)
        if (slice_starts(issues->diagnostics->at[i].pointer, at))
            return;
    issues_add(issues, TEXT("manifest-value"), at, message);
}

// The first resource of the file that reads the source `name`, and how many there are, up to two.
static uint32_t manifest_socket_owners(const struct ast_file *file, struct slice name,
                                       const struct resource_decl **first) {
    *first = nullptr;
    uint32_t count = 0;
    EACH (component, file->components)
        EACH (resource, component->resources)
            if (slice_equal(resource->source, name)) {
                if (!count)
                    *first = resource;
                if (++count == 2)
                    return count;
            }
    return count;
}

// A socket refusal: the lower error of the source's line.
static bool manifest_socket_refuse(struct lower_error *error, const struct source_decl *source,
                                   struct slice message) {
    *error = (struct lower_error){TEXT("source-line"), message, source->span};
    return false;
}

// The name of a JSON kind as serde's `Unexpected` shows it.
static struct slice manifest_unexpected(const struct json *value) {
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
        return format("string {:?}", value->string);
    case JSON_ARRAY:
        return TEXT("sequence");
    case JSON_OBJECT:
        return TEXT("map");
    }
    UNREACHABLE("unknown JSON kind");
}

static bool manifest_invalid(const struct json *value, struct slice expected, struct slice *error) {
    *error = format("invalid type: {}, expected {}", manifest_unexpected(value), expected);
    return false;
}

static bool manifest_string(const struct json *value, struct slice *out, struct slice *error) {
    if (json_is_text(value, out))
        return true;
    return manifest_invalid(value, TEXT("a string"), error);
}

static bool manifest_optional_string(const struct json *value, struct slice_option *out,
                                     struct slice *error) {
    if (value->kind == JSON_NULL) {
        *out = (struct slice_option){};
        return true;
    }
    struct slice text = {};
    if (!manifest_string(value, &text, error))
        return false;
    *out = (struct slice_option){true, text};
    return true;
}

static bool manifest_optional_u64(const struct json *value, struct u64_option *out, struct slice *error) {
    *out = (struct u64_option){};
    if (value->kind == JSON_NULL)
        return true;
    if (value->kind == JSON_UNSIGNED) {
        *out = (struct u64_option){true, value->whole};
        return true;
    }
    if (value->kind == JSON_SIGNED) {
        *error = format("invalid value: integer `{}`, expected u64", value->negative);
        return false;
    }
    return manifest_invalid(value, TEXT("u64"), error);
}

static bool manifest_bool(const struct json *value, bool *out, struct slice *error) {
    if (json_is_bool(value, out))
        return true;
    return manifest_invalid(value, TEXT("a boolean"), error);
}

// `EventStream` read from a JSON value as serde derives it, with `deny_unknown_fields`: the keys
// in key order, then the required field.
bool manifest_event_stream(const struct json *value, struct event_stream *out, struct slice *error) {
    if (value->kind != JSON_OBJECT)
        return manifest_invalid(value, TEXT("struct EventStream"), error);
    struct event_stream stream = {};
    bool has_event = false;
    EACH (entry, value->object) {
        struct slice key = entry->key;
        if (slice_is(key, "on_event")) {
            if (!manifest_string(&entry->value, &stream.on_event, error))
                return false;
            has_event = true;
        } else if (slice_is(key, "on_open")) {
            if (!manifest_optional_string(&entry->value, &stream.on_open, error))
                return false;
        } else if (slice_is(key, "on_end")) {
            if (!manifest_optional_string(&entry->value, &stream.on_end, error))
                return false;
        } else if (slice_is(key, "idle_ms")) {
            if (!manifest_optional_u64(&entry->value, &stream.idle_ms, error))
                return false;
        } else if (slice_is(key, "reconnect")) {
            if (!manifest_bool(&entry->value, &stream.reconnect, error))
                return false;
        } else {
            *error = format("unknown field `{}`, expected one of `on_event`, `on_open`, `on_end`, "
                            "`idle_ms`, `reconnect`",
                            key);
            return false;
        }
    }
    if (!has_event) {
        *error = TEXT("missing field `on_event`");
        return false;
    }
    *out = stream;
    return true;
}

// manifest.rs:271-281
bool manifest_read_manifest(struct active_policy *policy, struct slice root, struct slice path,
                            struct u8_list_option *out, struct slice *error) {
    struct u8_list bytes = {};
    struct file_error failure = {};
    if (workspace_policy_read_app_bytes(policy, root, path, &bytes, &failure)) {
        *out = (struct u8_list_option){true, bytes};
        return true;
    }
    if (failure.kind == FILE_NOT_FOUND) {
        *out = (struct u8_list_option){};
        return true;
    }
    *error = format("Read or repair the manifest: {}", failure.text);
    return false;
}

// manifest.rs:285-287
bool manifest_frame_health_core(const struct manifest *self) {
    struct json health = manifest_member(self->json, TEXT("frame_health"));
    return json_equal(manifest_member(health, TEXT("mode")), json_text(TEXT("core")));
}

// manifest.rs:338-345
struct slice_list manifest_data_actor(const struct manifest *self) {
    struct slice_list out = {};
    struct json sources = manifest_member(manifest_member(self->json, TEXT("dataActor")), TEXT("sources"));
    struct json_list *items = json_is_array(&sources);
    if (items) {
        EACH (item, *items) {
            struct slice source = {};
            if (json_is_text(item, &source))
                PUSH(&out, source);
        }
    }
    return out;
}

// manifest.rs:353-358
struct slice_list manifest_rust_drawing_keys(const struct manifest *self) {
    static const struct slice KEYS[] = {TEXT("worlds"), TEXT("surfaces")};
    struct slice_list out = {};
    for (size_t i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++) {
        struct json rows = manifest_member(self->json, KEYS[i]);
        struct slice_json_map *object = json_is_object(&rows);
        if (object && object->count)
            PUSH(&out, KEYS[i]);
    }
    return out;
}

// manifest.rs:361-370
bool manifest_admit_data_actor(const struct manifest *self, bool standalone_apple, bool development,
                               struct slice *error) {
    struct slice_list sources = manifest_data_actor(self);
    if (sources.count && !(standalone_apple && development)) {
        *error =
            TEXT("app.json/dataActor requires a standalone development build. Use the source CLI on a Mac "
                 "with Xcode and run `exact build ios --sdk simulator` or `exact build macos`. Release "
                 "builds refuse it. Remove dataActor for other products.");
        return false;
    }
    return true;
}

// manifest.rs:413-420
struct slice_list manifest_linked_locals(const struct manifest *self) {
    struct slice_list out = {};
    struct json link = manifest_member(self->json, TEXT("link"));
    struct json_list *items = json_is_array(&link);
    if (items) {
        EACH (item, *items) {
            struct slice id = {};
            if (json_is_text(item, &id) && slice_starts(id, TEXT("local/")))
                PUSH(&out, id);
        }
    }
    return out;
}

// manifest.rs:422-489
bool manifest_check_sockets(const struct manifest *self, const struct ast_file *file,
                            struct slice_option host, bool web, struct lower_error *error) {
    EACH (source, file->sources) {
        struct slice_option target = source_decl_socket_target(source);
        if (!source_decl_is_socket(source) && !target.some)
            continue;
        struct slice name = source->name;
        if (!web && !(host.some && slice_in(host.value, "ios", "macos")))
            return manifest_socket_refuse(
                error, source,
                format("WebSocket source `{}` requires the web publisher or an iOS or macOS build. "
                       "Use a separate HTTP source on this target.",
                       name));

        // The browser's constructor takes a URL and subprotocols.
        struct slice refused = {};
        bool found = false;
        EACH (line, source->lines) {
            struct source_word *first = line->words.count ? &line->words.at[0] : nullptr;
            if (!slice_is(line->key, "header") || !first)
                continue;
            if (first->kind != SOURCE_WORD_BARE && first->kind != SOURCE_WORD_QUOTED)
                continue;
            struct slice field = first->kind == SOURCE_WORD_BARE ? first->bare : first->quoted;
            if (slice_equal_ignore_case(field, TEXT("sec-websocket-protocol")))
                continue;
            refused = field;
            found = true;
            break;
        }
        if (found && host.some && slice_is(host.value, "web"))
            return manifest_socket_refuse(error, source,
                                          format("A browser cannot set `{}` on WebSocket source `{}`. "
                                                 "Use one Sec-WebSocket-Protocol token for a subprotocol or "
                                                 "a single-use ticket in the URL for authentication.",
                                                 refused, name));

        const struct resource_decl *owner = nullptr;
        uint32_t owners = manifest_socket_owners(file, name, &owner);
        bool one_shot = manifest_previews(file, name);
        if (target.some) {
            bool named = false;
            EACH (other, file->sources)
                if (slice_equal(other->name, target.value) && source_decl_is_socket(other))
                    named = true;
            if (!named)
                return manifest_socket_refuse(
                    error, source,
                    format("For `socket {}`, name a WebSocket source used by a resource in `event_streams`.",
                           target.value));
            if (one_shot || owners > 0)
                return manifest_socket_refuse(
                    error, source, format("Use `send` with socket message `{}` in an action.", name));
            continue;
        }

        const struct ast_component *root = file->components.count ? &file->components.at[0] : nullptr;
        bool selected = false;
        if (owners > 0 && root) {
            bool in_root = false;
            EACH (resource, root->resources)
                if (resource_decl_equal(resource, owner))
                    in_root = true;
            struct json streams = manifest_member(self->json, TEXT("event_streams"));
            selected = in_root && json_get(&streams, owner->name);
        }
        bool sent = false;
        EACH (component, file->components)
            EACH (action, component->actions)
                if (fetches_send_using(action->body, name, false).some)
                    sent = true;
        if (!selected || owners > 1 || one_shot || sent)
            return manifest_socket_refuse(
                error, source,
                format("Use WebSocket source `{}` only on one root resource named by `event_streams`.",
                       name));
    }
    return true;
}

// manifest.rs:492-499
struct slice_list manifest_started_actions(const struct manifest *self) {
    static const struct slice ACTIONS[] = {TEXT("on_event"), TEXT("on_open"), TEXT("on_end")};
    struct slice_list out = {};
    struct json streams = manifest_member(self->json, TEXT("event_streams"));
    struct slice_json_map *rows = json_is_object(&streams);
    if (!rows)
        return out;
    EACH (entry, *rows)
        for (size_t i = 0; i < sizeof ACTIONS / sizeof ACTIONS[0]; i++) {
            struct json action = manifest_member(entry->value, ACTIONS[i]);
            struct slice text = {};
            if (json_is_text(&action, &text))
                PUSH(&out, text);
        }
    return out;
}

// manifest.rs:501-540
bool manifest_event_streams(const struct manifest *self, const struct ast_component *root,
                            struct slice_event_stream_pair_list *out, struct slice *error) {
    *out = (struct slice_event_stream_pair_list){};
    const struct json *streams = json_get(&self->json, TEXT("event_streams"));
    if (!streams)
        return true;
    struct slice_json_map *rows = json_is_object(streams);
    if (!rows || !rows->count) {
        *error = TEXT("event_streams must name at least one root resource");
        return false;
    }
    if (!root) {
        *error = TEXT("event_streams requires a root component");
        return false;
    }
    for (uint32_t i = 0; i < rows->count; i++) {
        struct slice name = rows->at[i].key;
        struct event_stream stream = {};
        struct slice message = {};
        if (!manifest_event_stream(&rows->at[i].value, &stream, &message)) {
            *error = format("event_streams.{}: {}", name, message);
            return false;
        }
        bool declared = false;
        EACH (resource, root->resources)
            declared |= slice_equal(resource->name, name);
        if (!declared) {
            *error = format("event_streams.{} must select one declared root resource", name);
            return false;
        }
        struct slice actions[3] = {stream.on_event};
        uint32_t count = 1;
        if (stream.on_open.some)
            actions[count++] = stream.on_open.value;
        if (stream.on_end.some)
            actions[count++] = stream.on_end.value;
        for (uint32_t a = 0; a < count; a++) {
            bool found = false;
            EACH (action, root->actions)
                found |= slice_equal(action->name, actions[a]);
            if (!found) {
                *error = format("Missing stream action {} on the root component", actions[a]);
                return false;
            }
        }
        PUSH(out, ((struct slice_event_stream_pair){name, stream}));
    }
    return true;
}

// manifest.rs:772-774
bool manifest_read(struct slice app_dir, struct manifest *out, struct slice *error) {
    struct manifest_u8_list_pair pair = {};
    if (!manifest_read_with_source(app_dir, &pair, error))
        return false;
    *out = pair.first;
    return true;
}

// manifest.rs:776-778
bool manifest_read_with_source(struct slice app_dir, struct manifest_u8_list_pair *out, struct slice *error) {
    return manifest_read_with_source_in(app_dir, nullptr, out, error);
}

// manifest.rs:780-790
bool manifest_read_with_source_in(struct slice app_dir, struct active_policy *policy,
                                  struct manifest_u8_list_pair *out, struct slice *error) {
    struct manifest_slice_preflight_diagnostic_list_u8_list_tuple inspected =
        manifest_inspect_in(app_dir, policy);
    if (!inspected.third.count) {
        *out = (struct manifest_u8_list_pair){inspected.first, inspected.fourth};
        return true;
    }
    *error = manifest_error_message(inspected.third);
    return false;
}

// manifest.rs:792-798
struct slice manifest_error_message(struct preflight_diagnostic_list errors) {
    struct slice_list lines = {};
    EACH (e, errors)
        PUSH(&lines, format("{}{}: {}", e->file, e->pointer, e->remedy));
    return slice_join(lines, TEXT("\n"));
}

// manifest.rs:821-823
struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_inspect(struct slice app_dir) {
    return manifest_inspect_in(app_dir, nullptr);
}

// manifest.rs:825-847
static struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_inspect_in(
    struct slice app_dir, struct active_policy *policy) {
    struct slice authored = path_join(app_dir, TEXT("app.json"));
    struct slice generated = path_join(app_dir, TEXT(".shells/app.json"));
    struct u8_list_option_slice_result input = manifest_read_result(policy, app_dir, authored);
    bool current = false;
    if (path_is_file(generated) && input.ok) {
        struct u8_list_option_slice_result record =
            manifest_read_result(policy, app_dir, path_join(app_dir, TEXT(".shells/app-source.sha256")));
        current =
            manifest_generated_matches(input.value, record.ok ? record.value : (struct u8_list_option){});
    }
    struct slice path = authored;
    if (current) {
        input = manifest_read_result(policy, app_dir, generated);
        path = generated;
    }
    return manifest_inspect_bytes(app_dir, path, input);
}

// manifest.rs:849-866
struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_inspect_captured(
    struct slice app_dir, struct captured_manifest_option captured) {
    if (!captured.some)
        return manifest_inspect(app_dir);
    struct slice name = captured.value.generated ? TEXT(".shells/app.json") : TEXT("app.json");
    struct u8_list_option_slice_result input = {.ok = true, .value = captured.value.bytes};
    return manifest_inspect_bytes(app_dir, path_join(app_dir, name), input);
}

// manifest.rs:868-946
static struct manifest_slice_preflight_diagnostic_list_u8_list_tuple manifest_inspect_bytes(
    struct slice app_dir, struct slice path, struct u8_list_option_slice_result input) {
    struct preflight_diagnostic_list diagnostics = {};
    struct issues issues = issues_new(path, &diagnostics);
    bool declared = false;
    struct json json = json_null();
    if (!input.ok) {
        issues_add(&issues, TEXT("manifest-unreadable"), TEXT(""), input.error);
    } else if (input.value.some) {
        declared = true;
        struct json parsed = {};
        struct slice error = {};
        if (json_parse(text_of_bytes(input.value.value), &parsed, &error))
            json = parsed;
        else
            issues_add(&issues, TEXT("manifest-unreadable"), TEXT(""),
                       format("Repair the manifest JSON: {}", error));
    } else {
        json = json_object();
    }
    if (declared && diagnostics.count == 0)
        schema_check(&json, &issues);

    struct slice directory = app_dir;
    struct slice canonical = {};
    struct file_error ignored = {};
    if (path_canonical(app_dir, &canonical, &ignored))
        directory = canonical;
    struct slice name = TEXT("app");
    struct slice_option file_name = path_file_name(directory);
    if (file_name.some && text_is_utf8(file_name.value))
        name = file_name.value;
    struct slice display = {};
    if (name.length) {
        uint32_t end = 0;
        next_code_point(name, &end);
        display = format("{}{}", slice_upper(slice_to(name, end)), slice_from(name, end));
    }

    struct json app = manifest_member(json, TEXT("app"));
    struct json id_value = manifest_member(app, TEXT("id"));
    struct json name_value = manifest_member(app, TEXT("name"));
    struct manifest manifest = {};
    struct slice text = {};
    if (json_is_text(&id_value, &text))
        manifest.id = text;
    else
        manifest.id = format("com.exact.{}", name);
    if (json_is_text(&name_value, &text))
        manifest.name = text;
    else
        manifest.name = display;
    manifest.json = json;
    manifest.declared = declared;

    struct widget_list widgets = {};
    struct slice message = {};
    bool ok = manifest_widgets(&manifest, &widgets, &message);
    manifest_record(&issues, TEXT("/widgets"), ok, message);
    struct activity_list activities = {};
    message = (struct slice){};
    ok = manifest_live_activities(&manifest, &activities, &message);
    manifest_record(&issues, TEXT("/live_activities"), ok, message);
    struct watch_entry_option watch = {};
    message = (struct slice){};
    ok = manifest_watch(&manifest, &watch, &message);
    manifest_record(&issues, TEXT("/watch"), ok, message);
    message = (struct slice){};
    ok = manifest_check_mail_client(&manifest, &message);
    manifest_record(&issues, TEXT("/host/ios/mailClient"), ok, message);

    struct auth_manifest_option auth = {};
    message = (struct slice){};
    if (!manifest_auth(&manifest, &auth, &message))
        issues_add(&issues, TEXT("manifest-value"), TEXT("/auth"), message);

    struct u8_list bytes = input.ok && input.value.some ? input.value.value : (struct u8_list){};
    return (struct manifest_slice_preflight_diagnostic_list_u8_list_tuple){manifest, path, diagnostics,
                                                                           bytes};
}

// manifest.rs:949-975
// The system opens the default mail app with `mailto` URLs, so it has to register the scheme.
static bool manifest_check_mail_client(const struct manifest *self, struct slice *error) {
    struct json ios = manifest_member(manifest_member(self->json, TEXT("host")), TEXT("ios"));
    if (!json_equal(manifest_member(ios, TEXT("mailClient")), json_bool(true)))
        return true;
    bool mailto = false;
    struct json handlers = manifest_member(self->json, TEXT("protocol_handlers"));
    struct json_list *items = json_is_array(&handlers);
    if (items) {
        EACH (handler, *items) {
            if (json_equal(manifest_member(*handler, TEXT("distribution_only")), json_bool(true)))
                continue;
            struct json protocol = manifest_member(*handler, TEXT("protocol"));
            struct slice scheme = {};
            if (json_is_text(&protocol, &scheme) && slice_equal_ignore_case(scheme, TEXT("mailto")))
                mailto = true;
        }
    }
    struct json schemes = manifest_member(ios, TEXT("urlSchemes"));
    struct json_list *registered = json_is_array(&schemes);
    if (registered) {
        EACH (scheme, *registered) {
            struct slice text = {};
            if (json_is_text(scheme, &text) && slice_equal_ignore_case(text, TEXT("mailto")))
                mailto = true;
        }
    }
    if (!mailto) {
        *error = TEXT(
            "host.ios.mailClient needs the mailto scheme in every build. Remove distribution_only or add { "
            "\"protocol\": \"mailto\", \"url\": \"/compose?to=%s\" } to protocol_handlers, with a route of "
            "your app.");
        return false;
    }
    return true;
}

// manifest.rs:988-997
static bool manifest_generated_matches(struct u8_list_option authored, struct u8_list_option record) {
    struct slice digest = TEXT("none");
    if (authored.some) {
        struct u8_x32 hash = sha256(text_of_bytes(authored.value));
        digest = hex_text(hash.at, sizeof hash.at);
    }
    return record.some && text_is_utf8(text_of_bytes(record.value))
           && slice_equal(slice_trim(text_of_bytes(record.value)), digest);
}

// manifest.rs:1184-1188
bool manifest_previews(const struct ast_file *file, struct slice name) {
    EACH (component, file->components)
        EACH (resource, component->resources)
            if (resource->placeholder.some && slice_equal(resource->placeholder.value.source, name))
                return true;
    struct collection_decl_list collections = ast_file_collections(file);
    EACH (collection, collections)
        if (collection->served.some && slice_equal(collection->served.value.source, name))
            return true;
    return false;
}
