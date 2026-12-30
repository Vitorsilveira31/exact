// contract/cli/src/manifest/auth.rs
#include "../driver.h"

static const struct slice ANSWER_FIELDS_1[] = {
    TEXT("code"), TEXT("state"), TEXT("iss"), TEXT("error"), TEXT("error_description"), TEXT("error_uri"),
};
static const struct slice_list ANSWER_FIELDS = {(void *)ANSWER_FIELDS_1, 6, 0};

static bool auth_same_origin_path(struct slice url);
static struct slice auth_manifest_secret_grant(const struct auth_manifest *self);
static bool auth_url_text_ok(struct slice url);
static bool auth_dns_label(struct slice label);
static struct compile_error auth_required(struct slice name, struct syntax_span span);
static bool auth_check_headers(const struct ast_file *file, bool (*granted)(void *context, struct slice),
                               void *granted_context,
                               struct compile_error (*refusal)(void *context, struct slice,
                                                               struct syntax_span),
                               void *refusal_context, struct compile_error_list *error);

LIST(grants_origin_list, struct grants_origin);

// Whether `byte` is one of the characters of `set`.
static bool auth_byte_in(uint8_t byte, const char *set) {
    for (const char *c = set; *c; c++)
        if (byte == (uint8_t)*c)
            return true;
    return false;
}

static bool auth_any_byte(struct slice text, const char *set) {
    for (uint32_t i = 0; i < text.length; i++)
        if (auth_byte_in((uint8_t)text.at[i], set))
            return true;
    return false;
}

// The text before the first byte of `stops`, or all of `text`.
static struct slice auth_before(struct slice text, const char *stops) {
    uint32_t end = 0;
    while (end < text.length && !auth_byte_in((uint8_t)text.at[end], stops))
        end++;
    return slice_to(text, end);
}

static bool auth_has_control(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        uint32_t code = next_code_point(text, &i);
        if (is_control(code))
            return true;
    }
    return false;
}

// `x["key"]` as a pointer: null when `x` is null or lacks the key.
static const struct json *auth_member(const struct json *x, struct slice key) {
    return x ? json_get(x, key) : nullptr;
}

// `string` of auth_web_auth: removes `key` from `web` and reads its text, which must not be empty.
static bool auth_web_string(struct slice_json_map *web, struct slice key, struct slice *out,
                            struct slice *error) {
    struct json value = {};
    if (slice_json_map_remove(web, key, &value) && json_is_text(&value, out) && out->length > 0)
        return true;
    *error = format("app.json auth.web.{} needs a nonempty string", key);
    return false;
}

// `path` of auth_web_auth: a same-origin path read from `web`, with the account origin in front.
static bool auth_web_path(struct slice_json_map *web, struct slice origin, struct slice key,
                          struct slice *out, struct slice *error) {
    struct slice url = {};
    if (!auth_web_string(web, key, &url, error))
        return false;
    if (!auth_same_origin_path(url)) {
        *error =
            format("app.json auth.web.{} needs a path on the account origin, such as `/auth/session`, "
                   "without a scheme, host, `//`, `\\`, percent escape, `.` or `..` segment, or fragment",
                   key);
        return false;
    }
    *out = format("{}{}", origin, url);
    return true;
}

// The name of a JSON value as serde's `Unexpected` shows it.
static struct slice auth_unexpected(const struct json *value) {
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

static bool auth_serde_invalid(const struct json *value, struct slice expected, struct slice *error) {
    *error = format("invalid type: {}, expected {}", auth_unexpected(value), expected);
    return false;
}

static bool auth_serde_string(const struct json *value, struct slice *out, struct slice *error) {
    if (json_is_text(value, out))
        return true;
    return auth_serde_invalid(value, TEXT("a string"), error);
}

// `WebClient` read from a JSON array, as serde reads a struct from a sequence: by position.
static bool auth_web_client_array(const struct json_list *items, struct web_client *out,
                                  struct slice *error) {
    struct slice *fields[] = {&out->client_id, &out->resource, &out->origin};
    for (uint32_t i = 0; i < 3; i++) {
        if (i >= items->count) {
            *error = format("invalid length {}, expected struct WebClient with 3 elements", items->count);
            return false;
        }
        if (!auth_serde_string(&items->at[i], fields[i], error))
            return false;
    }
    if (items->count > 3) {
        *error = format("invalid length {}, expected fewer elements in array", items->count);
        return false;
    }
    return true;
}

// `WebClient` read from a JSON object with `deny_unknown_fields`: the keys in key order, then the missing fields.
static bool auth_web_client_object(const struct slice_json_map *object, struct web_client *out,
                                   struct slice *error) {
    static const struct slice NAMES[] = {TEXT("clientId"), TEXT("resource"), TEXT("origin")};
    struct slice *fields[] = {&out->client_id, &out->resource, &out->origin};
    bool seen[] = {false, false, false};
    EACH (entry, *object) {
        uint32_t field = 0;
        while (field < 3 && !slice_equal(entry->key, NAMES[field]))
            field++;
        if (field == 3) {
            *error =
                format("unknown field `{}`, expected one of `clientId`, `resource`, `origin`", entry->key);
            return false;
        }
        if (!auth_serde_string(&entry->value, fields[field], error))
            return false;
        seen[field] = true;
    }
    for (uint32_t field = 0; field < 3; field++) {
        if (!seen[field]) {
            *error = format("missing field `{}`", NAMES[field]);
            return false;
        }
    }
    return true;
}

static bool auth_web_client(const struct json *value, struct web_client *out, struct slice *error) {
    if (value->kind == JSON_ARRAY)
        return auth_web_client_array(&value->array, out, error);
    if (value->kind == JSON_OBJECT)
        return auth_web_client_object(&value->object, out, error);
    return auth_serde_invalid(value, TEXT("struct WebClient"), error);
}

// `Vec<WebClient>` read from `rows`, as serde reads it.
static bool auth_web_clients(const struct json *rows, struct web_client_list *out, struct slice *error) {
    struct json_list *items = json_is_array(rows);
    if (!items)
        return auth_serde_invalid(rows, TEXT("a sequence"), error);
    EACH (item, *items) {
        struct web_client client = {};
        if (!auth_web_client(item, &client, error))
            return false;
        PUSH(out, client);
    }
    return true;
}

// Adds `origin` to `origins` unless it is there already, where it reports false: `BTreeSet::insert`.
static bool auth_origin_insert(struct grants_origin_list *origins, struct grants_origin origin) {
    EACH (seen, *origins) {
        if (grants_origin_equal(seen, &origin))
            return false;
    }
    PUSH(origins, origin);
    return true;
}

// The `oauth2-pkce` branch of auth_web_auth: the public client, its other resources and the provider.
static bool auth_web_pkce(const struct json *json, struct slice_json_map *web, struct slice origin,
                          struct web_auth_option *out, struct slice *error) {
    struct slice why = {};
    struct slice client = {};
    if (!auth_web_string(web, TEXT("clientId"), &client, &why)) {
        *error = format("{} for auth.web.kind oauth2-pkce", why);
        return false;
    }
    struct web_client_list additional_clients = {};
    struct json rows = {};
    if (slice_json_map_remove(web, TEXT("additionalClients"), &rows)
        && !auth_web_clients(&rows, &additional_clients, &why)) {
        *error = format("auth.web.additionalClients: {}", why);
        return false;
    }
    if (origin.length == 0 || slice_trim(client).length == 0 || auth_has_control(client) || web->count > 0) {
        *error = TEXT("Give auth.web kind, a public clientId, the API origin and optional additionalClients");
        return false;
    }
    struct auth_manifest_option found = {};
    if (!manifest_provider(json, &found, &why)) {
        *error = why;
        return false;
    }
    if (!found.some) {
        *error = TEXT("auth.web needs auth.kind oauth2-pkce");
        return false;
    }
    struct auth_manifest provider = found.value;
    if (provider.password) {
        *error = TEXT("Use auth.web.kind `cookie-session` with auth.kind `password`");
        return false;
    }
    if (!provider.user_info_endpoint.some) {
        *error = TEXT("Set auth.userInfoEndpoint for browser OAuth sign-in");
        return false;
    }
    struct grants_origin_list origins = {};
    struct grants_origin first = {};
    if (!grants_origin_of(origin, &first, error))
        return false;
    PUSH(&origins, first);
    EACH (other, additional_clients) {
        bool malformed = slice_trim(other->client_id).length == 0 || auth_has_control(other->client_id)
                         || !auth_endpoint_ok(other->resource) || !auth_api_origin(other->origin);
        struct grants_origin other_origin = {};
        if (!malformed) {
            if (!grants_origin_of(other->origin, &other_origin, error))
                return false;
            malformed = !auth_origin_insert(&origins, other_origin);
        }
        if (malformed) {
            *error = TEXT("Each auth.web.additionalClients entry needs a public clientId, an absolute HTTPS "
                          "resource and a distinct API origin");
            return false;
        }
    }
    provider.client_id = client;
    struct web_auth auth = {
        .pkce = {true, provider},
        .additional_clients = additional_clients,
        .origin = origin,
        .issuer = provider.issuer,
        .session = format("{}/.exact/session", origin),
        .sign_in = format("{}/.exact/sign-in", origin),
        .sign_out = format("{}/.exact/sign-out", origin),
    };
    *out = (struct web_auth_option){true, auth};
    return true;
}

// auth.rs:406-499
bool auth_web_auth(const struct json *json, struct web_auth_option *out, struct slice *error) {
    const struct json *web_json = auth_member(auth_member(json, TEXT("auth")), TEXT("web"));
    if (!web_json) {
        *out = (struct web_auth_option){};
        return true;
    }
    struct slice_json_map *object = json_is_object(web_json);
    if (!object) {
        *error = TEXT("app.json auth.web must be an object");
        return false;
    }
    struct slice_json_map web = slice_json_map_clone(*object);
    struct slice origin = {};
    struct json origin_value = {};
    if (slice_json_map_remove(&web, TEXT("origin"), &origin_value)) {
        struct slice text = {};
        if (!json_is_text(&origin_value, &text) || !auth_api_origin(text)) {
            *error =
                TEXT("app.json auth.web.origin needs an HTTPS origin without a path or query (HTTP only on "
                     "loopback)");
            return false;
        }
        origin = slice_trim_end_of(text, TEXT("/"));
    }
    struct slice kind = {};
    if (!auth_web_string(&web, TEXT("kind"), &kind, error))
        return false;
    if (slice_is(kind, "oauth2-pkce"))
        return auth_web_pkce(json, &web, origin, out, error);
    if (!slice_is(kind, "cookie-session")) {
        *error = TEXT("app.json auth.web.kind must be `cookie-session` or `oauth2-pkce`");
        return false;
    }
    const struct json *issuer_json = auth_member(auth_member(json, TEXT("auth")), TEXT("issuer"));
    struct slice issuer = {};
    if (!issuer_json || !json_is_text(issuer_json, &issuer) || !auth_endpoint_ok(issuer)) {
        *error = TEXT("app.json auth.web needs auth.issuer, an absolute HTTPS URL (HTTP only for localhost, "
                      "127.0.0.1 or [::1])");
        return false;
    }
    struct web_auth auth = {.issuer = issuer, .origin = origin};
    if (!auth_web_path(&web, origin, TEXT("session"), &auth.session, error))
        return false;
    if (!auth_web_path(&web, origin, TEXT("signIn"), &auth.sign_in, error))
        return false;
    if (!auth_web_path(&web, origin, TEXT("signOut"), &auth.sign_out, error))
        return false;
    if (web.count > 0) {
        *error = format("app.json auth.web has unknown key `{}`; remove it", web.at[0].key);
        return false;
    }
    *out = (struct web_auth_option){true, auth};
    return true;
}

// auth.rs:502-509
// A path the browser resolves against the configured origin.
static bool auth_same_origin_path(struct slice url) {
    struct slice path = auth_before(url, "?");
    if (url.length == 0 || url.at[0] != '/' || (url.length > 1 && url.at[1] == '/') || !auth_url_text_ok(url)
        || auth_any_byte(url, "%"))
        return false;
    struct slice_list segments = slice_split(path, TEXT("/"));
    for (uint32_t i = 1; i < segments.count; i++) {
        if (slice_is(segments.at[i], ".") || slice_is(segments.at[i], ".."))
            return false;
    }
    return true;
}

// auth.rs:513-515
// The kept-secret grant derived from the manifest.
static struct slice auth_manifest_secret_grant(const struct auth_manifest *self) {
    return format("secret.keep {}", self->secret);
}

// auth.rs:518-522
bool auth_valid_secret(struct slice name) {
    if (name.length == 0)
        return false;
    for (uint32_t i = 0; i < name.length;) {
        if (is_whitespace(next_code_point(name, &i)))
            return false;
    }
    struct slice error = {};
    return grants_validate(format("secret.keep {}", name), &error);
}

// auth.rs:524-526
bool auth_whitespace(uint32_t c) {
    return is_whitespace(c) || c == 0xFEFF;
}

// auth.rs:528-530
static bool auth_url_text_ok(struct slice url) {
    for (uint32_t i = 0; i < url.length;) {
        uint32_t code = next_code_point(url, &i);
        if (code == '#' || code == '\\' || auth_whitespace(code) || is_control(code))
            return false;
    }
    return true;
}

// auth.rs:532-552
bool auth_endpoint_ok(struct slice url) {
    struct slice rest = {};
    if (!slice_split_once(url, TEXT("://"), NULL, &rest))
        return false;
    struct slice authority = auth_before(rest, "/?");
    uint32_t host_end = slice_find(authority, TEXT("]"), 0);
    if (host_end != NONE) {
        host_end++;
    } else {
        host_end = slice_find(authority, TEXT(":"), 0);
        if (host_end == NONE)
            host_end = authority.length;
    }
    struct slice host = slice_to(authority, host_end);
    bool local = slice_is(host, "127.0.0.1") || slice_is(host, "[::1]")
                 || slice_equal_ignore_case(host, TEXT("localhost"));
    struct grants_origin origin = {};
    struct slice error = {};
    return auth_url_text_ok(url) && authority.length > 0 && !auth_any_byte(authority, "@*\"'")
           && grants_origin_of(url, &origin, &error)
           && (slice_is(origin.scheme, "https") || (slice_is(origin.scheme, "http") && local));
}

// Every `.`-separated part of `text` is a DNS label.
static bool auth_dns_labels(struct slice text) {
    struct slice_list parts = slice_split(text, TEXT("."));
    EACH (part, parts) {
        if (!auth_dns_label(*part))
            return false;
    }
    return true;
}

// auth.rs:559-578
bool auth_callback_ok(struct slice url) {
    struct slice scheme = {};
    struct slice rest = {};
    if (!slice_split_once(url, TEXT(":/"), &scheme, &rest))
        return false;
    struct slice first = {};
    struct slice labels = {};
    if (!slice_split_once(scheme, TEXT("."), &first, &labels))
        return false;
    bool located = rest.length > 0;
    if (rest.length > 0 && rest.at[0] == '/')
        located = auth_dns_labels(auth_before(slice_from(rest, 1), "/?"));
    return first.length > 0 && is_ascii_letter(first.at[0]) && auth_dns_label(first)
           && auth_dns_labels(labels) && located && auth_url_text_ok(url);
}

// auth.rs:594-609
bool auth_callback_query(struct slice url, struct slice *error) {
    struct slice query = {};
    slice_split_once(url, TEXT("?"), NULL, &query);
    struct slice_set names = {};
    struct slice_list pairs = slice_split(query, TEXT("&"));
    EACH (pair, pairs) {
        if (pair->length == 0)
            continue;
        struct slice name = {};
        if (!slice_split_once(*pair, TEXT("="), &name, NULL))
            name = *pair;
        name = auth_form_decoded(name);
        if (slice_list_has(ANSWER_FIELDS, name)) {
            *error = format("app.json auth.callback's query names {:?}, which the provider's answer carries; "
                            "remove it",
                            name);
            return false;
        }
        if (!slice_set_add(&names, name)) {
            *error = format("app.json auth.callback's query names {:?} twice; keep one", name);
            return false;
        }
    }
    return true;
}

// The value of the hexadecimal digit at `at`, or -1 past the end or when there is none.
static int auth_hex_at(struct slice text, uint32_t at) {
    return at < text.length ? hex_digit((uint8_t)text.at[at]) : -1;
}

// auth.rs:614-635
struct slice auth_form_decoded(struct slice text) {
    struct u8_list decoded = {};
    for (uint32_t at = 0; at < text.length; at++) {
        uint8_t byte = (uint8_t)text.at[at];
        int high = auth_hex_at(text, at + 1);
        int low = auth_hex_at(text, at + 2);
        if (byte == '%' && high >= 0 && low >= 0) {
            PUSH(&decoded, (uint8_t)(high * 16 + low));
            at += 2;
        } else if (byte == '+') {
            PUSH(&decoded, ' ');
        } else {
            PUSH(&decoded, byte);
        }
    }
    return lossy_utf8((const char *)decoded.at, decoded.count);
}

// auth.rs:637-644
static bool auth_dns_label(struct slice label) {
    if (label.length == 0 || label.at[0] == '-' || label.at[label.length - 1] == '-')
        return false;
    for (uint32_t i = 0; i < label.length; i++) {
        if (!is_ascii_alphanumeric((uint8_t)label.at[i]) && label.at[i] != '-')
            return false;
    }
    return true;
}

// auth.rs:656-665
static struct compile_error auth_required(struct slice name, struct syntax_span span) {
    return (struct compile_error){
        .pass = TEXT("app"),
        .id = TEXT("app-auth-required"),
        .message = format("Add an `auth` block to app.json with `kind: oauth2-pkce` for `{}`", name),
        .span = span,
    };
}

// The first use of the account by `file`: a partition declaration, else the account call of the plan.
static bool auth_account_use(const struct ast_file *file, const struct plan *plan, struct slice *name,
                             struct syntax_span *span) {
    struct collection_decl_list collections = ast_file_collections(file);
    EACH (decl, collections) {
        if (decl->partition.some) {
            *name = TEXT("partition account keep-sealed");
            *span = decl->partition.value.span;
            return true;
        }
    }
    struct slice_option call = plan_account_call(plan);
    if (!call.some)
        return false;
    struct syntax_span_option use = grants_source_use(file, call.value, false);
    *name = call.value;
    *span = use.some ? use.value : file->components.at[0].span;
    return true;
}

// auth.rs:669-682
// Child resources can be refused before a plan exists. Report the missing
// manifest at the imported account declaration alongside the type refusal.
struct compile_error_option auth_missing_imported_account(struct slice root, const struct ast_file *file) {
    const struct resource_decl *resource = nullptr;
    for (uint32_t c = 1; c < file->components.count && !resource; c++) {
        EACH (r, file->components.at[c].resources) {
            if (slice_is(r->source, "exactAccount") && r->span.source_id != 0) {
                resource = r;
                break;
            }
        }
    }
    if (!resource)
        return (struct compile_error_option){};
    struct manifest manifest = {};
    struct slice why = {};
    if (!manifest_read(root, &manifest, &why))
        return (struct compile_error_option){};
    struct auth_manifest_option auth = {};
    if (!manifest_auth(&manifest, &auth, &why) || auth.some)
        return (struct compile_error_option){};
    return (struct compile_error_option){true, auth_required(resource->source, resource->span)};
}

// auth.rs:686-700
// An API copies a shared header to each endpoint. Report the first refused
// secret at each declaration, even if the header contains several placeholders.
static bool auth_check_headers(const struct ast_file *file, bool (*granted)(void *context, struct slice),
                               void *granted_context,
                               struct compile_error (*refusal)(void *context, struct slice,
                                                               struct syntax_span),
                               void *refusal_context, struct compile_error_list *error) {
    struct syntax_span_list seen = {};
    struct compile_error_list errors = {};
    EACH (source, file->sources) {
        struct slice_syntax_span_pair_list secrets = fetches_header_secrets(source);
        EACH (secret, secrets) {
            if (granted(granted_context, secret->first))
                continue;
            bool fresh = true;
            EACH (span, seen) {
                if (syntax_span_equal(*span, secret->second))
                    fresh = false;
            }
            if (!fresh)
                continue;
            PUSH(&seen, secret->second);
            PUSH(&errors, refusal(refusal_context, secret->first, secret->second));
        }
    }
    if (errors.count == 0)
        return true;
    *error = errors;
    return false;
}

struct auth_unsealed {
    struct slice host;
    const struct sources_sources *sources;
};

static bool auth_granted_none(void *, struct slice) {
    return false;
}

static struct compile_error auth_unsealed_refusal(void *context, struct slice name, struct syntax_span span) {
    const struct auth_unsealed *ctx = context;
    struct slice message =
        slice_is(ctx->host, "web")
            ? format("The web host cannot fill this app's source secret header with the kept "
                     "secret `{}`. Remove the header and use an `auth.web` cookie session with "
                     "a same-origin backend that adds it.",
                     name)
            : format("The `{}` host cannot fill the kept secret `{}` for this app. Remove the "
                     "header or use an account-capable host with `partition account "
                     "keep-sealed` and `auth` in app.json.",
                     ctx->host, name);
    return sources_sources_resolve(ctx->sources, (struct compile_error){
                                                     .pass = TEXT("target"),
                                                     .id = TEXT("target-secret-header"),
                                                     .message = message,
                                                     .span = span,
                                                 });
}

// auth.rs:702-726
bool auth_check_unsealed_headers(struct slice host, const struct ast_file *file,
                                 const struct sources_sources *sources, struct compile_error_list *error) {
    struct auth_unsealed ctx = {host, sources};
    return auth_check_headers(file, auth_granted_none, nullptr, auth_unsealed_refusal, &ctx, error);
}

struct auth_build {
    struct slice input;
    struct slice root;
    const struct sources_sources *sources;
    // The secrets of the grant the manifest implies, and the names of the kept grants, read once.
    struct slice_list implicit;
    bool explicit_read;
    struct slice_list explicit;
};

static struct compile_error auth_build_refusal(const struct auth_build *ctx, struct slice id,
                                               struct slice message, struct syntax_span span) {
    struct slice file = slice_is(id, "app-manifest") ? ctx->input : sources_sources_path(ctx->sources, span);
    return (struct compile_error){
        .pass = TEXT("app"),
        .id = id,
        .message = message,
        .span = span,
        .file = {true, file},
    };
}

static bool auth_build_granted(void *context, struct slice name) {
    struct auth_build *ctx = context;
    if (!auth_valid_secret(name))
        return false;
    if (slice_list_has(ctx->implicit, name))
        return true;
    if (!ctx->explicit_read) {
        ctx->explicit = grants_kept_names(ctx->root);
        ctx->explicit_read = true;
    }
    return slice_list_has(ctx->explicit, name);
}

static struct compile_error auth_source_secret_refusal(void *context, struct slice name,
                                                       struct syntax_span span) {
    return auth_build_refusal(context, TEXT("app-auth-source-secret"),
                              format("Source secret `{}` needs a valid `secret.keep {}` grant or the name in "
                                     "app.json auth.secret",
                                     name, name),
                              span);
}

// auth.rs:728-780
bool auth_check_build(struct slice input, struct slice root, const struct ast_file *file,
                      const struct plan *plan, const struct manifest *manifest,
                      const struct sources_sources *sources, struct compile_error_list *error) {
    struct auth_build ctx = {.input = input, .root = root, .sources = sources};
    struct auth_manifest_option auth = {};
    if (manifest) {
        struct slice why = {};
        if (!manifest_auth(manifest, &auth, &why)) {
            *error = compile_error_list_from_compile_error(
                auth_build_refusal(&ctx, TEXT("app-manifest"), why, syntax_span_point(1, 1)));
            return false;
        }
    }
    if (!auth.some) {
        struct slice name = {};
        struct syntax_span span = {};
        if (!auth_account_use(file, plan, &name, &span))
            return true;
        *error = compile_error_list_from_compile_error(
            sources_sources_resolve(sources, auth_required(name, span)));
        return false;
    }
    struct slice implicit_grant = auth_manifest_secret_grant(&auth.value);
    struct grants parsed = {};
    struct slice_list grant_errors = {};
    if (!grants_parse(implicit_grant, &parsed, &grant_errors))
        UNREACHABLE("the manifest validates the secret grant");
    ctx.implicit = grants_secrets(&parsed);
    return auth_check_headers(file, auth_build_granted, &ctx, auth_source_secret_refusal, &ctx, error);
}
