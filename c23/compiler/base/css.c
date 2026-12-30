#include "css.h"
#include <stdio.h>

// ---- tokens ----------------------------------------------------------------------------------

struct reader {
    struct slice text;
    size_t at;
};

static bool at_end(const struct reader *r) {
    return r->at >= r->text.length;
}
// The byte `offset` further on, or -1 past the end.
static int byte_at(const struct reader *r, size_t offset) {
    return r->at + offset < r->text.length ? (uint8_t)r->text.at[r->at + offset] : -1;
}
static struct slice bytes(const char *at, size_t size) {
    return (struct slice){at, (uint32_t)size};
}
static struct slice from(const struct reader *r, size_t start) {
    return bytes(r->text.at + start, r->at - start);
}
static bool newline(int byte) {
    return byte == '\n' || byte == '\r' || byte == '\f';
}
static bool digit(int byte) {
    return byte >= '0' && byte <= '9';
}
static bool letter(int byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}
static bool starts(const struct reader *r, const char *word) {
    return slice_starts(bytes(r->text.at + r->at, r->text.length - r->at), slice_of(word));
}

static bool name_starts(const struct reader *r) {
    int byte = byte_at(r, 0);
    if (byte == '-') {
        int next = byte_at(r, 1);
        return letter(next) || next == '-' || next == '_' || next == '\\' || next == 0 || next >= 0x80;
    }
    return letter(byte) || byte == '_' || byte == 0 || byte >= 0x80
           || (byte == '\\' && !newline(byte_at(r, 1)));
}

static void skip_comment(struct reader *r) {
    for (r->at += 2; !at_end(r); ++r->at)
        if (byte_at(r, 0) == '*' && byte_at(r, 1) == '/') {
            r->at += 2;
            return;
        }
}
static struct slice comment(struct reader *r) {
    size_t start = r->at + 2;
    skip_comment(r);
    struct slice whole = from(r, start);
    if (slice_ends(whole, TEXT("*/"))) whole.length -= 2;
    return whole;
}

// After the backslash, which no newline follows.
static void put_escape(struct reader *r, struct builder *b) {
    uint32_t code = 0;
    int digits = 0;
    for (; digits < 6 && !at_end(r) && hex_digit((uint32_t)byte_at(r, 0)) >= 0; ++digits)
        code = code * 16 + (uint32_t)hex_digit((uint8_t)r->text.at[r->at++]);
    if (digits) {
        int byte = byte_at(r, 0);
        if (byte == ' ' || byte == '\t' || newline(byte))
            r->at += byte == '\r' && byte_at(r, 1) == '\n' ? 2 : 1;
        if (!code || code > 0x10ffff || (code >= 0xd800 && code < 0xe000)) code = 0xfffd;
    } else if (at_end(r)) {
        code = 0xfffd;
    } else {
        uint32_t offset = (uint32_t)r->at;
        code = next_code_point(r->text, &offset);
        r->at = offset;
        if (!code) code = 0xfffd;
    }
    put_code_point(b, code);
}

static struct slice name(struct reader *r) {
    size_t start = r->at;
    struct builder b = {};
    bool copied = false;
    for (;;) {
        int byte = byte_at(r, 0);
        if (letter(byte) || digit(byte) || byte == '_' || byte == '-' || byte >= 0x80) {
            if (copied) put_byte(&b, (char)byte);
            ++r->at;
            continue;
        }
        // The first escape is read even before a newline, where the name then ends.
        if (byte != '\\' && byte != 0) return copied ? built(&b) : from(r, start);
        if (!copied) put(&b, from(r, start));
        copied = true;
        if (byte == '\\' && newline(byte_at(r, 1))) return built(&b);
        ++r->at;
        if (byte)
            put_escape(r, &b);
        else
            put_code_point(&b, 0xfffd);
    }
}

static struct css_token quoted(struct reader *r) {
    int quote = byte_at(r, 0);
    size_t start = ++r->at;
    struct builder b = {};
    bool copied = false;
    enum css_token_kind kind = CSS_QUOTED_STRING;
    for (; !at_end(r);) {
        int byte = byte_at(r, 0);
        if (byte == quote) {
            struct slice text = copied ? built(&b) : from(r, start);
            ++r->at;
            return (struct css_token){.kind = kind, .text = text};
        }
        if (newline(byte)) {
            kind = CSS_BAD_STRING;
            break;
        }
        if (byte != '\\' && byte != 0) {
            if (copied) put_byte(&b, (char)byte);
            ++r->at;
            continue;
        }
        if (!copied) put(&b, from(r, start));
        copied = true;
        ++r->at;
        if (!byte)
            put_code_point(&b, 0xfffd);
        else if (newline(byte_at(r, 0)))
            r->at += starts(r, "\r\n") ? 2 : 1;
        else if (!at_end(r))
            put_escape(r, &b);
    }
    return (struct css_token){.kind = kind, .text = copied ? built(&b) : from(r, start)};
}

static struct css_token bad_url(struct reader *r, size_t start) {
    while (!at_end(r)) {
        int byte = byte_at(r, 0);
        if (byte == ')') {
            struct slice text = from(r, start);
            ++r->at;
            return (struct css_token){.kind = CSS_BAD_URL, .text = text};
        }
        ++r->at;
        if (byte == '\\' && (byte_at(r, 0) == ')' || byte_at(r, 0) == '\\')) ++r->at;
    }
    return (struct css_token){.kind = CSS_BAD_URL, .text = from(r, start)};
}

// After `url(`. False when a quoted string follows, which makes it a function.
static bool unquoted_url(struct reader *r, struct css_token *out) {
    size_t ahead = 0;
    while (byte_at(r, ahead) == ' ' || byte_at(r, ahead) == '\t' || newline(byte_at(r, ahead)))
        ++ahead;
    int first = byte_at(r, ahead);
    if (first == '"' || first == '\'') return false;
    r->at += ahead;
    *out = (struct css_token){.kind = CSS_UNQUOTED_URL, .text = {"", 0}};
    if (first < 0) return true;
    if (first == ')') {
        ++r->at;
        return true;
    }
    size_t start = r->at;
    struct builder b = {};
    bool copied = false;
    for (;;) {
        int byte = byte_at(r, 0);
        if (byte == ' ' || byte == '\t' || newline(byte)) {
            out->text = copied ? built(&b) : from(r, start);
            while (byte_at(r, 0) == ' ' || byte_at(r, 0) == '\t' || newline(byte_at(r, 0)))
                ++r->at;
            if (at_end(r)) return true;
            if (r->text.at[r->at++] != ')') *out = bad_url(r, start);
            return true;
        }
        if (byte == ')' || byte < 0) {
            out->text = copied ? built(&b) : from(r, start);
            if (byte == ')') ++r->at;
            return true;
        }
        bool control = (byte > 0 && byte < 0x20) || byte == 0x7f;
        if (control || byte == '"' || byte == '\'' || byte == '(') {
            ++r->at;
            *out = bad_url(r, start);
            return true;
        }
        if (byte != '\\' && byte != 0) {
            if (copied) put_byte(&b, (char)byte);
            ++r->at;
            continue;
        }
        if (!copied) put(&b, from(r, start));
        copied = true;
        ++r->at;
        if (!byte) {
            put_code_point(&b, 0xfffd);
        } else if (newline(byte_at(r, 0))) {
            *out = bad_url(r, start);
            return true;
        } else {
            put_escape(r, &b);
        }
    }
}

static struct css_token numeric(struct reader *r) {
    struct css_token t = {.kind = CSS_NUMBER};
    double sign = byte_at(r, 0) == '-' ? -1 : 1, whole = 0, fraction = 0;
    t.has_sign = byte_at(r, 0) == '-' || byte_at(r, 0) == '+';
    r->at += t.has_sign;
    for (; digit(byte_at(r, 0)); ++r->at)
        whole = whole * 10 + (byte_at(r, 0) - '0');
    t.is_integer = true;
    if (byte_at(r, 0) == '.' && digit(byte_at(r, 1))) {
        t.is_integer = false;
        double factor = 0.1;
        for (++r->at; digit(byte_at(r, 0)); ++r->at) {
            fraction += (byte_at(r, 0) - '0') * factor;
            factor *= 0.1;
        }
    }
    double value = sign * (whole + fraction);
    int mark = byte_at(r, 1);
    if ((byte_at(r, 0) == 'e' || byte_at(r, 0) == 'E')
        && (digit(mark) || ((mark == '+' || mark == '-') && digit(byte_at(r, 2))))) {
        t.is_integer = false;
        ++r->at;
        double direction = mark == '-' ? -1 : 1, exponent = 0;
        r->at += mark == '+' || mark == '-';
        for (; digit(byte_at(r, 0)); ++r->at)
            exponent = exponent * 10 + (byte_at(r, 0) - '0');
        value *= (pow)(10, direction * exponent);
    }
    if (t.is_integer)
        t.int_value = value >= INT32_MAX ? INT32_MAX : value <= INT32_MIN ? INT32_MIN : (int32_t)value;
    if (byte_at(r, 0) == '%') {
        ++r->at;
        t.kind = CSS_PERCENTAGE;
        t.value = (float)(value / 100);
        return t;
    }
    t.value = (float)value;
    if (name_starts(r)) {
        t.kind = CSS_DIMENSION;
        t.text = name(r);
    }
    return t;
}

static struct css_token named(struct reader *r) {
    struct slice text = name(r);
    if (byte_at(r, 0) != '(') return (struct css_token){.kind = CSS_IDENT, .text = text};
    ++r->at;
    struct css_token url;
    if (slice_is_ignore_case(text, "url") && unquoted_url(r, &url)) return url;
    return (struct css_token){.kind = CSS_FUNCTION, .text = text};
}

static struct css_token symbol(struct reader *r, size_t size, enum css_token_kind kind) {
    struct css_token t = {.kind = kind};
    if (kind == CSS_DELIM) t.delim = (uint8_t)r->text.at[r->at];
    r->at += size;
    return t;
}
// One character, or two when `=` follows it.
static struct css_token match(struct reader *r, enum css_token_kind kind) {
    return byte_at(r, 1) == '=' ? symbol(r, 2, kind) : symbol(r, 1, CSS_DELIM);
}

// The next token, or false at the end.
static bool next_token(struct reader *r, struct css_token *out) {
    if (at_end(r)) return false;
    int byte = byte_at(r, 0), next = byte_at(r, 1);
    if (byte == ' ' || byte == '\t' || newline(byte)) {
        size_t start = r->at;
        while (byte_at(r, 0) == ' ' || byte_at(r, 0) == '\t' || newline(byte_at(r, 0)))
            ++r->at;
        *out = (struct css_token){.kind = CSS_WHITE_SPACE, .text = from(r, start)};
        return true;
    }
    if (letter(byte) || byte == '_' || byte == 0 || byte >= 0x80) {
        *out = named(r);
        return true;
    }
    switch (byte) {
    case '"':
    case '\'': *out = quoted(r); break;
    case '#':
        ++r->at;
        if (name_starts(r))
            *out = (struct css_token){.kind = CSS_ID_HASH, .text = name(r)};
        else if (digit(next) || next == '-')
            *out = (struct css_token){.kind = CSS_HASH, .text = name(r)};
        else
            *out = (struct css_token){.kind = CSS_DELIM, .delim = '#'};
        break;
    case '$': *out = match(r, CSS_SUFFIX_MATCH); break;
    case '*': *out = match(r, CSS_SUBSTRING_MATCH); break;
    case '^': *out = match(r, CSS_PREFIX_MATCH); break;
    case '|': *out = match(r, CSS_DASH_MATCH); break;
    case '~': *out = match(r, CSS_INCLUDE_MATCH); break;
    case '(': *out = symbol(r, 1, CSS_PARENTHESIS_BLOCK); break;
    case ')': *out = symbol(r, 1, CSS_CLOSE_PARENTHESIS); break;
    case '[': *out = symbol(r, 1, CSS_SQUARE_BRACKET_BLOCK); break;
    case ']': *out = symbol(r, 1, CSS_CLOSE_SQUARE_BRACKET); break;
    case '{': *out = symbol(r, 1, CSS_CURLY_BRACKET_BLOCK); break;
    case '}': *out = symbol(r, 1, CSS_CLOSE_CURLY_BRACKET); break;
    case ',': *out = symbol(r, 1, CSS_COMMA); break;
    case ':': *out = symbol(r, 1, CSS_COLON); break;
    case ';': *out = symbol(r, 1, CSS_SEMICOLON); break;
    case '+':
    case '-':
        if (digit(next) || (next == '.' && digit(byte_at(r, 2))))
            *out = numeric(r);
        else if (starts(r, "-->"))
            *out = symbol(r, 3, CSS_CDC);
        else if (byte == '-' && name_starts(r))
            *out = named(r);
        else
            *out = symbol(r, 1, CSS_DELIM);
        break;
    case '.': *out = digit(next) ? numeric(r) : symbol(r, 1, CSS_DELIM); break;
    case '/':
        *out = next == '*' ? (struct css_token){.kind = CSS_COMMENT, .text = comment(r)}
                           : symbol(r, 1, CSS_DELIM);
        break;
    case '<': *out = starts(r, "<!--") ? symbol(r, 4, CSS_CDO) : symbol(r, 1, CSS_DELIM); break;
    case '@':
        ++r->at;
        *out = name_starts(r) ? (struct css_token){.kind = CSS_AT_KEYWORD, .text = name(r)}
                              : (struct css_token){.kind = CSS_DELIM, .delim = '@'};
        break;
    case '\\': *out = newline(next) ? symbol(r, 1, CSS_DELIM) : named(r); break;
    default: *out = digit(byte) ? numeric(r) : symbol(r, 1, CSS_DELIM); break;
    }
    return true;
}

// ---- the parser --------------------------------------------------------------------------------

enum : uint8_t { CLOSE_CURLY_BRACKET = 1 << 5, CLOSE_SQUARE_BRACKET = 1 << 6, CLOSE_PARENTHESIS = 1 << 7 };

static uint8_t delimiter(int byte) {
    switch (byte) {
    case ';': return CSS_BEFORE_SEMICOLON;
    case '!': return CSS_BEFORE_BANG;
    case ',': return CSS_BEFORE_COMMA;
    case '{': return CSS_BEFORE_CURLY_BRACKET_BLOCK;
    case '}': return CLOSE_CURLY_BRACKET;
    case ']': return CLOSE_SQUARE_BRACKET;
    case ')': return CLOSE_PARENTHESIS;
    default: return 0;
    }
}
static enum css_block opened(enum css_token_kind kind) {
    switch (kind) {
    case CSS_FUNCTION:
    case CSS_PARENTHESIS_BLOCK: return CSS_PARENTHESIS;
    case CSS_SQUARE_BRACKET_BLOCK: return CSS_SQUARE_BRACKET;
    case CSS_CURLY_BRACKET_BLOCK: return CSS_CURLY_BRACKET;
    default: return CSS_NO_BLOCK;
    }
}
static enum css_block closed(enum css_token_kind kind) {
    switch (kind) {
    case CSS_CLOSE_PARENTHESIS: return CSS_PARENTHESIS;
    case CSS_CLOSE_SQUARE_BRACKET: return CSS_SQUARE_BRACKET;
    case CSS_CLOSE_CURLY_BRACKET: return CSS_CURLY_BRACKET;
    default: return CSS_NO_BLOCK;
    }
}

static struct reader reader_of(const struct css_parser *p) {
    return (struct reader){p->text, *p->position};
}

static void skip_block(struct css_parser *p, enum css_block block) {
    struct reader r = reader_of(p);
    struct u8_list {
        uint8_t *at;
        uint32_t count, room;
    } open = {};
    PUSH(&open, block);
    struct css_token token;
    while (open.count && next_token(&r, &token)) {
        if (closed(token.kind) && closed(token.kind) == open.at[open.count - 1]) --open.count;
        if (opened(token.kind)) PUSH(&open, opened(token.kind));
    }
    *p->position = r.at;
}
static void leave_opened(struct css_parser *p) {
    if (p->at_start_of) skip_block(p, p->at_start_of);
    p->at_start_of = CSS_NO_BLOCK;
}

struct css_parser css_parser_new(struct slice text) {
    return (struct css_parser){.text = text, .position = NEW(size_t)};
}

struct css_error css_unexpected(struct css_token token) {
    return (struct css_error){.kind = CSS_UNEXPECTED_TOKEN, .token = token};
}
struct css_error css_end_of_input(void) {
    return (struct css_error){.kind = CSS_END_OF_INPUT};
}
struct css_error css_custom(const void *value) {
    return (struct css_error){.kind = CSS_CUSTOM, .custom = value};
}

void css_skip_whitespace(struct css_parser *p) {
    leave_opened(p);
    struct reader r = reader_of(p);
    for (;;) {
        int byte = byte_at(&r, 0);
        if (byte == ' ' || byte == '\t' || newline(byte))
            ++r.at;
        else if (byte == '/' && byte_at(&r, 1) == '*')
            skip_comment(&r);
        else
            break;
    }
    *p->position = r.at;
}

bool css_next_including_whitespace_and_comments(struct css_parser *p, struct css_token *out,
                                                struct css_error *error) {
    leave_opened(p);
    struct reader r = reader_of(p);
    if ((p->stop_before & delimiter(byte_at(&r, 0))) || !next_token(&r, out)) {
        *error = css_end_of_input();
        return false;
    }
    *p->position = r.at;
    p->at_start_of = opened(out->kind);
    return true;
}
bool css_next_including_whitespace(struct css_parser *p, struct css_token *out, struct css_error *error) {
    do
        TRY(css_next_including_whitespace_and_comments(p, out, error));
    while (out->kind == CSS_COMMENT);
    return true;
}
bool css_next(struct css_parser *p, struct css_token *out, struct css_error *error) {
    css_skip_whitespace(p);
    return css_next_including_whitespace_and_comments(p, out, error);
}

size_t css_position(const struct css_parser *p) {
    return *p->position;
}
struct slice css_slice(const struct css_parser *p, size_t start, size_t end) {
    return bytes(p->text.at + start, end - start);
}
struct slice css_slice_from(const struct css_parser *p, size_t start) {
    return css_slice(p, start, *p->position);
}

struct css_state css_state(const struct css_parser *p) {
    return (struct css_state){*p->position, p->at_start_of};
}
void css_reset(struct css_parser *p, struct css_state state) {
    *p->position = state.position;
    p->at_start_of = state.at_start_of;
}

bool css_expect_exhausted(struct css_parser *p, struct css_error *error) {
    struct css_state start = css_state(p);
    struct css_token token;
    struct css_error end;
    bool more = css_next(p, &token, &end);
    if (more) *error = css_unexpected(token);
    css_reset(p, start);
    return !more;
}
bool css_is_exhausted(struct css_parser *p) {
    struct css_error ignored;
    return css_expect_exhausted(p, &ignored);
}

struct css_parser css_enter(struct css_parser *p) {
    static const uint8_t stops[] = {[CSS_PARENTHESIS] = CLOSE_PARENTHESIS,
                                    [CSS_SQUARE_BRACKET] = CLOSE_SQUARE_BRACKET,
                                    [CSS_CURLY_BRACKET] = CLOSE_CURLY_BRACKET};
    if (!p->at_start_of) panic(TEXT("a nested parser needs a function or an opening bracket before it"));
    return (struct css_parser){
        .text = p->text, .position = p->position, .stop_before = stops[p->at_start_of]};
}
bool css_leave(struct css_parser *p, struct css_parser *inner, bool ok, struct css_error *error) {
    ok = ok && css_expect_exhausted(inner, error);
    leave_opened(inner);
    leave_opened(p);
    return ok;
}

struct css_parser css_until(struct css_parser *p, uint8_t delimiters) {
    struct css_parser inner = *p;
    inner.stop_before |= delimiters;
    p->at_start_of = CSS_NO_BLOCK;
    return inner;
}
bool css_end_until(struct css_parser *p, struct css_parser *inner, bool ok, struct css_error *error) {
    ok = ok && css_expect_exhausted(inner, error);
    leave_opened(inner);
    struct css_token token;
    for (;;) {
        struct reader r = reader_of(p);
        if ((inner->stop_before & delimiter(byte_at(&r, 0))) || !next_token(&r, &token)) return ok;
        *p->position = r.at;
        if (opened(token.kind)) skip_block(p, opened(token.kind));
    }
}

static bool expect(struct css_parser *p, enum css_token_kind kind, struct css_token *out,
                   struct css_error *error) {
    TRY(css_next(p, out, error));
    if (out->kind == kind) return true;
    *error = css_unexpected(*out);
    return false;
}
static bool expect_named(struct css_parser *p, enum css_token_kind kind, struct slice name,
                         struct css_error *error) {
    struct css_token token;
    TRY(expect(p, kind, &token, error));
    if (slice_equal_ignore_case(token.text, name)) return true;
    *error = css_unexpected(token);
    return false;
}

bool css_expect_ident(struct css_parser *p, struct slice *out, struct css_error *error) {
    struct css_token token;
    TRY(expect(p, CSS_IDENT, &token, error));
    *out = token.text;
    return true;
}
bool css_expect_ident_matching(struct css_parser *p, struct slice name, struct css_error *error) {
    return expect_named(p, CSS_IDENT, name, error);
}
bool css_expect_string(struct css_parser *p, struct slice *out, struct css_error *error) {
    struct css_token token;
    TRY(expect(p, CSS_QUOTED_STRING, &token, error));
    *out = token.text;
    return true;
}
bool css_expect_url(struct css_parser *p, struct slice *out, struct css_error *error) {
    struct css_token token;
    TRY(css_next(p, &token, error));
    if (token.kind == CSS_UNQUOTED_URL) {
        *out = token.text;
        return true;
    }
    if (token.kind == CSS_FUNCTION && slice_is_ignore_case(token.text, "url")) {
        struct css_parser inner = css_enter(p);
        return css_leave(p, &inner, css_expect_string(&inner, out, error), error);
    }
    *error = css_unexpected(token);
    return false;
}
bool css_expect_function_matching(struct css_parser *p, struct slice name, struct css_error *error) {
    return expect_named(p, CSS_FUNCTION, name, error);
}
bool css_expect_number(struct css_parser *p, float *out, struct css_error *error) {
    struct css_token token;
    TRY(expect(p, CSS_NUMBER, &token, error));
    *out = token.value;
    return true;
}
bool css_expect_comma(struct css_parser *p, struct css_error *error) {
    return expect(p, CSS_COMMA, &(struct css_token){}, error);
}
bool css_expect_colon(struct css_parser *p, struct css_error *error) {
    return expect(p, CSS_COLON, &(struct css_token){}, error);
}
bool css_expect_delim(struct css_parser *p, uint32_t character, struct css_error *error) {
    struct css_token token;
    TRY(expect(p, CSS_DELIM, &token, error));
    if (token.delim == character) return true;
    *error = css_unexpected(token);
    return false;
}
bool css_expect_parenthesis_block(struct css_parser *p, struct css_error *error) {
    return expect(p, CSS_PARENTHESIS_BLOCK, &(struct css_token){}, error);
}
bool css_expect_square_bracket_block(struct css_parser *p, struct css_error *error) {
    return expect(p, CSS_SQUARE_BRACKET_BLOCK, &(struct css_token){}, error);
}
bool css_expect_curly_bracket_block(struct css_parser *p, struct css_error *error) {
    return expect(p, CSS_CURLY_BRACKET_BLOCK, &(struct css_token){}, error);
}

// ---- writing -----------------------------------------------------------------------------------

static void put_hex_escape(struct builder *b, uint8_t byte) {
    put_byte(b, '\\');
    if (byte > 15) put_byte(b, "0123456789abcdef"[byte >> 4]);
    put_byte(b, "0123456789abcdef"[byte & 15]);
    put_byte(b, ' ');
}

void css_put_name(struct builder *b, struct slice name) {
    for (uint32_t i = 0; i < name.length; ++i) {
        uint8_t byte = (uint8_t)name.at[i];
        if (letter(byte) || digit(byte) || byte == '_' || byte == '-' || byte >= 0x80)
            put_byte(b, (char)byte);
        else if (!byte)
            put_code_point(b, 0xfffd);
        else if (byte < 0x20 || byte == 0x7f)
            put_hex_escape(b, byte);
        else {
            put_byte(b, '\\');
            put_byte(b, (char)byte);
        }
    }
}
void css_put_identifier(struct builder *b, struct slice name) {
    if (slice_is(name, "-")) {
        put(b, TEXT("\\-"));
        return;
    }
    if (name.length && !slice_starts(name, TEXT("--"))) {
        if (name.at[0] == '-') {
            put_byte(b, '-');
            name = slice_from(name, 1);
        }
        if (digit((uint8_t)name.at[0])) {
            put_hex_escape(b, (uint8_t)name.at[0]);
            name = slice_from(name, 1);
        }
    }
    css_put_name(b, name);
}
static void put_quoted(struct builder *b, struct slice text) {
    for (uint32_t i = 0; i < text.length; ++i) {
        uint8_t byte = (uint8_t)text.at[i];
        if (byte == '"' || byte == '\\') put_byte(b, '\\');
        if (!byte)
            put_code_point(b, 0xfffd);
        else if (byte < 0x20 || byte == 0x7f)
            put_hex_escape(b, byte);
        else
            put_byte(b, (char)byte);
    }
}
void css_put_string(struct builder *b, struct slice text) {
    put_byte(b, '"');
    put_quoted(b, text);
    put_byte(b, '"');
}
static void put_url(struct builder *b, struct slice text) {
    for (uint32_t i = 0; i < text.length; ++i) {
        uint8_t byte = (uint8_t)text.at[i];
        if (byte <= ' ' || byte == 0x7f) {
            put_hex_escape(b, byte);
            continue;
        }
        if (strchr("()\"'\\", byte)) put_byte(b, '\\');
        put_byte(b, (char)byte);
    }
}

// The text of dtoa for a finite, non-zero value: `length` digits, the first `point` of them before the decimal
// point, laid out as dtoa's prettify lays them out. It writes at `out` and returns its length.
static size_t dtoa_text(char *out, bool negative, const char *digits, int length, int point) {
    size_t at = 0;
    if (negative) out[at++] = '-';
    int exponent = point - length;
    if (exponent >= 0 && point <= 21) {
        for (int i = 0; i < length; i++)
            out[at++] = digits[i];
        for (int i = length; i < point; i++)
            out[at++] = '0';
        out[at++] = '.';
        out[at++] = '0';
    } else if (point > 0 && point <= 21) {
        for (int i = 0; i < point; i++)
            out[at++] = digits[i];
        out[at++] = '.';
        for (int i = point; i < length; i++)
            out[at++] = digits[i];
    } else if (point > -6 && point <= 0) {
        out[at++] = '0';
        out[at++] = '.';
        for (int i = point; i < 0; i++)
            out[at++] = '0';
        for (int i = 0; i < length; i++)
            out[at++] = digits[i];
    } else {
        out[at++] = digits[0];
        if (length > 1) {
            out[at++] = '.';
            for (int i = 1; i < length; i++)
                out[at++] = digits[i];
        }
        out[at++] = 'e';
        at += (size_t)snprintf(out + at, 8, "%d", point - 1);
    }
    return at;
}

struct restricted {
    size_t start, end;
    bool decimal_point, scientific;
};

// dtoa-short's rounding of a dtoa text to `precision` significant digits, in `buf` after its first byte, which
// is a placeholder. A carry on the digit after the rounded ones runs through the placeholder too. The text
// keeps its exponent as it is written, and the digits are rounded half up on that one digit only.
static struct restricted restrict_precision(char *buf, size_t length, int precision) {
    buf[0] = '0';
    bool negative = buf[1] == '-';
    if (negative) buf[1] = '0';
    size_t pos_dot = 0, pos_exp = 0, prec_start = 0;
    bool has_dot = false, has_exp = false, has_start = false;
    for (size_t i = 1; i < length; i++) {
        if (buf[i] == '.') {
            pos_dot = i;
            has_dot = true;
        } else if (buf[i] == 'e') {
            pos_exp = i;
            has_exp = true;
            break;
        } else if (!has_start && buf[i] != '0') {
            prec_start = i;
            has_start = true;
        }
    }
    if (!has_start) return (struct restricted){0, 1, false, false};
    size_t coeff_end = has_exp ? pos_exp : length;
    if (!has_dot) pos_dot = coeff_end;
    size_t end = prec_start + (size_t)precision;
    size_t prec_end = pos_dot > prec_start && pos_dot <= end ? end + 1 : end;
    size_t new_coeff_end = coeff_end;
    if (prec_end < coeff_end) {
        char next = buf[prec_end];
        new_coeff_end = prec_end;
        if (next >= '5') {
            for (size_t i = prec_end; i-- > 0;) {
                if (buf[i] == '.') continue;
                if (buf[i] != '9') {
                    buf[i]++;
                    new_coeff_end = i + 1;
                    break;
                }
                buf[i] = '0';
            }
        }
    }
    if (new_coeff_end < pos_dot) {
        for (size_t i = new_coeff_end; i < pos_dot; i++)
            buf[i] = '0';
        new_coeff_end = pos_dot;
    } else {
        for (size_t i = new_coeff_end; i-- > 0;) {
            if (buf[i] != '0') {
                if (buf[i] == '.') new_coeff_end = i;
                break;
            }
            new_coeff_end = i;
        }
    }
    size_t real_end = new_coeff_end;
    if (has_exp) {
        size_t exp_length = length - pos_exp;
        if (new_coeff_end != pos_exp)
            for (size_t i = 0; i < exp_length; i++)
                buf[new_coeff_end + i] = buf[pos_exp + i];
        real_end = new_coeff_end + exp_length;
    }
    size_t start = 0;
    if (negative) {
        if (buf[1] == '0' && buf[2] != '.') {
            buf[1] = '-';
            start = 1;
        } else {
            buf[0] = '-';
        }
    } else if (buf[0] == '0' && buf[1] != '.') {
        start = 1;
    }
    return (struct restricted){start, real_end, pos_dot < new_coeff_end, has_exp};
}

// dtoa's Grisu2 for an f32, as the crate dtoa 1.0.11 runs it with 32-bit significands. The digits it gives can
// be one more than the shortest ones, so the port follows the crate's arithmetic step for step.
struct diy {
    uint32_t f;
    int32_t e;
};

static const uint32_t POW10_32[10] = {1,      10,      100,      1000,      10000,
                                      100000, 1000000, 10000000, 100000000, 1000000000};
// The cached powers of ten of dtoa for an f32: `CACHED_F[i] * 2^CACHED_E[i]`, the power 10^(-36 + 8 i).
static const uint32_t CACHED_F[12] = {0xaa242499, 0xfd87b5f3, 0xbce50865, 0x8cbccc09, 0xd1b71759, 0x9c400000,
                                      0xe8d4a510, 0xad78ebc6, 0x813f3979, 0xc097ce7c, 0x8f7e32ce, 0xd5d238a5};
static const int32_t CACHED_E[12] = {-151, -125, -98, -71, -45, -18, 8, 35, 62, 88, 115, 141};

static struct diy diy_of_float(float value) {
    union {
        float number;
        uint32_t bits;
    } view = {value};
    int32_t biased = (int32_t)((view.bits & 0x7f800000) >> 23);
    uint32_t significand = view.bits & 0x007fffff;
    if (biased) return (struct diy){significand + 0x800000, biased - 127 - 23};
    return (struct diy){significand, 1 - 127 - 23};
}

static struct diy diy_normalize(struct diy v) {
    while (!(v.f & 1u << 31)) {
        v.f <<= 1;
        v.e--;
    }
    return v;
}

static struct diy diy_normalize_boundary(struct diy v) {
    while (!(v.f & 1u << 24)) {
        v.f <<= 1;
        v.e--;
    }
    v.f <<= 7;
    v.e -= 7;
    return v;
}

static struct diy diy_multiply(struct diy a, struct diy b) {
    uint64_t product = (uint64_t)a.f * b.f + (1ull << 31);
    return (struct diy){(uint32_t)(product >> 32), a.e + b.e + 32};
}

static struct diy cached_power(int32_t e, int64_t *k) {
    double dk = (double)(3 - 32 - e) * 0.30102999566398114 - (double)(-36 + 1);
    int64_t steps = (int64_t)dk;
    if (dk - (double)steps > 0.0) steps++;
    int64_t index = (steps >> 3) + 1;
    *k = -(-36 + (index << 3));
    return (struct diy){CACHED_F[index], CACHED_E[index]};
}

static uint32_t count_decimal_digits32(uint32_t n) {
    for (uint32_t digits = 1; digits < 9; digits++)
        if (n < POW10_32[digits]) return digits;
    return 9;
}

// The rounding of dtoa's grisu_round: the last digit goes down while `rest` moves towards `wp_w`.
static void grisu_round(char *buffer, size_t length, uint32_t delta, uint32_t rest, uint32_t ten_kappa,
                        uint32_t wp_w) {
    while (rest < wp_w && delta - rest >= ten_kappa
           && (rest + ten_kappa < wp_w || wp_w - rest > rest + ten_kappa - wp_w)) {
        if (length) buffer[length - 1]--;
        rest += ten_kappa;
    }
}

// dtoa's digit_gen: writes the digits of `w` within `delta` and returns their count; `*exponent` is the decimal
// exponent of the last digit.
static size_t grisu_digits(struct diy w, struct diy mp, uint32_t delta, char *buffer, int64_t k,
                           int64_t *exponent) {
    uint32_t shift = (uint32_t)-mp.e;
    struct diy one = {1u << shift, mp.e};
    uint32_t wp_w = mp.f - w.f;
    uint32_t p1 = mp.f >> shift;
    uint32_t p2 = mp.f & (one.f - 1);
    int64_t kappa = count_decimal_digits32(p1);
    size_t length = 0;
    while (kappa > 0) {
        uint32_t d = p1 / POW10_32[kappa - 1];
        p1 %= POW10_32[kappa - 1];
        if (d || length) buffer[length++] = (char)('0' + d);
        kappa--;
        uint32_t tmp = (p1 << shift) + p2;
        if (tmp <= delta) {
            *exponent = k + kappa;
            grisu_round(buffer, length, delta, tmp, POW10_32[kappa] << shift, wp_w);
            return length;
        }
    }
    for (;;) {
        p2 *= 10;
        delta *= 10;
        uint8_t d = (uint8_t)(p2 >> shift);
        if (d || length) buffer[length++] = (char)('0' + d);
        p2 &= one.f - 1;
        kappa--;
        if (p2 < delta) {
            *exponent = k + kappa;
            int64_t index = -kappa;
            uint32_t scale = index < 9 ? POW10_32[index] : 0;
            grisu_round(buffer, length, delta, p2, one.f, wp_w * scale);
            return length;
        }
    }
}

// The digits and exponent of dtoa's Grisu2 for a finite, positive f32: value ~ digits x 10^exponent.
static size_t grisu2(float value, char *buffer, int64_t *exponent) {
    struct diy v = diy_of_float(value);
    struct diy w_minus = {(v.f == 0x800000) ? (v.f << 2) - 1 : (v.f << 1) - 1,
                          v.f == 0x800000 ? v.e - 2 : v.e - 1};
    struct diy w_plus = diy_normalize_boundary((struct diy){(v.f << 1) + 1, v.e - 1});
    w_minus.f <<= w_minus.e - w_plus.e;
    w_minus.e = w_plus.e;
    int64_t k = 0;
    struct diy c = cached_power(w_plus.e, &k);
    struct diy w = diy_multiply(diy_normalize(v), c);
    struct diy wp = diy_multiply(w_plus, c);
    struct diy wm = diy_multiply(w_minus, c);
    wm.f += 1;
    wp.f -= 1;
    return grisu_digits(w, wp, wp.f - wm.f, buffer, k, exponent);
}

// Six significant digits, as the Rust crate dtoa-short writes an f32, and `.0` after an integral value that
// has neither a point nor an exponent.
static void put_short(struct builder *b, float n) {
    char digits[32];
    int64_t exponent = 0;
    size_t length = grisu2(fabsf(n), digits, &exponent);
    char buf[64] = {};
    size_t text = dtoa_text(buf + 1, n < 0, digits, (int)length, (int)((int64_t)length + exponent));
    struct restricted kept = restrict_precision(buf, text + 1, 6);
    put(b, (struct slice){buf + kept.start, (uint32_t)(kept.end - kept.start)});
    if (truncf(n) == n && !kept.decimal_point && !kept.scientific) put(b, TEXT(".0"));
}
static void put_numeric(struct builder *b, const struct css_token *t, float value) {
    if (value == 0 && signbit(value)) {
        put(b, TEXT("-0"));
        return;
    }
    if (t->has_sign && value >= 0) put_byte(b, '+');
    if (t->is_integer)
        put_integer(b, t->int_value);
    else if (value == 0)
        put(b, TEXT("0.0"));
    else
        put_short(b, value);
}

void css_put_token(struct builder *b, const struct css_token *t) {
    static const char *const symbols[] = {
        [CSS_COLON] = ":",
        [CSS_SEMICOLON] = ";",
        [CSS_COMMA] = ",",
        [CSS_INCLUDE_MATCH] = "~=",
        [CSS_DASH_MATCH] = "|=",
        [CSS_PREFIX_MATCH] = "^=",
        [CSS_SUFFIX_MATCH] = "$=",
        [CSS_SUBSTRING_MATCH] = "*=",
        [CSS_CDO] = "<!--",
        [CSS_CDC] = "-->",
        [CSS_PARENTHESIS_BLOCK] = "(",
        [CSS_SQUARE_BRACKET_BLOCK] = "[",
        [CSS_CURLY_BRACKET_BLOCK] = "{",
        [CSS_CLOSE_PARENTHESIS] = ")",
        [CSS_CLOSE_SQUARE_BRACKET] = "]",
        [CSS_CLOSE_CURLY_BRACKET] = "}",
    };
    switch (t->kind) {
    case CSS_IDENT: css_put_identifier(b, t->text); return;
    case CSS_AT_KEYWORD:
        put_byte(b, '@');
        css_put_identifier(b, t->text);
        return;
    case CSS_HASH:
        put_byte(b, '#');
        css_put_name(b, t->text);
        return;
    case CSS_ID_HASH:
        put_byte(b, '#');
        css_put_identifier(b, t->text);
        return;
    case CSS_QUOTED_STRING: css_put_string(b, t->text); return;
    case CSS_UNQUOTED_URL:
        put(b, TEXT("url("));
        put_url(b, t->text);
        put_byte(b, ')');
        return;
    case CSS_DELIM: put_code_point(b, t->delim); return;
    case CSS_NUMBER: put_numeric(b, t, t->value); return;
    case CSS_PERCENTAGE:
        put_numeric(b, t, t->value * 100);
        put_byte(b, '%');
        return;
    case CSS_DIMENSION:
        put_numeric(b, t, t->value);
        // An exponent would read back as part of the number.
        if (slice_is_ignore_case(t->text, "e")
            || (t->text.length > 1 && (t->text.at[0] | 32) == 'e' && t->text.at[1] == '-')) {
            put(b, TEXT("\\65 "));
            css_put_name(b, slice_from(t->text, 1));
        } else {
            css_put_identifier(b, t->text);
        }
        return;
    case CSS_WHITE_SPACE: put(b, t->text); return;
    case CSS_COMMENT:
        put(b, TEXT("/*"));
        put(b, t->text);
        put(b, TEXT("*/"));
        return;
    case CSS_FUNCTION:
        css_put_identifier(b, t->text);
        put_byte(b, '(');
        return;
    case CSS_BAD_URL:
        put(b, TEXT("url("));
        put(b, t->text);
        put_byte(b, ')');
        return;
    case CSS_BAD_STRING:
        put_byte(b, '"');
        put_quoted(b, t->text);
        return;
    default: put_text(b, symbols[t->kind]); return;
    }
}

bool css_token_equal(struct css_token a, struct css_token b) {
    if (a.kind != b.kind || a.delim != b.delim || !slice_equal(a.text, b.text)) return false;
    return a.has_sign == b.has_sign && a.is_integer == b.is_integer && a.int_value == b.int_value
           && a.value == b.value;
}
