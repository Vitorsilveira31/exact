// contract/cli/src/manifest/auth.rs
#include "../driver.h"

#define PASSWORD TEXT("password")

static bool auth_read_scopes(struct json_option scopes, struct slice_list *out, struct slice *error);
static bool auth_second_client(struct json entry, struct slice client, struct slice_option resource,
                               bool user_info, struct slice_slice_pair *out, struct slice *error);
static bool auth_authorization_query(struct slice *endpoint, struct slice_option resource,
                                     struct json_option parameters, struct slice *error);

// Whether the text has a control character.
static bool auth_has_control(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        if (is_control(next_code_point(text, &i)))
            return true;
    }
    return false;
}

// Whether the text has a white-space or control character, which a scope may not have.
static bool auth_has_bad_scope_character(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if (auth_whitespace(c) || is_control(c))
            return true;
    }
    return false;
}

// A member removed from the copy of the auth object, which must be a nonempty string.
static bool auth_take_text(struct slice_json_map *auth, struct slice key, struct slice *out,
                           struct slice *error) {
    struct json value = {};
    if (slice_json_map_remove(auth, key, &value) && json_is_text(&value, out) && out->length)
        return true;
    *error = format("app.json auth.{} needs a nonempty string", key);
    return false;
}

// A removed endpoint: a nonempty string that is an absolute HTTPS URL.
static bool auth_endpoint(struct slice_json_map *auth, struct slice key, struct slice *out,
                          struct slice *error) {
    if (!auth_take_text(auth, key, out, error))
        return false;
    if (!auth_endpoint_ok(*out)) {
        *error = format("app.json auth.{} needs an absolute HTTPS URL without userinfo or a fragment; "
                        "HTTP is allowed only for localhost, 127.0.0.1 or [::1]",
                        key);
        return false;
    }
    return true;
}

// The names that an authorization query may not set, because the library sets them.
static bool auth_reserved(struct slice name) {
    return slice_in(name, "response_type", "response_mode", "client_id", "client_secret", "client_assertion",
                    "redirect_uri", "scope", "state", "code_challenge", "code_challenge_method", "nonce",
                    "request", "request_uri", "code", "code_verifier", "access_token", "refresh_token",
                    "id_token", "grant_type", "iss");
}

// Appends one `name=value` to an endpoint's query, which gets its `?` or `&` first.
static bool auth_append(struct builder *b, struct slice_set *names, bool *has_query, struct slice name,
                        struct slice value, struct slice *error) {
    if (!slice_set_add(names, name)) {
        *error = format("set auth parameter {:?} only once", name);
        return false;
    }
    put(b, *has_query ? TEXT("&") : TEXT("?"));
    *has_query = true;
    put(b, name);
    put(b, TEXT("="));
    put(b, fetch_template_encode(value));
    return true;
}

// The other client of an Apple entry: `additionalClients` holds one object with `clientId` and
// `resource` and no other key.
static bool auth_other_client(struct json entry, struct slice *client_id, struct slice *resource) {
    struct slice_json_map *apple = json_is_object(&entry);
    if (!apple || apple->count != 1)
        return false;
    struct json *list = slice_json_map_get(*apple, TEXT("additionalClients"));
    struct json_list *clients = list ? json_is_array(list) : nullptr;
    if (!clients || clients->count != 1)
        return false;
    struct slice_json_map *other = json_is_object(&clients->at[0]);
    if (!other || other->count != 2)
        return false;
    struct json *id = slice_json_map_get(*other, TEXT("clientId"));
    struct json *url = slice_json_map_get(*other, TEXT("resource"));
    return id && url && json_is_text(id, client_id) && json_is_text(url, resource);
}

// auth.rs:110-114
bool manifest_auth(const struct manifest *self, struct auth_manifest_option *out, struct slice *error) {
    if (!manifest_provider(&self->json, out, error))
        return false;
    struct web_auth_option web = {};
    return auth_web_auth(&self->json, &web, error);
}

// auth.rs:116-228
bool manifest_provider(const struct json *json, struct auth_manifest_option *out, struct slice *error) {
    *out = (struct auth_manifest_option){};
    struct json *value = json_get(json, TEXT("auth"));
    if (!value)
        return true;
    if (!json_is_object(value)) {
        *error = TEXT("app.json auth must be an object");
        return false;
    }
    struct slice_json_map auth = json_clone(*value).object;
    struct json *scope = slice_json_map_get(auth, TEXT("scope"));
    struct slice unused = {};
    if (!auth.count || (auth.count == 1 && scope && json_is_text(scope, &unused)))
        return true;
    slice_json_map_remove(&auth, TEXT("web"), nullptr);
    struct json apple_value = {};
    bool has_apple = slice_json_map_remove(&auth, TEXT("apple"), &apple_value);
    struct json_option scopes = {};
    scopes.some = slice_json_map_remove(&auth, TEXT("scopes"), &scopes.value);
    struct json_option parameters = {};
    parameters.some = slice_json_map_remove(&auth, TEXT("authorizationParameters"), &parameters.value);
    bool has_resource = slice_json_map_has(auth, TEXT("resource"));
    bool has_user_info = slice_json_map_has(auth, TEXT("userInfoEndpoint"));

    struct slice kind = {};
    if (!auth_take_text(&auth, TEXT("kind"), &kind, error))
        return false;
    bool password = false;
    if (slice_is(kind, "oauth2-pkce"))
        password = false;
    else if (slice_equal(kind, PASSWORD))
        password = true;
    else {
        *error = TEXT("app.json auth.kind must be `oauth2-pkce` or `password`");
        return false;
    }
    struct slice client_id = {};
    if (!auth_take_text(&auth, TEXT("clientId"), &client_id, error))
        return false;
    if (!slice_trim(client_id).length || auth_has_control(client_id)) {
        *error = TEXT("app.json auth.clientId must be a nonempty string without control characters");
        return false;
    }
    struct slice callback = {};
    if (!password && !auth_take_text(&auth, TEXT("callback"), &callback, error))
        return false;
    if (!password && !auth_callback_ok(callback)) {
        *error =
            TEXT("app.json auth.callback needs a private-use reverse-DNS URI scheme with a path or a DNS "
                 "host, such as `com.example.app:/oauth` or `com.example.app://oauth`, without a fragment");
        return false;
    }
    if (!auth_callback_query(callback, error))
        return false;
    struct slice secret = {};
    if (!auth_take_text(&auth, TEXT("secret"), &secret, error))
        return false;
    if (!auth_valid_secret(secret)) {
        *error = TEXT("app.json auth.secret needs a valid `secret.keep` name");
        return false;
    }
    struct slice issuer = {};
    if (!auth_endpoint(&auth, TEXT("issuer"), &issuer, error))
        return false;
    struct slice token_endpoint = {};
    if (!auth_endpoint(&auth, TEXT("tokenEndpoint"), &token_endpoint, error))
        return false;

    if (password) {
        struct slice browser = {};
        bool found = true;
        if (has_apple)
            browser = TEXT("apple");
        else if (parameters.some)
            browser = TEXT("authorizationParameters");
        else if (auth.count)
            browser = auth.at[0].key;
        else
            found = false;
        if (found) {
            *error = format("app.json auth.{} is not a setting of a `password` sign-in; remove it", browser);
            return false;
        }
        struct slice_list scope_list = {};
        if (scopes.some && !auth_read_scopes(scopes, &scope_list, error))
            return false;
        *out = (struct auth_manifest_option){true,
                                             {
                                                 .password = true,
                                                 .issuer = issuer,
                                                 .token_endpoint = token_endpoint,
                                                 .client_id = client_id,
                                                 .scopes = scope_list,
                                                 .callback = callback,
                                                 .secret = secret,
                                             }};
        return true;
    }

    struct slice authorization_endpoint = {};
    if (!auth_endpoint(&auth, TEXT("authorizationEndpoint"), &authorization_endpoint, error))
        return false;
    struct slice_option resource = {};
    if (has_resource) {
        if (!auth_endpoint(&auth, TEXT("resource"), &resource.value, error))
            return false;
        resource.some = true;
    }
    struct slice_option user_info_endpoint = {};
    if (has_user_info) {
        if (!auth_endpoint(&auth, TEXT("userInfoEndpoint"), &user_info_endpoint.value, error))
            return false;
        user_info_endpoint.some = true;
    }
    struct slice_slice_pair_option apple_client = {};
    if (has_apple) {
        if (!auth_second_client(apple_value, client_id, resource, user_info_endpoint.some,
                                &apple_client.value, error))
            return false;
        apple_client.some = true;
    }
    if (!auth_authorization_query(&authorization_endpoint, resource, parameters, error))
        return false;
    if (auth.count) {
        *error = format("app.json auth has unknown key `{}`; remove it", auth.at[0].key);
        return false;
    }
    struct slice_list scope_list = {};
    if (!auth_read_scopes(scopes, &scope_list, error))
        return false;
    *out = (struct auth_manifest_option){true,
                                         {
                                             .password = false,
                                             .issuer = issuer,
                                             .authorization_endpoint = authorization_endpoint,
                                             .token_endpoint = token_endpoint,
                                             .user_info_endpoint = user_info_endpoint,
                                             .apple_client = apple_client,
                                             .client_id = client_id,
                                             .scopes = scope_list,
                                             .callback = callback,
                                             .secret = secret,
                                         }};
    return true;
}

// auth.rs:237-245
static bool auth_read_scopes(struct json_option scopes, struct slice_list *out, struct slice *error) {
    struct slice_list list = {};
    struct json_list *items = scopes.some ? json_is_array(&scopes.value) : nullptr;
    bool valid = items != nullptr && items->count != 0;
    for (uint32_t i = 0; valid && i < items->count; i++) {
        struct slice text = {};
        valid = json_is_text(&items->at[i], &text) && text.length != 0 && !auth_has_bad_scope_character(text);
        if (valid)
            PUSH(&list, text);
    }
    if (!valid) {
        *error = TEXT("app.json auth.scopes needs a nonempty array of nonempty strings without whitespace or "
                      "control characters");
        return false;
    }
    *out = list;
    return true;
}

// auth.rs:247-281
static bool auth_second_client(struct json entry, struct slice client, struct slice_option resource,
                               bool user_info, struct slice_slice_pair *out, struct slice *error) {
    struct slice invalid =
        TEXT("auth.apple.additionalClients needs one other clientId, userInfoEndpoint and two "
             "HTTPS resources with distinct origins");
    struct slice other_client = {};
    struct slice other_resource = {};
    if (!auth_other_client(entry, &other_client, &other_resource)) {
        *error = invalid;
        return false;
    }
    if (!resource.some) {
        *error = invalid;
        return false;
    }
    struct slice primary = resource.value;
    if (!user_info || !slice_trim(other_client).length || auth_has_control(other_client)
        || slice_equal(other_client, client) || !slice_starts(primary, TEXT("https://"))
        || !slice_starts(other_resource, TEXT("https://")) || !auth_endpoint_ok(other_resource)) {
        *error = invalid;
        return false;
    }
    struct grants_origin first = {};
    struct grants_origin second = {};
    if (!grants_origin_of(primary, &first, error))
        return false;
    if (!grants_origin_of(other_resource, &second, error))
        return false;
    if (slice_equal(first.scheme, second.scheme) && slice_equal(first.host, second.host)
        && first.port == second.port) {
        *error = invalid;
        return false;
    }
    *out = (struct slice_slice_pair){other_client, other_resource};
    return true;
}

// Authorize with public provider parameters. Only the resource indicator also belongs on the code
// and refresh grants (RFC 8707).
// auth.rs:285-363
static bool auth_authorization_query(struct slice *endpoint, struct slice_option resource,
                                     struct json_option parameters, struct slice *error) {
    struct slice_set names = {};
    struct slice query = {};
    slice_split_once(*endpoint, TEXT("?"), nullptr, &query);
    struct slice_list pairs = slice_split(query, TEXT("&"));
    EACH (pair, pairs) {
        if (!pair->length)
            continue;
        struct slice before = {};
        struct slice after = {};
        struct slice name = *pair;
        struct slice value = {};
        if (slice_split_once(*pair, TEXT("="), &before, &after)) {
            name = before;
            value = after;
        }
        name = auth_form_decoded(name);
        if (auth_reserved(name) || !slice_set_add(&names, name)) {
            *error = format("remove the reserved or repeated parameter {:?} from auth.authorizationEndpoint",
                            name);
            return false;
        }
        if (slice_equal(name, TEXT("resource")) && !auth_endpoint_ok(auth_form_decoded(value))) {
            *error = TEXT("use an absolute HTTPS URL for the resource indicator");
            return false;
        }
    }

    struct builder b = {};
    put(&b, *endpoint);
    bool has_query = slice_contains(*endpoint, TEXT("?"));
    if (resource.some && !auth_append(&b, &names, &has_query, TEXT("resource"), resource.value, error))
        return false;
    if (parameters.some) {
        struct slice_json_map *params = json_is_object(&parameters.value);
        if (!params) {
            *error = TEXT("auth.authorizationParameters needs an object of strings");
            return false;
        }
        EACH (param, *params) {
            struct slice name = param->key;
            bool plain = name.length != 0;
            for (uint32_t i = 0; plain && i < name.length; i++) {
                uint8_t c = name.at[i];
                plain = is_ascii_alphanumeric(c) || c == '-' || c == '.' || c == '_';
            }
            if (auth_reserved(name) || slice_equal(name, TEXT("resource")) || !plain) {
                *error = format("remove reserved or invalid auth.authorizationParameters key {:?}", name);
                return false;
            }
            struct slice text = {};
            if (!json_is_text(&param->value, &text) || !text.length || auth_has_control(text)) {
                *error = format("auth.authorizationParameters.{} needs a nonempty string without control "
                                "characters",
                                name);
                return false;
            }
            if (!auth_append(&b, &names, &has_query, name, text, error))
                return false;
        }
    }
    *endpoint = built(&b);
    return true;
}

// auth.rs:375-383
bool auth_api_origin(struct slice value) {
    if (!auth_endpoint_ok(value))
        return false;
    struct slice authority = {};
    if (!slice_split_once(value, TEXT("://"), nullptr, &authority))
        return false;
    struct slice trimmed = {};
    if (slice_strip_suffix(authority, TEXT("/"), &trimmed))
        authority = trimmed;
    for (uint32_t i = 0; i < authority.length; i++) {
        uint8_t c = authority.at[i];
        if (c == '/' || c == '?' || c == '%' || c == '{' || c == '}')
            return false;
    }
    return true;
}
