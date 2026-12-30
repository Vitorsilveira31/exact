// location/src/codec.rs
#include "location.h"

static struct slice_slice_map codec_own_pairs(struct slice_slice_map pairs);

// A path that is not a plain absolute path: no leading slash, a leading `//`, or a `?`, `#` or `\`.
static bool codec_is_bad_path(struct slice path) {
    if (!slice_starts(path, TEXT("/")) || slice_starts(path, TEXT("//")))
        return true;
    for (uint32_t i = 0; i < path.length; i++) {
        uint8_t c = path.at[i];
        if (c == '?' || c == '#' || c == '\\')
            return true;
    }
    return false;
}

static bool codec_digits(struct slice text) {
    if (!text.length)
        return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_digit(text.at[i]))
            return false;
    return true;
}

// Digits without a leading zero.
static bool codec_positive(struct slice text) {
    return !slice_starts(text, TEXT("0")) && codec_digits(text);
}

// Keeps every pair, for `|_| true`.
static bool codec_keep_all(void *context, struct slice_option pair) {
    (void)context;
    (void)pair;
    return true;
}

// codec.rs:298-338
bool codec_parse_kind_borrowed(struct model_kind kind, struct slice text, struct model_parameter_option *out,
                               struct slice *error) {
    *out = (struct model_parameter_option){};
    uint64_t unsigned_value;
    int64_t signed_value;
    switch (kind.kind) {
    case MODEL_KIND_TEXT:
        return true;
    case MODEL_KIND_UINT:
        if (codec_digits(text) && slice_u64(text, &unsigned_value)) {
            *out =
                (struct model_parameter_option){true, {.kind = MODEL_PARAMETER_UINT, .uint = unsigned_value}};
            return true;
        }
        *error = TEXT("use an unsigned 64-bit decimal integer");
        return false;
    case MODEL_KIND_SAFE_UINT:
        if (slice_u64(text, &unsigned_value) && unsigned_value <= SAFE_INT_MAX
            && (slice_is(text, "0") || codec_positive(text))) {
            *out = (struct model_parameter_option){
                true, {.kind = MODEL_PARAMETER_SAFE_UINT, .safe_uint = unsigned_value}};
            return true;
        }
        *error = TEXT("use an exact binary64 unsigned integer (0..=9007199254740991)");
        return false;
    case MODEL_KIND_SAFE_INT: {
        struct slice magnitude_text = text;
        slice_strip_prefix(text, TEXT("-"), &magnitude_text);
        if (slice_i64(text, &signed_value)) {
            uint64_t magnitude = signed_value < 0 ? 0 - (uint64_t)signed_value : (uint64_t)signed_value;
            if (magnitude <= SAFE_INT_MAX
                && (slice_is(text, "0") || (!slice_is(text, "-0") && codec_positive(magnitude_text)))) {
                *out = (struct model_parameter_option){
                    true, {.kind = MODEL_PARAMETER_SAFE_INT, .safe_int = signed_value}};
                return true;
            }
        }
        *error = TEXT("use an exact binary64 signed integer (-9007199254740991..=9007199254740991)");
        return false;
    }
    case MODEL_KIND_BOOL:
        if (slice_is(text, "true") || slice_is(text, "false")) {
            *out = (struct model_parameter_option){
                true, {.kind = MODEL_PARAMETER_BOOL, .bool_ = slice_is(text, "true")}};
            return true;
        }
        *error = TEXT("use true or false");
        return false;
    case MODEL_KIND_ENUM:
        if (slice_list_has(kind.enum_, text))
            return true;
        *error = TEXT("use one of the declared enum values");
        return false;
    }
    UNREACHABLE("codec_parse_kind_borrowed: unknown kind");
}

// codec.rs:339-381
bool codec_decode_destination_cow(const struct model_routes *table, struct slice path,
                                  struct slice_slice_map query, struct model_destination *out,
                                  struct model_refusal *error) {
    if (codec_is_bad_path(path)) {
        *error = codec_bad_path();
        return false;
    }
    struct slice_list segs = {};
    struct slice_list path_parts = model_parts(path);
    EACH (part, path_parts) {
        struct slice seg = {};
        if (!codec_unescape_cow(*part, &seg, error))
            return false;
        PUSH(&segs, seg);
    }
    const struct model_route *row = model_routes_path_row_slices(table, segs);
    if (!row) {
        *error = model_refuse(REASON_UNKNOWN_ROUTE, path, TEXT("open a URL the app declares"));
        return false;
    }
    // Report collisions before type errors, then validate in decoded key order.
    struct slice_list row_parts = model_parts(row->pattern);
    for (uint32_t i = 0; i < row_parts.count && i < segs.count; i++) {
        struct slice name = {};
        if (!slice_strip_prefix(row_parts.at[i], TEXT(":"), &name))
            continue;
        bool fresh = false;
        *slice_slice_map_entry(&query, name, &fresh) = segs.at[i];
        if (!fresh) {
            *error = model_refuse(REASON_DUPLICATE, name, TEXT("put a path parameter only in the path"));
            return false;
        }
    }
    struct slice_model_parameter_map params = {};
    EACH (entry, query) {
        const struct location_model_param *param = nullptr;
        EACH (candidate, row->params)
            if (slice_equal(candidate->name, entry->key)) {
                param = candidate;
                break;
            }
        if (!param) {
            *error = model_refuse(REASON_UNKNOWN_PARAMETER, entry->key,
                                  TEXT("use a parameter declared on this destination"));
            return false;
        }
        struct model_parameter_option parsed = {};
        struct slice fix = {};
        if (!codec_parse_kind_borrowed(param->kind, entry->value, &parsed, &fix)) {
            *error = model_refuse(REASON_TYPE, entry->key, fix);
            return false;
        }
        struct model_parameter value = {};
        if (parsed.some)
            value = parsed.value;
        else if (param->kind.kind == MODEL_KIND_TEXT)
            value = (struct model_parameter){.kind = MODEL_PARAMETER_TEXT, .text = entry->value};
        else
            value = (struct model_parameter){.kind = MODEL_PARAMETER_ENUM, .enum_ = entry->value};
        slice_model_parameter_map_put(&params, entry->key, value);
    }
    return model_routes_destination(table, row->name, params, out, error);
}

// codec.rs:382-395
bool codec_decode_destination(const struct model_routes *table, struct slice path,
                              struct slice_slice_map query, struct model_destination *out,
                              struct model_refusal *error) {
    return codec_decode_destination_cow(table, path, query, out, error);
}

// codec.rs:397-411
struct slice codec_join_query(struct slice path, struct slice_slice_map query) {
    struct builder result = {};
    put(&result, path);
    uint32_t i = 0;
    EACH (entry, query) {
        put_byte(&result, i == 0 ? '?' : '&');
        i++;
        codec_push_escaped(entry->key, &result);
        put_byte(&result, '=');
        codec_push_escaped(entry->value, &result);
    }
    return built(&result);
}

// codec.rs:412-417
static struct slice_slice_map codec_own_pairs(struct slice_slice_map pairs) {
    return pairs;
}

// codec.rs:419-422
bool codec_split_query(struct slice url, struct slice_slice_slice_map_pair *out,
                       struct model_refusal *error) {
    struct slice_slice_slice_map_pair split = {};
    if (!codec_split_query_pairs(url, codec_keep_all, nullptr, &split, error))
        return false;
    *out = (struct slice_slice_slice_map_pair){split.first, codec_own_pairs(split.second)};
    return true;
}

// codec.rs:433-449
void codec_push_escaped(struct slice value, struct builder *out) {
    static const char HEX_DIGITS[] = "0123456789ABCDEF";
    uint32_t start = 0;
    for (uint32_t i = 0; i < value.length; i++) {
        uint8_t c = value.at[i];
        if (!(is_ascii_alphanumeric(c) || c == '-' || c == '.' || c == '_' || c == '~')) {
            if (start < i)
                put(out, (struct slice){value.at + start, i - start});
            put_byte(out, '%');
            put_byte(out, HEX_DIGITS[c >> 4]);
            put_byte(out, HEX_DIGITS[c & 0xf]);
            start = i + 1;
        }
    }
    if (start < value.length)
        put(out, (struct slice){value.at + start, value.length - start});
}

// codec.rs:460-500
bool codec_unescape_cow(struct slice value, struct slice *out, struct model_refusal *error) {
    bool plain = true;
    for (uint32_t i = 0; i < value.length; i++) {
        uint8_t c = value.at[i];
        if (c < 0x21 || c > 0x7e || c == '%')
            plain = false;
    }
    if (plain) {
        *out = value;
        return true;
    }
    struct builder b = {};
    for (uint32_t i = 0; i < value.length;) {
        uint8_t c = value.at[i];
        if (c == '%') {
            int high = value.length - i >= 3 ? hex_digit(value.at[i + 1]) : -1;
            int low = value.length - i >= 3 ? hex_digit(value.at[i + 2]) : -1;
            if (high < 0 || low < 0) {
                *error = model_refuse(REASON_ESCAPE, TEXT("percent escape"),
                                      TEXT("write two hexadecimal digits after every percent sign"));
                return false;
            }
            put_byte(&b, (char)(high << 4 | low));
            i += 3;
        } else if (c >= 0x21 && c <= 0x7e) {
            put_byte(&b, (char)c);
            i++;
        } else {
            *error = model_refuse(REASON_SYNTAX, TEXT("raw URL byte"),
                                  TEXT("percent-encode spaces, controls and non-ASCII text"));
            return false;
        }
    }
    struct slice text = built(&b);
    if (!valid_utf8(text.at, text.length)) {
        *error = model_refuse(REASON_UTF8, TEXT("escaped bytes"), TEXT("encode valid UTF-8 text"));
        return false;
    }
    *out = text;
    return true;
}

// codec.rs:504-527
bool model_routes_unmatched_url(const struct model_routes *self, struct slice url, struct slice *out,
                                struct model_refusal *error) {
    struct slice_slice_slice_map_pair split = {};
    if (!codec_split_query_pairs(url, codec_keep_all, nullptr, &split, error))
        return false;
    struct slice path = split.first;
    if (codec_is_bad_path(path)) {
        *error = codec_bad_path();
        return false;
    }
    struct builder written = {};
    struct slice_list segments = model_parts(path);
    EACH (seg, segments) {
        put_byte(&written, '/');
        struct slice text = {};
        if (!codec_unescape_cow(*seg, &text, error))
            return false;
        codec_push_escaped(text, &written);
    }
    if (!written.length)
        put_byte(&written, '/');
    struct slice canonical = url_canonical(built(&written));
    // The spelling is one this table opens again: a path whose dot segments leave it
    // starting `//` is refused, not answered.
    if (slice_starts(canonical, TEXT("//"))) {
        *error = codec_bad_path();
        return false;
    }
    struct model_destination destination = {};
    if (!codec_decode_destination_cow(self, TEXT("/"), split.second, &destination, error))
        return false;
    struct u8_x24 buf = {};
    struct builder whole = {};
    put(&whole, canonical);
    codec_push_query(TEXT("/"), destination.params, &whole, &buf);
    *out = built(&whole);
    return true;
}

// codec.rs:529-531
bool model_routes_open(const struct model_routes *self, struct slice url, struct model_location *out,
                       struct model_refusal *error) {
    struct query query = {};
    return query_parse(&query, self, url, out, error);
}

// codec.rs:533-538
bool model_routes_open_with_fragment(const struct model_routes *self, struct slice url,
                                     struct model_location *out, struct model_refusal *error) {
    struct slice base = url;
    struct slice fragment = {};
    bool has_fragment = slice_split_once(url, TEXT("#"), &base, &fragment);
    struct query query = {};
    struct model_location location = {};
    if (!query_parse(&query, self, base, &location, error))
        return false;
    *out = model_location_with_fragment(location, (struct slice_option){has_fragment, fragment});
    return true;
}

// codec.rs:540-542
bool model_routes_url(const struct model_routes *self, const struct model_location *value, struct slice *out,
                      struct model_refusal *error) {
    struct query query = {};
    return query_encode(&query, self, value, out, error);
}

// codec.rs:544-551
bool model_routes_url_with_fragment(const struct model_routes *self, const struct model_location *value,
                                    struct slice *out, struct model_refusal *error) {
    struct query query = {};
    struct slice encoded = {};
    if (!query_encode(&query, self, value, &encoded, error))
        return false;
    struct slice_option fragment = model_location_fragment(value);
    if (fragment.some) {
        struct builder whole = {};
        put(&whole, encoded);
        put_byte(&whole, '#');
        put(&whole, fragment.value);
        encoded = built(&whole);
    }
    *out = encoded;
    return true;
}
