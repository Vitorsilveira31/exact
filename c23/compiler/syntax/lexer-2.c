// contract/syntax/src/lexer.rs
#include "syntax.h"

#define ACCEPTED                                                                                             \
    TEXT("a string accepts \\n \\t \\\" \\\\ \\` \\$ and \\u{…}, a Unicode code point in hex (`\\u{2011}`, " \
         "`\\u2011`)")

static struct size_option lexer_template_end(struct slice text, size_t pos, struct nest outer);
static struct size_option lexer_quoted_end(struct slice text, size_t start, uint8_t quote);
static size_t lexer_skip_escaped(struct slice text, size_t slash);

// lexer.rs:552-611
bool lexer_lexer_parse_number_literal(struct slice text, struct syntax_span span, struct lexer_token_list out,
                                      double *result, struct lex_error *error) {
    uint32_t int_len = 0;
    while (int_len < text.length && is_ascii_digit((uint8_t)text.at[int_len]))
        int_len++;
    if (slice_starts(text, TEXT("0")) && int_len > 1) {
        uint32_t line_start = 0;
        for (uint32_t i = out.count; i-- > 0;) {
            enum token_kind_kind kind = out.at[i].kind.kind;
            if (kind == TOKEN_KIND_NEWLINE || kind == TOKEN_KIND_INDENT || kind == TOKEN_KIND_DEDENT) {
                line_start = i + 1;
                break;
            }
        }
        struct lexer_token_list line = SUBLIST(out, line_start, out.count);
        bool midi_bytes = false;
        if (line.count >= 2 && line.at[0].kind.kind == TOKEN_KIND_IDENT
            && line.at[1].kind.kind == TOKEN_KIND_IDENT && slice_is(line.at[1].kind.ident, "midi")
            && slice_in(line.at[0].kind.ident, "tap", "expect")) {
            bool has_text = false, has_clock = false;
            for (uint32_t i = 2; i < line.count; i++) {
                const struct token_kind *kind = &line.at[i].kind;
                has_text |= kind->kind == TOKEN_KIND_STR;
                has_clock |= kind->kind == TOKEN_KIND_IDENT
                             && (slice_is(kind->ident, "at") || slice_is(kind->ident, "clock"));
            }
            midi_bytes = has_text && !has_clock;
        }
        if (!midi_bytes) {
            struct syntax_span error_span = span;
            error_span.end_col = span.col;
            *error = (struct lex_error){
                TEXT("syntax-bad-number"),
                TEXT("a decimal number cannot have leading zeroes; write the decimal value without leading "
                     "zeroes "
                     "(10 for decimal ten, 8 for octal 010)"),
                error_span,
            };
            return false;
        }
    }
    double number = 0;
    if (slice_f64(text, &number) && isfinite(number)) {
        *result = number;
        return true;
    }
    // `text.get(..24)` is absent when the text is shorter or cut inside a character.
    struct slice shown = text;
    if (text.length > 24 && ((uint8_t)text.at[24] & 0xC0) != 0x80)
        shown = format("{}…", slice_to(text, 24));
    struct syntax_span error_span = span;
    error_span.end_col = span.col;
    *error = (struct lex_error){
        TEXT("syntax-bad-number"),
        format("`{}` is too large for a number, whose largest is about 1.8e308", shown),
        error_span,
    };
    return false;
}

// lexer.rs:613-664
bool lexer_lexer_string(struct slice text, size_t start, uint32_t quote, struct syntax_span span,
                        struct slice_size_pair *out, struct lex_error *error) {
    uint8_t quote_byte = quote;
    size_t body_start = start + 1;
    // Fast path: scan the raw bytes for the closing quote or a backslash. A string without escapes
    // is a slice of the text, which is immutable.
    size_t scan = body_start;
    while (scan < text.length) {
        uint8_t b = text.at[scan];
        if (b == quote_byte) {
            *out = (struct slice_size_pair){slice_range(text, body_start, scan), scan + 1};
            return true;
        }
        if (b == '\\')
            break;
        scan++;
    }
    struct builder string = {};
    put(&string, slice_range(text, body_start, scan));
    size_t pos = scan;
    while (pos < text.length) {
        uint8_t b = text.at[pos];
        if (b == '\\') {
            struct scalar_size_pair decoded = {};
            struct slice message = {};
            if (!lexer_escape(slice_from(text, pos + 1), &decoded, &message)) {
                *error = (struct lex_error){TEXT("syntax-bad-escape"), message, span};
                return false;
            }
            put_code_point(&string, decoded.first);
            pos += 1 + decoded.second;
        } else if (b == quote_byte) {
            *out = (struct slice_size_pair){built(&string), pos + 1};
            return true;
        } else {
            size_t segment = pos;
            pos++;
            while (pos < text.length && text.at[pos] != '\\' && text.at[pos] != quote_byte)
                pos++;
            put(&string, slice_range(text, segment, pos));
        }
    }
    *error = (struct lex_error){TEXT("syntax-unterminated-string"), TEXT("string never closes"), span};
    return false;
}

// lexer.rs:667-673
void lexer_pop_delim(struct delim_list *delims, enum delim target) {
    for (uint32_t i = delims->count; i-- > 0;) {
        if (delims->at[i] == target) {
            delims->count = i;
            return;
        }
    }
    POP(delims);
}

// lexer.rs:684-726
bool lexer_escape(struct slice rest, struct scalar_size_pair *out, struct slice *error) {
    if (!rest.length) {
        *error = format("a `\\` ends the line, escaping nothing; {}", ACCEPTED);
        return false;
    }
    uint32_t width = 0;
    uint32_t c = next_code_point(rest, &width);
    uint32_t simple = 0;
    switch (c) {
    case 'n':
        simple = '\n';
        break;
    case 't':
        simple = '\t';
        break;
    case '"':
        simple = '"';
        break;
    case '\\':
        simple = '\\';
        break;
    case '`':
        simple = '`';
        break;
    case '$':
        simple = '$';
        break;
    case 'u': {
        struct slice after_u = slice_from(rest, 1);
        struct slice hex = {};
        uint32_t len = 0;
        if (after_u.length && after_u.at[0] == '{') {
            struct slice before = {};
            if (slice_split_once(slice_from(after_u, 1), TEXT("}"), &before, nullptr) && before.length >= 1
                && before.length <= 6) {
                hex = before;
                len = hex.length + 3;
            }
        } else if (after_u.length >= 4) {
            hex = slice_to(after_u, 4);
            len = 5;
        }
        bool valid = hex.length > 0;
        for (uint32_t i = 0; valid && i < hex.length; i++)
            valid = is_ascii_hex((uint8_t)hex.at[i]);
        if (!valid) {
            *error = format(
                "`\\u` takes a code point in hex, in braces (`\\u{{2011}}`, `\\u{{1F600}}`) or as four "
                "digits (`\\u2011`); {}",
                ACCEPTED);
            return false;
        }
        uint32_t code = 0;
        for (uint32_t i = 0; i < hex.length; i++) {
            uint8_t digit = hex.at[i];
            code = code * 16 + (is_ascii_digit(digit) ? digit - '0' : (digit | 0x20) - 'a' + 10);
        }
        if (code >= 0x110000 || (code >= 0xD800 && code <= 0xDFFF)) {
            *error = format(
                "`\\u{{{}}}` is no Unicode character: a code point is 0 to 10FFFF, and not a surrogate "
                "(write `\\u{{1F600}}`, not a surrogate pair)",
                hex);
            return false;
        }
        *out = (struct scalar_size_pair){code, len};
        return true;
    }
    default:
        if (c == 'r')
            *error =
                format("unknown escape `\\{}`; {}. Write `\\u000d` for a carriage return or `\\\\r` for a "
                       "backslash followed by r.",
                       CHAR(c), ACCEPTED);
        else
            *error = format("unknown escape `\\{}`; {}", CHAR(c), ACCEPTED);
        return false;
    }
    *out = (struct scalar_size_pair){simple, width};
    return true;
}

// lexer.rs:730-732
struct size_option lexer_template_literal_end(struct slice text, size_t start) {
    return lexer_template_end(text, start + 1, (struct nest){.kind = NEST_TEMPLATE});
}

// lexer.rs:736-738
struct size_option lexer_template_expr_end(struct slice text) {
    return lexer_template_end(text, 0, (struct nest){.kind = NEST_EXPR, .expr = 0});
}

// lexer.rs:746-787
static struct size_option lexer_template_end(struct slice text, size_t pos, struct nest outer) {
    LIST(nest_stack, struct nest);
    struct nest_stack stack = {};
    PUSH(&stack, outer);
    while (pos < text.length) {
        struct nest *top = LAST(stack);
        if (!top)
            return (struct size_option){};
        uint8_t byte = text.at[pos];
        if (byte == '\\') {
            pos = lexer_skip_escaped(text, pos);
        } else if ((top->kind == NEST_TEMPLATE && byte == '`')
                   || (top->kind == NEST_EXPR && top->expr == 0 && byte == '}')) {
            POP(&stack);
            if (!stack.count)
                return (struct size_option){true, pos};
            pos++;
        } else if (top->kind == NEST_TEMPLATE && byte == '$' && pos + 1 < text.length
                   && text.at[pos + 1] == '{') {
            PUSH(&stack, ((struct nest){.kind = NEST_EXPR, .expr = 0}));
            pos += 2;
        } else if (top->kind == NEST_EXPR && byte == '"') {
            struct size_option quoted = lexer_quoted_end(text, pos, '"');
            if (!quoted.some)
                return (struct size_option){};
            pos = quoted.value;
        } else if (top->kind == NEST_EXPR && byte == '`') {
            PUSH(&stack, ((struct nest){.kind = NEST_TEMPLATE}));
            pos++;
        } else if (top->kind == NEST_EXPR && byte == '{') {
            top->expr++;
            pos++;
        } else if (top->kind == NEST_EXPR && byte == '}') {
            top->expr--;
            pos++;
        } else {
            pos += byte < 0x80 ? 1 : lexer_char_len(text, pos);
        }
    }
    return (struct size_option){};
}

// lexer.rs:789-800
static struct size_option lexer_quoted_end(struct slice text, size_t start, uint8_t quote) {
    size_t pos = start + 1;
    while (pos < text.length) {
        uint8_t byte = text.at[pos];
        if (byte == '\\')
            pos = lexer_skip_escaped(text, pos);
        else if (byte == quote)
            return (struct size_option){true, pos + 1};
        else
            pos += lexer_char_len(text, pos);
    }
    return (struct size_option){};
}

// lexer.rs:802-809
static size_t lexer_skip_escaped(struct slice text, size_t slash) {
    size_t next = slash + 1;
    if (next >= text.length)
        return next;
    return next + lexer_char_len(text, next);
}

// lexer.rs:811-813
size_t lexer_char_len(struct slice text, size_t pos) {
    if (pos >= text.length)
        return 1;
    uint32_t end = pos;
    next_code_point(text, &end);
    return end - pos;
}
