// The tokens of a TOML document and the decoders of its raw text, as toml_parser (1.1.7) gives them: the
// same tokens, the same decoded text and kind, and the first problem with the crate's description, expected
// list and span. Spans are bytes of the document. The text of an error follows the toml crate (1.2.3).
#include "toml-parts.h"

// ---- Errors --------------------------------------------------------------------------------------------------

void toml_report(struct toml_problems *problems, struct toml_problem problem) {
    if (problems->any) return;
    problems->any = true;
    problems->first = problem;
}

#define LIT(text) {true, {text, sizeof text - 1}}
#define DESC(text) {false, {text, sizeof text - 1}}
#define GIVEN(array) ((struct toml_expected_list){array, sizeof array / sizeof *array, true})
#define NO_EXPECTED ((struct toml_expected_list){nullptr, 0, true})
#define UNSET ((struct toml_expected_list){})

static const struct toml_expected EXPECT_SINGLE[] = {LIT("'")};
static const struct toml_expected EXPECT_DOUBLE[] = {LIT("\"")};
static const struct toml_expected EXPECT_ML_SINGLE[] = {LIT("'''")};
static const struct toml_expected EXPECT_ML_DOUBLE[] = {LIT("\"\"\"")};
static const struct toml_expected EXPECT_NEWLINE[] = {LIT("\n")};
static const struct toml_expected EXPECT_HASH[] = {LIT("#")};
static const struct toml_expected EXPECT_0X[] = {LIT("0x")};
static const struct toml_expected EXPECT_0O[] = {LIT("0o")};
static const struct toml_expected EXPECT_0B[] = {LIT("0b")};
static const struct toml_expected EXPECT_TRUE[] = {LIT("true")};
static const struct toml_expected EXPECT_FALSE[] = {LIT("false")};
static const struct toml_expected EXPECT_INF[] = {LIT("inf")};
static const struct toml_expected EXPECT_NAN[] = {LIT("nan")};
static const struct toml_expected EXPECT_DIGITS[] = {DESC("digits")};
static const struct toml_expected EXPECT_LITERAL_STRING[] = {DESC("literal string")};
static const struct toml_expected EXPECT_UNICODE[] = {DESC("unicode hexadecimal value")};
static const struct toml_expected EXPECT_PRINTABLE[] = {DESC("printable characters")};
static const struct toml_expected EXPECT_LITERAL_CHARS[] = {DESC("non-single-quote visible characters")};
static const struct toml_expected EXPECT_ML_LITERAL_CHARS[] = {DESC("non-single-quote characters")};
static const struct toml_expected EXPECT_BASIC_CHARS[] = {DESC("non-double-quote visible characters"),
                                                          LIT("\\")};
static const struct toml_expected EXPECT_ML_BASIC_CHARS[] = {LIT("\\"), DESC("characters")};
static const struct toml_expected EXPECT_ESCAPES[] = {
    LIT("b"), LIT("e"), LIT("f"), LIT("n"), LIT("r"), LIT("\\"), LIT("\""), LIT("x"), LIT("u"), LIT("U"),
};
static const struct toml_expected EXPECT_KEY_CHARS[] = {DESC("letters"), DESC("numbers"), LIT("-"), LIT("_")};
static const struct toml_expected EXPECT_KEY_STRINGS[] = {DESC("basic string"), DESC("literal string")};

// Quotes a control character as `escape_debug` does.
static void put_escaped_control(struct builder *b, uint8_t c) {
    switch (c) {
    case 0: put(b, TEXT("\\0")); return;
    case '\t': put(b, TEXT("\\t")); return;
    case '\n': put(b, TEXT("\\n")); return;
    case '\r': put(b, TEXT("\\r")); return;
    default: put_format(b, "\\u{{{:x}}}", (uint32_t)c);
    }
}

// `render_literal` of the toml crate: a literal quoted in backticks, a newline named, a control text escaped.
static struct slice render_literal(struct slice text) {
    if (slice_is(text, "\n")) return TEXT("newline");
    if (slice_is(text, "`")) return TEXT("'`'");
    bool control = true;
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t c = text.at[i];
        if (!(c < 0x20 || c == 0x7f)) control = false;
    }
    struct builder b = {};
    put_byte(&b, '`');
    if (control) {
        for (uint32_t i = 0; i < text.length; i++)
            put_escaped_control(&b, text.at[i]);
    } else {
        put(&b, text);
    }
    put_byte(&b, '`');
    return built(&b);
}

struct slice toml_problem_message(const struct toml_problem *problem) {
    struct builder b = {};
    put(&b, problem->description);
    const struct toml_expected_list *list = &problem->expected;
    if (list->given) {
        put(&b, TEXT(", expected "));
        if (list->count == 0) put(&b, TEXT("nothing"));
        for (uint32_t i = 0; i < list->count; i++) {
            if (i) put(&b, TEXT(", "));
            const struct toml_expected *e = &list->at[i];
            put(&b, e->literal ? render_literal(e->text) : e->text);
        }
    }
    return built(&b);
}

static bool is_continuation(uint8_t b) {
    return (b & 0xc0) == 0x80;
}

// The line and the column of `index`, as the toml crate counts them: characters within the line, and an index
// inside a character stays at its byte.
static uint32_t column_of(struct slice input, uint32_t index, uint32_t *line_out) {
    if (!input.length) {
        *line_out = 0;
        return index;
    }
    uint32_t safe = index < input.length - 1 ? index : input.length - 1;
    uint32_t column_offset = index - safe;
    uint32_t line_start = 0;
    for (uint32_t i = safe; i-- > 0;) {
        if (input.at[i] == '\n') {
            line_start = i + 1;
            break;
        }
    }
    uint32_t line = 0;
    for (uint32_t i = 0; i < line_start; i++)
        line += input.at[i] == '\n';
    // The slice up to `safe` is valid UTF-8 unless the next byte continues the character that holds `safe`.
    bool complete = !(safe + 1 < input.length && is_continuation(input.at[safe + 1]));
    uint32_t column = safe - line_start;
    if (complete) {
        uint32_t chars = 0;
        for (uint32_t i = line_start; i <= safe; i++)
            chars += !is_continuation(input.at[i]);
        column = chars - 1;
    }
    *line_out = line;
    return column + column_offset;
}

// The text of the line `line`, without its line end.
static struct slice line_text(struct slice input, uint32_t line) {
    uint32_t start = 0, seen = 0;
    for (uint32_t i = 0; i < input.length && seen < line; i++) {
        if (input.at[i] == '\n') {
            seen++;
            start = i + 1;
        }
    }
    uint32_t end = start;
    while (end < input.length && input.at[end] != '\n')
        end++;
    return slice_range(input, start, end);
}

// The quoted line with carets under the span, as `Display` of the crate's `Error`.
static void put_context(struct builder *b, struct slice input, uint32_t start, uint32_t end) {
    uint32_t line = 0;
    uint32_t column = column_of(input, start, &line);
    uint32_t line_num = line + 1, column_num = column + 1;
    uint32_t gutter = format("{}", line_num).length;
    struct slice content = line_text(input, line);
    uint32_t highlight = end - start;
    uint32_t room = content.length > column ? content.length - column : 0;
    if (highlight > room) highlight = room;
    put_format(b, "TOML parse error at line {}, column {}\n", line_num, column_num);
    put_bytes(b, ' ', gutter + 1);
    put(b, TEXT("|\n"));
    put_format(b, "{} | {}\n", line_num, content);
    put_bytes(b, ' ', gutter + 1);
    put_byte(b, '|');
    put_bytes(b, ' ', column + 1);
    put_byte(b, '^');
    for (uint32_t i = 1; i < highlight; i++)
        put_byte(b, '^');
    put_byte(b, '\n');
}

struct slice toml_error_text(struct slice document, bool has_span, uint32_t start, uint32_t end,
                             struct slice message) {
    struct builder b = {};
    if (has_span) put_context(&b, document, start, end);
    put(&b, message);
    put_byte(&b, '\n');
    return built(&b);
}

// ---- Tokens (toml_parser lexer) ------------------------------------------------------------------------------

static bool is_blank(uint8_t b) {
    return b == ' ' || b == '\t';
}

// The bytes that end a bare word.
static bool is_atom_stop(uint8_t b) {
    switch (b) {
    case '.':
    case '=':
    case ',':
    case '[':
    case ']':
    case '{':
    case '}':
    case ' ':
    case '\t':
    case '#':
    case '\r':
    case '\n': return true;
    default: return false;
    }
}

// The offset after a basic string whose opening quote ends before `at`.
static uint32_t basic_string_end(struct slice input, uint32_t at) {
    while (at < input.length) {
        uint8_t c = input.at[at];
        if (c == '"') return at + 1;
        if (c == '\n') return at;
        at++;
        if (c == '\\' && at < input.length && (input.at[at] == '\\' || input.at[at] == '"')) at++;
    }
    return at;
}

static uint32_t literal_string_end(struct slice input, uint32_t at) {
    while (at < input.length && input.at[at] != '\'' && input.at[at] != '\n')
        at++;
    if (at < input.length && input.at[at] == '\'') at++;
    return at;
}

// Up to two quotes after the closing delimiter belong to the string.
static uint32_t closing_quotes(struct slice input, uint32_t at, uint8_t quote) {
    for (int extra = 0; extra < 2 && at < input.length && input.at[at] == quote; extra++)
        at++;
    return at;
}

static uint32_t ml_literal_string_end(struct slice input, uint32_t at) {
    uint32_t close = slice_find(input, TEXT("'''"), at);
    at = close == NONE ? input.length : close + 3;
    return closing_quotes(input, at, '\'');
}

static uint32_t ml_basic_string_end(struct slice input, uint32_t at) {
    while (at < input.length) {
        if (input.at[at] == '\\') {
            at++;
            if (at < input.length && (input.at[at] == '\\' || input.at[at] == '"')) at++;
            continue;
        }
        if (slice_starts(slice_from(input, at), TEXT("\"\"\""))) {
            at += 3;
            break;
        }
        at++;
    }
    return closing_quotes(input, at, '"');
}

// Reads one token at `*at` and moves past it.
static enum toml_token_kind lex_token(struct slice input, uint32_t *at) {
    uint8_t c = input.at[*at];
    switch (c) {
    case '.': (*at)++; return TOML_DOT;
    case '=': (*at)++; return TOML_EQUALS;
    case ',': (*at)++; return TOML_COMMA;
    case '[': (*at)++; return TOML_LEFT_SQUARE;
    case ']': (*at)++; return TOML_RIGHT_SQUARE;
    case '{': (*at)++; return TOML_LEFT_CURLY;
    case '}': (*at)++; return TOML_RIGHT_CURLY;
    case '\n': (*at)++; return TOML_NEWLINE;
    case ' ':
    case '\t':
        while (*at < input.length && is_blank(input.at[*at]))
            (*at)++;
        return TOML_WHITESPACE;
    case '#':
        while (*at < input.length && input.at[*at] != '\r' && input.at[*at] != '\n')
            (*at)++;
        return TOML_COMMENT;
    case '\r': *at += (*at + 1 < input.length && input.at[*at + 1] == '\n') ? 2 : 1; return TOML_NEWLINE;
    case '\'':
        if (slice_starts(slice_from(input, *at), TEXT("'''"))) {
            *at = ml_literal_string_end(input, *at + 3);
            return TOML_ML_LITERAL_STRING;
        }
        *at = literal_string_end(input, *at + 1);
        return TOML_LITERAL_STRING;
    case '"':
        if (slice_starts(slice_from(input, *at), TEXT("\"\"\""))) {
            *at = ml_basic_string_end(input, *at + 3);
            return TOML_ML_BASIC_STRING;
        }
        *at = basic_string_end(input, *at + 1);
        return TOML_BASIC_STRING;
    default:
        while (*at < input.length && !is_atom_stop(input.at[*at]))
            (*at)++;
        return TOML_ATOM;
    }
}

struct toml_token_list toml_lex(struct slice document) {
    struct toml_token_list tokens = {};
    uint32_t at = 0;
    if (document.length >= 3 && (uint8_t)document.at[0] == 0xef && (uint8_t)document.at[1] == 0xbb
        && (uint8_t)document.at[2] == 0xbf)
        at = 3;
    while (at < document.length) {
        uint32_t start = at;
        enum toml_token_kind kind = lex_token(document, &at);
        PUSH(&tokens, ((struct toml_token){kind, start, at}));
    }
    PUSH(&tokens, ((struct toml_token){TOML_EOF, document.length, document.length}));
    return tokens;
}

// ---- Decoding a raw token -------------------------------------------------------------------------------------

// The raw text being decoded, its place in the document, the problems, and the text written so far.
struct raw_decode {
    struct slice raw;
    uint32_t base;
    struct toml_problems *problems;
    struct builder out;
};

static struct raw_decode decode_of(struct toml_raw raw, struct toml_problems *problems) {
    return (struct raw_decode){.raw = raw.text, .base = raw.start, .problems = problems};
}

// Reports a problem whose span is in bytes of the raw text.
static void report(struct raw_decode *d, struct slice description, struct toml_expected_list expected,
                   uint32_t start, uint32_t end) {
    struct toml_problem problem = {description, expected, true, d->base + start, d->base + end};
    toml_report(d->problems, problem);
}

static uint32_t offset_of(const struct raw_decode *d, struct slice part) {
    return (uint32_t)(part.at - d->raw.at);
}
static bool starts_byte(struct slice s, char c) {
    return s.length && s.at[0] == c;
}
static bool ends_byte(struct slice s, char c) {
    return s.length && s.at[s.length - 1] == c;
}
static bool is_dec_digit(uint8_t b) {
    return b >= '0' && b <= '9';
}
static bool is_unquoted_key_byte(uint8_t b) {
    return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || is_dec_digit(b) || b == '-' || b == '_';
}

// The byte sets of the ABNF grammar: `literal-char`, `basic-unescaped`, and the multi-line variants.
static bool literal_byte(uint8_t b) {
    return b == 0x09 || (b >= 0x20 && b <= 0x26) || (b >= 0x28 && b <= 0x7e) || b >= 0x80;
}
static bool basic_unescaped(uint8_t b) {
    return b == 0x09 || b == ' ' || b == 0x21 || (b >= 0x23 && b <= 0x5b) || (b >= 0x5d && b <= 0x7e)
           || b >= 0x80;
}
static bool is_basic_unescaped(uint8_t b) {
    return basic_unescaped(b);
}
static bool is_basic_invalid(uint8_t b) {
    return !basic_unescaped(b) && b != '\\';
}
static bool is_ml_basic_unescaped(uint8_t b) {
    return basic_unescaped(b) || b == '"' || b == '\n';
}
static bool is_ml_basic_invalid(uint8_t b) {
    return !is_ml_basic_unescaped(b) && b != '\\' && b != '\r';
}

// The longest prefix of `*s` whose bytes satisfy `keep`; `*s` is left after it.
static struct slice take_while(struct slice *s, bool (*keep)(uint8_t)) {
    uint32_t n = 0;
    while (n < s->length && keep((uint8_t)s->at[n]))
        n++;
    struct slice taken = slice_to(*s, n);
    *s = slice_from(*s, n);
    return taken;
}

// ---- Scalars (toml_parser decoder/scalar.rs) -----------------------------------------------------------------

static struct toml_scalar scalar_kind(enum toml_scalar_kind kind, uint32_t radix) {
    return (struct toml_scalar){kind, false, radix, {}};
}

static struct toml_scalar boolean_kind(bool value) {
    return (struct toml_scalar){TOML_BOOLEAN, value, 10, {}};
}

static struct slice invalid_description(struct toml_scalar kind) {
    switch (kind.kind) {
    case TOML_STRING: return TEXT("invalid string");
    case TOML_BOOLEAN: return TEXT("invalid boolean");
    case TOML_DATETIME: return TEXT("invalid date-time");
    case TOML_FLOAT: return TEXT("invalid float");
    case TOML_INTEGER: break;
    }
    switch (kind.radix) {
    case 16: return TEXT("invalid hexadecimal number");
    case 8: return TEXT("invalid octal number");
    case 2: return TEXT("invalid binary number");
    default: return TEXT("invalid integer number");
    }
}

// The digits of a float, or of an integer in any radix, as `IntegerRadix` separators are checked.
static bool is_any_digit(uint8_t b, struct toml_scalar kind) {
    if (kind.kind == TOML_FLOAT) return is_dec_digit(b);
    return is_dec_digit(b) || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

static bool radix_digit(uint32_t radix, uint32_t code) {
    switch (radix) {
    case 16: return code < 0x80 && is_ascii_hex(code);
    case 8: return code >= '0' && code <= '7';
    case 2: return code == '0' || code == '1';
    default: return code >= '0' && code <= '9';
    }
}

// The text of the value written as it stands.
static struct toml_scalar decode_as(struct raw_decode *d, struct slice symbol, struct toml_scalar kind) {
    d->out.length = 0;
    put(&d->out, symbol);
    return kind;
}

static struct toml_scalar decode_as_is(struct raw_decode *d, struct toml_scalar kind) {
    return decode_as(d, d->raw, kind);
}

static struct toml_scalar decode_invalid(struct raw_decode *d) {
    struct slice s = d->raw;
    if (slice_ends(s, TEXT("'''")))
        report(d, TEXT("missing opening quote"), GIVEN(EXPECT_ML_SINGLE), 0, 0);
    else if (slice_ends(s, TEXT("\"\"\"")))
        report(d, TEXT("missing opening quote"), GIVEN(EXPECT_ML_DOUBLE), 0, 0);
    else if (slice_ends(s, TEXT("'")))
        report(d, TEXT("missing opening quote"), GIVEN(EXPECT_SINGLE), 0, 0);
    else if (slice_ends(s, TEXT("\"")))
        report(d, TEXT("missing opening quote"), GIVEN(EXPECT_DOUBLE), 0, 0);
    else
        report(d, TEXT("string values must be quoted"), GIVEN(EXPECT_LITERAL_STRING), 0, s.length);
    d->out.length = 0;
    put(&d->out, s);
    return scalar_kind(TOML_STRING, 10);
}

static struct toml_scalar decode_symbol(struct raw_decode *d, struct slice symbol, struct toml_scalar kind,
                                        struct toml_expected_list expected) {
    if (!slice_equal(d->raw, symbol)) {
        if (slice_contains(d->raw, TEXT(" "))) return decode_invalid(d);
        report(d, invalid_description(kind), expected, 0, d->raw.length);
    }
    return decode_as(d, symbol, kind);
}

// Digits and underscores of a decimal, consumed from `*value`; false when a part is empty or has a leading zero.
static bool ensure_dec_uint(struct raw_decode *d, struct slice *value, bool zero_prefix,
                            struct slice description) {
    struct slice start = *value;
    uint32_t digits = 0, at = 0;
    while (at < value->length) {
        uint8_t c = value->at[at];
        if (is_dec_digit(c))
            digits++;
        else if (c != '_')
            break;
        at++;
    }
    *value = slice_from(*value, at);
    if (digits == 0) {
        uint32_t position = offset_of(d, start);
        report(d, description, GIVEN(EXPECT_DIGITS), position, position);
        return false;
    }
    if (digits > 1 && starts_byte(start, '0') && !zero_prefix) {
        uint32_t position = offset_of(d, start);
        report(d, TEXT("unexpected leading zero"), NO_EXPECTED, position, position + 1);
        return false;
    }
    return true;
}

static bool ensure_no_leading_zero(struct raw_decode *d, struct slice value) {
    if (!starts_byte(value, '0')) return true;
    uint32_t start = offset_of(d, value);
    report(d, TEXT("unexpected leading zero"), NO_EXPECTED, start, start + 1);
    return false;
}

// Mantissa, fraction and exponent; every part is checked, as `&=` in the crate evaluates each.
static bool ensure_float(struct raw_decode *d, struct slice value) {
    bool valid = true;
    valid &= ensure_dec_uint(d, &value, false, TEXT("invalid mantissa"));
    if (starts_byte(value, '.')) {
        value = slice_from(value, 1);
        valid &= ensure_dec_uint(d, &value, true, TEXT("invalid fraction"));
    }
    if (starts_byte(value, 'e') || starts_byte(value, 'E')) {
        value = slice_from(value, 1);
        if (starts_byte(value, '+') || starts_byte(value, '-')) value = slice_from(value, 1);
        valid &= ensure_dec_uint(d, &value, true, TEXT("invalid exponent"));
    }
    if (value.length) {
        report(d, TEXT("invalid float"), NO_EXPECTED, offset_of(d, value), d->raw.length);
        valid = false;
    }
    return valid;
}

static uint32_t first_sign(struct slice raw) {
    uint32_t i = 0;
    while (i < raw.length && raw.at[i] != '+' && raw.at[i] != '-')
        i++;
    return i;
}

static bool ensure_radixed_value(struct raw_decode *d, struct slice value, uint32_t radix) {
    bool valid = true;
    if (starts_byte(value, '+') || starts_byte(value, '-')) {
        uint32_t position = first_sign(d->raw);
        report(d, TEXT("unexpected sign"), NO_EXPECTED, position, position + 1);
        valid = false;
        value = slice_from(value, 1);
    }
    uint32_t at = 0;
    while (at < value.length) {
        uint32_t index = at;
        uint32_t code = next_code_point(value, &at);
        if (!radix_digit(radix, code) && code != '_') {
            uint32_t position = offset_of(d, value) + index;
            report(d, invalid_description(scalar_kind(TOML_INTEGER, radix)), UNSET, position, position);
            valid = false;
        }
    }
    return valid;
}

// The digits of `stream` without the underscores that separate them, written to the output.
static struct toml_scalar decode_float_or_integer(struct raw_decode *d, struct slice stream,
                                                  struct toml_scalar kind) {
    d->out.length = 0;
    uint32_t stream_start = offset_of(d, stream);
    while (stream.length) {
        uint32_t sep = slice_find(stream, TEXT("_"), 0);
        uint32_t sep_start = sep == NONE ? stream.length : sep;
        uint32_t part_start = offset_of(d, stream);
        uint32_t part_end = part_start + sep_start;
        struct slice part = slice_to(stream, sep_start);
        stream = slice_from(stream, sep_start);
        if (sep != NONE) {
            stream = slice_from(stream, 1);
            bool invalid = false;
            if (sep_start > 0)
                invalid = !is_any_digit(d->raw.at[part_start + sep_start - 1], kind);
            else if (part_start == stream_start)
                invalid = true;
            if (stream.length)
                invalid |= !is_any_digit(stream.at[0], kind);
            else
                invalid = true;
            if (invalid)
                report(d, TEXT("`_` may only go between digits"), NO_EXPECTED, part_end, part_end + 1);
        }
        if (part.length) put(&d->out, part);
    }
    return kind;
}

static struct toml_scalar decode_datetime_or_float_or_integer(struct raw_decode *d, struct slice value) {
    uint32_t digit_end = 0;
    while (digit_end < value.length && is_dec_digit(value.at[digit_end]))
        digit_end++;
    if (digit_end == value.length) {
        struct toml_scalar kind = scalar_kind(TOML_INTEGER, 10);
        if (!ensure_no_leading_zero(d, value)) return kind;
        return decode_float_or_integer(d, d->raw, kind);
    }
    struct slice rest = slice_from(value, digit_end);
    if (starts_byte(rest, '-') || starts_byte(rest, ':'))
        return decode_as_is(d, scalar_kind(TOML_DATETIME, 10));
    if (slice_contains(rest, TEXT(" "))) return decode_invalid(d);
    if (slice_find(rest, TEXT("."), 0) != NONE || slice_find(rest, TEXT("e"), 0) != NONE
        || slice_find(rest, TEXT("E"), 0) != NONE) {
        struct toml_scalar kind = scalar_kind(TOML_FLOAT, 10);
        if (!ensure_float(d, value)) return kind;
        return decode_float_or_integer(d, d->raw, kind);
    }
    if (starts_byte(rest, '_')) {
        struct toml_scalar kind = scalar_kind(TOML_INTEGER, 10);
        if (!ensure_no_leading_zero(d, value)) return kind;
        return decode_float_or_integer(d, d->raw, kind);
    }
    return decode_invalid(d);
}

// A radix prefix of `0x`, `0o` or `0b`, whose digits follow; `upper` is the capital that the crate refuses.
static struct toml_scalar decode_radixed(struct raw_decode *d, struct slice value, bool signed_value,
                                         uint32_t radix, uint8_t letter, uint8_t upper,
                                         struct toml_expected_list lower) {
    if (slice_contains(value, TEXT(" "))) return decode_invalid(d);
    if (signed_value) report(d, TEXT("integers with a radix cannot be signed"), NO_EXPECTED, 0, 1);
    if (letter == upper) {
        uint32_t position = offset_of(d, value);
        report(d, TEXT("radix must be lowercase"), lower, position, position + 2);
    }
    struct toml_scalar kind = scalar_kind(TOML_INTEGER, radix);
    struct slice stream = slice_from(value, 2);
    if (ensure_radixed_value(d, stream, radix)) return decode_float_or_integer(d, stream, kind);
    return kind;
}

// A `0d` prefix, which is redundant in a decimal integer.
static struct toml_scalar decode_decimal_prefix(struct raw_decode *d, struct slice value, bool signed_value) {
    if (slice_contains(value, TEXT(" "))) return decode_invalid(d);
    if (signed_value) report(d, TEXT("integers with a radix cannot be signed"), NO_EXPECTED, 0, 1);
    struct toml_scalar kind = scalar_kind(TOML_INTEGER, 10);
    struct slice stream = slice_from(value, 2);
    report(d, TEXT("redundant integer number prefix"), NO_EXPECTED, 0, 2);
    if (ensure_radixed_value(d, stream, 10)) return decode_float_or_integer(d, stream, kind);
    return kind;
}

// A number that starts with `0`: a radix prefix, or a decimal, float or date-time.
static struct toml_scalar decode_zero_prefix(struct raw_decode *d, struct slice value, bool signed_value) {
    if (value.length == 1) return decode_float_or_integer(d, d->raw, scalar_kind(TOML_INTEGER, 10));
    switch (value.at[1]) {
    case 'x': return decode_radixed(d, value, signed_value, 16, 'x', 'X', GIVEN(EXPECT_0X));
    case 'X': return decode_radixed(d, value, signed_value, 16, 'X', 'X', GIVEN(EXPECT_0X));
    case 'o': return decode_radixed(d, value, signed_value, 8, 'o', 'O', GIVEN(EXPECT_0O));
    case 'O': return decode_radixed(d, value, signed_value, 8, 'O', 'O', GIVEN(EXPECT_0O));
    case 'b': return decode_radixed(d, value, signed_value, 2, 'b', 'B', GIVEN(EXPECT_0B));
    case 'B': return decode_radixed(d, value, signed_value, 2, 'B', 'B', GIVEN(EXPECT_0B));
    case 'd':
    case 'D': return decode_decimal_prefix(d, value, signed_value);
    default: return decode_datetime_or_float_or_integer(d, value);
    }
}

// `inf` or `nan` after a sign, which must be spelled exactly so.
static struct toml_scalar decode_signed_special(struct raw_decode *d, struct slice value, struct slice symbol,
                                                struct toml_expected_list expected) {
    struct toml_scalar kind = scalar_kind(TOML_FLOAT, 10);
    if (slice_equal(value, symbol)) return decode_as_is(d, kind);
    uint32_t start = offset_of(d, value);
    report(d, invalid_description(kind), expected, start, start + value.length);
    return decode_as(d, symbol, kind);
}

// A number with one or more signs before it; the value of a float keeps the sign only when it is written whole.
static struct toml_scalar decode_sign_prefix(struct raw_decode *d, struct slice value) {
    uint8_t first = 0;
    for (;;) {
        if (!value.length) return decode_invalid(d);
        first = value.at[0];
        if (first != '+' && first != '-') break;
        uint32_t start = offset_of(d, value);
        report(d, TEXT("redundant numeric sign"), NO_EXPECTED, start, start + 1);
        value = slice_from(value, 1);
    }
    switch (first) {
    case '_':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9': return decode_datetime_or_float_or_integer(d, value);
    case '0': return decode_zero_prefix(d, value, true);
    case '.': {
        struct toml_scalar kind = scalar_kind(TOML_FLOAT, 10);
        if (ensure_float(d, d->raw)) return decode_float_or_integer(d, d->raw, kind);
        return kind;
    }
    case 'i':
    case 'I': return decode_signed_special(d, value, TEXT("inf"), GIVEN(EXPECT_INF));
    case 'n':
    case 'N': return decode_signed_special(d, value, TEXT("nan"), GIVEN(EXPECT_NAN));
    default: return decode_invalid(d);
    }
}

// Any raw scalar that is not quoted: its kind, and its value written to the output.
static struct toml_scalar decode_unquoted(struct raw_decode *d) {
    struct slice s = d->raw;
    if (!s.length) return decode_invalid(d);
    uint8_t first = s.at[0];
    if (!is_dec_digit(first) && slice_contains(s, TEXT(" "))) return decode_invalid(d);
    switch (first) {
    case '+':
    case '-': return decode_sign_prefix(d, slice_from(s, 1));
    case '_':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9': return decode_datetime_or_float_or_integer(d, s);
    case '0': return decode_zero_prefix(d, s, false);
    case '.': {
        struct toml_scalar kind = scalar_kind(TOML_FLOAT, 10);
        if (ensure_float(d, s)) return decode_float_or_integer(d, d->raw, kind);
        return kind;
    }
    case 't':
    case 'T': return decode_symbol(d, TEXT("true"), boolean_kind(true), GIVEN(EXPECT_TRUE));
    case 'f':
    case 'F': return decode_symbol(d, TEXT("false"), boolean_kind(false), GIVEN(EXPECT_FALSE));
    case 'i':
    case 'I': return decode_symbol(d, TEXT("inf"), scalar_kind(TOML_FLOAT, 10), GIVEN(EXPECT_INF));
    case 'n':
    case 'N': return decode_symbol(d, TEXT("nan"), scalar_kind(TOML_FLOAT, 10), GIVEN(EXPECT_NAN));
    default: return decode_invalid(d);
    }
}

// ---- Strings and keys (toml_parser decoder/string.rs) --------------------------------------------------------

static struct slice strip_start_newline(struct slice s) {
    if (starts_byte(s, '\n')) return slice_from(s, 1);
    if (s.length >= 2 && s.at[0] == '\r' && s.at[1] == '\n') return slice_from(s, 2);
    return s;
}

static void decode_literal_string(struct raw_decode *d) {
    d->out.length = 0;
    struct slice s = d->raw;
    if (starts_byte(s, '\''))
        s = slice_from(s, 1);
    else
        report(d, TEXT("invalid literal string"), GIVEN(EXPECT_SINGLE), 0, 0);
    if (ends_byte(s, '\''))
        s = slice_to(s, s.length - 1);
    else
        report(d, TEXT("invalid literal string"), GIVEN(EXPECT_SINGLE), d->raw.length, d->raw.length);
    for (uint32_t i = 0; i < s.length; i++) {
        if (literal_byte((uint8_t)s.at[i])) continue;
        uint32_t position = offset_of(d, slice_from(s, i));
        report(d, TEXT("invalid literal string"), GIVEN(EXPECT_LITERAL_CHARS), position, position);
    }
    put(&d->out, s);
}

static void decode_ml_literal_string(struct raw_decode *d) {
    d->out.length = 0;
    struct slice s = d->raw;
    if (slice_starts(s, TEXT("'''")))
        s = slice_from(s, 3);
    else
        report(d, TEXT("invalid multi-line literal string"), GIVEN(EXPECT_SINGLE), 0, 0);
    s = strip_start_newline(s);
    if (slice_ends(s, TEXT("'''"))) {
        s = slice_to(s, s.length - 3);
    } else {
        report(d, TEXT("invalid multi-line literal string"), GIVEN(EXPECT_SINGLE), d->raw.length,
               d->raw.length);
        while (ends_byte(s, '\''))
            s = slice_to(s, s.length - 1);
    }
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t b = s.at[i];
        if (b == '\'' || b == '\n') continue;
        if (b == '\r') {
            if (!(i + 1 < s.length && s.at[i + 1] == '\n')) {
                uint32_t position = offset_of(d, slice_from(s, i + 1));
                report(d, TEXT("carriage return must be followed by newline"), GIVEN(EXPECT_NEWLINE),
                       position, position);
            }
        } else if (!literal_byte(b)) {
            uint32_t position = offset_of(d, slice_from(s, i));
            report(d, TEXT("invalid multi-line literal string"), GIVEN(EXPECT_ML_LITERAL_CHARS), position,
                   position);
        }
    }
    put(&d->out, s);
}

static bool is_hex_digit_byte(uint8_t b) {
    return b < 0x80 && is_ascii_hex(b);
}

// The character of `digits` hexadecimal digits at the start of `*s`; U+FFFD when they are few or do not name one.
static uint32_t hex_escape(struct raw_decode *d, struct slice *s, uint32_t digits) {
    uint32_t n = 0;
    while (n < s->length && n < digits && is_hex_digit_byte((uint8_t)s->at[n]))
        n++;
    struct slice value = slice_to(*s, n);
    *s = slice_from(*s, n);
    if (n != digits) {
        uint32_t position = offset_of(d, *s);
        report(d, TEXT("too few unicode value digits"), GIVEN(EXPECT_UNICODE), position, position);
        return 0xfffd;
    }
    uint64_t code = 0;
    for (uint32_t i = 0; i < value.length; i++)
        code = code * 16 + (uint64_t)hex_digit(value.at[i]);
    if (code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)) {
        uint32_t position = offset_of(d, value);
        report(d, TEXT("invalid value"), GIVEN(EXPECT_UNICODE), position, position);
        return 0xfffd;
    }
    return (uint32_t)code;
}

// The character of an escape whose backslash was read; `*s` moves past the escape.
static uint32_t escape_seq_char(struct raw_decode *d, struct slice *s) {
    struct slice start = *s;
    if (!s->length) {
        uint32_t position = offset_of(d, *s);
        report(d, TEXT("missing escaped value"), GIVEN(EXPECT_ESCAPES), position, position);
        return '\\';
    }
    uint8_t id = s->at[0];
    *s = slice_from(*s, 1);
    switch (id) {
    case 'b': return 0x08;
    case 'e': return 0x1b;
    case 'f': return 0x0c;
    case 'n': return '\n';
    case 'r': return '\r';
    case 't': return '\t';
    case 'x': return hex_escape(d, s, 2);
    case 'u': return hex_escape(d, s, 4);
    case 'U': return hex_escape(d, s, 8);
    case '\\': return '\\';
    case '"': return '"';
    default: {
        *s = start;
        uint32_t position = offset_of(d, *s);
        report(d, TEXT("missing escaped value"), GIVEN(EXPECT_ESCAPES), position, position);
        return '\\';
    }
    }
}

static void decode_basic_string(struct raw_decode *d) {
    d->out.length = 0;
    struct slice s = d->raw;
    if (starts_byte(s, '"'))
        s = slice_from(s, 1);
    else
        report(d, TEXT("invalid basic string"), GIVEN(EXPECT_DOUBLE), 0, 0);
    if (ends_byte(s, '"'))
        s = slice_to(s, s.length - 1);
    else
        report(d, TEXT("invalid basic string"), GIVEN(EXPECT_DOUBLE), d->raw.length, d->raw.length);
    put(&d->out, take_while(&s, is_basic_unescaped));
    while (s.length) {
        if (s.at[0] == '\\') {
            s = slice_from(s, 1);
            put_code_point(&d->out, escape_seq_char(d, &s));
        } else {
            struct slice invalid = take_while(&s, is_basic_invalid);
            uint32_t start = offset_of(d, invalid);
            report(d, TEXT("invalid basic string"), GIVEN(EXPECT_BASIC_CHARS), start, start + invalid.length);
            put(&d->out, invalid);
        }
        put(&d->out, take_while(&s, is_basic_unescaped));
    }
}

// A backslash, then the white space that continues the line, through the next line with content.
static void escaped_newline(struct raw_decode *d, struct slice *s) {
    while (s->length && is_blank(s->at[0]))
        *s = slice_from(*s, 1);
    struct slice start = *s;
    if (starts_byte(*s, '\n')) {
        *s = slice_from(*s, 1);
    } else if (starts_byte(*s, '\r')) {
        *s = slice_from(*s, 1);
        if (starts_byte(*s, '\n'))
            *s = slice_from(*s, 1);
        else
            report(d, TEXT("carriage return must be followed by newline"), GIVEN(EXPECT_NEWLINE),
                   offset_of(d, *s), offset_of(d, *s));
    } else {
        *s = start;
        uint32_t position = offset_of(d, *s);
        report(d, TEXT("invalid multi-line basic string"), GIVEN(EXPECT_NEWLINE), position, position);
        return;
    }
    for (;;) {
        struct slice before = *s;
        while (s->length && (is_blank(s->at[0]) || s->at[0] == '\n'))
            *s = slice_from(*s, 1);
        if (starts_byte(*s, '\r')) {
            uint32_t n = 2;
            if (!slice_starts(*s, TEXT("\r\n"))) {
                uint32_t position = offset_of(d, *s) + 1;
                report(d, TEXT("carriage return must be followed by newline"), GIVEN(EXPECT_NEWLINE),
                       position, position);
                n = 1;
            }
            *s = slice_from(*s, n);
        }
        if (s->length == before.length) return;
    }
}

static void decode_ml_basic_string(struct raw_decode *d) {
    struct slice s = d->raw;
    if (slice_starts(s, TEXT("\"\"\"")))
        s = slice_from(s, 3);
    else
        report(d, TEXT("invalid multi-line basic string"), GIVEN(EXPECT_DOUBLE), 0, 0);
    s = strip_start_newline(s);
    if (slice_ends(s, TEXT("\"\"\"")))
        s = slice_to(s, s.length - 3);
    else
        report(d, TEXT("invalid multi-line basic string"), GIVEN(EXPECT_DOUBLE), d->raw.length,
               d->raw.length);
    put(&d->out, take_while(&s, is_ml_basic_unescaped));
    while (s.length) {
        if (s.at[0] == '\\') {
            s = slice_from(s, 1);
            if (s.length && (is_blank(s.at[0]) || s.at[0] == '\r' || s.at[0] == '\n'))
                escaped_newline(d, &s);
            else
                put_code_point(&d->out, escape_seq_char(d, &s));
        } else if (s.at[0] == '\r') {
            uint32_t n = 2;
            if (!slice_starts(s, TEXT("\r\n"))) {
                uint32_t position = offset_of(d, s) + 1;
                report(d, TEXT("carriage return must be followed by newline"), GIVEN(EXPECT_NEWLINE),
                       position, position);
                n = 1;
            }
            put(&d->out, slice_to(s, n));
            s = slice_from(s, n);
        } else {
            struct slice invalid = take_while(&s, is_ml_basic_invalid);
            uint32_t start = offset_of(d, invalid);
            report(d, TEXT("invalid multi-line basic string"), GIVEN(EXPECT_ML_BASIC_CHARS), start,
                   start + invalid.length);
            put(&d->out, invalid);
        }
        put(&d->out, take_while(&s, is_ml_basic_unescaped));
    }
}

static void decode_unquoted_key(struct raw_decode *d) {
    struct slice s = d->raw;
    if (!s.length) report(d, TEXT("unquoted keys cannot be empty"), GIVEN(EXPECT_KEY_CHARS), 0, 0);
    uint32_t first = 0;
    while (first < s.length && is_unquoted_key_byte((uint8_t)s.at[first]))
        first++;
    if (first < s.length) {
        uint32_t end = first;
        while (end < s.length && !is_unquoted_key_byte((uint8_t)s.at[end]))
            end++;
        report(d, TEXT("invalid unquoted key"), GIVEN(EXPECT_KEY_CHARS), first, end);
    }
    put(&d->out, s);
}

// ---- Public decoders ---------------------------------------------------------------------------------------------

struct toml_scalar toml_decode_scalar(struct toml_raw raw, struct toml_problems *problems) {
    struct raw_decode d = decode_of(raw, problems);
    struct toml_scalar kind = {};
    switch (raw.encoding) {
    case TOML_BARE: kind = decode_unquoted(&d); break;
    case TOML_LITERAL:
        decode_literal_string(&d);
        kind = scalar_kind(TOML_STRING, 10);
        break;
    case TOML_BASIC:
        decode_basic_string(&d);
        kind = scalar_kind(TOML_STRING, 10);
        break;
    case TOML_ML_LITERAL:
        decode_ml_literal_string(&d);
        kind = scalar_kind(TOML_STRING, 10);
        break;
    case TOML_ML_BASIC:
        decode_ml_basic_string(&d);
        kind = scalar_kind(TOML_STRING, 10);
        break;
    }
    kind.text = built(&d.out);
    return kind;
}

struct slice toml_decode_key(struct toml_raw raw, struct toml_problems *problems) {
    struct raw_decode d = decode_of(raw, problems);
    switch (raw.encoding) {
    case TOML_BARE: decode_unquoted_key(&d); break;
    case TOML_LITERAL: decode_literal_string(&d); break;
    case TOML_BASIC: decode_basic_string(&d); break;
    case TOML_ML_LITERAL:
        report(&d, TEXT("keys cannot be multi-line literal strings"), GIVEN(EXPECT_KEY_STRINGS), 0,
               d.raw.length);
        decode_ml_literal_string(&d);
        break;
    case TOML_ML_BASIC:
        report(&d, TEXT("keys cannot be multi-line basic strings"), GIVEN(EXPECT_KEY_STRINGS), 0,
               d.raw.length);
        decode_ml_basic_string(&d);
        break;
    }
    return built(&d.out);
}

void toml_check_comment(struct toml_raw raw, struct toml_problems *problems) {
    struct raw_decode d = decode_of(raw, problems);
    if (!starts_byte(raw.text, '#')) report(&d, TEXT("missing comment start"), GIVEN(EXPECT_HASH), 0, 0);
    for (uint32_t i = 0; i < raw.text.length; i++) {
        uint8_t b = raw.text.at[i];
        bool allowed = b == 0x09 || (b >= 0x20 && b <= 0x7e) || b >= 0x80;
        if (!allowed) report(&d, TEXT("invalid comment character"), GIVEN(EXPECT_PRINTABLE), i, i);
    }
}

void toml_check_newline(struct toml_raw raw, struct toml_problems *problems) {
    struct raw_decode d = decode_of(raw, problems);
    if (slice_is(raw.text, "\r"))
        report(&d, TEXT("carriage return must be followed by newline"), GIVEN(EXPECT_NEWLINE), 1, 1);
}

void toml_check_whitespace(struct toml_raw raw, struct toml_problems *problems) {
    (void)raw;
    (void)problems;
}
