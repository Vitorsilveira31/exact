// JSON values: reading, writing, copies and order. Reading refuses what
// RFC 8259 refuses and says where, and a value nests at most 127 deep.
#include "json-reader.h"
#include "../../engine/number.h"
#include <stdlib.h>

struct json json_texts(struct slice_list x) {
    struct json_list list = {};
    EACH (text, x)
        PUSH(&list, json_text(*text));
    return json_array(list);
}

struct json json_object_of(const struct slice_json_map_entry *at, size_t count) {
    struct json object = json_object();
    for (size_t i = 0; i < count; i++)
        slice_json_map_put(&object.object, at[i].key, at[i].value);
    return object;
}

struct json json_array_of(const struct json *at, size_t count) {
    return json_array((struct json_list){copied(at, count * sizeof *at), (uint32_t)count, (uint32_t)count});
}

// ---- Members -----------------------------------------------------------------

void json_set(struct json *object, struct slice key, struct json value) {
    if (object->kind == JSON_NULL) *object = json_object();
    if (object->kind != JSON_OBJECT)
        panic(format("cannot access key {:?} in a JSON value that is not an object", key));
    slice_json_map_put(&object->object, key, value);
}

struct json *json_get(const struct json *x, struct slice key) {
    return x->kind == JSON_OBJECT ? slice_json_map_get(x->object, key) : nullptr;
}

struct json *json_at(const struct json *x, size_t index) {
    return x->kind == JSON_ARRAY && index < x->array.count ? &x->array.at[index] : nullptr;
}

struct json json_member(const struct json *x, struct slice key) {
    const struct json *found = json_get(x, key);
    return found ? *found : json_null();
}

bool json_is_text(const struct json *x, struct slice *out) {
    if (x->kind != JSON_STRING) return false;
    *out = x->string;
    return true;
}

bool json_is_bool(const struct json *x, bool *out) {
    if (x->kind != JSON_BOOL) return false;
    *out = x->boolean;
    return true;
}

bool json_is_f64(const struct json *x, double *out) {
    switch (x->kind) {
    case JSON_UNSIGNED: *out = (double)x->whole; return true;
    case JSON_SIGNED: *out = (double)x->negative; return true;
    case JSON_DOUBLE: *out = x->number; return true;
    default: return false;
    }
}

bool json_is_u64(const struct json *x, uint64_t *out) {
    if (x->kind != JSON_UNSIGNED) return false;
    *out = x->whole;
    return true;
}

bool json_is_i64(const struct json *x, int64_t *out) {
    if (x->kind == JSON_SIGNED)
        *out = x->negative;
    else if (x->kind == JSON_UNSIGNED && x->whole <= INT64_MAX)
        *out = (int64_t)x->whole;
    else
        return false;
    return true;
}

struct json_list *json_is_array(const struct json *x) {
    return x->kind == JSON_ARRAY ? (struct json_list *)&x->array : nullptr;
}

struct slice_json_map *json_is_object(const struct json *x) {
    return x->kind == JSON_OBJECT ? (struct slice_json_map *)&x->object : nullptr;
}

// ---- Copies and equality -------------------------------------------------------

struct json_list json_list_clone(struct json_list x) {
    struct json_list copy = COPY(x);
    EACH (item, copy)
        *item = json_clone(*item);
    return copy;
}

struct slice_json_map slice_json_map_clone(struct slice_json_map x) {
    struct slice_json_map copy = COPY(x);
    EACH (member, copy)
        member->value = json_clone(member->value);
    return copy;
}

struct json json_clone(struct json x) {
    if (x.kind == JSON_ARRAY) x.array = json_list_clone(x.array);
    if (x.kind == JSON_OBJECT) x.object = slice_json_map_clone(x.object);
    return x;
}

bool json_list_equal(struct json_list a, struct json_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!json_equal(a.at[i], b.at[i])) return false;
    return true;
}

bool slice_json_map_equal(struct slice_json_map a, struct slice_json_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!slice_equal(a.at[i].key, b.at[i].key) || !json_equal(a.at[i].value, b.at[i].value)) return false;
    return true;
}

bool json_equal(struct json a, struct json b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case JSON_NULL: return true;
    case JSON_BOOL: return a.boolean == b.boolean;
    case JSON_UNSIGNED: return a.whole == b.whole;
    case JSON_SIGNED: return a.negative == b.negative;
    case JSON_DOUBLE: return a.number == b.number;
    case JSON_STRING: return slice_equal(a.string, b.string);
    case JSON_ARRAY: return json_list_equal(a.array, b.array);
    case JSON_OBJECT: return slice_json_map_equal(a.object, b.object);
    }
    return false;
}

static int compare_f64(double a, double b) {
    return (a > b) - (a < b);
}

int json_list_compare(struct json_list a, struct json_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = json_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}

int slice_json_map_compare(struct slice_json_map a, struct slice_json_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = json_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}

int json_compare(struct json a, struct json b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case JSON_NULL: return 0;
    case JSON_BOOL: return a.boolean - b.boolean;
    case JSON_UNSIGNED: return (a.whole > b.whole) - (a.whole < b.whole);
    case JSON_SIGNED: return (a.negative > b.negative) - (a.negative < b.negative);
    case JSON_DOUBLE: return compare_f64(a.number, b.number);
    case JSON_STRING: return slice_compare(a.string, b.string);
    case JSON_ARRAY: return json_list_compare(a.array, b.array);
    case JSON_OBJECT: return slice_json_map_compare(a.object, b.object);
    }
    return 0;
}

// ---- Writing --------------------------------------------------------------------

// The shortest digits, with an exponent outside 0.00001 to 9999999999999999; for a float, 0.000001 to 9999999999999.
void json_put_number(struct builder *b, double n, bool wide) {
    if (is_negative(n)) put_byte(b, '-');
    if (n == 0) {
        put(b, TEXT("0.0"));
        return;
    }
    int point;
    struct builder digits = {};
    put_unsigned(&digits, wide ? shortest_digits(fabs(n), true, &point) : shortest_digits_single((float)fabs(n), true, &point));
    struct slice text = built(&digits);
    int length = (int)text.length, exponent = point - 1;
    if (exponent < (wide ? -5 : -6) || exponent > (wide ? 15 : 12)) {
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

void json_put_string(struct builder *b, struct slice text) {
    put_byte(b, '"');
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        unsigned char c = (unsigned char)text.at[i];
        if (c >= ' ' && c != '"' && c != '\\') continue;
        put(b, slice_range(text, start, i));
        start = i + 1;
        static const char SHORT[] = {
            ['\b'] = 'b', ['\t'] = 't', ['\n'] = 'n', ['\f'] = 'f', ['\r'] = 'r', ['"'] = '"', ['\\'] = '\\'};
        put_byte(b, '\\');
        if (SHORT[c])
            put_byte(b, SHORT[c]);
        else
            put_format(b, "u{:04x}", c);
    }
    put(b, slice_from(text, start));
    put_byte(b, '"');
}

// A line end and two spaces for each level when `pretty`.
static void put_break(struct builder *b, bool pretty, uint32_t depth) {
    if (!pretty) return;
    put_byte(b, '\n');
    put_bytes(b, ' ', 2 * depth);
}

static void put_value(struct builder *b, struct json x, bool pretty, uint32_t depth) {
    switch (x.kind) {
    case JSON_NULL: put(b, TEXT("null")); return;
    case JSON_BOOL: put(b, x.boolean ? TEXT("true") : TEXT("false")); return;
    case JSON_UNSIGNED: put_unsigned(b, x.whole); return;
    case JSON_SIGNED: put_integer(b, x.negative); return;
    case JSON_DOUBLE: json_put_number(b, x.number, true); return;
    case JSON_STRING: json_put_string(b, x.string); return;
    case JSON_ARRAY:
        put_byte(b, '[');
        EACH (item, x.array) {
            if (item != x.array.at) put_byte(b, ',');
            put_break(b, pretty, depth + 1);
            put_value(b, *item, pretty, depth + 1);
        }
        if (x.array.count) put_break(b, pretty, depth);
        put_byte(b, ']');
        return;
    case JSON_OBJECT:
        put_byte(b, '{');
        EACH (member, x.object) {
            if (member != x.object.at) put_byte(b, ',');
            put_break(b, pretty, depth + 1);
            json_put_string(b, member->key);
            put(b, pretty ? TEXT(": ") : TEXT(":"));
            put_value(b, member->value, pretty, depth + 1);
        }
        if (x.object.count) put_break(b, pretty, depth);
        put_byte(b, '}');
        return;
    }
}

void json_put(struct builder *b, struct json x) {
    put_value(b, x, false, 0);
}

void json_put_pretty(struct builder *b, struct json x) {
    put_value(b, x, true, 0);
}

struct slice json_print(struct json x) {
    struct builder b = {};
    json_put(&b, x);
    return built(&b);
}

struct slice json_print_pretty(struct json x) {
    struct builder b = {};
    json_put_pretty(&b, x);
    return built(&b);
}

// ---- Reading ----------------------------------------------------------------------

// `back` columns before `at`, on the same line.
static bool refuse_back(struct json_reader *r, struct slice what, uint32_t at, uint32_t back) {
    uint32_t line = 1, start = 0;
    for (uint32_t i = 0; i < at; i++)
        if (r->text.at[i] == '\n') {
            line++;
            start = i + 1;
        }
    uint32_t column = at - start;
    *r->error = format("{} at line {} column {}", what, line, column - min_u32(column, back));
    return false;
}
bool json_refuse_at(struct json_reader *r, struct slice what, uint32_t at) {
    return refuse_back(r, what, at, 0);
}
static bool json_refuse_before(struct json_reader *r, const char *what, uint32_t back) {
    return refuse_back(r, slice_of(what), r->at, back);
}

bool json_refuse(struct json_reader *r, const char *what) {
    return json_refuse_at(r, slice_of(what), r->at);
}
bool json_refuse_next(struct json_reader *r, const char *what) {
    return json_refuse_at(r, slice_of(what), min_u32(r->text.length, r->at + 1));
}

bool json_read_word(struct json_reader *r, const char *rest) {
    for (; *rest; rest++) {
        int c = json_peek(r);
        if (c < 0) return json_refuse(r, "EOF while parsing a value");
        r->at++;
        if (c != *rest) return json_refuse(r, "expected ident");
    }
    return true;
}

// The powers are exact up to 10^22 and rounded above, which this reader's
// rounding of long numbers follows.
static double power_of_ten(int exponent) {
    struct builder b = {};
    put(&b, TEXT("1e"));
    put_integer(&b, exponent);
    double n = 0;
    read_number(built(&b), &n);
    return n;
}

static bool number_of(struct json_reader *r, bool positive, uint64_t digits, int64_t exponent, struct json *out) {
    double n = (double)digits;
    for (; exponent < -308 && n != 0; exponent += 308)
        n /= 1e308;
    if (n != 0) {
        if (exponent > 308) return json_refuse(r, "number out of range");
        n = exponent >= 0 ? n * power_of_ten((int)exponent) : n / power_of_ten((int)-exponent);
        if (isinf(n)) return json_refuse(r, "number out of range");
    }
    *out = (struct json){.kind = JSON_DOUBLE, .number = positive ? n : -n};
    return true;
}

static bool read_exponent(struct json_reader *r, bool positive, uint64_t digits, int64_t start, struct json *out) {
    r->at++;
    bool up = json_peek(r) != '-';
    if (json_peek(r) == '+' || json_peek(r) == '-') r->at++;
    int c = json_peek(r);
    if (c < 0) return json_refuse(r, "EOF while parsing a value");
    r->at++;
    if (!is_digit((char)c)) return json_refuse(r, "invalid number");
    int64_t exponent = c - '0';
    for (; (c = json_peek(r)) >= '0' && c <= '9'; r->at++) {
        exponent = exponent * 10 + (c - '0');
        if (exponent > INT32_MAX) {
            r->at++;
            if (digits && up) return json_refuse(r, "number out of range");
            while ((c = json_peek(r)) >= '0' && c <= '9')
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

static bool read_fraction(struct json_reader *r, bool positive, uint64_t digits, int64_t before,
                          struct json *out) {
    r->at++;
    int64_t after = 0;
    int c;
    for (; (c = json_peek(r)) >= '0' && c <= '9'; r->at++) {
        if (!fits(digits, c)) {
            while ((c = json_peek(r)) >= '0' && c <= '9')
                r->at++;
            break;
        }
        digits = digits * 10 + (uint64_t)(c - '0');
        after--;
    }
    if (!after && !(r->at && is_digit(r->text.at[r->at - 1])))
        return json_refuse_next(r, c < 0 ? "EOF while parsing a value" : "invalid number");
    if (c == 'e' || c == 'E') return read_exponent(r, positive, digits, before + after, out);
    return number_of(r, positive, digits, before + after, out);
}

static bool read_json_number(struct json_reader *r, bool positive, struct json *out) {
    int c = json_peek(r);
    if (c < 0) return json_refuse(r, "EOF while parsing a value");
    r->at++;
    if (!is_digit((char)c)) return json_refuse(r, "invalid number");
    uint64_t digits = (uint64_t)(c - '0');
    int64_t dropped = 0;
    if (c == '0' && (c = json_peek(r)) >= '0' && c <= '9') return json_refuse_next(r, "invalid number");
    for (; (c = json_peek(r)) >= '0' && c <= '9'; r->at++) {
        if (dropped || !fits(digits, c))
            dropped++;
        else
            digits = digits * 10 + (uint64_t)(c - '0');
    }
    if (c == '.') return read_fraction(r, positive, digits, dropped, out);
    if (c == 'e' || c == 'E') return read_exponent(r, positive, digits, dropped, out);
    if (dropped) return number_of(r, positive, digits, dropped, out);
    if (positive)
        *out = json_u64(digits);
    else if (digits && digits <= (uint64_t)INT64_MAX + 1)
        *out = (struct json){.kind = JSON_SIGNED, .negative = (int64_t)(0 - digits)};
    else
        *out = (struct json){.kind = JSON_DOUBLE, .number = -(double)digits};
    return true;
}

bool json_read_hex(struct json_reader *r, uint32_t *unit) {
    if (r->text.length - r->at < 4) {
        r->at = r->text.length;
        return json_refuse(r, "EOF while parsing a string");
    }
    *unit = 0;
    bool good = true;
    for (int i = 0; i < 4; i++) {
        uint32_t c = (unsigned char)r->text.at[r->at++];
        good &= is_ascii_hex(c);
        *unit = *unit * 16 + (is_ascii_digit(c) ? c - '0' : (c | 32) - 'a' + 10);
    }
    return good || json_refuse(r, "invalid escape");
}

static bool read_unicode(struct json_reader *r, struct builder *b) {
    uint32_t unit, low;
    TRY(json_read_hex(r, &unit));
    if (unit >= 0xDC00 && unit <= 0xDFFF) return json_refuse(r, "lone leading surrogate in hex escape");
    if (unit < 0xD800 || unit > 0xDFFF) {
        put_code_point(b, unit);
        return true;
    }
    for (const char *want = "\\u"; *want; want++) {
        int c = json_peek(r);
        if (c < 0) return json_refuse(r, "EOF while parsing a string");
        r->at++;
        if (c != *want) return json_refuse(r, "unexpected end of hex escape");
    }
    TRY(json_read_hex(r, &low));
    if (low < 0xDC00 || low > 0xDFFF) return json_refuse(r, "lone leading surrogate in hex escape");
    put_code_point(b, 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00));
    return true;
}

bool json_read_string(struct json_reader *r, struct slice *out) {
    struct builder b = {};
    uint32_t start = r->at;
    r->plain = true;
    for (;;) {
        int c = json_peek(r);
        if (c < 0) return json_refuse(r, "EOF while parsing a string");
        r->at++;
        if (c < ' ') return json_refuse(r, "control character (\\u0000-\\u001F) found while parsing a string");
        if (c != '"' && c != '\\') continue;
        struct slice run = slice_range(r->text, start, r->at - 1);
        if (c == '"') {
            put(&b, run);
            *out = b.length ? built(&b) : (struct slice){};
            if (!r->bytes) return true;
            // The place is that of the first malformed byte when the string has no escapes.
            uint32_t rest = out->length - (uint32_t)valid_utf8_length(out->at, out->length);
            return !rest || json_refuse_before(r, "invalid unicode code point", rest);
        }
        put(&b, run);
        r->plain = false;
        c = json_peek(r);
        if (c < 0) return json_refuse(r, "EOF while parsing a string");
        r->at++;
        static const char MEANT[128] = {['"'] = '"',  ['\\'] = '\\', ['/'] = '/',  ['b'] = '\b',
                                        ['f'] = '\f', ['n'] = '\n',  ['r'] = '\r', ['t'] = '\t'};
        if (c == 'u')
            TRY(read_unicode(r, &b));
        else if (c < 128 && MEANT[c])
            put_byte(&b, MEANT[c]);
        else
            return json_refuse(r, "invalid escape");
        start = r->at;
    }
}

static bool read_array(struct json_reader *r, struct json *out) {
    struct json_list items = {};
    for (;;) {
        int c = json_skip(r);
        if (c < 0) return json_refuse_next(r, "EOF while parsing a list");
        if (c == ']') break;
        if (items.count) {
            if (c != ',') return json_refuse_next(r, "expected `,` or `]`");
            r->at++;
            c = json_skip(r);
            if (c == ']') return json_refuse_next(r, "trailing comma");
            if (c < 0) return json_refuse_next(r, "EOF while parsing a value");
        }
        struct json item;
        TRY(json_read_value(r, &item));
        PUSH(&items, item);
    }
    r->at++;
    *out = json_array(items);
    return true;
}

// Members come in document order. Sorting them stably puts the repeated keys of a run in document
// order, and the last of them wins. A map insert per member would be quadratic on a long object.
static void settle_members(struct slice_json_map *members) {
    SORT(members, slice_order);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < members->count; i++)
        if (i + 1 == members->count || slice_order(&members->at[i].key, &members->at[i + 1].key) != 0)
            members->at[kept++] = members->at[i];
    members->count = kept;
}

static bool read_object(struct json_reader *r, struct json *out) {
    struct slice_json_map members = {};
    for (bool first = true;; first = false) {
        int c = json_skip(r);
        if (c < 0) return json_refuse_next(r, "EOF while parsing an object");
        if (c == '}') break;
        if (!first) {
            if (c != ',') return json_refuse_next(r, "expected `,` or `}`");
            r->at++;
            c = json_skip(r);
            if (c == '}') return json_refuse_next(r, "trailing comma");
            if (c < 0) return json_refuse_next(r, "EOF while parsing a value");
        }
        if (c != '"') return json_refuse_next(r, "key must be a string");
        r->at++;
        struct slice key;
        TRY(json_read_string(r, &key));
        c = json_skip(r);
        if (c != ':') return json_refuse_next(r, c < 0 ? "EOF while parsing an object" : "expected `:`");
        r->at++;
        struct json value;
        TRY(json_read_value(r, &value));
        PUSH(&members, ((struct slice_json_map_entry){key, value}));
    }
    r->at++;
    settle_members(&members);
    *out = (struct json){.kind = JSON_OBJECT, .object = members};
    return true;
}

bool json_read_value(struct json_reader *r, struct json *out) {
    int c = json_skip(r);
    if (c < 0) return json_refuse_next(r, "EOF while parsing a value");
    if (is_digit((char)c)) return read_json_number(r, true, out);
    if (c == '[' || c == '{') {
        if (!--r->depth) return json_refuse_next(r, "recursion limit exceeded");
        r->at++;
        TRY(c == '[' ? read_array(r, out) : read_object(r, out));
        r->depth++;
        return true;
    }
    if (!slice_contains(TEXT("ntf-\""), slice_range(r->text, r->at, r->at + 1)))
        return json_refuse_next(r, "expected value");
    r->at++;
    switch (c) {
    case 'n': *out = json_null(); return json_read_word(r, "ull");
    case 't': *out = json_bool(true); return json_read_word(r, "rue");
    case 'f': *out = json_bool(false); return json_read_word(r, "alse");
    case '-': return read_json_number(r, false, out);
    default: *out = json_text((struct slice){}); return json_read_string(r, &out->string);
    }
}

bool json_parse(struct slice text, struct json *out, struct slice *error) {
    struct json_reader r = {.text = text, .depth = JSON_DEPTH, .error = error};
    TRY(json_read_value(&r, out));
    return json_skip(&r) < 0 || json_refuse_next(&r, "trailing characters");
}
