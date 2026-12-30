// loader/src/cache.rs
#include "loader.h"

static struct u64_option cache_parse_delta_seconds_ms(struct slice raw);
static struct parsed_url_option parsed_url_parse_after_scheme(struct slice after_scheme, bool is_https);
static uint16_t cache_default_port(bool is_https);
static struct slice_u16_option_pair_option cache_parse_authority(struct slice authority, bool is_https);
static struct slice cache_remove_dot_segments(struct slice path);
static bool header_has(struct slice_slice_pair_list headers, struct slice name);
static bool cache_all_digits(struct slice text);
static bool cache_scheme_valid(struct slice scheme);

static bool header_has(struct slice_slice_pair_list headers, struct slice name) {
    EACH (header, headers)
        if (slice_equal_ignore_case(header->first, name))
            return true;
    return false;
}

static bool cache_all_digits(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_digit((uint8_t)text.at[i]))
            return false;
    return true;
}

static bool cache_scheme_valid(struct slice scheme) {
    if (!scheme.length || !is_ascii_letter((uint8_t)scheme.at[0]))
        return false;
    for (uint32_t i = 1; i < scheme.length; i++) {
        uint8_t b = (uint8_t)scheme.at[i];
        if (!is_ascii_alphanumeric(b) && b != '+' && b != '-' && b != '.')
            return false;
    }
    return true;
}

// cache.rs:403-434
struct api_reply cache_merge_304(const struct stored *stored,
                                 struct slice_slice_pair_list not_modified_headers,
                                 bool keep_stale_age_seed) {
    if (stored->reply.kind != API_REPLY_RESPONSE)
        return api_reply_clone(&stored->reply);
    struct slice_slice_pair_list merged = {};
    EACH (pair, stored->reply.response.headers) {
        if (!keep_stale_age_seed && slice_is_ignore_case(pair->first, "age"))
            continue;
        if (!header_has(not_modified_headers, pair->first))
            PUSH(&merged, *pair);
    }
    EXTEND(&merged, not_modified_headers);
    return (struct api_reply){
        .kind = API_REPLY_RESPONSE,
        .response = {stored->reply.response.status, merged, u8_list_clone(stored->reply.response.body)}};
}

// cache.rs:436-453
void cache_attach_validators(struct slice_slice_pair_list *headers, const struct stored *stored) {
    if (stored->etag.some && !header_has(*headers, TEXT("if-none-match")))
        PUSH(headers, {TEXT("If-None-Match"), stored->etag.value});
    if (stored->last_modified.some && !header_has(*headers, TEXT("if-modified-since")))
        PUSH(headers, {TEXT("If-Modified-Since"), stored->last_modified.value});
}

// cache.rs:456-462
// Strictly parse RFC 9111 §1.2.2 `delta-seconds = 1*DIGIT` in milliseconds.
static struct u64_option cache_parse_delta_seconds_ms(struct slice raw) {
    struct slice trimmed = slice_trim_of(slice_trim(raw), TEXT("\""));
    if (!trimmed.length || !cache_all_digits(trimmed))
        return (struct u64_option){};
    uint64_t seconds;
    if (!slice_u64(trimmed, &seconds))
        return (struct u64_option){};
    return (struct u64_option){true, seconds > UINT64_MAX / 1000 ? UINT64_MAX : seconds * 1000};
}

// cache.rs:464-473
uint64_t cache_parse_age_ms(struct slice_slice_pair_list headers) {
    EACH (header, headers)
        if (slice_is_ignore_case(header->first, "age")) {
            struct u64_option ms = cache_parse_delta_seconds_ms(header->second);
            if (ms.some)
                return ms.value;
        }
    return 0;
}

// cache.rs:475-481
struct slice_option cache_first_header(struct slice_slice_pair_list headers, struct slice target) {
    EACH (header, headers)
        if (slice_equal_ignore_case(header->first, target)) {
            struct slice value = slice_trim(header->second);
            return value.length ? (struct slice_option){true, value} : (struct slice_option){};
        }
    return (struct slice_option){};
}

// cache.rs:483-528
struct directives cache_parse_directives(struct slice_slice_pair_list headers) {
    struct directives d = {};
    bool duplicate_max_age = false;
    EACH (header, headers) {
        if (slice_is_ignore_case(header->first, "vary")) {
            struct slice_list tokens = slice_split(header->second, TEXT(","));
            EACH (tok, tokens)
                if (slice_is(slice_trim(*tok), "*"))
                    d.vary_star = true;
            continue;
        }
        if (!slice_is_ignore_case(header->first, "cache-control"))
            continue;
        struct slice_list directive_list = slice_split(header->second, TEXT(","));
        EACH (raw, directive_list) {
            struct slice directive = slice_trim(*raw);
            struct slice key = {}, value = {};
            if (slice_is_ignore_case(directive, "no-store")) {
                d.no_store = true;
            } else if (slice_is_ignore_case(directive, "no-cache")) {
                d.no_cache = true;
            } else if (slice_is_ignore_case(directive, "must-revalidate")) {
                d.must_revalidate = true;
            } else if (slice_split_once(directive, TEXT("="), &key, &value)) {
                key = slice_trim(key);
                if (slice_is_ignore_case(key, "max-age")) {
                    if (d.max_age_ms.some || duplicate_max_age) {
                        d.max_age_ms = (struct u64_option){};
                        duplicate_max_age = true;
                    } else {
                        struct u64_option parsed = cache_parse_delta_seconds_ms(value);
                        d.max_age_ms = parsed;
                        if (!parsed.some)
                            duplicate_max_age = true;
                    }
                } else if (slice_is_ignore_case(key, "stale-while-revalidate")) {
                    struct u64_option parsed = cache_parse_delta_seconds_ms(value);
                    if (parsed.some)
                        d.swr_ms = parsed.value;
                } else if (slice_is_ignore_case(key, "no-cache")) {
                    d.no_cache = true;
                }
            }
        }
    }
    return d;
}

// cache.rs:530-534
size_t cache_entry_bytes(struct u8_list body, struct slice_slice_pair_list headers) {
    size_t total = body.count;
    EACH (header, headers) {
        size_t n = (size_t)header->first.length + header->second.length;
        total = total > SIZE_MAX - n ? SIZE_MAX : total + n;
    }
    return total;
}

// cache.rs:546-553
struct parsed_url_option parsed_url_parse(struct slice raw) {
    struct slice scheme = {}, after = {};
    if (!slice_split_once(raw, TEXT("://"), &scheme, &after))
        return (struct parsed_url_option){};
    bool is_https = slice_is_ignore_case(scheme, "https");
    if (!is_https && !slice_is_ignore_case(scheme, "http"))
        return (struct parsed_url_option){};
    return parsed_url_parse_after_scheme(after, is_https);
}

// cache.rs:555-577
static struct parsed_url_option parsed_url_parse_after_scheme(struct slice after_scheme, bool is_https) {
    uint32_t auth_end = 0;
    while (auth_end < after_scheme.length) {
        char c = after_scheme.at[auth_end];
        if (c == '/' || c == '?' || c == '#')
            break;
        auth_end++;
    }
    struct slice_u16_option_pair_option authority =
        cache_parse_authority(slice_to(after_scheme, auth_end), is_https);
    if (!authority.some)
        return (struct parsed_url_option){};
    struct slice without_frag = slice_from(after_scheme, auth_end);
    uint32_t hash = slice_find(without_frag, TEXT("#"), 0);
    if (hash != NONE)
        without_frag = slice_to(without_frag, hash);
    struct slice raw_path = without_frag, before = {}, after = {};
    struct slice_option query = {};
    if (slice_split_once(without_frag, TEXT("?"), &before, &after)) {
        raw_path = before;
        query = (struct slice_option){true, after};
    }
    struct slice path = raw_path.length ? cache_remove_dot_segments(raw_path) : TEXT("/");
    return (struct parsed_url_option){true,
                                      {is_https, authority.value.first, authority.value.second, path, query}};
}

// cache.rs:579-583
bool parsed_url_same_origin(const struct parsed_url *self, const struct parsed_url *other) {
    return self->is_https == other->is_https && u16_option_equal(self->port, other->port)
           && slice_equal_ignore_case(self->host, other->host);
}

// cache.rs:585-589
bool parsed_url_matches(const struct parsed_url *self, struct slice url) {
    struct parsed_url_option other = parsed_url_parse(url);
    return other.some && parsed_url_same_origin(self, &other.value)
           && slice_equal(self->path, other.value.path) && slice_option_equal(self->query, other.value.query);
}

// cache.rs:592-598
static uint16_t cache_default_port(bool is_https) {
    return is_https ? 443 : 80;
}

// cache.rs:600-626
static struct slice_u16_option_pair_option cache_parse_authority(struct slice authority, bool is_https) {
    struct slice host_port = authority, before = {}, after = {};
    if (slice_rsplit_once(authority, TEXT("@"), &before, &after))
        host_port = after;
    struct slice raw_host = {};
    struct slice_option raw_port = {};
    if (slice_starts(host_port, TEXT("["))) {
        struct slice rest = slice_from(host_port, 1), after_bracket = {};
        if (!slice_split_once(rest, TEXT("]"), &raw_host, &after_bracket))
            return (struct slice_u16_option_pair_option){};
        if (after_bracket.length) {
            struct slice port_text = {};
            if (!slice_strip_prefix(after_bracket, TEXT(":"), &port_text))
                return (struct slice_u16_option_pair_option){};
            raw_port = (struct slice_option){true, port_text};
        }
    } else if (slice_split_once(host_port, TEXT(":"), &raw_host, &before)) {
        raw_port = (struct slice_option){true, before};
    } else {
        raw_host = host_port;
    }
    if (!raw_host.length)
        return (struct slice_u16_option_pair_option){};
    struct u16_option port = {};
    if (raw_port.some && raw_port.value.length) {
        if (!cache_all_digits(raw_port.value))
            return (struct slice_u16_option_pair_option){};
        uint16_t n;
        if (!slice_u16(raw_port.value, &n))
            return (struct slice_u16_option_pair_option){};
        if (n != cache_default_port(is_https))
            port = (struct u16_option){true, n};
    }
    return (struct slice_u16_option_pair_option){true, {raw_host, port}};
}

// cache.rs:630-673
struct parsed_url_option cache_resolve_uri_reference(const struct parsed_url *base, struct slice reference) {
    if (!reference.length)
        return (struct parsed_url_option){true, *base};
    if (slice_starts(reference, TEXT("//")))
        return parsed_url_parse_after_scheme(slice_from(reference, 2), base->is_https);
    // Absolute URI with explicit scheme (`scheme ":" ...`).
    struct slice scheme_part = {};
    if (slice_split_once(reference, TEXT(":"), &scheme_part, nullptr) && cache_scheme_valid(scheme_part))
        return parsed_url_parse(reference);
    struct slice without_frag = reference;
    uint32_t hash = slice_find(reference, TEXT("#"), 0);
    if (hash != NONE)
        without_frag = slice_to(reference, hash);
    if (!without_frag.length)
        return (struct parsed_url_option){true, *base};
    struct parsed_url out = *base;
    if (slice_starts(without_frag, TEXT("?"))) {
        out.query = (struct slice_option){true, slice_from(without_frag, 1)};
        return (struct parsed_url_option){true, out};
    }
    struct slice ref_path = without_frag, before = {}, after = {};
    struct slice_option query = {};
    if (slice_split_once(without_frag, TEXT("?"), &before, &after)) {
        ref_path = before;
        query = (struct slice_option){true, after};
    }
    if (slice_starts(ref_path, TEXT("/"))) {
        out.path = cache_remove_dot_segments(ref_path);
    } else if (!ref_path.length) {
        out.path = base->path;
    } else {
        uint32_t slash = slice_rfind(base->path, TEXT("/"));
        struct slice base_dir = slash == NONE ? TEXT("/") : slice_to(base->path, slash + 1);
        out.path = cache_remove_dot_segments(format("{}{}", base_dir, ref_path));
    }
    out.query = query;
    return (struct parsed_url_option){true, out};
}

// RFC 3986 §5.2.4 `remove_dot_segments` for HTTP absolute paths.
static struct slice cache_remove_dot_segments(struct slice path) {
    if (slice_starts(path, TEXT("/")) && !slice_contains(path, TEXT("//"))
        && !slice_contains(path, TEXT("/.")))
        return path;
    struct slice_list segments = {};
    struct slice trimmed = slice_starts(path, TEXT("/")) ? slice_from(path, 1) : path;
    bool trailing_slash = slice_ends(path, TEXT("/"));
    struct slice_list pieces = slice_split(trimmed, TEXT("/"));
    EACH (seg, pieces) {
        if (!seg->length || slice_is(*seg, "."))
            trailing_slash = true;
        else if (slice_is(*seg, "..")) {
            (void)POP(&segments);
            trailing_slash = true;
        } else {
            PUSH(&segments, *seg);
            trailing_slash = false;
        }
    }
    struct slice joined = slice_join(segments, TEXT("/"));
    if (trailing_slash && joined.length)
        return format("/{}/", joined);
    return format("/{}", joined);
}
