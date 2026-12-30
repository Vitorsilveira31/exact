// web/src/app_head.rs
#include "projection.h"
#include "head-policy.h"
#include "sdui.h"

struct site_head {
    bool module, import_map, needs_policy;
};

enum head_resource { HEAD_ICON, HEAD_STYLESHEET, HEAD_SCRIPT };

static struct slice string_at(const struct json *item, struct slice key) {
    struct json value = json_member(item, key);
    return value.kind == JSON_STRING ? value.string : (struct slice){};
}

static struct json strings(const struct json *item, const char *const *keys) {
    struct json result = json_object();
    for (; *keys; keys++) {
        struct slice key = slice_of(*keys);
        struct json value = json_member(item, key);
        if (value.kind == JSON_STRING)
            json_set(&result, key, value);
    }
    return result;
}

static bool same_origin_path(struct slice path) {
    if (!slice_starts(path, TEXT("/")) || slice_starts(path, TEXT("//")) || slice_contains(path, TEXT("\\")))
        return false;
    for (uint32_t i = 0; i < path.length;)
        if (is_control(next_code_point(path, &i)))
            return false;
    return true;
}

static bool share_target(const struct web_projection *context, const struct json *target, struct json *out,
                         struct slice *error) {
    struct slice action = string_at(target, TEXT("action"));
    if (!same_origin_path(action)) {
        *error = TEXT("share_target.action needs a same-origin path");
        return false;
    }
    uint32_t end =
        min_u32(action.length, min_u32(slice_find(action, TEXT("?"), 0), slice_find(action, TEXT("#"), 0)));
    struct slice_option key = url_web_path_key(slice_to(action, end), false);
    if (!context->plan->routes.count || !key.some || !slice_set_has(context->paths, key.value)) {
        *error = format("Set share_target.action to a published route. No page matches {}",
                        json_print(json_text(action)));
        return false;
    }
    struct json raw = json_member(target, TEXT("params"));
    struct json params = strings(&raw, (const char *[]){"title", "text", "url", nullptr});
    if (!params.object.count) {
        *error = TEXT("Name a title, text or url field in share_target.params");
        return false;
    }
    struct slice_set used = {};
    EACH (field, params.object) {
        if (!slice_set_add(&used, field->value.string)) {
            *error = TEXT("Use distinct names for the fields in share_target.params");
            return false;
        }
    }
    *out = OBJECT({TEXT("action"), json_text(action)}, {TEXT("method"), json_text(TEXT("GET"))},
                  {TEXT("enctype"), json_text(TEXT("application/x-www-form-urlencoded"))},
                  {TEXT("params"), params});
    return true;
}

static bool local_resource(struct web_projection *context, struct slice path, enum head_resource type,
                           struct slice *url, struct slice *error) {
    slice_strip_prefix(path, TEXT("/"), &path);
    bool valid = slice_starts(path, TEXT("assets/"));
    for (uint32_t i = 0; valid && i < path.length; ++i) {
        unsigned char c = path.at[i];
        valid = is_ascii_alphanumeric(c) || c == '/' || c == '.' || c == '-' || c == '_';
    }
    bool extension = type == HEAD_ICON
                         ? slice_ends(path, TEXT(".png")) || slice_ends(path, TEXT(".svg"))
                               || slice_ends(path, TEXT(".ico")) || slice_ends(path, TEXT(".webp"))
                     : type == HEAD_SCRIPT ? slice_ends(path, TEXT(".js")) || slice_ends(path, TEXT(".mjs"))
                                           : slice_ends(path, TEXT(".css"));
    if (!valid || !extension) {
        *error =
            format("Web head asset {} needs a local assets/ path of type {}", json_print(json_text(path)),
                   type == HEAD_ICON     ? TEXT(".png, .svg, .ico, .webp")
                   : type == HEAD_SCRIPT ? TEXT(".js, .mjs")
                                         : TEXT(".css"));
        return false;
    }
    TRY(web_asset_collect(&context->assets, context->directory, path, true, error));
    struct web_fingerprint *file = web_asset_cache_get(context->assets.fingerprints, path);
    file->icon |= type == HEAD_ICON;
    *url = format("/{}", file->published_path);
    return true;
}

static bool app_manifest(struct web_projection *context, struct builder *html, struct json_list *findings,
                         struct slice *error) {
    const struct json *manifest = &context->manifest->json;
    struct json names = json_member(manifest, TEXT("icons"));
    struct json_list icons = {};
    if (names.kind == JSON_ARRAY) {
        EACH (icon, names.array) {
            struct slice src;
            TRY(local_resource(context, string_at(icon, TEXT("src")), HEAD_ICON, &src, error));
            if (!icons.count)
                put_format(html, "<link rel=\"icon\" href=\"{}\">", src);
            struct json item = strings(icon, (const char *[]){"sizes", "type", "purpose", nullptr});
            json_set(&item, TEXT("src"), json_text(src));
            PUSH(&icons, item);
        }
    }
    const struct json *target = json_get(manifest, TEXT("share_target"));
    if (target && json_get(target, TEXT("handle"))) {
        *error = TEXT("Remove share_target.handle for the web. The browser opens the action route directly.");
        return false;
    }
    struct json start = json_member(manifest, TEXT("start_url"));
    if (!icons.count || start.kind != JSON_STRING) {
        if (!target)
            return true;
        *error = TEXT("To publish share_target, set start_url and supply icons");
        return false;
    }
    if (!same_origin_path(start.string)) {
        *error = TEXT("start_url needs a same-origin path");
        return false;
    }
    struct json data = strings(manifest, (const char *[]){"id", "name", "short_name", "display", "start_url",
                                                          "theme_color", "background_color", nullptr});
    json_set(&data, TEXT("icons"), json_array(icons));
    struct json launch = json_member(manifest, TEXT("launch_handler"));
    struct json mode = json_member(&launch, TEXT("client_mode"));
    if (mode.kind == JSON_STRING)
        json_set(&data, TEXT("launch_handler"), OBJECT({TEXT("client_mode"), mode}));
    if (target) {
        struct json share;
        TRY(share_target(context, target, &share, error));
        json_set(&data, TEXT("share_target"), share);
        if (slice_is(string_at(target, TEXT("method")), "POST")
            || slice_is(string_at(target, TEXT("enctype")), "multipart/form-data")
            || json_get(json_get(target, TEXT("params")), TEXT("files")))
            web_warning(findings, TEXT("web.share-target-get"),
                        TEXT("The static site receives share_target text fields as GET query parameters. "
                             "It cannot receive POST requests or files."),
                        TEXT("web/REFERENCE.md#refusals"), json_null());
    }
    struct slice bytes = json_print(data);
    struct u8_x32 hash = sha256(bytes);
    struct slice path = web_hashed_path(TEXT("assets/app.webmanifest"), hex_text(hash.at, sizeof hash.at));
    put_format(html, "<link rel=\"manifest\" href=\"/{}\">", path);
    slice_slice_map_put(&context->assets.files, path, bytes);
    return true;
}

static bool valid_name(struct slice key) {
    for (uint32_t i = 0; i < key.length; i++) {
        unsigned char c = key.at[i];
        if (!is_ascii_letter(c) && c != '_' && c != ':'
            && !(i > 0 && (is_ascii_digit(c) || c == '.' || c == '-')))
            return false;
    }
    return key.length > 0;
}

static struct slice folded(const struct json *attrs, struct slice key) {
    return slice_ascii_lower(slice_trim(string_at(attrs, key)));
}

static bool social(struct slice value) {
    return slice_starts(value, TEXT("og:")) || slice_starts(value, TEXT("twitter:"));
}

static struct slice reserved(struct slice tag, const struct json *attrs, struct slice_set rel,
                             struct slice kind) {
    if (slice_is(tag, "meta")) {
        struct slice name = folded(attrs, TEXT("name"));
        if (json_get(attrs, TEXT("charset")) || slice_in(name, "charset", "viewport")
            || slice_starts(name, TEXT("exact-")))
            return TEXT("the web build");
        if (slice_is(name, "description"))
            return TEXT("Contract head.description");
        if (slice_is(name, "robots"))
            return TEXT("Contract head.robots");
        if (slice_is(name, "theme-color"))
            return TEXT("app.json theme_color");
        if (slice_is(name, "color-scheme"))
            return TEXT("app.json userInterfaceStyle");
        if (social(name) || social(folded(attrs, TEXT("property"))))
            return TEXT("Contract head.title, head.description and head.image");
    }
    if (slice_is(tag, "link")) {
        if (slice_set_has(rel, TEXT("canonical")))
            return TEXT("Contract head.canonical");
        if (slice_set_has(rel, TEXT("icon")))
            return TEXT("app.json icons");
        if (slice_set_has(rel, TEXT("manifest")))
            return TEXT("app.json icons and start_url");
    }
    if (slice_in(tag, "link", "script") && slice_starts(kind, TEXT("application/vnd.exact.")))
        return TEXT("the web build");
    return (struct slice){};
}

static bool external_resource(struct web_projection *context, struct json *href, bool script,
                              struct slice *error) {
    struct slice path, local, suffix;
    if (json_is_text(href, &path)) {
        if (web_local_asset(path, &local, &suffix)) {
            struct slice url;
            TRY(local_resource(context, local, script ? HEAD_SCRIPT : HEAD_STYLESHEET, &url, error));
            *href = json_text(format("{}{}", url, suffix));
            return true;
        }
        struct web_url parsed;
        if (web_url_parse(path, &parsed, error) && slice_in(parsed.scheme, "http", "https")
            && !parsed.username.length && !parsed.password.some)
            return !script || web_policy_origin(context, TEXT("script-src"), web_url_origin(&parsed), error);
    }
    *error =
        format("Use an assets/ path or an absolute HTTP(S) URL for {}", script ? TEXT("src") : TEXT("href"));
    return false;
}

static bool import_names(const struct json *names, struct slice *error) {
    if (names->kind != JSON_OBJECT) {
        *error = TEXT("Use an import map object with imports and scopes. Exact supplies module integrity");
        return false;
    }
    EACH (item, names->object) {
        if (slice_starts(item->key, TEXT("regions/"))) {
            *error = format("Remove {}. Exact reserves regions/ for route modules",
                            json_print(json_text(item->key)));
            return false;
        }
    }
    return true;
}

static bool import_map(struct slice body, struct slice *error) {
    if (!slice_starts(slice_trim_start(body), TEXT("{"))) {
        *error = TEXT("Use a JSON object for importmap text");
        return false;
    }
    struct json map;
    if (!json_parse(body, &map, error) || map.kind != JSON_OBJECT) {
        *error = TEXT("Use an import map object with imports and scopes. Exact supplies module integrity");
        return false;
    }
    EACH (item, map.object) {
        if (slice_is(item->key, "imports"))
            TRY(import_names(&item->value, error));
        else if (slice_is(item->key, "scopes") && item->value.kind == JSON_OBJECT) {
            EACH (scope, item->value.object)
                TRY(import_names(&scope->value, error));
        } else {
            *error =
                TEXT("Use an import map object with imports and scopes. Exact supplies module integrity");
            return false;
        }
    }
    return true;
}

static bool inline_text(struct builder *html, struct slice tag, const struct json *value,
                        struct slice *error) {
    if (slice_is(tag, "script") && (value->kind == JSON_ARRAY || value->kind == JSON_OBJECT)) {
        put(html, slice_replace(json_print(*value), TEXT("<"), TEXT("\\u003C")));
        return true;
    }
    if (!slice_in(tag, "script", "style") || value->kind != JSON_STRING) {
        *error = TEXT("Use text only for a script or style. Only script takes JSON");
        return false;
    }
    struct slice text = value->string;
    struct slice lower = slice_ascii_lower(text);
    if (slice_contains(text, TEXT("<!--")) || slice_contains(lower, TEXT("</script"))
        || (slice_is(tag, "style") && slice_contains(lower, TEXT("</style")))
        || slice_contains(text, TEXT("\0"))) {
        *error = format(
            "Escape the opening < of comments and closing tags in {}.text and remove null characters", tag);
        return false;
    }
    put(html, slice_replace(slice_replace(text, TEXT("\r\n"), TEXT("\n")), TEXT("\r"), TEXT("\n")));
    return true;
}

static bool entry(struct web_projection *context, struct site_head *site, const struct json *row,
                  struct builder *html, struct slice *error) {
    if (row->kind != JSON_OBJECT || row->object.count != 1) {
        *error = TEXT("Use one tag per entry");
        return false;
    }
    struct slice tag = row->object.at->key;
    const struct json *values = &row->object.at->value;
    if (!slice_in(tag, "script", "style", "link", "meta")) {
        *error = TEXT("Use script, style, link or meta");
        return false;
    }
    if (values->kind != JSON_OBJECT) {
        *error = TEXT("Use an object of attributes");
        return false;
    }
    struct json attrs = json_object();
    EACH (attr, values->object) {
        if (slice_is(attr->key, "text"))
            continue;
        struct slice key = slice_ascii_lower(attr->key);
        if (!valid_name(key) || json_get(&attrs, key)) {
            *error = format("Use a valid, unique attribute name for {}", json_print(json_text(key)));
            return false;
        }
        if (attr->value.kind != JSON_STRING && !(attr->value.kind == JSON_BOOL && attr->value.boolean)) {
            *error = format("Use a string or true for {}", attr->key);
            return false;
        }
        json_set(&attrs, key, attr->value);
    }
    struct slice kind = folded(&attrs, TEXT("type"));
    struct slice_set rel = {};
    EACH (word, slice_split_ascii_whitespace(folded(&attrs, TEXT("rel"))))
        slice_set_add(&rel, *word);
    if (slice_is(tag, "meta") && json_get(&attrs, TEXT("http-equiv"))) {
        *error = TEXT("Remove meta http-equiv. Exact writes the policy and a second policy can only narrow "
                      "it. Use host.web.csp");
        return false;
    }
    struct slice owner = reserved(tag, &attrs, rel, kind);
    if (owner.length) {
        *error = format("Exact writes this {}. Leave it to {}", tag, owner);
        return false;
    }
    const struct json *text = json_get(values, TEXT("text"));
    bool script = slice_is(tag, "script");
    bool stylesheet = slice_is(tag, "link") && slice_set_has(rel, TEXT("stylesheet"));
    bool map = script && slice_is(kind, "importmap");
    site->needs_policy |= script || stylesheet || slice_is(tag, "style");
    if (script) {
        if (map && (site->module || site->import_map || json_get(&attrs, TEXT("src")))) {
            *error = TEXT("Put one inline importmap with text before every module script");
            return false;
        }
        if (map) {
            site->import_map = true;
            json_set(&attrs, TEXT("type"), json_text(TEXT("importmap")));
        }
        site->module |= slice_is(kind, "module");
        if (text && json_get(&attrs, TEXT("src"))) {
            *error = TEXT("Give a script either src or text");
            return false;
        }
        if (!slice_in(kind, "application/json", "application/ld+json"))
            slice_slice_list_map_entry(&context->head_sources, TEXT("script-src"), nullptr);
    }
    if (script || stylesheet) {
        struct json *href = json_get(&attrs, script ? TEXT("src") : TEXT("href"));
        if (href)
            TRY(external_resource(context, href, script, error));
    }
    put_format(html, "<{}", tag);
    EACH (attr, attrs.object) {
        if (attr->value.kind == JSON_STRING)
            web_attribute(html, attr->key, attr->value.string);
        else
            put_format(html, " {}", attr->key);
    }
    put_byte(html, '>');
    uint32_t start = html->length;
    if (text)
        TRY(inline_text(html, tag, text, error));
    if (map)
        TRY(import_map(slice_from(built(html), start), error));
    if (slice_in(tag, "script", "style"))
        put_format(html, "</{}>", tag);
    return true;
}

bool web_app_head(struct web_projection *context, struct slice *html, struct json_list *findings,
                  struct slice *error) {
    struct json host = json_member(&context->manifest->json, TEXT("host"));
    struct json web = json_member(&host, TEXT("web"));
    const struct json *head = json_get(&web, TEXT("head"));
    struct site_head site = {.needs_policy = json_get(&web, TEXT("csp")) != nullptr};
    struct builder entries = {}, result = {};
    if (head) {
        if (head->kind != JSON_ARRAY) {
            *error = TEXT("host.web.head needs an array");
            return false;
        }
        for (size_t i = 0; i < head->array.count; i++) {
            if (!entry(context, &site, &head->array.at[i], &entries, error)) {
                *error = format("host.web.head[{}]: {}", i, *error);
                return false;
            }
        }
    }
    TRY(web_policy_configure(context, &web, error));
    if (site.needs_policy && web_sdui_used(context->plan)) {
        *error = TEXT("Remove scripts and stylesheets from host.web.head and remove host.web.csp for "
                      "server-driven screens");
        return false;
    }
    TRY(app_manifest(context, &result, findings, error));
    put(&result, built(&entries));
    *html = built(&result);
    return true;
}
