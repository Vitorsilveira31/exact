// Moves past JSON whose value is not wanted, with the refusals of serde_json's `ignore_value`. They differ from
// those of the reader of values at the end of the text.
#include "json-reader.h"

static bool digit_next(const struct json_reader *r) {
    int c = json_peek(r);
    return c >= '0' && c <= '9';
}

static void skip_digits(struct json_reader *r) {
    while (digit_next(r))
        r->at++;
}

// After the opening quote.
static bool skip_string(struct json_reader *r) {
    for (;;) {
        int c = json_peek(r);
        if (c < 0) return json_refuse(r, "EOF while parsing a string");
        if (c < ' ') return json_refuse(r, "control character (\\u0000-\\u001F) found while parsing a string");
        r->at++;
        if (c == '"') return true;
        if (c != '\\') continue;
        c = json_peek(r);
        if (c < 0) return json_refuse(r, "EOF while parsing a string");
        r->at++;
        if (c == 'u')
            TRY(json_read_hex(r, &(uint32_t){0}));
        else if (!slice_contains(TEXT("\"\\/bfnrt"), (struct slice){&(char){(char)c}, 1}))
            return json_refuse(r, "invalid escape");
    }
}

static bool skip_exponent(struct json_reader *r) {
    int c = json_peek(r);
    if (c != 'e' && c != 'E') return true;
    r->at++;
    c = json_peek(r);
    if (c == '+' || c == '-') r->at++;
    bool good = digit_next(r);
    if (json_peek(r) >= 0) r->at++;
    if (!good) return json_refuse(r, "invalid number");
    skip_digits(r);
    return true;
}

// After the sign.
static bool skip_number(struct json_reader *r) {
    int c = json_peek(r);
    if (c >= 0) r->at++;
    if (c < '0' || c > '9') return json_refuse(r, "invalid number");
    if (c == '0' && digit_next(r)) return json_refuse_next(r, "invalid number");
    skip_digits(r);
    if (json_peek(r) == '.') {
        r->at++;
        if (!digit_next(r)) return json_refuse_next(r, "invalid number");
        skip_digits(r);
    }
    return skip_exponent(r);
}

static bool skip_name(struct json_reader *r) {
    int c = json_skip(r);
    if (c != '"') return json_refuse_next(r, c < 0 ? "EOF while parsing an object" : "key must be a string");
    r->at++;
    TRY(skip_string(r));
    c = json_skip(r);
    if (c != ':') return json_refuse_next(r, c < 0 ? "EOF while parsing an object" : "expected `:`");
    r->at++;
    return true;
}

// A null, a boolean, a number or a text, of which `c` comes next.
static bool skip_scalar(struct json_reader *r, int c) {
    if (c >= '0' && c <= '9') return skip_number(r);
    r->at++;
    switch (c) {
    case 'n': return json_read_word(r, "ull");
    case 't': return json_read_word(r, "rue");
    case 'f': return json_read_word(r, "alse");
    case '-': return skip_number(r);
    case '"': return skip_string(r);
    default: r->at--; return json_refuse_next(r, "expected value");
    }
}

bool json_skip_value(struct json_reader *r) {
    struct builder open = {}; // the brackets that are to be closed
    for (;;) {
        int c = json_skip(r);
        if (c < 0) return json_refuse_next(r, "EOF while parsing a value");
        bool first = c == '[' || c == '{';
        if (first) {
            r->at++;
            put_byte(&open, (char)c);
        } else {
            TRY(skip_scalar(r, c));
        }
        // Closes what ends here, until another item or member begins.
        for (;; first = false) {
            if (!open.length) return true;
            bool list = open.at[open.length - 1] == '[';
            c = json_skip(r);
            if (c < 0) return json_refuse_next(r, list ? "EOF while parsing a list" : "EOF while parsing an object");
            if (c == (list ? ']' : '}')) {
                r->at++;
                open.length--;
                continue;
            }
            if (first) break;
            if (c != ',') return json_refuse_next(r, list ? "expected `,` or `]`" : "expected `,` or `}`");
            r->at++;
            break;
        }
        if (open.at[open.length - 1] == '{') TRY(skip_name(r));
    }
}
