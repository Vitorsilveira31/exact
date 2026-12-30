// contract/types/src/static_data.rs
#include "types.h"

static bool json_parser_parse_value(struct json_parser *self, uint32_t depth, struct slice ptr,
                                    struct json_val *out, struct type_error *error);
static bool json_parser_parse_lit(struct json_parser *self, struct u8_list lit, struct json_val val,
                                  struct json_val *out, struct type_error *error);
static bool json_parser_parse_array(struct json_parser *self, uint32_t depth, struct slice ptr,
                                    struct json_val *out, struct type_error *error);
static bool json_parser_parse_object(struct json_parser *self, uint32_t depth, struct slice ptr,
                                     struct json_val *out, struct type_error *error);
static bool json_parser_parse_string(struct json_parser *self, struct slice *out, struct type_error *error);
static bool json_parser_parse_hex4(struct json_parser *self, uint16_t *out, struct type_error *error);

// Whether the next byte is `byte`.
static bool json_parser_next_is(const struct json_parser *self, uint8_t byte) {
    struct u8_option next = json_parser_peek(self);
    return next.some && next.value == byte;
}

// Whether the next byte is an ASCII digit.
static bool json_parser_digit_next(const struct json_parser *self) {
    struct u8_option next = json_parser_peek(self);
    return next.some && is_ascii_digit(next.value);
}

static void json_parser_skip_digits(struct json_parser *self) {
    while (json_parser_digit_next(self))
        self->pos += 1;
}

// static_data.rs:770-772
struct u8_option json_parser_peek(const struct json_parser *self) {
    if (self->pos >= self->bytes.count)
        return (struct u8_option){};
    return (struct u8_option){true, self->bytes.at[self->pos]};
}

// static_data.rs:774-785
bool json_parser_parse_root(struct json_parser *self, struct json_val *out, struct type_error *error) {
    json_parser_skip_ws(self);
    struct json_val val;
    TRY(json_parser_parse_value(self, 0, TEXT(""), &val, error));
    json_parser_skip_ws(self);
    if (self->pos < self->bytes.count)
        return json_parser_err(self, TEXT("data-invalid-json"),
                               TEXT("unexpected trailing characters after JSON value"), error);
    *out = val;
    return true;
}

// static_data.rs:787-808
static bool json_parser_parse_value(struct json_parser *self, uint32_t depth, struct slice ptr,
                                    struct json_val *out, struct type_error *error) {
    json_parser_skip_ws(self);
    struct u8_option next = json_parser_peek(self);
    if (!next.some)
        return json_parser_err(self, TEXT("data-invalid-json"), TEXT("unexpected end of JSON input"), error);
    switch (next.value) {
    case 'n':
        return json_parser_parse_lit(self, LIST_OF(struct u8_list, 'n', 'u', 'l', 'l'),
                                     (struct json_val){.kind = JSON_VAL_NULL}, out, error);
    case 't':
        return json_parser_parse_lit(self, LIST_OF(struct u8_list, 't', 'r', 'u', 'e'),
                                     (struct json_val){.kind = JSON_VAL_BOOL, .bool_ = true}, out, error);
    case 'f':
        return json_parser_parse_lit(self, LIST_OF(struct u8_list, 'f', 'a', 'l', 's', 'e'),
                                     (struct json_val){.kind = JSON_VAL_BOOL, .bool_ = false}, out, error);
    case '"': {
        struct slice text;
        TRY(json_parser_parse_string(self, &text, error));
        *out = (struct json_val){.kind = JSON_VAL_STR, .str = text};
        return true;
    }
    case '-':
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
        return json_parser_parse_number(self, ptr, out, error);
    case '[':
        return json_parser_parse_array(self, depth + 1, ptr, out, error);
    case '{':
        return json_parser_parse_object(self, depth + 1, ptr, out, error);
    default: {
        uint32_t at = self->pos;
        uint32_t code = next_code_point(self->src, &at);
        return json_parser_err(self, TEXT("data-invalid-json"),
                               format("unexpected character `{}` in JSON", CHAR(code)), error);
    }
    }
}

// static_data.rs:810-817
static bool json_parser_parse_lit(struct json_parser *self, struct u8_list lit, struct json_val val,
                                  struct json_val *out, struct type_error *error) {
    bool same = self->pos + lit.count <= self->bytes.count
                && memcmp(self->bytes.at + self->pos, lit.at, lit.count) == 0;
    if (!same)
        return json_parser_err(self, TEXT("data-invalid-json"), TEXT("invalid JSON literal"), error);
    self->pos += lit.count;
    *out = val;
    return true;
}

// static_data.rs:819-854
static bool json_parser_parse_array(struct json_parser *self, uint32_t depth, struct slice ptr,
                                    struct json_val *out, struct type_error *error) {
    if (depth > MAX_TYPE_DEPTH)
        return sink_err(TEXT("data-too-deep"),
                        format("`{}` at `{}`: JSON nesting exceeds maximum depth ({})", self->display,
                               static_data_shown_ptr(ptr), MAX_TYPE_DEPTH),
                        self->span, error);
    self->pos += 1; // '['
    json_parser_skip_ws(self);
    struct json_val_list items = {};
    if (json_parser_next_is(self, ']')) {
        self->pos += 1;
        *out = (struct json_val){.kind = JSON_VAL_ARR, .arr = items};
        return true;
    }
    for (;;) {
        struct slice child_ptr = format("{}/{}", ptr, items.count);
        struct json_val item;
        TRY(json_parser_parse_value(self, depth, child_ptr, &item, error));
        PUSH(&items, item);
        json_parser_skip_ws(self);
        if (json_parser_next_is(self, ',')) {
            self->pos += 1;
            json_parser_skip_ws(self);
        } else if (json_parser_next_is(self, ']')) {
            self->pos += 1;
            *out = (struct json_val){.kind = JSON_VAL_ARR, .arr = items};
            return true;
        } else {
            return json_parser_err(self, TEXT("data-invalid-json"), TEXT("expected `,` or `]` in JSON array"),
                                   error);
        }
    }
}

// static_data.rs:856-913
static bool json_parser_parse_object(struct json_parser *self, uint32_t depth, struct slice ptr,
                                     struct json_val *out, struct type_error *error) {
    if (depth > MAX_TYPE_DEPTH)
        return sink_err(TEXT("data-too-deep"),
                        format("`{}` at `{}`: JSON nesting exceeds maximum depth ({})", self->display,
                               static_data_shown_ptr(ptr), MAX_TYPE_DEPTH),
                        self->span, error);
    self->pos += 1; // '{'
    json_parser_skip_ws(self);
    struct slice_json_val_pair_list items = {};
    struct slice_set seen = {};
    if (json_parser_next_is(self, '}')) {
        self->pos += 1;
        *out = (struct json_val){.kind = JSON_VAL_OBJ, .obj = items};
        return true;
    }
    for (;;) {
        json_parser_skip_ws(self);
        if (!json_parser_next_is(self, '"'))
            return json_parser_err(self, TEXT("data-invalid-json"),
                                   TEXT("expected quoted object key in JSON"), error);
        struct slice key;
        TRY(json_parser_parse_string(self, &key, error));
        struct slice child_ptr = static_data_append_ptr(ptr, key);
        if (!slice_set_add(&seen, key))
            return sink_err(TEXT("data-duplicate-key"),
                            format("`{}` at `{}`: duplicate JSON object key `{}`", self->display,
                                   static_data_shown_ptr(child_ptr), key),
                            self->span, error);
        json_parser_skip_ws(self);
        if (!json_parser_next_is(self, ':'))
            return json_parser_err(self, TEXT("data-invalid-json"),
                                   TEXT("expected `:` after JSON object key"), error);
        self->pos += 1;
        struct json_val value;
        TRY(json_parser_parse_value(self, depth, child_ptr, &value, error));
        PUSH(&items, {key, value});
        json_parser_skip_ws(self);
        if (json_parser_next_is(self, ',')) {
            self->pos += 1;
        } else if (json_parser_next_is(self, '}')) {
            self->pos += 1;
            *out = (struct json_val){.kind = JSON_VAL_OBJ, .obj = items};
            return true;
        } else {
            return json_parser_err(self, TEXT("data-invalid-json"),
                                   TEXT("expected `,` or `}` in JSON object"), error);
        }
    }
}

// static_data.rs:915-1019
static bool json_parser_parse_string(struct json_parser *self, struct slice *out, struct type_error *error) {
    self->pos += 1; // opening '"'
    struct builder text = {};
    size_t chunk_start = self->pos;
    while (self->pos < self->bytes.count) {
        uint8_t b = self->bytes.at[self->pos];
        if (b == '"') {
            put(&text, slice_range(self->src, chunk_start, self->pos));
            self->pos += 1;
            *out = built(&text);
            return true;
        }
        if (b == '\\') {
            put(&text, slice_range(self->src, chunk_start, self->pos));
            self->pos += 1;
            if (self->pos >= self->bytes.count)
                return json_parser_err(self, TEXT("data-invalid-json"),
                                       TEXT("unterminated escape in JSON string"), error);
            uint8_t esc = self->bytes.at[self->pos];
            if (esc >= 0x80)
                return json_parser_err(self, TEXT("data-invalid-json"),
                                       TEXT("invalid escape sequence in JSON string"), error);
            self->pos += 1;
            switch (esc) {
            case '"':
                put_byte(&text, '"');
                break;
            case '\\':
                put_byte(&text, '\\');
                break;
            case '/':
                put_byte(&text, '/');
                break;
            case 'b':
                put_code_point(&text, 0x08);
                break;
            case 'f':
                put_code_point(&text, 0x0C);
                break;
            case 'n':
                put_byte(&text, '\n');
                break;
            case 'r':
                put_byte(&text, '\r');
                break;
            case 't':
                put_byte(&text, '\t');
                break;
            case 'u': {
                uint16_t code;
                TRY(json_parser_parse_hex4(self, &code, error));
                uint32_t scalar = code;
                if (code >= 0xD800 && code <= 0xDBFF) {
                    // High surrogate: must be followed by `\u` + low surrogate.
                    if (self->pos + 2 > self->bytes.count || self->bytes.at[self->pos] != '\\'
                        || self->bytes.at[self->pos + 1] != 'u')
                        return json_parser_err(self, TEXT("data-invalid-json"),
                                               TEXT("unpaired UTF-16 high surrogate in JSON string"), error);
                    self->pos += 2;
                    uint16_t low;
                    TRY(json_parser_parse_hex4(self, &low, error));
                    if (low < 0xDC00 || low > 0xDFFF)
                        return json_parser_err(self, TEXT("data-invalid-json"),
                                               TEXT("invalid UTF-16 low surrogate in JSON string"), error);
                    scalar = 0x10000 + ((((uint32_t)code - 0xD800) << 10) | ((uint32_t)low - 0xDC00));
                } else if (code >= 0xDC00 && code <= 0xDFFF) {
                    return json_parser_err(self, TEXT("data-invalid-json"),
                                           TEXT("unpaired UTF-16 low surrogate in JSON string"), error);
                }
                put_code_point(&text, scalar);
                break;
            }
            default:
                return json_parser_err(self, TEXT("data-invalid-json"),
                                       TEXT("invalid escape sequence in JSON string"), error);
            }
            chunk_start = self->pos;
        } else if (b < 0x20) {
            return json_parser_err(self, TEXT("data-invalid-json"),
                                   TEXT("unescaped control character in JSON string"), error);
        } else {
            self->pos += 1;
        }
    }
    return json_parser_err(self, TEXT("data-invalid-json"), TEXT("unterminated JSON string"), error);
}

// static_data.rs:1021-1037
static bool json_parser_parse_hex4(struct json_parser *self, uint16_t *out, struct type_error *error) {
    // `str::get` gives no slice that ends inside a character.
    size_t end = self->pos + 4;
    bool whole =
        end <= self->src.length && (end == self->src.length || ((uint8_t)self->src.at[end] & 0xC0) != 0x80);
    if (!whole)
        return json_parser_err(self, TEXT("data-invalid-json"),
                               TEXT("incomplete `\\uXXXX` escape in JSON string"), error);
    struct slice hex = slice_range(self->src, self->pos, end);
    struct scalar_list chars = {};
    for (uint32_t at = 0; at < hex.length;)
        PUSH(&chars, next_code_point(hex, &at));
    struct u16_option value = value_json_hex4(chars);
    if (!value.some)
        return sink_err(TEXT("data-invalid-json"),
                        format("`{}`: invalid `\\uXXXX` hex escape `{}`", self->display, hex), self->span,
                        error);
    self->pos += 4;
    *out = value.value;
    return true;
}

// static_data.rs:1039-1110
bool json_parser_parse_number(struct json_parser *self, struct slice ptr, struct json_val *out,
                              struct type_error *error) {
    size_t start = self->pos;
    if (json_parser_next_is(self, '-'))
        self->pos += 1;
    if (json_parser_next_is(self, '0')) {
        self->pos += 1;
        if (json_parser_digit_next(self))
            return json_parser_err(self, TEXT("data-invalid-json"), TEXT("leading zero in JSON number"),
                                   error);
    } else if (json_parser_digit_next(self)) {
        self->pos += 1;
        json_parser_skip_digits(self);
    } else {
        return json_parser_err(self, TEXT("data-invalid-json"), TEXT("invalid JSON number"), error);
    }
    if (json_parser_next_is(self, '.')) {
        self->pos += 1;
        if (!json_parser_digit_next(self))
            return json_parser_err(self, TEXT("data-invalid-json"),
                                   TEXT("expected digit after decimal point in JSON number"), error);
        json_parser_skip_digits(self);
    }
    if (json_parser_next_is(self, 'e') || json_parser_next_is(self, 'E')) {
        self->pos += 1;
        if (json_parser_next_is(self, '+') || json_parser_next_is(self, '-'))
            self->pos += 1;
        if (!json_parser_digit_next(self))
            return json_parser_err(self, TEXT("data-invalid-json"),
                                   TEXT("expected digit in JSON number exponent"), error);
        json_parser_skip_digits(self);
    }
    struct slice raw = slice_range(self->src, start, self->pos);
    double num;
    if (!slice_f64(raw, &num))
        return sink_err(
            TEXT("data-invalid-json"),
            format("`{}` at `{}`: invalid JSON number `{}`", self->display, static_data_shown_ptr(ptr), raw),
            self->span, error);
    if (!isfinite(num))
        return sink_err(TEXT("data-type-mismatch"),
                        format("`{}` at `{}`: number `{}` overflows IEEE-754 finite range", self->display,
                               static_data_shown_ptr(ptr), raw),
                        self->span, error);
    *out = (struct json_val){.kind = JSON_VAL_NUM, .num = num};
    return true;
}

// static_data.rs:1122-1136
bool inline_eval_bump(struct inline_eval *self, struct syntax_span span, struct slice ptr,
                      struct type_error *error) {
    self->nodes += 1;
    if (self->nodes > STATIC_DATA_MAX_VALUE_NODES)
        return sink_err(TEXT("data-too-large"),
                        format("`{}` at `{}`: static data exceeds the maximum node count ({})", self->display,
                               static_data_shown_ptr(ptr), STATIC_DATA_MAX_VALUE_NODES),
                        span, error);
    return true;
}
