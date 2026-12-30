// js/value/src/parse.rs
#include "js-value.h"

static const double PARSE_POW10_1[] = {
    1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
    1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22,
};
static const struct f64_list PARSE_POW10 = {(void *)PARSE_POW10_1, 23, 0};

static bool parse_parser_string_slow(struct parse_parser *self, size_t start, size_t end,
                                     struct slice_key_interner_mut_pair *out,
                                     struct js_value_parse_error *error);

// The bytes of `text` and its text, sharing memory.
static struct u8_list bytes_of(struct slice text) {
    return (struct u8_list){(uint8_t *)text.at, text.length, text.length};
}
static struct slice text_of(struct u8_list bytes) {
    return (struct slice){(const char *)bytes.at, bytes.count};
}

// The length of the longest prefix of `bytes` that is UTF-8, as `std::str::from_utf8` reports it:
// the start of the first sequence that is not valid, or of one cut off by the end.
static size_t utf8_valid_up_to(struct u8_list bytes) {
    size_t at = 0;
    while (at < bytes.count) {
        uint8_t first = bytes.at[at];
        if (first < 0x80) {
            at++;
            continue;
        }
        size_t width;
        uint8_t low = 0x80, high = 0xBF;
        if (first >= 0xC2 && first <= 0xDF) {
            width = 2;
        } else if (first == 0xE0) {
            width = 3;
            low = 0xA0;
        } else if ((first >= 0xE1 && first <= 0xEC) || first == 0xEE || first == 0xEF) {
            width = 3;
        } else if (first == 0xED) {
            width = 3;
            high = 0x9F;
        } else if (first == 0xF0) {
            width = 4;
            low = 0x90;
        } else if (first >= 0xF1 && first <= 0xF3) {
            width = 4;
        } else if (first == 0xF4) {
            width = 4;
            high = 0x8F;
        } else {
            return at;
        }
        for (size_t k = 1; k < width; k++) {
            uint8_t lo = k == 1 ? low : 0x80, hi = k == 1 ? high : 0xBF;
            if (at + k >= bytes.count || bytes.at[at + k] < lo || bytes.at[at + k] > hi)
                return at;
        }
        at += width;
    }
    return bytes.count;
}

// The text of `raw`, which ends at the parser's position. Invalid UTF-8 is an error there, with the
// column moved back to the byte where the invalid part begins.
static bool parse_parser_text(const struct parse_parser *self, struct u8_list raw, struct slice *out,
                              struct js_value_parse_error *error) {
    size_t valid = utf8_valid_up_to(raw);
    if (valid == raw.count) {
        *out = text_of(raw);
        return true;
    }
    *error = parse_parser_error_at(self, self->at, CODE_INVALID_UNICODE_CODE_POINT);
    size_t back = raw.count - valid;
    error->column = error->column > back ? error->column - back : 0;
    return false;
}

// parse.rs:470-488
bool parse_parser_skip_string(struct parse_parser *self, struct js_value_parse_error *error) {
    for (;;) {
        size_t start = self->at;
        self->at = value_scan_plain_json_bytes(self->bytes, start);
        struct u8_list raw = SUBLIST(self->bytes, start, self->at);
        size_t valid = utf8_valid_up_to(raw);
        if (valid != raw.count) {
            *error = parse_parser_error_at(self, start + valid + 1, CODE_INVALID_UNICODE_CODE_POINT);
            return false;
        }
        struct u8_option byte = parse_parser_next(self);
        if (!byte.some) {
            *error = parse_parser_error(self, CODE_EOF_WHILE_PARSING_STRING);
            return false;
        }
        if (byte.value == '"')
            return true;
        if (byte.value != '\\') {
            *error = parse_parser_error(self, CODE_CONTROL_CHARACTER_WHILE_PARSING_STRING);
            return false;
        }
        uint32_t escaped;
        TRY(parse_parser_escape(self, &escaped, error));
    }
}

// parse.rs:490-506
bool parse_parser_end_array(struct parse_parser *self, struct js_value_parse_error *error) {
    struct u8_option next = parse_parser_whitespace(self);
    if (!next.some) {
        *error = parse_parser_peek_error(self, CODE_EOF_WHILE_PARSING_LIST);
        return false;
    }
    if (next.value == ']') {
        self->at += 1;
        return true;
    }
    if (next.value != ',') {
        *error = parse_parser_peek_error(self, CODE_TRAILING_CHARACTERS);
        return false;
    }
    self->at += 1;
    struct u8_option after = parse_parser_whitespace(self);
    bool closed = after.some && after.value == ']';
    *error = parse_parser_peek_error(self, closed ? CODE_TRAILING_COMMA : CODE_TRAILING_CHARACTERS);
    return false;
}

// parse.rs:508-518
bool parse_parser_end_object(struct parse_parser *self, struct js_value_parse_error *error) {
    struct u8_option next = parse_parser_whitespace(self);
    if (!next.some) {
        *error = parse_parser_peek_error(self, CODE_EOF_WHILE_PARSING_OBJECT);
        return false;
    }
    if (next.value == '}') {
        self->at += 1;
        return true;
    }
    *error =
        parse_parser_peek_error(self, next.value == ',' ? CODE_TRAILING_COMMA : CODE_TRAILING_CHARACTERS);
    return false;
}

// parse.rs:521-534
bool parse_parser_ident(struct parse_parser *self, struct u8_list rest, struct js_value_parse_error *error) {
    if (self->at + rest.count <= self->bytes.count
        && slice_equal(text_of(SUBLIST(self->bytes, self->at, self->at + rest.count)), text_of(rest))) {
        self->at += rest.count;
        return true;
    }
    for (uint32_t i = 0; i < rest.count; i++) {
        struct u8_option byte = parse_parser_next(self);
        if (!byte.some) {
            *error = parse_parser_error(self, CODE_EOF_WHILE_PARSING_VALUE);
            return false;
        }
        if (byte.value != rest.at[i]) {
            *error = parse_parser_error(self, CODE_EXPECTED_SOME_IDENT);
            return false;
        }
    }
    return true;
}

// parse.rs:538-694
bool parse_parser_number(struct parse_parser *self, size_t start, bool positive,
                         struct f64_option (*read_float)(struct slice), struct json_number *out,
                         struct js_value_parse_error *error) {
    size_t len = self->bytes.count;
    uint64_t significand = 0;
    bool overflowed = false;
    bool zero = true;
    struct u8_option first = parse_parser_next(self);
    if (!first.some) {
        *error = parse_parser_error(self, CODE_EOF_WHILE_PARSING_VALUE);
        return false;
    }
    if (first.value == '0') {
        struct u8_option next = parse_parser_peek(self);
        if (next.some && is_ascii_digit(next.value)) {
            *error = parse_parser_peek_error(self, CODE_INVALID_NUMBER);
            return false;
        }
    } else if (first.value >= '1' && first.value <= '9') {
        significand = first.value - '0';
        zero = false;
        size_t at = self->at;
        // Any 19 decimal digits fit in a u64, including the first.
        size_t safe_end = len < at + 18 ? len : at + 18;
        while (at < safe_end) {
            uint8_t d = (uint8_t)(self->bytes.at[at] - '0');
            if (d >= 10)
                break;
            significand = significand * 10 + d;
            at++;
        }
        if (at == safe_end) {
            while (at < len) {
                uint8_t d = (uint8_t)(self->bytes.at[at] - '0');
                if (d >= 10)
                    break;
                at++;
                uint64_t product, sum;
                if (!overflowed && !__builtin_mul_overflow(significand, 10, &product)
                    && !__builtin_add_overflow(product, d, &sum))
                    significand = sum;
                else
                    overflowed = true;
            }
        }
        self->at = at;
    } else {
        *error = parse_parser_error(self, CODE_INVALID_NUMBER);
        return false;
    }
    struct u8_option after = parse_parser_peek(self);
    if (!overflowed && !(after.some && (after.value == '.' || after.value == 'e' || after.value == 'E'))) {
        if (positive)
            *out = (struct json_number){JSON_NUMBER_POS_INT, .pos_int = significand};
        else if (zero)
            *out = (struct json_number){JSON_NUMBER_FLOAT, .float_ = -0.0};
        else if (significand <= UINT64_C(1) << 63)
            *out = (struct json_number){JSON_NUMBER_NEG_INT, .neg_int = (int64_t)(UINT64_C(0) - significand)};
        else
            *out = (struct json_number){JSON_NUMBER_FLOAT, .float_ = -(double)significand};
        return true;
    }
    int64_t frac_digits = 0;
    if (self->at < len && self->bytes.at[self->at] == '.') {
        size_t at = self->at + 1;
        size_t frac_start = at;
        while (at < len) {
            uint8_t d = (uint8_t)(self->bytes.at[at] - '0');
            if (d >= 10)
                break;
            if (d != 0)
                zero = false;
            if (!overflowed) {
                if (significand <= (UINT64_MAX - 9) / 10)
                    significand = significand * 10 + d;
                else
                    overflowed = true;
            }
            at++;
        }
        self->at = at;
        frac_digits = (int64_t)(at - frac_start);
        if (at == frac_start) {
            struct u8_option next = parse_parser_peek(self);
            *error = next.some ? parse_parser_peek_error(self, CODE_INVALID_NUMBER)
                               : parse_parser_peek_error(self, CODE_EOF_WHILE_PARSING_VALUE);
            return false;
        }
    }
    int32_t signed_exponent = 0;
    if (self->at < len && (self->bytes.at[self->at] == 'e' || self->bytes.at[self->at] == 'E')) {
        self->at += 1;
        bool positive_exponent = true;
        struct u8_option sign = parse_parser_peek(self);
        if (sign.some && sign.value == '+') {
            self->at += 1;
        } else if (sign.some && sign.value == '-') {
            self->at += 1;
            positive_exponent = false;
        }
        struct u8_option digit = parse_parser_next(self);
        if (!digit.some) {
            *error = parse_parser_error(self, CODE_EOF_WHILE_PARSING_VALUE);
            return false;
        }
        if (!is_ascii_digit(digit.value)) {
            *error = parse_parser_error(self, CODE_INVALID_NUMBER);
            return false;
        }
        int32_t exponent = digit.value - '0';
        while (self->at < len && is_ascii_digit(self->bytes.at[self->at])) {
            int32_t d = self->bytes.at[self->at] - '0';
            self->at++;
            if (exponent > (INT32_MAX - d) / 10) {
                // serde_json stops here: a nonzero number is out of range, the rest (a zero, or a
                // vanishing negative exponent) is a zero of the number's sign.
                if (!zero && positive_exponent) {
                    *error = parse_parser_error(self, CODE_NUMBER_OUT_OF_RANGE);
                    return false;
                }
                while (self->at < len && is_ascii_digit(self->bytes.at[self->at]))
                    self->at++;
                *out = (struct json_number){JSON_NUMBER_FLOAT, .float_ = positive ? 0.0 : -0.0};
                return true;
            }
            exponent = exponent * 10 + d;
        }
        signed_exponent = positive_exponent ? exponent : -exponent;
    }
    if (zero) {
        *out = (struct json_number){JSON_NUMBER_FLOAT, .float_ = positive ? 0.0 : -0.0};
        return true;
    }
    // Both operands are exact in this range. Let the visitor handle larger exponents.
    int64_t exp10 = (int64_t)signed_exponent - frac_digits;
    if (!overflowed && significand <= UINT64_C(1) << 53 && signed_exponent <= 22 && exp10 >= -22) {
        double value = (double)significand;
        if (exp10 > 0)
            value *= PARSE_POW10.at[exp10];
        else if (exp10 < 0)
            value /= PARSE_POW10.at[-exp10];
        *out = (struct json_number){JSON_NUMBER_FLOAT, .float_ = positive ? value : -value};
        return true;
    }
    // The text is JSON number syntax, which is ASCII and which the decimal reader accepts.
    struct slice text = text_of(SUBLIST(self->bytes, start, self->at));
    if (utf8_valid_up_to(bytes_of(text)) != text.length)
        text = (struct slice){};
    struct f64_option value = read_float(text);
    if (value.some && isfinite(value.value)) {
        *out = (struct json_number){JSON_NUMBER_FLOAT, .float_ = value.value};
        return true;
    }
    *error = parse_parser_error(self, CODE_NUMBER_OUT_OF_RANGE);
    return false;
}

// parse.rs:697-720
bool parse_parser_interned_key(struct parse_parser *self, struct slice *out,
                               struct js_value_parse_error *error) {
    size_t start = self->at;
    size_t end = value_scan_plain_json_bytes(self->bytes, start);
    if (end < self->bytes.count && self->bytes.at[end] == '"') {
        struct u8_list raw = SUBLIST(self->bytes, start, end);
        self->at = end + 1;
        struct u64_size_pair miss;
        if (key_interner_lookup_raw(&self->keys, raw, out, &miss))
            return true;
        struct slice text;
        TRY(parse_parser_text(self, raw, &text, error));
        *out = key_interner_insert_at(&self->keys, miss.second, miss.first, text);
        return true;
    }
    struct slice_key_interner_mut_pair string;
    TRY(parse_parser_string(self, &string, error));
    struct u64_size_pair miss;
    if (key_interner_lookup_raw(string.second, bytes_of(string.first), out, &miss))
        return true;
    *out = key_interner_insert_at(string.second, miss.second, miss.first, string.first);
    return true;
}

// parse.rs:726-740
bool parse_parser_string(struct parse_parser *self, struct slice_key_interner_mut_pair *out,
                         struct js_value_parse_error *error) {
    size_t start = self->at;
    size_t end = value_scan_plain_json_bytes(self->bytes, start);
    if (end < self->bytes.count && self->bytes.at[end] == '"') {
        self->at = end + 1;
        struct u8_list raw = SUBLIST(self->bytes, start, end);
        struct slice text;
        TRY(parse_parser_text(self, raw, &text, error));
        *out = (struct slice_key_interner_mut_pair){text, &self->keys};
        return true;
    }
    return parse_parser_string_slow(self, start, end, out, error);
}

// parse.rs:743-783
static bool parse_parser_string_slow(struct parse_parser *self, size_t start, size_t end,
                                     struct slice_key_interner_mut_pair *out,
                                     struct js_value_parse_error *error) {
    self->scratch.count = 0;
    for (;;) {
        self->at = end;
        struct u8_option next = parse_parser_peek(self);
        if (!next.some) {
            *error = parse_parser_error(self, CODE_EOF_WHILE_PARSING_STRING);
            return false;
        }
        if (next.value == '"') {
            struct u8_list raw;
            if (!self->scratch.count) {
                raw = SUBLIST(self->bytes, start, self->at);
            } else {
                EXTEND(&self->scratch, SUBLIST(self->bytes, start, self->at));
                raw = self->scratch;
            }
            self->at += 1;
            struct slice text;
            TRY(parse_parser_text(self, raw, &text, error));
            *out = (struct slice_key_interner_mut_pair){text, &self->keys};
            return true;
        }
        if (next.value == '\\') {
            EXTEND(&self->scratch, SUBLIST(self->bytes, start, self->at));
            self->at += 1;
            uint32_t c;
            TRY(parse_parser_escape(self, &c, error));
            struct builder encoded = {};
            put_code_point(&encoded, c);
            EXTEND(&self->scratch, bytes_of(built(&encoded)));
            start = self->at;
            end = value_scan_plain_json_bytes(self->bytes, start);
            continue;
        }
        self->at += 1;
        *error = parse_parser_error(self, CODE_CONTROL_CHARACTER_WHILE_PARSING_STRING);
        return false;
    }
}
