// location/src/url.rs
#include "location.h"

static bool url_fragment_escape(void *, uint8_t b);
static bool url_component_escape(void *, uint8_t b);
static bool url_path_escape(void *, uint8_t b);
static bool url_query_escape(void *, uint8_t b);
static bool url_needs_segments(struct slice path);
static struct slice url_path_query(struct slice input);
static uint8_t url_dot_kind(struct slice s);
static bool url_web_plain(struct slice part, bool pattern);

// url.rs:9-11
static bool url_fragment_escape(void *, uint8_t b) {
    return !(b >= 0x21 && b <= 0x7e) || b == '"' || b == '<' || b == '>' || b == '`';
}

// url.rs:16-19
struct slice url_canonical(struct slice location) {
    struct slice path = location;
    slice_strip_prefix(location, TEXT("/"), &path);
    return url_path_query(url_clean(path, false));
}

// url.rs:24-29
struct slice url_fragment_of(struct slice location) {
    struct slice fragment;
    if (!slice_split_once(url_clean(location, true), TEXT("#"), NULL, &fragment))
        return (struct slice){};
    return url_encode(fragment, url_fragment_escape, nullptr);
}

// url.rs:34-36
struct slice url_encode_fragment(struct slice fragment) {
    return url_encode(url_clean(fragment, false), url_fragment_escape, nullptr);
}

// url.rs:82-84
struct slice url_encode_uri_component(struct slice value) {
    return url_encode(value, url_component_escape, nullptr);
}

// url.rs:86-88
static bool url_component_escape(void *, uint8_t b) {
    return !is_ascii_alphanumeric(b)
           && !(b == '-' || b == '_' || b == '.' || b == '!' || b == '~' || b == '*' || b == '\'' || b == '('
                || b == ')');
}

// url.rs:92-113
struct slice_option url_web_path_key(struct slice path, bool pattern) {
    if (!slice_starts(path, TEXT("/")))
        return (struct slice_option){};
    struct slice body = slice_from(path, 1);
    if (!body.length)
        return (struct slice_option){true, path};
    struct slice_list parts = slice_split(body, TEXT("/"));
    bool all_plain = true;
    EACH (part, parts) {
        if (!url_web_plain(*part, pattern)) {
            all_plain = false;
            break;
        }
    }
    if (all_plain)
        return (struct slice_option){true, path};
    struct builder key = {};
    EACH (part, parts) {
        put_byte(&key, '/');
        if (url_web_plain(*part, pattern)) {
            put(&key, *part);
            continue;
        }
        struct slice text;
        struct model_refusal unused;
        if (!codec_unescape_cow(url_encode(*part, url_path_escape, nullptr), &text, &unused))
            return (struct slice_option){};
        if (!model_valid_path_text(text))
            return (struct slice_option){};
        url_encode_into(&key, text, url_component_escape, nullptr);
    }
    return (struct slice_option){true, built(&key)};
}

// url.rs:116-118
void url_push_literal(struct slice part, struct builder *out) {
    url_encode_into(out, part, url_path_escape, nullptr);
}

// url.rs:121-130
bool url_encode_route_segment(struct slice value, struct slice *out, struct model_refusal *error) {
    if (slice_in(value, "", ".", "..")) {
        *error = model_refuse(REASON_TYPE, TEXT("path segment"),
                              TEXT("a path parameter cannot be empty, `.` or `..`"));
        return false;
    }
    *out = url_encode_uri_component(value);
    return true;
}

// url.rs:133-135
struct slice_option url_fragment_id(struct slice fragment) {
    struct u8_list bytes = url_decode_bytes(fragment, false);
    if (!valid_utf8((const char *)bytes.at, bytes.count))
        return (struct slice_option){};
    return (struct slice_option){true, {(const char *)bytes.at, bytes.count}};
}

// url.rs:138-143
struct slice url_decode_url(struct slice input, bool plus) {
    if (!slice_contains(input, TEXT("%")) && (!plus || !slice_contains(input, TEXT("+"))))
        return input;
    struct u8_list bytes = url_decode_bytes(input, plus);
    return lossy_utf8((const char *)bytes.at, bytes.count);
}

// url.rs:146-163
struct slice url_search_param_url(struct slice url, struct slice name) {
    struct slice base = url;
    uint32_t hash = slice_find(url, TEXT("#"), 0);
    if (hash != NONE)
        base = slice_to(url, hash);
    uint32_t question = slice_find(base, TEXT("?"), 0);
    if (question == NONE)
        return (struct slice){};
    struct slice_list pairs = slice_split(slice_from(base, question + 1), TEXT("&"));
    EACH (pair, pairs) {
        if (!pair->length)
            continue;
        struct slice key = *pair, value = {};
        uint32_t equals = slice_find(*pair, TEXT("="), 0);
        if (equals != NONE) {
            key = slice_to(*pair, equals);
            value = slice_from(*pair, equals + 1);
        }
        bool encoded = slice_find(key, TEXT("%"), 0) != NONE || slice_find(key, TEXT("+"), 0) != NONE;
        bool matched = encoded ? slice_equal(url_decode_url(key, true), name) : slice_equal(key, name);
        if (matched)
            return url_decode_url(value, true);
    }
    return (struct slice){};
}

// url.rs:165-176
struct slice url_clean(struct slice input, bool trim_start) {
    uint32_t start = 0, end = input.length;
    if (trim_start)
        while (start < end && (uint8_t)input.at[start] <= ' ')
            start++;
    while (end > start && (uint8_t)input.at[end - 1] <= ' ')
        end--;
    struct slice trimmed = slice_range(input, start, end);
    bool removes = false;
    for (uint32_t i = 0; i < trimmed.length; i++)
        removes |= trimmed.at[i] == '\t' || trimmed.at[i] == '\n' || trimmed.at[i] == '\r';
    if (!removes)
        return trimmed;
    struct builder out = {};
    for (uint32_t i = 0; i < trimmed.length; i++) {
        char c = trimmed.at[i];
        if (c != '\t' && c != '\n' && c != '\r')
            put_byte(&out, c);
    }
    return built(&out);
}

// url.rs:195-197
static bool url_path_escape(void *, uint8_t b) {
    return url_fragment_escape(nullptr, b) || b == '#' || b == '?' || b == '^' || b == '{' || b == '}' || b == '|';
}

// url.rs:199-201
static bool url_query_escape(void *, uint8_t b) {
    return !(b >= 0x21 && b <= 0x7e) || b == '"' || b == '#' || b == '<' || b == '>' || b == '\'';
}

// url.rs:203-205
static bool url_needs_segments(struct slice path) {
    if (slice_find(path, TEXT("\\"), 0) != NONE)
        return true;
    if (slice_find(path, TEXT("."), 0) == NONE && slice_find(path, TEXT("%"), 0) == NONE)
        return false;
    EACH (segment, slice_split(path, TEXT("/")))
        if (url_dot_kind(*segment) != 0)
            return true;
    return false;
}

// url.rs:208-215
bool url_is_canonical(struct slice url) {
    struct slice path = url, query = {};
    uint32_t question = slice_find(url, TEXT("?"), 0);
    if (question != NONE) {
        path = slice_to(url, question);
        query = slice_from(url, question + 1);
    }
    if (!slice_starts(path, TEXT("/")))
        return false;
    for (uint32_t i = 0; i < path.length; i++)
        if (url_path_escape(nullptr, (uint8_t)path.at[i]))
            return false;
    if (url_needs_segments(path))
        return false;
    if (path.length != url.length && !query.length)
        return false;
    for (uint32_t i = 0; i < query.length; i++)
        if (url_query_escape(nullptr, (uint8_t)query.at[i]))
            return false;
    return true;
}

// url.rs:217-245
static struct slice url_path_query(struct slice input) {
    uint32_t hash = slice_find(input, TEXT("#"), 0);
    if (hash != NONE)
        input = slice_to(input, hash);
    uint32_t question = slice_find(input, TEXT("?"), 0);
    struct slice path = input, query = {};
    if (question != NONE) {
        path = slice_to(input, question);
        query = slice_from(input, question + 1);
    }
    struct builder out = {};
    if (url_needs_segments(path)) {
        // The output holds the segment stack. A final dot leaves a trailing slash.
        struct slice_list segments = {};
        uint32_t start = 0;
        for (uint32_t i = 0; i < path.length; i++) {
            if (path.at[i] == '/' || path.at[i] == '\\') {
                PUSH(&segments, slice_range(path, start, i));
                start = i + 1;
            }
        }
        PUSH(&segments, slice_from(path, start));
        for (uint32_t i = 0; i < segments.count; i++) {
            uint8_t dot = url_dot_kind(segments.at[i]);
            if (dot == 2) {
                uint32_t slash = slice_rfind(built(&out), TEXT("/"));
                out.length = slash == NONE ? 0 : slash;
            }
            if (dot == 0 || i + 1 == segments.count)
                put_byte(&out, '/');
            if (dot == 0)
                url_encode_into(&out, segments.at[i], url_path_escape, nullptr);
        }
    } else {
        put_byte(&out, '/');
        url_encode_into(&out, path, url_path_escape, nullptr);
    }
    if (query.length) {
        put_byte(&out, '?');
        url_encode_into(&out, query, url_query_escape, nullptr);
    }
    return built(&out);
}

// url.rs:247-259
static uint8_t url_dot_kind(struct slice s) {
    struct slice rest = s;
    for (uint8_t dots = 1; dots <= 2; dots++) {
        if (slice_starts(rest, TEXT(".")))
            rest = slice_from(rest, 1);
        else if (slice_starts(rest, TEXT("%2e")) || slice_starts(rest, TEXT("%2E")))
            rest = slice_from(rest, 3);
        else
            return 0;
        if (!rest.length)
            return dots;
    }
    return 0;
}

// url.rs:261-278
void url_encode_into(struct builder *out, struct slice input, bool (*escape)(void *context, uint8_t),
                     void *context) {
    static const char HEX[] = "0123456789ABCDEF";
    uint32_t kept = 0;
    for (uint32_t i = 0; i < input.length; i++) {
        uint8_t b = (uint8_t)input.at[i];
        if (escape(context, b)) {
            put(out, slice_range(input, kept, i));
            put_byte(out, '%');
            put_byte(out, HEX[b >> 4]);
            put_byte(out, HEX[b & 15]);
            kept = i + 1;
        }
    }
    put(out, slice_from(input, kept));
}

// url.rs:280-284
struct slice url_encode(struct slice input, bool (*escape)(void *context, uint8_t), void *context) {
    struct builder out = {};
    url_encode_into(&out, input, escape, context);
    return built(&out);
}

// url.rs:286-307
struct u8_list url_decode_bytes(struct slice input, bool plus) {
    struct u8_list out = {};
    for (uint32_t i = 0; i < input.length; i++) {
        uint8_t b = input.at[i];
        if (b == '%' && i + 2 < input.length) {
            int high = hex_digit(input.at[i + 1]), low = hex_digit(input.at[i + 2]);
            if (high >= 0 && low >= 0) {
                PUSH(&out, (uint8_t)(high * 16 + low));
                i += 2;
                continue;
            }
        }
        PUSH(&out, plus && b == '+' ? ' ' : b);
    }
    return out;
}

// The `plain` test of the web path key: a pattern's capture, or a literal that needs no escape.
static bool url_web_plain(struct slice part, bool pattern) {
    return (pattern && slice_starts(part, TEXT(":"))) || model_plain_literal(part);
}
