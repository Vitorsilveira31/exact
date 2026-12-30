// `Url::parse` of the WHATWG URL Standard, the basic URL parser without a base, as the url crate 2.5 runs it.
#include "web-host.h"

enum encode_set : uint8_t {
    ENCODE_C0,
    ENCODE_FRAGMENT,
    ENCODE_QUERY,
    ENCODE_SPECIAL_QUERY,
    ENCODE_PATH,
    ENCODE_USERINFO
};

static bool must_encode(uint8_t byte, enum encode_set set) {
    if (byte < 0x20 || byte > 0x7E) return true;
    bool query = byte == ' ' || byte == '"' || byte == '#' || byte == '<' || byte == '>';
    bool path = query || byte == '?' || byte == '`' || byte == '{' || byte == '}';
    switch (set) {
    case ENCODE_C0: return false;
    case ENCODE_FRAGMENT: return byte == ' ' || byte == '"' || byte == '<' || byte == '>' || byte == '`';
    case ENCODE_QUERY: return query;
    case ENCODE_SPECIAL_QUERY: return query || byte == '\'';
    case ENCODE_PATH: return path || byte == '^';
    case ENCODE_USERINFO:
        return path || byte == '/' || byte == ':' || byte == ';' || byte == '=' || byte == '@'
               || (byte >= '[' && byte <= '^') || byte == '|';
    }
    return false;
}

static void put_encoded(struct builder *out, uint8_t byte, enum encode_set set) {
    if (must_encode(byte, set))
        put_format(out, "%{:02X}", (uint64_t)byte);
    else
        put_byte(out, (char)byte);
}

// The text a builder holds, which the builder then forgets: the next text starts in fresh memory.
static struct slice take(struct builder *b) {
    struct slice text = built(b);
    *b = (struct builder){};
    return text;
}

static bool is_special(struct slice scheme) {
    return slice_in(scheme, "http", "https", "ws", "wss", "ftp", "file");
}

// The port of a scheme when a URL does not write one, or -1 for a scheme without one.
static int32_t default_port(struct slice scheme) {
    if (slice_in(scheme, "http", "ws")) return 80;
    if (slice_in(scheme, "https", "wss")) return 443;
    if (slice_is(scheme, "ftp")) return 21;
    return -1;
}

// The components of a parsed URL, before serialization.
struct parts {
    struct slice scheme;
    struct builder username, password;
    struct builder path_text; // of an opaque path
    struct slice_list segments;
    struct builder query, fragment;
    struct web_host host;
    struct builder buffer;
    bool has_password, has_host, has_port, has_query, has_fragment, opaque, at_sign_seen, password_seen;
    bool has_authority;
    bool inside_brackets;
    bool lone_at_sign; // the only `@` of the authority, at its start: the userinfo is empty
    uint16_t port;
};

static bool is_windows_drive_letter(struct slice text) {
    return text.length == 2 && is_ascii_letter((uint8_t)text.at[0])
           && (text.at[1] == ':' || text.at[1] == '|');
}

// A segment that the url crate reads as a Windows drive letter, with a colon or a bar and, when it is longer,
// a backslash after it. The crate keeps such a last segment on `..` in every scheme.
static bool is_drive_segment(struct slice text) {
    return text.length >= 2 && is_ascii_letter((uint8_t)text.at[0])
           && (text.at[1] == ':' || text.at[1] == '|') && (text.length == 2 || text.at[2] == '\\');
}

static bool is_single_dot(struct slice text) {
    return slice_is(text, ".") || slice_equal_ignore_case(text, TEXT("%2e"));
}

static bool is_double_dot(struct slice text) {
    return slice_in(slice_ascii_lower(text), "..", ".%2e", "%2e.", "%2e%2e");
}

static void shorten_path(struct parts *url) {
    if (!url->segments.count) return;
    if (is_drive_segment(url->segments.at[url->segments.count - 1])) return;
    url->segments.count--;
}

static void push_segment(struct parts *url, struct slice segment) {
    PUSH(&url->segments, segment);
}

// Path state: `buffer` holds the segment that ends at `c`; the slashes and the file scheme are the caller's.
static void finish_segment(struct parts *url, bool slash_ends, bool file) {
    struct slice segment = take(&url->buffer);
    if (is_double_dot(segment)) {
        shorten_path(url);
        if (!slash_ends) push_segment(url, TEXT(""));
    } else if (is_single_dot(segment)) {
        if (!slash_ends) push_segment(url, TEXT(""));
    } else {
        if (file && !url->segments.count && is_windows_drive_letter(segment)) {
            struct builder drive = {};
            put_byte(&drive, segment.at[0]);
            put_byte(&drive, ':');
            segment = built(&drive);
        }
        push_segment(url, segment);
    }
}

// ---- the states of the basic URL parser -----------------------------------------------------------

enum state : uint8_t {
    STATE_SCHEME_START,
    STATE_SCHEME,
    STATE_SPECIAL_SLASHES,
    STATE_SPECIAL_IGNORE_SLASHES,
    STATE_PATH_OR_AUTHORITY,
    STATE_AUTHORITY,
    STATE_HOST,
    STATE_PORT,
    STATE_FILE,
    STATE_FILE_SLASH,
    STATE_FILE_HOST,
    STATE_PATH_START,
    STATE_PATH,
    STATE_OPAQUE_PATH,
    STATE_QUERY,
    STATE_FRAGMENT,
};

// `c` is the code point at `at`, or -1 past the end. The states move `at` as the specification says:
// a state that takes a code point it does not own moves back one.
struct machine {
    struct slice in;
    const bool *tab_before; // per byte of `in`: a tab or line break was dropped right before it
    int32_t at;
    enum state state;
    struct parts *url;
    bool special;
    enum web_error error;
};

static bool at_end(int c) {
    return c < 0;
}

static bool is_slash(int c) {
    return c == '/' || c == '\\';
}

// Whether the code point after `at` is `c`.
static bool next_is(const struct machine *m, char c) {
    return m->at + 1 < (int32_t)m->in.length && m->in.at[m->at + 1] == c;
}

static bool fail(struct machine *m, enum web_error error) {
    m->error = error;
    return false;
}

static bool scheme_step(struct machine *m, int c) {
    if (c >= 0 && (is_ascii_alphanumeric((uint32_t)c) || c == '+' || c == '-' || c == '.')) {
        put_byte(&m->url->buffer, (char)ascii_lower((uint32_t)c));
        return true;
    }
    if (c != ':') return fail(m, WEB_ERROR_RELATIVE_WITHOUT_BASE);
    m->url->scheme = take(&m->url->buffer);
    m->special = is_special(m->url->scheme);
    if (slice_is(m->url->scheme, "file")) {
        m->state = STATE_FILE;
    } else if (m->special) {
        m->state = STATE_SPECIAL_SLASHES;
    } else if (next_is(m, '/')) {
        m->at++;
        m->state = STATE_PATH_OR_AUTHORITY;
    } else {
        m->url->opaque = true;
        m->state = STATE_OPAQUE_PATH;
    }
    return true;
}

static bool special_slashes_step(struct machine *m, int c) {
    if (c == '/' && next_is(m, '/'))
        m->at++;
    else
        m->at--;
    m->state = STATE_SPECIAL_IGNORE_SLASHES;
    return true;
}

static bool special_ignore_step(struct machine *m, int c) {
    if (is_slash(c)) return true;
    m->state = STATE_AUTHORITY;
    m->at--;
    return true;
}

static bool path_or_authority_step(struct machine *m, int c) {
    if (c == '/') {
        m->state = STATE_AUTHORITY;
    } else {
        m->state = STATE_PATH;
        m->at--;
    }
    return true;
}

// The userinfo of the authority before the `@` is in the buffer: the first colon starts the password.
static void take_userinfo(struct parts *url) {
    struct slice info = take(&url->buffer);
    if (url->at_sign_seen) {
        struct builder prefixed = {};
        put(&prefixed, TEXT("%40"));
        put(&prefixed, info);
        info = built(&prefixed);
    }
    url->at_sign_seen = true;
    for (uint32_t i = 0; i < info.length; i++) {
        uint8_t byte = (uint8_t)info.at[i];
        if (byte == ':' && !url->password_seen) {
            url->password_seen = true;
            continue;
        }
        put_encoded(url->password_seen ? &url->password : &url->username, byte, ENCODE_USERINFO);
    }
}

static bool authority_step(struct machine *m, int c) {
    struct parts *url = m->url;
    url->has_authority = true;
    if (c == '@') {
        url->lone_at_sign = !url->at_sign_seen && !url->buffer.length;
        take_userinfo(url);
        return true;
    }
    if (at_end(c) || c == '/' || c == '?' || c == '#' || (m->special && c == '\\')) {
        // An empty host after userinfo fails, except that a lone `@` followed by the end of the input is no userinfo.
        bool userinfo = url->username.length || url->password.length;
        if (url->lone_at_sign ? !at_end(c) && !url->buffer.length : userinfo && !url->buffer.length)
            return fail(m, WEB_ERROR_EMPTY_HOST);
        m->at -= (int32_t)url->buffer.length + 1;
        url->buffer = (struct builder){};
        m->state = STATE_HOST;
        return true;
    }
    put_byte(&url->buffer, (char)c);
    return true;
}

static bool parse_into_host(struct machine *m) {
    struct slice text = take(&m->url->buffer);
    return web_host_parse(text, m->special, &m->url->host, &m->error);
}

static bool host_step(struct machine *m, int c) {
    struct parts *url = m->url;
    if (c == ':' && !url->inside_brackets) {
        if (!url->buffer.length) return fail(m, WEB_ERROR_EMPTY_HOST);
        if (!parse_into_host(m)) return false;
        url->has_host = true;
        m->state = STATE_PORT;
        return true;
    }
    if (at_end(c) || c == '/' || c == '?' || c == '#' || (m->special && c == '\\')) {
        m->at--;
        if (m->special && !url->buffer.length) return fail(m, WEB_ERROR_EMPTY_HOST);
        if (!parse_into_host(m)) return false;
        url->has_host = true;
        m->state = STATE_PATH_START;
        return true;
    }
    if (c == '[') url->inside_brackets = true;
    if (c == ']') url->inside_brackets = false;
    put_byte(&url->buffer, (char)c);
    return true;
}

static bool port_step(struct machine *m, int c) {
    struct parts *url = m->url;
    if (c >= 0 && is_ascii_digit((uint32_t)c)) {
        put_byte(&url->buffer, (char)c);
        return true;
    }
    if (!(at_end(c) || c == '/' || c == '?' || c == '#' || (m->special && c == '\\')))
        return fail(m, WEB_ERROR_INVALID_PORT);
    if (url->buffer.length) {
        uint32_t port = 0;
        for (uint32_t i = 0; i < url->buffer.length; i++) {
            port = port * 10 + (uint32_t)(url->buffer.at[i] - '0');
            if (port > 65535) return fail(m, WEB_ERROR_INVALID_PORT);
        }
        url->buffer = (struct builder){};
        if ((int32_t)port != default_port(url->scheme)) {
            url->port = (uint16_t)port;
            url->has_port = true;
        }
    }
    m->state = STATE_PATH_START;
    m->at--;
    return true;
}

static bool file_step(struct machine *m, int c) {
    if (is_slash(c)) {
        m->state = STATE_FILE_SLASH;
    } else {
        m->state = STATE_PATH;
        m->at--;
    }
    return true;
}

static bool file_slash_step(struct machine *m, int c) {
    if (is_slash(c)) {
        m->state = STATE_FILE_HOST;
    } else {
        m->state = STATE_PATH;
        m->at--;
    }
    return true;
}

// The host of a file URL. An empty host, or `localhost`, is no host: the path then starts at the terminator, so a
// slash there is the first (empty) segment. A Windows drive letter is no host either: it stays the first segment.
static bool file_host_step(struct machine *m, int c) {
    struct parts *url = m->url;
    if (!(at_end(c) || is_slash(c) || c == '?' || c == '#')) {
        put_byte(&url->buffer, (char)c);
        return true;
    }
    m->at--;
    struct slice text = built(&url->buffer);
    if (is_windows_drive_letter(text)) {
        m->state = STATE_PATH;
        return true;
    }
    if (!text.length) {
        m->state = STATE_PATH;
        return true;
    }
    struct web_host host = {};
    if (!web_host_parse(take(&url->buffer), true, &host, &m->error)) return false;
    if (!slice_is(host.text, "localhost")) {
        url->host = host;
        url->has_host = true;
    }
    m->state = slice_is(host.text, "localhost") ? STATE_PATH : STATE_PATH_START;
    return true;
}

static bool path_start_step(struct machine *m, int c) {
    struct parts *url = m->url;
    if (m->special) {
        m->state = STATE_PATH;
        if (!is_slash(c)) m->at--;
    } else if (c == '?') {
        url->has_query = true;
        m->state = STATE_QUERY;
    } else if (c == '#') {
        url->has_fragment = true;
        m->state = STATE_FRAGMENT;
    } else if (c >= 0) {
        m->state = STATE_PATH;
        if (c != '/') m->at--;
    }
    return true;
}

static bool path_step(struct machine *m, int c) {
    struct parts *url = m->url;
    bool file = slice_is(url->scheme, "file");
    if (at_end(c) || c == '/' || (m->special && c == '\\') || c == '?' || c == '#') {
        bool slash = c == '/' || (m->special && c == '\\');
        finish_segment(url, slash, file);
        if (c == '?') {
            url->has_query = true;
            m->state = STATE_QUERY;
        } else if (c == '#') {
            url->has_fragment = true;
            m->state = STATE_FRAGMENT;
        }
        return true;
    }
    // The url crate ends a file path's first segment `X:` when a tab or line break follows it and more text
    // comes after: it reads the segment only once the tab has been passed. Without a tab the segment goes on.
    bool drive = file && !url->segments.count && url->buffer.length == 2 && url->buffer.at[1] == ':'
                 && is_ascii_letter((uint8_t)url->buffer.at[0]) && m->tab_before[m->at];
    if (drive) push_segment(url, take(&url->buffer));
    put_encoded(&url->buffer, (uint8_t)c, ENCODE_PATH);
    return true;
}

static bool opaque_path_step(struct machine *m, int c) {
    struct parts *url = m->url;
    if (c == '?') {
        url->has_query = true;
        m->state = STATE_QUERY;
    } else if (c == '#') {
        url->has_fragment = true;
        m->state = STATE_FRAGMENT;
    } else if (c >= 0) {
        put_encoded(&url->path_text, (uint8_t)c, ENCODE_C0);
    }
    return true;
}

static bool query_step(struct machine *m, int c) {
    struct parts *url = m->url;
    if (c == '#') {
        url->has_fragment = true;
        m->state = STATE_FRAGMENT;
    } else if (c >= 0) {
        put_encoded(&url->query, (uint8_t)c, m->special ? ENCODE_SPECIAL_QUERY : ENCODE_QUERY);
    }
    return true;
}

static bool fragment_step(struct machine *m, int c) {
    if (c >= 0) put_encoded(&m->url->fragment, (uint8_t)c, ENCODE_FRAGMENT);
    return true;
}

static bool scheme_start_step(struct machine *m, int c) {
    if (c < 0 || !is_ascii_letter((uint32_t)c)) return fail(m, WEB_ERROR_RELATIVE_WITHOUT_BASE);
    put_byte(&m->url->buffer, (char)ascii_lower((uint32_t)c));
    m->state = STATE_SCHEME;
    return true;
}

static bool step(struct machine *m, int c) {
    switch (m->state) {
    case STATE_SCHEME_START: return scheme_start_step(m, c);
    case STATE_SCHEME: return scheme_step(m, c);
    case STATE_SPECIAL_SLASHES: return special_slashes_step(m, c);
    case STATE_SPECIAL_IGNORE_SLASHES: return special_ignore_step(m, c);
    case STATE_PATH_OR_AUTHORITY: return path_or_authority_step(m, c);
    case STATE_AUTHORITY: return authority_step(m, c);
    case STATE_HOST: return host_step(m, c);
    case STATE_PORT: return port_step(m, c);
    case STATE_FILE: return file_step(m, c);
    case STATE_FILE_SLASH: return file_slash_step(m, c);
    case STATE_FILE_HOST: return file_host_step(m, c);
    case STATE_PATH_START: return path_start_step(m, c);
    case STATE_PATH: return path_step(m, c);
    case STATE_OPAQUE_PATH: return opaque_path_step(m, c);
    case STATE_QUERY: return query_step(m, c);
    case STATE_FRAGMENT: return fragment_step(m, c);
    }
    return false;
}

static bool run(struct machine *m) {
    for (m->at = 0;; m->at++) {
        int c = m->at < (int32_t)m->in.length ? (uint8_t)m->in.at[m->at] : -1;
        if (!step(m, c)) return false;
        if (m->at >= (int32_t)m->in.length) return true;
    }
}

// ---- the result -----------------------------------------------------------------------------------

// Leading and trailing controls and spaces go; tabs and line breaks go everywhere.
// Also sets `tab_before[i]` when a tab or line break was dropped right before byte i of the result.
static struct slice cleaned(struct slice text, const bool **tab_before) {
    uint32_t start = 0, end = text.length;
    while (start < end && (uint8_t)text.at[start] <= ' ')
        start++;
    while (end > start && (uint8_t)text.at[end - 1] <= ' ')
        end--;
    struct builder out = {};
    bool *gaps = allocate(end - start + 1);
    bool dropped = false;
    for (uint32_t i = start; i < end; i++) {
        if (text.at[i] == '\t' || text.at[i] == '\n' || text.at[i] == '\r') {
            dropped = true;
            continue;
        }
        gaps[out.length] = dropped;
        dropped = false;
        put_byte(&out, text.at[i]);
    }
    *tab_before = gaps;
    return built(&out);
}

static struct slice serialized_path(const struct parts *url) {
    if (url->opaque) return built(&url->path_text);
    struct builder path = {};
    for (uint32_t i = 0; i < url->segments.count; i++) {
        put_byte(&path, '/');
        put(&path, url->segments.at[i]);
    }
    return built(&path);
}

// Whether the serialization has `//`: a host, an authority, or a file URL, which always has one.
static bool authority_written(const struct parts *url) {
    return url->has_host || url->has_authority || slice_is(url->scheme, "file");
}

static void serialize(const struct parts *url, struct builder *out) {
    put(out, url->scheme);
    put_byte(out, ':');
    if (authority_written(url)) {
        put(out, TEXT("//"));
        if (url->username.length || url->password.length) {
            put(out, built(&url->username));
            if (url->password.length) {
                put_byte(out, ':');
                put(out, built(&url->password));
            }
            put_byte(out, '@');
        }
        put(out, url->host.text);
        if (url->has_port) put_format(out, ":{}", (uint64_t)url->port);
    } else if (!authority_written(url) && !url->opaque && url->segments.count > 1
               && !url->segments.at[0].length) {
        put(out, TEXT("/."));
    }
    put(out, serialized_path(url));
    if (url->has_query) {
        put_byte(out, '?');
        put(out, built(&url->query));
    }
    if (url->has_fragment) {
        put_byte(out, '#');
        put(out, built(&url->fragment));
    }
}

static void drop_leading_empty_segments(struct slice_list *segments) {
    uint32_t empty = 0;
    while (empty < segments->count && !segments->at[empty].length)
        empty++;
    if (empty == segments->count && empty > 0) empty--;
    segments->at += empty;
    segments->count -= empty;
}

bool web_url_parse(struct slice text, struct web_url *out, struct slice *error) {
    struct parts url = {};
    const bool *tab_before = nullptr;
    struct slice in = cleaned(text, &tab_before);
    struct machine m = {.in = in, .tab_before = tab_before, .state = STATE_SCHEME_START, .url = &url};
    if (!run(&m)) {
        *error = web_error_text(m.error);
        return false;
    }
    // The url crate drops the empty segments that lead a file path, and keeps one when all of them are empty.
    if (slice_is(url.scheme, "file") && !url.opaque) drop_leading_empty_segments(&url.segments);
    struct builder serialization = {};
    serialize(&url, &serialization);
    *out = (struct web_url){};
    out->text = built(&serialization);
    out->scheme = url.scheme;
    out->username = built(&url.username);
    out->path = serialized_path(&url);
    if (url.password.length) out->password = (struct slice_option){true, built(&url.password)};
    if (url.has_query) out->query = (struct slice_option){true, built(&url.query)};
    if (url.has_fragment) out->fragment = (struct slice_option){true, built(&url.fragment)};
    if (url.has_host) {
        bool empty_host = !url.host.text.length;
        out->host_kind = empty_host ? WEB_HOST_NONE : url.host.kind;
        out->host = url.host.text;
        for (int i = 0; i < 16; i++)
            out->address[i] = url.host.address[i];
    }
    if (url.has_port) out->port = (struct u16_option){true, url.port};
    return true;
}

bool web_url_is_loopback(const struct web_url *url) {
    if (url->host_kind == WEB_HOST_IPV4) return url->address[0] == 127;
    if (url->host_kind != WEB_HOST_IPV6) return false;
    for (int i = 0; i < 15; i++)
        if (url->address[i]) return false;
    return url->address[15] == 1;
}

struct u16_option web_url_port(const struct web_url *url) {
    if (url->port.some) return url->port;
    int32_t known = default_port(url->scheme);
    return known >= 0 ? (struct u16_option){true, (uint16_t)known} : (struct u16_option){};
}

struct slice web_url_origin(const struct web_url *url) {
    if (slice_is(url->scheme, "blob")) {
        struct web_url inner = {};
        struct slice error = {};
        bool inner_web = web_url_parse(url->path, &inner, &error)
                         && (slice_is(inner.scheme, "http") || slice_is(inner.scheme, "https"));
        return inner_web ? web_url_origin(&inner) : TEXT("null");
    }
    bool tuple = url->host_kind != WEB_HOST_NONE && is_special(url->scheme) && !slice_is(url->scheme, "file");
    if (!tuple) return TEXT("null");
    struct builder origin = {};
    put(&origin, url->scheme);
    put(&origin, TEXT("://"));
    put(&origin, url->host);
    if (url->port.some) put_format(&origin, ":{}", (uint64_t)url->port.value);
    return built(&origin);
}
