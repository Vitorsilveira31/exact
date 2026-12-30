// contract/types/src/url.rs
#include "types.h"

static const struct slice RASTER_DATA_IMAGE_PREFIXES_1[] = {
    TEXT("data:image/png;base64,"),
    TEXT("data:image/jpeg;base64,"),
    TEXT("data:image/webp;base64,"),
    TEXT("data:image/gif;base64,"),
};
const struct slice_list RASTER_DATA_IMAGE_PREFIXES = {(void *)RASTER_DATA_IMAGE_PREFIXES_1, 4, 0};

static bool url_valid_scheme_ident(struct slice s);

// url.rs:48-55
// Validates RFC 3986 scheme syntax (`ALPHA *( ALPHA / DIGIT / "+" / "-" / "." )`).
static bool url_valid_scheme_ident(struct slice s) {
    if (!s.length || !is_ascii_letter((unsigned char)s.at[0]))
        return false;
    for (uint32_t i = 1; i < s.length; i++) {
        uint32_t b = (unsigned char)s.at[i];
        if (!is_ascii_alphanumeric(b) && b != '+' && b != '-' && b != '.')
            return false;
    }
    return true;
}

static bool url_refuse(struct url_refusal *error, struct url_refusal refusal) {
    *error = refusal;
    return false;
}

static bool url_is_slash(char c) {
    return c == '/' || c == '\\';
}

static bool url_scheme_stop(char c) {
    return c == ':' || url_is_slash(c) || c == '?' || c == '#';
}

// url.rs:124-179
bool url_admit_url_scheme(struct slice raw, enum url_sink sink, struct slice_list declared_custom_schemes,
                          struct url_refusal *error) {
    for (uint32_t i = 0; i < raw.length;) {
        if (is_control(next_code_point(raw, &i)))
            return url_refuse(error, (struct url_refusal){URL_REFUSAL_CONTROL_CHARACTER});
    }
    struct slice trimmed = slice_trim_of(raw, TEXT(" "));
    if (!trimmed.length)
        return true;
    if (trimmed.length >= 2 && url_is_slash(trimmed.at[0]) && url_is_slash(trimmed.at[1]))
        return url_refuse(error, (struct url_refusal){URL_REFUSAL_SCHEME_RELATIVE});
    if (url_is_slash(trimmed.at[0]) || slice_starts(trimmed, TEXT("?")) || slice_starts(trimmed, TEXT("#")))
        return true;

    uint32_t end = 0;
    while (end < trimmed.length && !url_scheme_stop(trimmed.at[end]))
        end++;
    if (end == trimmed.length || trimmed.at[end] != ':')
        return true;
    struct slice scheme = slice_ascii_lower(slice_to(trimmed, end));

    if (slice_is(scheme, "javascript"))
        return url_refuse(error, (struct url_refusal){URL_REFUSAL_FORBIDDEN_SCHEME,
                                                      .forbidden_scheme = TEXT("javascript")});
    if (slice_is(scheme, "vbscript"))
        return url_refuse(
            error, (struct url_refusal){URL_REFUSAL_FORBIDDEN_SCHEME, .forbidden_scheme = TEXT("vbscript")});
    if (slice_is(scheme, "data")) {
        if (sink == URL_SINK_IMAGE_SRC) {
            struct slice lower = slice_ascii_lower(trimmed);
            EACH (prefix, RASTER_DATA_IMAGE_PREFIXES)
                if (slice_starts(lower, *prefix))
                    return true;
        }
        return url_refuse(error, (struct url_refusal){URL_REFUSAL_DISALLOWED_DATA_URL});
    }
    if (slice_in(scheme, "http", "https"))
        return true;
    if (slice_in(scheme, "mailto", "tel") && sink != URL_SINK_IMAGE_SRC && sink != URL_SINK_MEDIA_SRC)
        return true;
    EACH (custom, declared_custom_schemes)
        if (url_valid_scheme_ident(*custom) && slice_equal_ignore_case(*custom, scheme))
            return true;
    return url_refuse(error,
                      (struct url_refusal){URL_REFUSAL_UNDECLARED_SCHEME, .undeclared_scheme = scheme});
}

static bool url_has_space(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        if (is_whitespace(next_code_point(text, &i)))
            return true;
    }
    return false;
}

// url.rs:200-239
bool url_normalize_http_origin(struct slice url, struct slice *out, struct slice *error) {
    uint32_t brace = slice_find(url, TEXT("{"), 0);
    struct slice head = slice_to(url, brace == NONE ? url.length : brace);
    struct slice scheme = {};
    struct slice rest = {};
    if (!slice_split_once(head, TEXT("://"), &scheme, &rest)) {
        *error = TEXT("the URL is absolute: `https://host/path`");
        return false;
    }
    scheme = slice_ascii_lower(scheme);
    if (!slice_in(scheme, "https", "http")) {
        *error = format("the URL's scheme is `https` or `http`, not `{}`", scheme);
        return false;
    }
    // The authority ends at a path, a query or a fragment, or at the end of
    // a URL with no `{…}` at all (`https://api.example.com`).
    uint32_t end = 0;
    while (end < rest.length && rest.at[end] != '/' && rest.at[end] != '?' && rest.at[end] != '#')
        end++;
    if (end == rest.length && head.length != url.length) {
        *error = TEXT("the URL's origin is written out, before any `{…}`: `https://host/{id}`, "
                      "not `https://{host}/…`");
        return false;
    }
    struct slice authority = slice_to(rest, end);
    if (!authority.length) {
        *error = TEXT("the URL names no host");
        return false;
    }
    if (slice_contains(authority, TEXT("@"))) {
        *error = TEXT("the URL has no user or password");
        return false;
    }
    if (url_has_space(authority) || slice_contains(authority, TEXT("\\"))) {
        *error = TEXT("the URL's host has a space or `\\`");
        return false;
    }
    struct slice lower = slice_ascii_lower(authority);
    struct slice host = {};
    struct slice port = {};
    if (slice_rsplit_once(lower, TEXT(":"), &host, &port)
        && ((slice_is(scheme, "https") && slice_is(port, "443"))
            || (slice_is(scheme, "http") && slice_is(port, "80"))))
        lower = host;
    *out = format("{}://{}", scheme, lower);
    return true;
}
