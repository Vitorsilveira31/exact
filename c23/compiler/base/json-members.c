// The members of a JSON object with the text of each value, as serde_json reads
// `BTreeMap<String, &RawValue>`. A value is checked for syntax only: its numbers may be out of
// range, its strings may hold lone surrogates, and its nesting has no limit.
#include "library.h"
#include "outside.h"
#include "../../engine/number.h"
#include <stdlib.h>

struct member_reader {
    struct slice text;
    uint32_t at;
    struct slice *error;
};

static int peek(const struct member_reader *r) {
    return r->at < r->text.length ? (unsigned char)r->text.at[r->at] : -1;
}

static bool is_digit_code(int c) {
    return c >= '0' && c <= '9';
}

static int skip_space(struct member_reader *r) {
    for (int c; (c = peek(r)) == ' ' || c == '\n' || c == '\t' || c == '\r';)
        r->at++;
    return peek(r);
}

// The error with its line and column, counted from the text before `at`.
static bool refuse_at(struct member_reader *r, struct slice what, uint32_t at) {
    uint32_t line = 1, start = 0;
    for (uint32_t i = 0; i < at; i++)
        if (r->text.at[i] == '\n') {
            line++;
            start = i + 1;
        }
    struct builder b = {};
    put(&b, what);
    put(&b, TEXT(" at line "));
    put_unsigned(&b, line);
    put(&b, TEXT(" column "));
    put_unsigned(&b, at - start);
    *r->error = built(&b);
    return false;
}

// The error at the position of the reader, and the error one byte further (serde's `peek_error`).
static bool refuse(struct member_reader *r, struct slice what) {
    return refuse_at(r, what, r->at);
}
static bool refuse_next(struct member_reader *r, struct slice what) {
    return refuse_at(r, what, min_u32(r->text.length, r->at + 1));
}

static bool read_word(struct member_reader *r, const char *rest) {
    for (; *rest; rest++) {
        int c = peek(r);
        if (c < 0) return refuse(r, TEXT("EOF while parsing a value"));
        r->at++;
        if (c != *rest) return refuse(r, TEXT("expected ident"));
    }
    return true;
}

static bool read_hex(struct member_reader *r, uint32_t *unit) {
    if (r->text.length - r->at < 4) {
        r->at = r->text.length;
        return refuse(r, TEXT("EOF while parsing a string"));
    }
    *unit = 0;
    bool good = true;
    for (int i = 0; i < 4; i++) {
        uint32_t c = (unsigned char)r->text.at[r->at++];
        good &= is_ascii_hex(c);
        *unit = *unit * 16 + (is_ascii_digit(c) ? c - '0' : (c | 32) - 'a' + 10);
    }
    return good || refuse(r, TEXT("invalid escape"));
}

// After `\u`: a surrogate pair is one code point, and a lone surrogate is refused.
static bool read_unicode(struct member_reader *r, struct builder *b) {
    uint32_t unit, low;
    TRY(read_hex(r, &unit));
    if (unit >= 0xDC00 && unit <= 0xDFFF) return refuse(r, TEXT("lone leading surrogate in hex escape"));
    if (unit < 0xD800 || unit > 0xDFFF) {
        put_code_point(b, unit);
        return true;
    }
    for (const char *want = "\\u"; *want; want++) {
        int c = peek(r);
        if (c < 0) return refuse(r, TEXT("EOF while parsing a string"));
        r->at++;
        if (c != *want) return refuse(r, TEXT("unexpected end of hex escape"));
    }
    TRY(read_hex(r, &low));
    if (low < 0xDC00 || low > 0xDFFF) return refuse(r, TEXT("lone leading surrogate in hex escape"));
    put_code_point(b, 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00));
    return true;
}

// A key: after its opening quote, decoded.
static bool read_key(struct member_reader *r, struct slice *out) {
    struct builder b = {};
    uint32_t start = r->at;
    for (;;) {
        int c = peek(r);
        if (c < 0) return refuse(r, TEXT("EOF while parsing a string"));
        r->at++;
        if (c < ' ')
            return refuse(r, TEXT("control character (\\u0000-\\u001F) found while parsing a string"));
        if (c != '"' && c != '\\') continue;
        put(&b, slice_range(r->text, start, r->at - 1));
        if (c == '"') {
            *out = b.length ? built(&b) : (struct slice){};
            return true;
        }
        c = peek(r);
        if (c < 0) return refuse(r, TEXT("EOF while parsing a string"));
        r->at++;
        static const char MEANT[128] = {['"'] = '"',  ['\\'] = '\\', ['/'] = '/',  ['b'] = '\b',
                                        ['f'] = '\f', ['n'] = '\n',  ['r'] = '\r', ['t'] = '\t'};
        if (c == 'u')
            TRY(read_unicode(r, &b));
        else if (c < 128 && MEANT[c])
            put_byte(&b, MEANT[c]);
        else
            return refuse(r, TEXT("invalid escape"));
        start = r->at;
    }
}

// A string of a raw value, after its opening quote: escapes are checked for their form only.
static bool skip_string(struct member_reader *r) {
    for (;;) {
        int c = peek(r);
        if (c < 0) return refuse(r, TEXT("EOF while parsing a string"));
        if (c < ' ')
            return refuse(r, TEXT("control character (\\u0000-\\u001F) found while parsing a string"));
        r->at++;
        if (c == '"') return true;
        if (c != '\\') continue;
        c = peek(r);
        if (c < 0) return refuse(r, TEXT("EOF while parsing a string"));
        r->at++;
        if (c == 'u') {
            uint32_t unit;
            TRY(read_hex(r, &unit));
        } else if (!(c == '"' || c == '\\' || c == '/' || c == 'b' || c == 'f' || c == 'n' || c == 'r'
                     || c == 't')) {
            return refuse(r, TEXT("invalid escape"));
        }
    }
}

// Raw numbers: the grammar only, with the errors of serde's `ignore_integer`, which differ from the
// errors of the value reader at the end of the text.
static bool skip_exponent(struct member_reader *r) {
    r->at++;
    int c = peek(r);
    if (c == '+' || c == '-') r->at++;
    c = peek(r);
    if (c < 0) return refuse(r, TEXT("invalid number"));
    r->at++;
    if (!is_digit_code(c)) return refuse(r, TEXT("invalid number"));
    while (is_digit_code(peek(r)))
        r->at++;
    return true;
}

static bool skip_decimal(struct member_reader *r) {
    r->at++;
    bool any = false;
    while (is_digit_code(peek(r))) {
        r->at++;
        any = true;
    }
    if (!any) return refuse_next(r, TEXT("invalid number"));
    int c = peek(r);
    return (c == 'e' || c == 'E') ? skip_exponent(r) : true;
}

static bool skip_integer(struct member_reader *r) {
    int c = peek(r);
    if (c < 0) return refuse(r, TEXT("invalid number"));
    r->at++;
    if (c == '0') {
        if (is_digit_code(peek(r))) return refuse_next(r, TEXT("invalid number"));
    } else if (c >= '1' && c <= '9') {
        while (is_digit_code(peek(r)))
            r->at++;
    } else {
        return refuse(r, TEXT("invalid number"));
    }
    c = peek(r);
    if (c == '.') return skip_decimal(r);
    return (c == 'e' || c == 'E') ? skip_exponent(r) : true;
}

// serde's `ignore_value`: one value. Open frames are kept on a stack, so nesting has no limit.
static bool skip_value(struct member_reader *r) {
    struct builder open = {};
    char enclosing = 0; // the frame whose next item, comma or end comes next
    for (;;) {
        int c = skip_space(r);
        if (c < 0) return refuse_next(r, TEXT("EOF while parsing a value"));
        char frame = 0;
        switch (c) {
        case 'n':
            r->at++;
            TRY(read_word(r, "ull"));
            break;
        case 't':
            r->at++;
            TRY(read_word(r, "rue"));
            break;
        case 'f':
            r->at++;
            TRY(read_word(r, "alse"));
            break;
        case '-':
            r->at++;
            TRY(skip_integer(r));
            break;
        case '"':
            r->at++;
            TRY(skip_string(r));
            break;
        case '[':
        case '{':
            if (enclosing) put_byte(&open, enclosing);
            enclosing = 0;
            r->at++;
            frame = (char)c;
            break;
        default:
            if (!is_digit_code(c)) return refuse_next(r, TEXT("expected value"));
            TRY(skip_integer(r));
            break;
        }
        bool accept_comma = false;
        if (!frame) {
            if (!enclosing) return true;
            frame = enclosing;
            enclosing = 0;
            accept_comma = true;
        }
        for (;;) {
            int d = skip_space(r);
            if (d < 0)
                return refuse_next(r, frame == '[' ? TEXT("EOF while parsing a list")
                                                   : TEXT("EOF while parsing an object"));
            if (d == ',' && accept_comma) {
                r->at++;
                break;
            }
            bool closes = (d == ']' && frame == '[') || (d == '}' && frame == '{');
            if (!closes) {
                if (accept_comma)
                    return refuse_next(r, frame == '[' ? TEXT("expected `,` or `]`")
                                                       : TEXT("expected `,` or `}`"));
                break;
            }
            r->at++;
            if (!open.length) return true;
            frame = open.at[--open.length];
            accept_comma = true;
        }
        if (frame == '{') {
            int k = skip_space(r);
            if (k < 0) return refuse_next(r, TEXT("EOF while parsing an object"));
            if (k != '"') return refuse_next(r, TEXT("key must be a string"));
            r->at++;
            TRY(skip_string(r));
            k = skip_space(r);
            if (k < 0) return refuse_next(r, TEXT("EOF while parsing an object"));
            if (k != ':') return refuse_next(r, TEXT("expected `:`"));
            r->at++;
        }
        enclosing = frame;
    }
}

// ---- Numbers and the top-level type errors -------------------------------------------------------

// The shortest digits, as the JSON writer prints them.
static void put_float_text(struct builder *b, double n) {
    if (is_negative(n)) put_byte(b, '-');
    if (n == 0) {
        put(b, TEXT("0.0"));
        return;
    }
    int point;
    struct builder digits = {};
    put_unsigned(&digits, shortest_digits(fabs(n), true, &point));
    struct slice text = built(&digits);
    int length = (int)text.length, exponent = point - 1;
    if (exponent < -5 || exponent > 15) {
        put(b, slice_to(text, 1));
        if (length > 1) {
            put_byte(b, '.');
            put(b, slice_from(text, 1));
        }
        put(b, exponent < 0 ? TEXT("e-") : TEXT("e+"));
        put_unsigned(b, (uint64_t)abs(exponent));
    } else if (point <= 0) {
        put(b, TEXT("0."));
        put_bytes(b, '0', (uint32_t)-point);
        put(b, text);
    } else if (point >= length) {
        put(b, text);
        put_bytes(b, '0', (uint32_t)(point - length));
        put(b, TEXT(".0"));
    } else {
        put(b, slice_to(text, (uint32_t)point));
        put_byte(b, '.');
        put(b, slice_from(text, (uint32_t)point));
    }
}

static double power_of_ten(int exponent) {
    struct builder b = {};
    put(&b, TEXT("1e"));
    put_integer(&b, exponent);
    double n = 0;
    read_number(built(&b), &n);
    return n;
}

static bool number_of(struct member_reader *r, bool positive, uint64_t digits, int64_t exponent,
                      struct json *out) {
    double n = (double)digits;
    for (; exponent < -308 && n != 0; exponent += 308)
        n /= 1e308;
    if (n != 0) {
        if (exponent > 308) return refuse(r, TEXT("number out of range"));
        n = exponent >= 0 ? n * power_of_ten((int)exponent) : n / power_of_ten((int)-exponent);
        if (isinf(n)) return refuse(r, TEXT("number out of range"));
    }
    *out = (struct json){.kind = JSON_DOUBLE, .number = positive ? n : -n};
    return true;
}

static bool read_exponent_value(struct member_reader *r, bool positive, uint64_t digits, int64_t start,
                                struct json *out) {
    r->at++;
    bool up = peek(r) != '-';
    if (peek(r) == '+' || peek(r) == '-') r->at++;
    int c = peek(r);
    if (c < 0) return refuse(r, TEXT("EOF while parsing a value"));
    r->at++;
    if (!is_digit_code(c)) return refuse(r, TEXT("invalid number"));
    int64_t exponent = c - '0';
    for (; (c = peek(r)) >= '0' && c <= '9'; r->at++) {
        exponent = exponent * 10 + (c - '0');
        if (exponent > INT32_MAX) {
            r->at++;
            if (digits && up) return refuse(r, TEXT("number out of range"));
            while (is_digit_code(peek(r)))
                r->at++;
            *out = (struct json){.kind = JSON_DOUBLE, .number = positive ? 0.0 : -0.0};
            return true;
        }
    }
    return number_of(r, positive, digits, up ? start + exponent : start - exponent, out);
}

static bool fits(uint64_t digits, int c) {
    return digits <= (UINT64_MAX - (uint64_t)(c - '0')) / 10;
}

static bool read_fraction_value(struct member_reader *r, bool positive, uint64_t digits, int64_t before,
                                struct json *out) {
    r->at++;
    int64_t after = 0;
    int c;
    for (; (c = peek(r)) >= '0' && c <= '9'; r->at++) {
        if (!fits(digits, c)) {
            while (is_digit_code(peek(r)))
                r->at++;
            c = peek(r);
            break;
        }
        digits = digits * 10 + (uint64_t)(c - '0');
        after--;
    }
    if (!after && !(r->at && is_digit_code(r->text.at[r->at - 1])))
        return refuse_next(r, c < 0 ? TEXT("EOF while parsing a value") : TEXT("invalid number"));
    if (c == 'e' || c == 'E') return read_exponent_value(r, positive, digits, before + after, out);
    return number_of(r, positive, digits, before + after, out);
}

// After the sign: a number as `serde_json::Value` reads it.
static bool read_number_value(struct member_reader *r, bool positive, struct json *out) {
    int c = peek(r);
    if (c < 0) return refuse(r, TEXT("EOF while parsing a value"));
    r->at++;
    if (!is_digit_code(c)) return refuse(r, TEXT("invalid number"));
    uint64_t digits = (uint64_t)(c - '0');
    int64_t dropped = 0;
    if (c == '0' && is_digit_code(peek(r))) return refuse_next(r, TEXT("invalid number"));
    for (; (c = peek(r)) >= '0' && c <= '9'; r->at++) {
        if (dropped || !fits(digits, c))
            dropped++;
        else
            digits = digits * 10 + (uint64_t)(c - '0');
    }
    if (c == '.') return read_fraction_value(r, positive, digits, dropped, out);
    if (c == 'e' || c == 'E') return read_exponent_value(r, positive, digits, dropped, out);
    if (dropped) return number_of(r, positive, digits, dropped, out);
    if (positive)
        *out = json_u64(digits);
    else if (digits && digits <= (uint64_t)INT64_MAX + 1)
        *out = (struct json){.kind = JSON_SIGNED, .negative = (int64_t)(0 - digits)};
    else
        *out = (struct json){.kind = JSON_DOUBLE, .number = -(double)digits};
    return true;
}

// serde's `peek_invalid_type` for a top-level value that is not an object: the type is named.
static bool not_a_map(struct member_reader *r, int c) {
    struct builder b = {};
    put(&b, TEXT("invalid type: "));
    if (c == 'n' || c == 't' || c == 'f') {
        r->at++;
        if (!read_word(r, c == 'n' ? "ull" : c == 't' ? "rue" : "alse")) return false;
        put(&b, c == 'n' ? TEXT("null") : c == 't' ? TEXT("boolean `true`") : TEXT("boolean `false`"));
    } else if (c == '-' || is_digit_code(c)) {
        struct json n = {};
        if (c == '-') r->at++;
        if (!read_number_value(r, c != '-', &n)) return false;
        if (n.kind == JSON_UNSIGNED) {
            put(&b, TEXT("integer `"));
            put_unsigned(&b, n.whole);
        } else if (n.kind == JSON_SIGNED) {
            put(&b, TEXT("integer `"));
            put_integer(&b, n.negative);
        } else {
            put(&b, TEXT("floating point `"));
            put_float_text(&b, n.number);
        }
        put_byte(&b, '`');
    } else if (c == '"') {
        r->at++;
        struct slice s = {};
        if (!read_key(r, &s)) return false;
        put(&b, TEXT("string "));
        put_text_debug(&b, s);
    } else if (c == '[') {
        put(&b, TEXT("sequence"));
    } else {
        return refuse_next(r, TEXT("expected value"));
    }
    put(&b, TEXT(", expected a map"));
    return refuse_at(r, built(&b), r->at);
}

// As in json.c: a stable sort by key, and the last of repeated keys wins. A map insert per member
// would be quadratic on a long object.
static void settle_members(struct slice_slice_map *members) {
    SORT(members, slice_order);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < members->count; i++)
        if (i + 1 == members->count || slice_order(&members->at[i].key, &members->at[i + 1].key) != 0)
            members->at[kept++] = members->at[i];
    members->count = kept;
}

bool json_members(struct slice text, struct slice_slice_map *out, struct slice *error) {
    struct member_reader r = {text, 0, error};
    *out = (struct slice_slice_map){};
    struct slice_slice_map members = {};
    int c = skip_space(&r);
    if (c < 0) return refuse_next(&r, TEXT("EOF while parsing a value"));
    if (c != '{') return not_a_map(&r, c);
    r.at++;
    for (bool first = true;; first = false) {
        int d = skip_space(&r);
        if (d < 0) return refuse_next(&r, TEXT("EOF while parsing an object"));
        if (d == '}') break;
        if (!first) {
            if (d != ',') return refuse_next(&r, TEXT("expected `,` or `}`"));
            r.at++;
            d = skip_space(&r);
            if (d == '}') return refuse_next(&r, TEXT("trailing comma"));
            if (d < 0) return refuse_next(&r, TEXT("EOF while parsing a value"));
        }
        if (d != '"') return refuse_next(&r, TEXT("key must be a string"));
        r.at++;
        struct slice key = {};
        TRY(read_key(&r, &key));
        d = skip_space(&r);
        if (d < 0) return refuse_next(&r, TEXT("EOF while parsing an object"));
        if (d != ':') return refuse_next(&r, TEXT("expected `:`"));
        r.at++;
        skip_space(&r);
        uint32_t start = r.at;
        TRY(skip_value(&r));
        PUSH(&members, ((struct slice_slice_map_entry){key, slice_range(text, start, r.at)}));
    }
    r.at++;
    if (skip_space(&r) >= 0) return refuse_next(&r, TEXT("trailing characters"));
    settle_members(&members);
    *out = members;
    return true;
}
