// host/macos/src/lib.rs, document.rs and workspace.rs
#include "macos.h"
#include "../plan/plan.h"
#include "../plan-analysis/plan-analysis.h"

static struct slice sanitized_name(struct slice raw, char extra, struct slice fallback) {
    struct builder name = {};
    for (uint32_t i = 0; i < raw.length; ++i) {
        char c = raw.at[i];
        if (is_ascii_alphanumeric(c) || c == '-' || c == extra)
            put_byte(&name, c);
    }
    return built(&name).length ? built(&name) : fallback;
}

struct slice macos_executable_name(const struct macos_app_config *config) {
    return sanitized_name(config->name, '_', TEXT("ExactApp"));
}

static bool invalid(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool has_control(struct slice s) {
    for (uint32_t i = 0; i < s.length;)
        if (is_control(next_code_point(s, &i)))
            return true;
    return false;
}

static bool word(struct slice text) {
    for (uint32_t i = 0; i < text.length; ++i)
        if (!is_ascii_alphanumeric(text.at[i]) && text.at[i] != '-')
            return false;
    return text.length > 0;
}

static bool document_config(const struct json *doc, struct slice *error) {
    struct slice name = {}, id = {}, extension = {};
    struct json n = json_member(doc, TEXT("name")), t = json_member(doc, TEXT("type")),
                ext = json_member(doc, TEXT("extension"));
    if (doc->kind != JSON_OBJECT || doc->object.count != 3 || !json_is_text(&n, &name)
        || !json_is_text(&t, &id) || !json_is_text(&ext, &extension))
        return invalid(error, TEXT("host.macos.document needs name, type and extension"));
    if (!slice_trim(name).length || has_control(name))
        return invalid(
            error,
            TEXT("host.macos.document.name must be the document kind that Finder shows, such as \"Lesson\""));
    struct slice lower = slice_ascii_lower(id);
    bool valid = slice_contains(id, TEXT(".")) && !slice_starts(lower, TEXT("public."))
                 && !slice_starts(lower, TEXT("com.apple.")) && !slice_starts(lower, TEXT("dyn."));
    EACH (part, slice_split(id, TEXT(".")))
        valid &= word(*part);
    if (!valid)
        return invalid(error, format("host.macos.document.type {:?} must be a reverse-DNS name that your app "
                                     "owns, such as \"org.example.lesson\"",
                                     id));
    if (!word(extension))
        return invalid(error, format("host.macos.document.extension {:?} must use letters, digits or hyphens "
                                     "without a dot, such as \"lesson\"",
                                     extension));
    return true;
}

static bool string_list(const struct json *value, struct slice key, struct slice_list *out,
                        struct slice *error) {
    if (!value)
        return true;
    if (value->kind != JSON_ARRAY)
        return invalid(error, format("{} must be an array of strings", key));
    EACH (item, value->array) {
        if (item->kind != JSON_STRING)
            return invalid(error, format("{} must be an array of strings", key));
        PUSH(out, item->string);
    }
    return true;
}

static bool workspace_config(const struct json *workspace, struct slice_option *out, struct slice *error) {
    static const char *const fields[] = {"panes",         "dividers",     "rows", "unsavedIndicator",
                                         "documentField", "documentTitle"};
    struct slice_list ids = {};
    struct builder json = {};
    put_byte(&json, '{');
    uint32_t panes = 0, count = 0;
    for (uint32_t i = 0; i < sizeof fields / sizeof *fields; ++i) {
        struct slice key = slice_of(fields[i]);
        const struct json *value = json_get(workspace, key);
        count += value != nullptr;
        bool optional = i == 3 && (!value || value->kind == JSON_NULL);
        if (i < 2) {
            if (!value || value->kind != JSON_ARRAY
                || (!i ? value->array.count < 2 : value->array.count + 1 != panes))
                return invalid(error, TEXT("host.macos.workspace needs two or more panes with one divider "
                                           "between adjacent panes"));
            panes = value->array.count;
            TRY(string_list(value, key, &ids, error));
        } else if (!optional) {
            if (!value || value->kind != JSON_STRING)
                return invalid(error, format("host.macos.workspace.{} must be a string", key));
            PUSH(&ids, value->string);
        }
        if (i)
            put_byte(&json, ',');
        put_format(&json, "\"{}\":", key);
        json_put(&json, optional ? json_null() : *value);
    }
    put_byte(&json, '}');
    if (count != workspace->object.count)
        return invalid(error, TEXT("invalid host.macos.workspace: unknown field"));
    struct slice_set seen = {};
    EACH (id, ids)
        if (!slice_trim(*id).length || has_control(*id) || !slice_set_add(&seen, *id))
            return invalid(error,
                           TEXT("host.macos.workspace must reference distinct, nonempty testId values"));
    *out = (struct slice_option){true, built(&json)};
    return true;
}

bool macos_validate_config(const struct macos_app_config *config, struct slice *error) {
    if (!slice_trim(config->name).length)
        return invalid(error, TEXT("app name must be nonempty; set `name` in app.json"));
    struct slice id = config->bundle_id;
    bool valid = id.length != 0;
    for (uint32_t i = 0; i < id.length; ++i)
        valid &= is_ascii_alphanumeric(id.at[i]) || id.at[i] == '-' || id.at[i] == '.' || id.at[i] == '_';
    if (!valid)
        return invalid(
            error,
            format("invalid CFBundleIdentifier `{}`; use ASCII letters, digits, `.`, `-`, or `_`", id));
    struct slice_set launches = {}, sources = {};
    EACH (name, config->launch) {
        bool ok = name->length && is_ascii_lower(name->at[0]);
        for (uint32_t i = 1; i < name->length; ++i)
            ok &= is_ascii_lower(name->at[i]) || is_ascii_digit(name->at[i]);
        if (!ok || !slice_set_add(&launches, *name))
            return invalid(error, TEXT("launch must list distinct module names matching [a-z][a-z0-9]*"));
    }
    if (config->mcp_relay && !config->store)
        return invalid(error, TEXT("host.macos.mcpRelay requires host.macos.store. Supply a store.rs that "
                                   "opens LocalMcp or remove mcpRelay."));
    if (config->mcp_relay && slice_in(id, ".", ".."))
        return invalid(error, TEXT("Set an app.id that names a private directory for host.macos.mcpRelay."));
    EACH (name, config->store_sources) {
        bool ok = config->store && name->length;
        for (uint32_t i = 0; i < name->length;)
            ok &= !is_whitespace(next_code_point(*name, &i));
        if (!ok || !slice_set_add(&sources, *name))
            return invalid(error,
                           TEXT("host.macos.storeSources requires store=true and distinct, nonempty names"));
    }
    if (config->document.kind != JSON_NULL)
        TRY(document_config(&config->document, error));
    const struct macos_window *w = &config->window;
    const double sizes[] = {w->width, w->height, w->min_width, w->min_height};
    const char *names[] = {"width", "height", "minWidth", "minHeight"};
    for (uint32_t i = 0; i < 4; ++i)
        if (!isfinite(sizes[i]) || sizes[i] <= 0)
            return invalid(error,
                           format("host.macos.window.{} must be finite and positive, got {}; fix app.json",
                                  names[i], sizes[i]));
    if (w->min_width > w->width || w->min_height > w->height)
        return invalid(error, format("host.macos.window minWidth/minHeight ({}x{}) cannot exceed "
                                     "width/height ({}x{}); fix app.json",
                                     w->min_width, w->min_height, w->width, w->height));
    return true;
}

static bool background(const struct json *value, struct u32_x2_option *out, struct slice *error) {
    if (value->kind != JSON_OBJECT)
        return invalid(error,
                       TEXT("host.macos.window.background must be an object with light and dark colors"));
    EACH (field, value->object)
        if (!slice_in(field->key, "light", "dark"))
            return invalid(error, format("unknown host.macos.window.background.{}, use only light and dark",
                                         field->key));
    for (uint32_t i = 0; i < 2; ++i) {
        struct slice key = i ? TEXT("dark") : TEXT("light");
        struct json color = json_member(value, key);
        struct slice hex = {};
        bool valid = json_is_text(&color, &hex) && hex.length == 7 && hex.at[0] == '#';
        for (uint32_t j = 1; valid && j < 7; ++j) {
            int digit = hex_digit(hex.at[j]);
            valid = digit >= 0;
            out->value.at[i] = (out->value.at[i] << 4) | (uint32_t)digit;
        }
        if (!valid)
            return invalid(error, format("host.macos.window.background.{} must be #rrggbb", key));
    }
    out->some = true;
    return true;
}

// modules/schema/src/local/info_keys.rs. A platform or device suffix cannot override a host key.
static struct slice key_root(struct slice key) {
    slice_split_once(key, TEXT("~"), &key, nullptr);
    struct slice root;
    if (slice_strip_suffix(key, TEXT("-iphoneos"), &root) || slice_strip_suffix(key, TEXT("-macos"), &root)
        || slice_strip_suffix(key, TEXT("-macosx"), &root))
        return root;
    return key;
}

static bool owned(struct slice key) {
    if (slice_in(key, "ATSApplicationFontsPath", "BGTaskSchedulerPermittedIdentifiers",
                 "CFBundleDevelopmentRegion", "CFBundleDisplayName", "CFBundleDocumentTypes",
                 "CFBundleExecutable", "CFBundleIdentifier", "CFBundleInfoDictionaryVersion", "CFBundleName",
                 "CFBundlePackageType", "CFBundleShortVersionString", "CFBundleSupportedPlatforms",
                 "CFBundleURLTypes", "CFBundleVersion", "LSApplicationQueriesSchemes",
                 "LSMinimumSystemVersion", "LSUIElement", "NSAppClip", "NSAppTransportSecurity",
                 "NSAutoFillRequiresTextContentTypeForOneTimeCodeOnMac", "NSExtension",
                 "NSHighResolutionCapable", "NSPrincipalClass", "UIBackgroundModes",
                 "UTExportedTypeDeclarations", "NSRemindersFullAccessUsageDescription")
        || slice_starts(key, TEXT("CFBundleIcon")) || slice_starts(key, TEXT("DTPlatform"))
        || slice_starts(key, TEXT("DTSDK")) || slice_starts(key, TEXT("DTXcode"))
        || slice_starts(key, TEXT("Exact")))
        return true;
    EACH (row, DEVICE_DEVICES)
        if (slice_list_has(row->macos, key) || slice_list_has(row->macos_optional, key))
            return true;
    return false;
}

static bool xml_text(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if ((c < 32 && c != '\t' && c != '\n' && c != '\r') || c == 0xfffe || c == 0xffff)
            return false;
    }
    return true;
}

static bool representable(const struct json *value) {
    switch (value->kind) {
    case JSON_NULL:
        return false;
    case JSON_STRING:
        return xml_text(value->string);
    case JSON_ARRAY:
        EACH (item, value->array)
            if (!representable(item))
                return false;
        break;
    case JSON_OBJECT:
        EACH (item, value->object)
            if (!xml_text(item->key) || !representable(&item->value))
                return false;
        break;
    default:
        break;
    }
    return true;
}

static bool containers(const struct json *manifest, const struct json *keys, struct slice id,
                       struct slice *error) {
    if (keys->kind != JSON_OBJECT)
        return invalid(error, TEXT("host.macos.infoPlist.NSUbiquitousContainers: use an object whose keys "
                                   "are iCloud container names"));
    struct slice granted = {};
    struct json grants = json_member(manifest, TEXT("grants"));
    if (grants.kind == JSON_ARRAY)
        EACH (line, grants.array) {
            if (line->kind != JSON_STRING)
                continue;
            struct slice_list words = slice_split_whitespace(line->string);
            if (!words.count || !slice_is(words.at[0], "device.icloud-documents"))
                continue;
            if (words.count > 2 || granted.length)
                return invalid(error, TEXT("Use a single device.icloud-documents grant and one container."));
            granted = words.count == 2 ? words.at[1] : format("iCloud.{}", id);
        }
    EACH (entry, keys->object)
        if (!granted.length || !slice_equal(entry->key, granted))
            return invalid(error, format("host.macos.infoPlist.NSUbiquitousContainers names {}, which the "
                                         "app does not have. Add \"device.icloud-documents {}\" to app.json "
                                         "grants, or remove {}. An app has one iCloud Documents container.",
                                         entry->key, entry->key, entry->key));
    return true;
}

static bool info_keys(const struct json *manifest, const struct json *mac, struct macos_app_config *c,
                      struct slice *error) {
    if (json_get(mac, TEXT("entitlements")))
        return invalid(error, TEXT("Remove host.macos.entitlements. Grant the capabilities required by the "
                                   "module in app.json grants."));
    struct json keys = json_member(mac, TEXT("infoPlist"));
    if (keys.kind == JSON_NULL)
        return true;
    if (keys.kind != JSON_OBJECT)
        return invalid(error, TEXT("host.macos.infoPlist must be an object of Info.plist keys"));
    EACH (entry, keys.object) {
        struct slice key = key_root(entry->key);
        if (owned(key))
            return invalid(
                error, format("Remove {} from host.macos.infoPlist. Exact controls this key.", entry->key));
        if (!entry->key.length || !xml_text(entry->key) || !representable(&entry->value))
            return invalid(error, format("host.macos.infoPlist.{}: use a string, boolean, number, array or "
                                         "object, without null or control characters",
                                         entry->key));
        if (slice_is(key, "CFBundleLocalizations")) {
            bool valid = entry->value.kind == JSON_ARRAY && entry->value.array.count;
            if (valid)
                EACH (item, entry->value.array)
                    valid &= item->kind == JSON_STRING && strings_is_language_tag(item->string);
            if (!valid)
                return invalid(error, format("host.macos.infoPlist.{}: list BCP 47 language tags, as in "
                                             "[\"en\", \"pt-BR\"], the one the app falls back to first",
                                             entry->key));
        }
        if (slice_is(key, "NSUbiquitousContainers"))
            TRY(containers(manifest, &entry->value, c->bundle_id, error));
    }
    c->info_keys = keys.object;
    return true;
}

static bool launches_documents(const struct json *manifest) {
    struct json launch = json_member(manifest, TEXT("launch_handler"));
    struct json mode = json_member(&launch, TEXT("client_mode"));
    struct json_list values = mode.kind == JSON_ARRAY ? mode.array : (struct json_list){&mode, 1, 0};
    EACH (item, values) {
        if (item->kind != JSON_STRING)
            continue;
        if (slice_is(item->string, "navigate-new"))
            return true;
        if (slice_in(item->string, "auto", "navigate-existing", "focus-existing"))
            return false;
    }
    return false;
}

static bool transport(const struct json *ats, struct macos_app_config *c, struct slice *error) {
    if (!ats)
        return true;
    if (ats->kind != JSON_OBJECT)
        return invalid(error, TEXT("host.macos.appTransportSecurity must be an object"));
    EACH (item, ats->object) {
        if (item->value.kind != JSON_BOOL)
            return invalid(error, format("host.macos.appTransportSecurity.{} must be a boolean", item->key));
        if (slice_is(item->key, "allowsArbitraryLoads"))
            c->allows_arbitrary_loads = item->value.boolean;
        else if (slice_is(item->key, "allowsLocalNetworking"))
            c->allows_local_networking = item->value.boolean;
        else
            return invalid(error, format("unknown host.macos.appTransportSecurity.{}", item->key));
    }
    return true;
}

// AppKit uses the optional delays but validates the shared object as a whole.
static bool tooltip_settings(const struct json *settings, struct macos_app_config *c, struct slice *error) {
    if (!settings)
        return true;
    if (settings->kind != JSON_OBJECT)
        return invalid(error, TEXT("Check web_tooltips in app.json. Use an object."));
    EACH (entry, settings->object) {
        const struct json *value = &entry->value;
        struct slice key = entry->key;
        bool valid = false;
        if (slice_in(key, "dismiss_on_keydown", "show_shortcuts", "follow_on_resize", "ignore_drags",
                     "dismiss_on_background_move"))
            valid = value->kind == JSON_BOOL;
        else if (slice_is(key, "placement"))
            valid = value->kind == JSON_STRING && slice_in(value->string, "above", "below");
        else if (slice_in(key, "viewport_inset", "pointer_center_max_width", "hover_delay_ms",
                          "focus_delay_ms")) {
            bool delay = slice_in(key, "hover_delay_ms", "focus_delay_ms");
            valid = value->kind == JSON_UNSIGNED && value->whole <= UINT16_MAX;
            if (delay && valid) {
                struct u16_option *slot =
                    slice_is(key, "hover_delay_ms") ? &c->hover_delay_ms : &c->focus_delay_ms;
                *slot = (struct u16_option){true, (uint16_t)value->whole};
            }
            valid |= delay && value->kind == JSON_NULL;
        }
        if (!valid)
            return invalid(error, format("Check web_tooltips in app.json. Invalid setting {}.", key));
    }
    return true;
}

static struct slice nonempty(struct json value, struct slice fallback) {
    return value.kind == JSON_STRING && slice_trim(value.string).length ? value.string : fallback;
}

static struct json field(const struct json *manifest, const struct json *app, struct slice key) {
    const struct json *value = json_get(app, key);
    return value ? *value : json_member(manifest, key);
}

bool macos_parse_config(const struct json *manifest, struct slice slug, struct macos_app_config *out,
                        struct slice *error) {
    struct json app = json_member(manifest, TEXT("app")), host = json_member(manifest, TEXT("host"));
    struct json mac = json_member(&host, TEXT("macos")), window = json_member(&mac, TEXT("window"));
    struct json number = field(manifest, &app, TEXT("buildNumber"));
    struct json start = json_member(manifest, TEXT("start_url"));
    struct slice clean = sanitized_name(slug, '.', TEXT("app"));
    struct macos_app_config c = {
        .name = nonempty(field(manifest, &app, TEXT("name")), slug),
        .bundle_id = nonempty(field(manifest, &app, TEXT("id")), format("com.exact.{}", clean)),
        .version = nonempty(field(manifest, &app, TEXT("version")), TEXT("1.0.0")),
        .build_number =
            number.kind == JSON_UNSIGNED ? format("{}", number.whole) : nonempty(number, TEXT("1")),
        .minimum_os = nonempty(json_member(&mac, TEXT("minimumOS")), TEXT("14.0")),
        .lang = nonempty(json_member(manifest, TEXT("lang")), TEXT("en")),
        .start_url = start.kind == JSON_STRING && start.string.length ? start.string : TEXT("/"),
        .window = {.width = 900, .height = 640, .min_width = 320, .min_height = 240},
        .explicit_otp_autofill = true,
        .worker_engine = true,
    };
    struct json rust = json_member(manifest, TEXT("rust"));
    struct json module = json_member(&rust, TEXT("module"));
    struct json package = json_member(&module, TEXT("package"));
    if (package.kind == JSON_STRING)
        c.rust_package = (struct slice_option){true, package.string};
    TRY(tooltip_settings(json_get(manifest, TEXT("web_tooltips")), &c, error));
    struct json handlers = json_member(manifest, TEXT("protocol_handlers"));
    if (handlers.kind == JSON_ARRAY)
        EACH (handler, handlers.array) {
            struct json protocol = json_member(handler, TEXT("protocol"));
            if (protocol.kind == JSON_STRING) {
                struct slice name = slice_trim(protocol.string);
                struct slice scheme = slice_trim_end_of(name, TEXT(":"));
                if (name.length && !slice_list_has(c.url_schemes, scheme))
                    PUSH(&c.url_schemes, scheme);
            }
        }
    TRY(string_list(json_get(manifest, TEXT("launch")), TEXT("launch"), &c.launch, error));
    const struct json *policy = json_get(&mac, TEXT("activationPolicy"));
    if (policy) {
        if (policy->kind != JSON_STRING || !slice_in(policy->string, "regular", "accessory"))
            return invalid(error, TEXT("host.macos.activationPolicy must be regular or accessory"));
        c.accessory = slice_is(policy->string, "accessory");
        if (c.accessory && launches_documents(manifest))
            return invalid(error,
                           TEXT("manifest-accessory-documents: accessory apps cannot use navigate-new"));
    }
    struct {
        const struct json *root;
        const char *key;
        bool *out;
    } flags[] = {
        {&mac, "keyboardNavigation", &c.keyboard_navigation},
        {&mac, "prewarmReader", &c.prewarm_reader},
        {&mac, "workerEngine", &c.worker_engine},
        {&mac, "store", &c.store},
        {&mac, "mcpRelay", &c.mcp_relay},
        {&window, "hiddenTitle", &c.window.hidden_title},
        {&window, "keepRunning", &c.window.keep_running},
        {&window, "compactToolbar", &c.window.compact_toolbar},
    };
    for (uint32_t i = 0; i < sizeof flags / sizeof *flags; ++i) {
        const struct json *v = json_get(flags[i].root, slice_of(flags[i].key));
        if (v && !json_is_bool(v, flags[i].out))
            return invalid(error, format("host.macos.{}{} must be a boolean",
                                         flags[i].root == &mac ? "" : "window.", flags[i].key));
    }
    if (json_get(&mac, TEXT("mcpHttp")) && !c.store)
        return invalid(error, TEXT("host.macos.mcpHttp requires host.macos.store. Supply a store.rs that "
                                   "opens LocalMcpHttp or remove mcpHttp."));
    TRY(transport(json_get(&mac, TEXT("appTransportSecurity")), &c, error));
    TRY(info_keys(manifest, &mac, &c, error));
    const struct json *sources = json_get(&mac, TEXT("storeSources"));
    TRY(string_list(sources, TEXT("host.macos.storeSources"), &c.store_sources, error));
    if (sources && !c.store_sources.count)
        return invalid(error, TEXT("List the native sources or omit host.macos.storeSources"));
    const struct json *workspace = json_get(&mac, TEXT("workspace"));
    if (workspace)
        TRY(workspace_config(workspace, &c.workspace, error));
    const struct json *doc = json_get(&mac, TEXT("document"));
    if (doc) {
        if (doc->kind == JSON_NULL)
            return invalid(error, TEXT("host.macos.document must be an object"));
        c.document = *doc;
    }
    const char *names[] = {"width", "height", "minWidth", "minHeight"};
    double *sizes[] = {&c.window.width, &c.window.height, &c.window.min_width, &c.window.min_height};
    for (uint32_t i = 0; i < 4; ++i) {
        const struct json *size = json_get(&window, slice_of(names[i]));
        if (size)
            json_is_f64(size, sizes[i]);
    }
    const struct json *bg = json_get(&window, TEXT("background"));
    if (bg)
        TRY(background(bg, &c.window.background, error));
    TRY(macos_validate_config(&c, error));
    *out = c;
    return true;
}
