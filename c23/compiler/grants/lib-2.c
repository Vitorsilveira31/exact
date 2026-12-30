// grants/src/lib.rs
#include "grants.h"

static bool grants_is_scheme_source(struct slice target);

// The next word of a line, as `Iterator::next` gives it: `next` is the index of the word after it.
static bool take_word(struct slice_list words, uint32_t *next, struct slice *word) {
    if (*next >= words.count)
        return false;
    *word = words.at[(*next)++];
    return true;
}

// Whether `authority` holds a character that an origin cannot have.
static bool origin_has_path_char(struct slice authority) {
    for (uint32_t i = 0; i < authority.length; i++)
        switch (authority.at[i]) {
        case '/':
        case '\\':
        case '?':
        case '#':
            return true;
        }
    return false;
}

// lib.rs:568-761
bool grant_set_parse(struct slice spec, struct grant_set *out, struct slice *error) {
    struct grant_set set = grant_set_none();
    struct slice_list lines = slice_lines(spec);
    for (uint32_t index = 0; index < lines.count; index++) {
        struct slice line = slice_trim(lines.at[index]);
        if (!line.length || slice_starts(line, TEXT("#")))
            continue;
        struct slice_list parts = slice_split_whitespace(line);
        struct slice capability = parts.at[0];
        uint32_t next = 1;
        struct slice first = {};
        if (!take_word(parts, &next, &first)) {
            *error = format("line {}: `{}` needs a target", index + 1, capability);
            return false;
        }
        // Decode one complete target; never reinterpret decoded content as grant lines. Legacy
        // unquoted tokenization stays unchanged.
        bool quoted_target = slice_in(capability, "fs.read", "fs.write") && slice_starts(first, TEXT("\""));
        struct slice quoted = {};
        if (quoted_target) {
            struct json value = {};
            struct slice decode_error = {};
            if (!json_parse(slice_trim_start(slice_from(line, capability.length)), &value, &decode_error)) {
                *error = format("line {}: bad quoted filesystem target: {}", index + 1, decode_error);
                return false;
            }
            // The first token is a string, so the value is one.
            if (!json_is_text(&value, &quoted))
                UNREACHABLE("quoted target is a string");
            for (uint32_t i = 0; i < quoted.length;) {
                if (is_control(next_code_point(quoted, &i))) {
                    *error =
                        format("line {}: quoted filesystem target contains a control character", index + 1);
                    return false;
                }
            }
        }
        struct slice target = quoted_target ? quoted : first;
        if (slice_in(capability, "net.fetch", "net.websocket") && slice_contains(target, TEXT("@"))) {
            // `https://api.example.com@evil.com` is the origin `evil.com`: a line that reads as one host and
            // admits another is refused here, before either parser (native or the browser's) sees it.
            *error = format("line {}: `{}`: an origin has no user or password", index + 1, target);
            return false;
        }
        struct grant grant = {};
        if (slice_in(capability, "net.fetch", "net.websocket") && slice_equal(target, LOCAL_NETWORK)) {
            // The local network, decided from a URL's host as written (LLP 1133.036 D5). Only a development
            // build's bake writes the word after it.
            bool loopback = false;
            struct slice extra = {};
            if (take_word(parts, &next, &extra)) {
                if (!slice_equal(extra, DEVELOPMENT)) {
                    *error = format("line {}: unexpected `{}` after the target", index + 1, extra);
                    return false;
                }
                loopback = true;
            }
            if (slice_is(capability, "net.fetch"))
                grant = (struct grant){.kind = GRANT_FETCH_LOCAL_NETWORK, .fetch_local_network = {loopback}};
            else
                grant = (struct grant){.kind = GRANT_WEB_SOCKET_LOCAL_NETWORK,
                                       .web_socket_local_network = {loopback}};
        } else if (slice_in(capability, "net.fetch", "net.websocket") && grants_is_scheme_source(target)) {
            // A scheme source, as CSP writes one (`https:`): every origin of the scheme. The platform's own
            // refusals still apply (App Transport Security, a browser's mixed-content blocking).
            struct slice scheme = slice_ascii_lower(slice_to(target, target.length - 1));
            if (slice_is(capability, "net.fetch") && slice_in(scheme, "http", "https")) {
                grant = (struct grant){.kind = GRANT_FETCH_SCHEME, .fetch_scheme = scheme};
            } else if (slice_is(capability, "net.websocket") && slice_in(scheme, "ws", "wss")) {
                grant = (struct grant){.kind = GRANT_WEB_SOCKET_SCHEME, .web_socket_scheme = scheme};
            } else {
                struct slice schemes =
                    slice_is(capability, "net.fetch") ? TEXT("`http:` or `https:`") : TEXT("`ws:` or `wss:`");
                *error = format("line {}: `{}`: a scheme-wide `{}` line is {}", index + 1, target, capability,
                                schemes);
                return false;
            }
        } else if (slice_in(capability, "net.fetch", "net.websocket")
                   && slice_contains(target, TEXT("://*."))) {
            struct grants_origin suffix = {};
            struct slice pattern_error = {};
            if (!grants_subdomains(target, &suffix, &pattern_error)) {
                *error = format("line {}: bad origin pattern `{}`: {}", index + 1, target, pattern_error);
                return false;
            }
            if (slice_is(capability, "net.fetch")) {
                if (!slice_in(suffix.scheme, "http", "https")) {
                    *error = format("line {}: `{}`: a subdomain `net.fetch` line needs `http` or `https`",
                                    index + 1, target);
                    return false;
                }
                grant = (struct grant){.kind = GRANT_FETCH_SUBDOMAINS, .fetch_subdomains = suffix};
            } else if (slice_in(suffix.scheme, "ws", "wss")) {
                grant = (struct grant){.kind = GRANT_WEB_SOCKET_SUBDOMAINS, .web_socket_subdomains = suffix};
            } else {
                *error = format("line {}: `{}`: a subdomain `net.websocket` line needs `ws` or `wss`",
                                index + 1, target);
                return false;
            }
        } else if (slice_in(capability, "net.fetch", "net.websocket")) {
            if (slice_contains(target, TEXT("*"))) {
                *error = format("line {}: `{}`: `*` is allowed only as `{} scheme://*.domain`", index + 1,
                                target, capability);
                return false;
            }
            struct grants_origin origin = {};
            struct slice origin_error = {};
            if (!grants_origin_grant(target, false, &origin, &origin_error)) {
                *error = format("line {}: bad origin `{}`: {}", index + 1, target, origin_error);
                return false;
            }
            if (slice_is(capability, "net.fetch") && !slice_in(origin.scheme, "http", "https")) {
                *error =
                    format("line {}: `{}`: a `net.fetch` line needs `http` or `https`", index + 1, target);
                return false;
            }
            // A socket's origin is `ws` or `wss`: a line with another scheme would admit none.
            if (slice_is(capability, "net.websocket") && !slice_in(origin.scheme, "ws", "wss")) {
                *error =
                    format("line {}: `{}`: a `net.websocket` line needs `ws` or `wss`", index + 1, target);
                return false;
            }
            if (slice_is(capability, "net.fetch"))
                grant = (struct grant){.kind = GRANT_FETCH, .fetch = origin};
            else
                grant = (struct grant){.kind = GRANT_WEB_SOCKET, .web_socket = origin};
        } else if (slice_in(capability, "fs.read", "fs.write", "sqlite.open")) {
            struct path_prefix_option prefix = path_prefix_new(target);
            if (!prefix.some) {
                *error = format("line {}: `{}` must be an absolute, resolved path", index + 1, target);
                return false;
            }
            struct slice refusal = {};
            if (!grants_namespace_refusal(capability, &prefix.value, &refusal)) {
                *error = format("line {}: `{}`: {}", index + 1, target, refusal);
                return false;
            }
            if (slice_is(capability, "fs.read"))
                grant = (struct grant){.kind = GRANT_FS_READ, .fs_read = prefix.value};
            else if (slice_is(capability, "fs.write"))
                grant = (struct grant){.kind = GRANT_FS_WRITE, .fs_write = prefix.value};
            else
                grant = (struct grant){.kind = GRANT_SQLITE_OPEN, .sqlite_open = prefix.value};
        } else if (slice_is(capability, "env.read")) {
            grant = (struct grant){.kind = GRANT_ENV_READ, .env_read = target};
        } else if (slice_is(capability, "secret.keep")) {
            if (!grants_valid_name(target)) {
                *error =
                    format("line {}: `{}` is not a secret name ([a-z0-9._-]{{1,64}})", index + 1, target);
                return false;
            }
            if (slice_starts(target, PRESENCE_PREFIX)) {
                *error = format("line {}: `{}`: `{}` names are the runner's own", index + 1, target,
                                PRESENCE_PREFIX);
                return false;
            }
            // The words after the name are its presence policy (LLP 1133.010 D4), which this grammar checks
            // and the runner reads; the grant is the name's either way.
            struct slice_list rest = SUBLIST(parts, next, parts.count);
            next = parts.count;
            struct presence_option presence = {};
            struct slice presence_error = {};
            if (!presence_words(rest, &presence, &presence_error)) {
                *error = format("line {}: {}", index + 1, presence_error);
                return false;
            }
            grant = (struct grant){.kind = GRANT_SECRET_KEEP, .secret_keep = target};
        } else if (slice_is(capability, "storage.kv")) {
            if (!grants_valid_name(target)) {
                *error = format("line {}: `{}` is not a kv scope ([a-z0-9._-]{{1,64}})", index + 1, target);
                return false;
            }
            grant = (struct grant){.kind = GRANT_STORAGE_KV, .storage_kv = target};
        } else {
            *error = format("line {}: unknown capability `{}`", index + 1, capability);
            return false;
        }
        // One capability and one target per line. Anything after the target refuses the line: a manifest typo
        // that split a target must stop a deployment, not silently grant its first word.
        struct slice extra = {};
        if (take_word(parts, &next, &extra) && !quoted_target) {
            *error = format("line {}: unexpected `{}` after the target", index + 1, extra);
            return false;
        }
        set = grant_set_with(set, grant);
    }
    *out = set;
    return true;
}

// lib.rs:770-781
bool grants_namespace_refusal(struct slice capability, const struct path_prefix *prefix,
                              struct slice *error) {
    struct slice_list components = path_prefix_components(prefix);
    if (components.count == 1 && slice_is(components.at[0], "home:")) {
        *error = TEXT("home-grant-whole: a line names a subtree of the home directory, such as `home:/.ssh`");
        return false;
    }
    if (components.count >= 1 && slice_is(components.at[0], "bundle:") && !slice_is(capability, "fs.read")) {
        *error = format("the bundle is read only: `{}` cannot name it", capability);
        return false;
    }
    return true;
}

// A CSP scheme source (CSP3 `scheme-source`): a scheme and its colon, nothing else.
static bool grants_is_scheme_source(struct slice target) {
    struct slice scheme = {};
    if (!slice_strip_suffix(target, TEXT(":"), &scheme) || !scheme.length || !is_ascii_letter(scheme.at[0]))
        return false;
    for (uint32_t i = 1; i < scheme.length; i++) {
        uint32_t c = scheme.at[i];
        if (!is_ascii_alphanumeric(c) && c != '+' && c != '-' && c != '.')
            return false;
    }
    return true;
}

// lib.rs:795-797
bool grants_origin_of(struct slice url, struct grants_origin *out, struct slice *error) {
    return grants_origin(url, false, out, error);
}

// lib.rs:803-811
bool grants_subdomains(struct slice target, struct grants_origin *out, struct slice *error) {
    struct slice scheme = {}, rest = {};
    if (!slice_split_once(target, TEXT("://*."), &scheme, &rest)) {
        *error = TEXT("expected `scheme://*.domain`");
        return false;
    }
    if (slice_contains(rest, TEXT("*")) || slice_contains(scheme, TEXT("*"))) {
        *error = TEXT("`*` is allowed only as the whole leftmost label");
        return false;
    }
    return grants_origin_grant(format("{}://{}", scheme, rest), true, out, error);
}

// lib.rs:815-822
bool grants_origin_grant(struct slice target, bool wildcard, struct grants_origin *out, struct slice *error) {
    struct slice scheme = {}, rest = {};
    if (!slice_split_once(target, TEXT("://"), &scheme, &rest)) {
        *error = TEXT("expected scheme://host");
        return false;
    }
    struct slice authority = slice_ends(rest, TEXT("/")) ? slice_to(rest, rest.length - 1) : rest;
    if (slice_contains(scheme, TEXT(":")) || origin_has_path_char(authority)) {
        *error = TEXT("an origin has no path, query or fragment");
        return false;
    }
    return grants_origin(target, wildcard, out, error);
}

#if !EXACT_WASM
// lib.rs:827-847
bool grants_origin(struct slice target, bool wildcard, struct grants_origin *out, struct slice *error) {
    struct web_url url = {};
    if (!web_url_parse(target, &url, error))
        return false;
    if (url.host_kind == WEB_HOST_NONE) {
        *error = TEXT("origin has no host");
        return false;
    }
    struct slice host = url.host;
    if (url.host_kind == WEB_HOST_DOMAIN && subsumes_host_has_empty_label(host)) {
        *error = TEXT("host contains an empty DNS label");
        return false;
    }
    if (wildcard) {
        if (url.host_kind != WEB_HOST_DOMAIN) {
            *error = TEXT("the suffix must be a domain, not an address");
            return false;
        }
        uint32_t labels = 0;
        EACH (label, slice_split(host, TEXT(".")))
            labels += label->length > 0;
        if (labels < 2 || slice_ends(host, TEXT("."))) {
            *error = TEXT("the suffix needs at least two labels (`*.example.com`, not `*.com`)");
            return false;
        }
    }
    struct u16_option port = web_url_port(&url);
    if (!port.some) {
        *error = format("no default port for `{}`", url.scheme);
        return false;
    }
    *out = grants_origin_new(url.scheme, host, port.value);
    return true;
}
#else
// lib.rs:850-901
#if defined(__wasm__)
__attribute__((import_module("exact_grants"), import_name("origin")))
#endif
extern int32_t grants_browser_origin(const char *input, size_t length, uint32_t wildcard,
                                     char *output, size_t capacity);

bool grants_origin(struct slice target, bool wildcard, struct grants_origin *out, struct slice *error) {
    // Ask for the length first. Allocation can grow WebAssembly memory and
    // invalidate a view held by the browser between the two calls.
    int32_t size = grants_browser_origin(target.at, target.length, wildcard, nullptr, 0);
    if (size < 1) {
        *error = TEXT("invalid URL origin");
        return false;
    }
    char *output = allocate((size_t)size);
    if (grants_browser_origin(target.at, target.length, wildcard, output, (size_t)size) != size) {
        *error = TEXT("invalid URL origin");
        return false;
    }
    struct slice text = {output, (uint32_t)size};
    if (!text_is_utf8(text)) {
        *error = TEXT("invalid URL origin");
        return false;
    }
    struct slice_list parts = slice_split(text, TEXT("\0"));
    struct slice scheme = parts.at[0];
    if (parts.count < 2) {
        *error = TEXT("invalid URL origin");
        return false;
    }
    struct slice host = parts.at[1];
    if (!slice_starts(host, TEXT("[")) && subsumes_host_has_empty_label(host)) {
        *error = TEXT("host contains an empty DNS label");
        return false;
    }
    if (parts.count < 3) {
        *error = TEXT("invalid URL origin");
        return false;
    }
    uint16_t port = 0;
    if (!slice_u16(parts.at[2], &port)) {
        *error = TEXT("invalid URL port");
        return false;
    }
    *out = grants_origin_new(scheme, host, port);
    return true;
}
#endif

// lib.rs:904-910
bool grants_valid_name(struct slice name) {
    if (name.length < 1 || name.length > 64)
        return false;
    bool all_dots = true;
    for (uint32_t i = 0; i < name.length; i++) {
        uint32_t c = name.at[i];
        if (!is_ascii_lower(c) && !is_ascii_digit(c) && c != '.' && c != '_' && c != '-')
            return false;
        all_dots = all_dots && c == '.';
    }
    return !all_dots;
}
