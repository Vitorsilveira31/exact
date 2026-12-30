// location/src/codec.rs
#include "location.h"

static bool codec_encode_flat(const struct model_routes *table, const struct model_destination *d,
                              struct slice *out, struct model_refusal *error);
static bool codec_push_encoded_path(const struct model_route *row, const struct model_destination *d,
                                    struct builder *out, struct u8_x24 *buf, size_t *result,
                                    struct model_refusal *error);
static bool codec_encode_at(const struct query *codec, const struct model_routes *table,
                            const struct model_location *value, struct slice *out,
                            struct model_refusal *error);
static bool codec_keep_all(void *, struct slice_option);
static bool codec_is_path_param(struct slice pattern, struct slice key);

// codec.rs:49-57
bool query_write(const struct query *self, const struct model_routes *_table, struct wire w,
                 struct slice *out, struct model_refusal *error) {
    (void)self;
    (void)_table;
    (void)error;
    if (w.context.some)
        slice_slice_map_put(&w.query, TEXT("_context"), w.context.value);
    EACH (outlet, w.outlets)
        slice_slice_map_put(&w.query, format("_outlet.{}", outlet->key), outlet->value);
    *out = codec_join_query(w.path, w.query);
    return true;
}

// codec.rs:58-75
bool query_read(const struct query *self, const struct model_routes *_table, struct slice url,
                struct wire *out, struct model_refusal *error) {
    (void)self;
    (void)_table;
    struct slice_slice_slice_map_pair split = {};
    TRY(codec_split_query(url, &split, error));
    struct slice_slice_map query = split.second;
    struct slice_option context = {};
    struct slice context_text = {};
    if (slice_slice_map_remove(&query, TEXT("_context"), &context_text))
        context = (struct slice_option){true, context_text};
    struct slice_slice_map outlets = {};
    struct slice_slice_map rest = {};
    EACH (entry, query) {
        if (!slice_starts(entry->key, TEXT("_outlet."))) {
            slice_slice_map_put(&rest, entry->key, entry->value);
            continue;
        }
        struct slice name = slice_from(entry->key, 8);
        if (!model_identifier(name)) {
            *error = model_refuse(REASON_SYNTAX, entry->key, TEXT("use a declared outlet name"));
            return false;
        }
        slice_slice_map_put(&outlets, name, entry->value);
    }
    *out = (struct wire){split.first, rest, context, outlets};
    return true;
}

// codec.rs:76-82
bool query_encode(const struct query *self, const struct model_routes *table,
                  const struct model_location *value, struct slice *out, struct model_refusal *error) {
    TRY(model_routes_validate(table, value, error));
    if (value->context.some || value->outlets.count)
        return codec_encode_at(self, table, value, out, error);
    return codec_encode_flat(table, &value->destination, out, error);
}

// codec.rs:83-101
bool query_parse(const struct query *self, const struct model_routes *table, struct slice url,
                 struct model_location *out, struct model_refusal *error) {
    struct slice_slice_slice_map_pair split = {};
    TRY(codec_split_query_pairs(url, codec_keep_all, nullptr, &split, error));
    bool structured = false;
    EACH (pair, split.second) {
        if (slice_equal(pair->key, TEXT("_context")) || slice_starts(pair->key, TEXT("_outlet."))) {
            structured = true;
            break;
        }
    }
    struct model_location value = {};
    if (structured) {
        size_t count = 0;
        TRY(codec_parse_at(self, table, url, 0, &count, &value, error));
    } else {
        struct model_destination destination = {};
        TRY(codec_decode_destination_cow(table, split.first, split.second, &destination, error));
        value.destination = destination;
    }
    TRY(model_routes_validate(table, &value, error));
    *out = value;
    return true;
}

// codec.rs:104-120
void codec_push_query(struct slice pattern, struct slice_model_parameter_map params, struct builder *out,
                      struct u8_x24 *buf) {
    char sep = '?';
    EACH (entry, params) {
        if (codec_is_path_param(pattern, entry->key))
            continue;
        put_byte(out, sep);
        sep = '&';
        codec_push_escaped(entry->key, out);
        put_byte(out, '=');
        codec_push_escaped(model_parameter_as_str(&entry->value, buf), out);
    }
}

// codec.rs:122-130
static bool codec_encode_flat(const struct model_routes *table, const struct model_destination *d,
                              struct slice *out, struct model_refusal *error) {
    const struct model_route *row = nullptr;
    TRY(model_routes_row(table, model_destination_route(d), &row, error));
    struct builder text = {};
    struct u8_x24 buf = {};
    size_t n = 0;
    TRY(codec_push_encoded_path(row, d, &text, &buf, &n, error));
    if (d->params.count > n)
        codec_push_query(row->pattern, d->params, &text, &buf);
    *out = built(&text);
    return true;
}

// codec.rs:132-159
static bool codec_push_encoded_path(const struct model_route *row, const struct model_destination *d,
                                    struct builder *out, struct u8_x24 *buf, size_t *result,
                                    struct model_refusal *error) {
    uint32_t start = out->length;
    size_t path_params = 0;
    struct slice_list parts = model_parts(row->pattern);
    EACH (part, parts) {
        put_byte(out, '/');
        if (!slice_starts(*part, TEXT(":"))) {
            url_push_literal(*part, out);
            continue;
        }
        struct slice name = slice_from(*part, 1);
        struct model_parameter *value = slice_model_parameter_map_get(d->params, name);
        if (!value) {
            *error = model_refuse(REASON_MISSING, name, TEXT("supply the path parameter"));
            return false;
        }
        if (value->kind == MODEL_PARAMETER_TEXT)
            codec_push_escaped(value->text, out);
        else if (value->kind == MODEL_PARAMETER_ENUM)
            codec_push_escaped(value->enum_, out);
        else
            put(out, model_parameter_as_str(value, buf));
        path_params++;
    }
    if (out->length == start)
        put_byte(out, '/');
    *result = path_params;
    return true;
}

// codec.rs:163-200
bool codec_split_query_pairs(struct slice url, bool (*keep)(void *context, struct slice_option),
                             void *context, struct slice_slice_slice_map_pair *out,
                             struct model_refusal *error) {
    if (slice_contains(url, TEXT("#"))) {
        *error = model_refuse(REASON_SYNTAX, TEXT("fragment"),
                              TEXT("this trial accepts path and typed query only"));
        return false;
    }
    struct slice path = url, query = {};
    slice_split_once(url, TEXT("?"), &path, &query);
    struct slice_slice_map pairs = {};
    if (query.length) {
        struct slice_list items = slice_split(query, TEXT("&"));
        EACH (pair, items) {
            struct slice key_source = *pair, raw_value = {};
            bool has_value = slice_split_once(*pair, TEXT("="), &key_source, &raw_value);
            struct slice key = {};
            struct model_refusal key_error = {};
            bool key_ok = codec_unescape_cow(key_source, &key, &key_error);
            if (!keep(context, key_ok ? (struct slice_option){true, key} : (struct slice_option){}))
                continue;
            if (!has_value) {
                *error = model_refuse(REASON_SYNTAX, *pair, TEXT("write each query parameter as name=value"));
                return false;
            }
            if (!key_ok) {
                *error = key_error;
                return false;
            }
            struct slice value = {};
            TRY(codec_unescape_cow(raw_value, &value, error));
            if (slice_slice_map_has(pairs, key)) {
                *error = model_refuse(REASON_DUPLICATE, key, TEXT("supply each parameter exactly once"));
                return false;
            }
            slice_slice_map_put(&pairs, key, value);
        }
    }
    *out = (struct slice_slice_slice_map_pair){path, pairs};
    return true;
}

// codec.rs:202-208
struct model_refusal codec_bad_path(void) {
    return model_refuse(REASON_SYNTAX, TEXT("path"),
                        TEXT("use an origin-relative path without a fragment or backslash"));
}

// codec.rs:210-227
bool codec_encode_destination(const struct model_routes *table, const struct model_destination *d,
                              struct slice_slice_slice_map_pair *out, struct model_refusal *error) {
    const struct model_route *row = nullptr;
    TRY(model_routes_row(table, model_destination_route(d), &row, error));
    struct builder path = {};
    struct u8_x24 buf = {};
    size_t n = 0;
    TRY(codec_push_encoded_path(row, d, &path, &buf, &n, error));
    struct slice_slice_map query = {};
    if (d->params.count > n) {
        EACH (entry, d->params)
            if (!codec_is_path_param(row->pattern, entry->key))
                slice_slice_map_put(&query, entry->key,
                                    slice_copy(model_parameter_as_str(&entry->value, &buf)));
    }
    *out = (struct slice_slice_slice_map_pair){built(&path), query};
    return true;
}

// codec.rs:229-253
static bool codec_encode_at(const struct query *codec, const struct model_routes *table,
                            const struct model_location *value, struct slice *out,
                            struct model_refusal *error) {
    struct slice_slice_slice_map_pair encoded = {};
    TRY(codec_encode_destination(table, &value->destination, &encoded, error));
    struct slice_option context = {};
    if (value->context.some) {
        struct slice text = {};
        TRY(codec_encode_flat(table, &value->context.value, &text, error));
        context = (struct slice_option){true, text};
    }
    struct slice_slice_map outlets = {};
    EACH (outlet, value->outlets) {
        struct slice text = {};
        TRY(codec_encode_at(codec, table, &outlet->value, &text, error));
        slice_slice_map_put(&outlets, outlet->key, text);
    }
    struct wire w = {encoded.first, encoded.second, context, outlets};
    return query_write(codec, table, w, out, error);
}

// codec.rs:254-296
bool codec_parse_at(const struct query *codec, const struct model_routes *table, struct slice url,
                    size_t depth, size_t *count, struct model_location *out, struct model_refusal *error) {
    *count += 1;
    if (depth >= MODEL_MAX_DEPTH || *count > MODEL_MAX_NODES) {
        *error = model_refuse(REASON_LIMIT, TEXT("location tree"),
                              TEXT("reduce nesting below 8 levels and size to 64 destinations"));
        return false;
    }
    struct wire w = {};
    TRY(query_read(codec, table, url, &w, error));
    struct model_destination destination = {};
    TRY(codec_decode_destination(table, w.path, w.query, &destination, error));
    struct model_destination_option context = {};
    if (w.context.some) {
        *count += 1;
        struct slice_slice_slice_map_pair split = {};
        TRY(codec_split_query_pairs(w.context.value, codec_keep_all, nullptr, &split, error));
        struct model_destination context_destination = {};
        TRY(codec_decode_destination_cow(table, split.first, split.second, &context_destination, error));
        context = (struct model_destination_option){true, context_destination};
    }
    const struct model_route *row = nullptr;
    TRY(model_routes_row(table, model_destination_route(&destination), &row, error));
    if (context.some && row->default_context.some
        && slice_equal(model_destination_route(&context.value), row->default_context.value)
        && !context.value.params.count)
        context = (struct model_destination_option){};
    struct slice_model_location_map outlets = {};
    EACH (outlet, w.outlets) {
        struct model_location child = {};
        TRY(codec_parse_at(codec, table, outlet->value, depth + 1, count, &child, error));
        slice_model_location_map_put(&outlets, outlet->key, child);
    }
    *out = (struct model_location){.destination = destination, .context = context, .outlets = outlets};
    return true;
}

// Keeps every pair.
static bool codec_keep_all(void *, struct slice_option) {
    return true;
}

// Whether a pattern has a path parameter named `key`.
static bool codec_is_path_param(struct slice pattern, struct slice key) {
    struct slice_list parts = model_parts(pattern);
    EACH (part, parts)
        if (slice_starts(*part, TEXT(":")) && slice_equal(slice_from(*part, 1), key))
            return true;
    return false;
}
