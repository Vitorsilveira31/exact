// ECMA-262 §12. Module declarations need cooked strings, delimiter pairs and byte offsets.
#include "ts-source.h"
#if CONTRACT_TS_IMPORTS

struct syntax_span ts_span(struct slice source, uint32_t start, uint32_t end) {
    uint32_t line = 1, column = 1;
    for (uint32_t i = 0; i < start; ++i) {
        if (source.at[i] == '\n') {
            line++;
            column = 1;
        } else {
            column++;
        }
    }
    uint32_t limit = start;
    while (limit < end && source.at[limit] != '\n')
        ++limit;
    if (limit < end && limit > start && source.at[limit - 1] == '\r')
        --limit;
    return syntax_span_at(line, column, column + (limit - start), 0);
}

static bool line_end(uint32_t c) {
    return c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029;
}

static bool word_start(uint32_t c) {
    return c == '$' || c == '_' || is_alphabetic(c);
}

static bool word_part(uint32_t c) {
    return word_start(c) || is_numeric(c) || c == 0x200c || c == 0x200d || (c >= 0x300 && c <= 0x36f);
}

static bool hex_escape(struct slice src, uint32_t *i, bool unicode, uint32_t *out) {
    bool braces = unicode && *i < src.length && src.at[*i] == '{';
    *i += braces;
    uint32_t n = 0, value = 0, count = unicode ? 4 : 2;
    while (*i < src.length && (braces || n < count)) {
        int digit = hex_digit((uint8_t)src.at[*i]);
        if (digit < 0)
            break;
        ++*i;
        n++;
        value = value * 16 + digit;
        if (value > 0x10ffff)
            return false;
    }
    if (braces ? (!n || *i >= src.length || src.at[(*i)++] != '}') : n != count)
        return false;
    *out = value;
    return true;
}

static bool escaped(struct slice src, uint32_t *i, struct builder *out) {
    if (*i == src.length)
        return false;
    uint32_t c = next_code_point(src, i);
    if (line_end(c)) {
        if (c == '\r' && *i < src.length && src.at[*i] == '\n')
            ++*i;
        return true;
    }
    switch (c) {
    case 'b': c = '\b'; break;
    case 'f': c = '\f'; break;
    case 'n': c = '\n'; break;
    case 'r': c = '\r'; break;
    case 't': c = '\t'; break;
    case 'v': c = '\v'; break;
    case '0': c = 0; break;
    case 'x':
    case 'u':
        TRY(hex_escape(src, i, c == 'u', &c));
        if (c >= 0xd800 && c <= 0xdbff && slice_starts(slice_from(src, *i), TEXT("\\u"))) {
            uint32_t after = *i + 2, low;
            if (hex_escape(src, &after, true, &low) && low >= 0xdc00 && low <= 0xdfff) {
                c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
                *i = after;
            }
        }
        if (c >= 0xd800 && c <= 0xdfff)
            c = 0xfffd;
        break;
    }
    put_code_point(out, c);
    return true;
}

static bool identifier(struct slice src, uint32_t *i, struct slice *text) {
    struct builder decoded = {};
    uint32_t from = *i;
    while (*i < src.length) {
        uint32_t next = *i;
        uint32_t c = next_code_point(src, &next);
        if (c == '\\') {
            put(&decoded, slice_range(src, from, *i));
            if (next == src.length || src.at[next++] != 'u')
                return false;
            TRY(hex_escape(src, &next, true, &c));
            if (!word_part(c))
                return false;
            put_code_point(&decoded, c);
            from = next;
        } else if (!word_part(c)) {
            break;
        }
        *i = next;
    }
    struct slice tail = slice_range(src, from, *i);
    if (!built(&decoded).length) {
        *text = tail;
    } else {
        put(&decoded, tail);
        *text = built(&decoded);
    }
    return true;
}

static bool begins_regexp(struct ts_tokens t) {
    if (!t.count)
        return true;
    const struct ts_token *last = t.at + t.count - 1;
    if (last->kind == TS_WORD)
        return slice_in(last->text, "return", "throw", "await", "yield", "case", "void", "typeof",
                        "delete", "in", "of", "instanceof", "else", "do", "default");
    if (last->kind != TS_PUNCT)
        return false;
    if (slice_is(last->text, ")") && last->mate != NONE && last->mate > 0)
        return slice_in(t.at[last->mate - 1].text, "if", "while", "for", "with");
    return !slice_in(last->text, ")", "]", "}", "++", "--", ".", "?.", "<", "`");
}

static bool regex_end(struct slice src, uint32_t *i) {
    bool set = false;
    while (*i < src.length) {
        uint32_t c = next_code_point(src, i);
        if (line_end(c))
            return false;
        if (c == '\\' && *i < src.length)
            next_code_point(src, i);
        else if (c == '[')
            set = true;
        else if (c == ']')
            set = false;
        else if (c == '/' && !set) {
            while (*i < src.length && is_ascii_letter((uint8_t)src.at[*i]))
                ++*i;
            return true;
        }
    }
    return false;
}

static bool quoted(struct slice src, uint32_t *i, char quote, struct slice *text, bool *interpolation) {
    struct builder out = {};
    while (*i < src.length) {
        uint32_t c = next_code_point(src, i);
        if (c == (uint32_t)quote) {
            *text = built(&out);
            return true;
        }
        if (quote == '`' && c == '$' && *i < src.length && src.at[*i] == '{') {
            *interpolation = true;
            *text = built(&out);
            return true;
        }
        if (c == '\\') {
            TRY(escaped(src, i, &out));
        } else {
            if (quote != '`' && (c == '\n' || c == '\r'))
                return false;
            if (c == '\r') {
                if (*i < src.length && src.at[*i] == '\n')
                    ++*i;
                c = '\n';
            }
            put_code_point(&out, c);
        }
    }
    return false;
}

static uint32_t punctuation(struct slice src, uint32_t at) {
    struct slice tail = slice_from(src, at);
    if (tail.length >= 3 && slice_in(slice_to(tail, 3), "===", "!==", "..."))
        return at + 3;
    if (tail.length >= 2 && slice_in(slice_to(tail, 2), "=>", "?.", "??", "==", "!=", "&&", "||", "++", "--"))
        return at + 2;
    return at + 1;
}

bool ts_lex(struct slice src, struct ts_tokens *tokens) {
    struct u32_list stack = {};
    bool resume = false;
    *tokens = (struct ts_tokens){};
    for (uint32_t i = 0; i < src.length;) {
        uint32_t start = i;
        uint32_t c = resume ? '`' : next_code_point(src, &i);
        enum ts_kind kind = TS_PUNCT;
        struct slice value = {};
        uint32_t mate = NONE;
        if (is_whitespace(c) || c == 0xfeff)
            continue;
        if (c == '/' && i < src.length && src.at[i] == '*') {
            uint32_t stop = slice_find(src, TEXT("*/"), i + 1);
            if (stop == NONE)
                return false;
            i = stop + 2;
            continue;
        }
        if ((c == '/' && i < src.length && src.at[i] == '/')
            || (start == 0 && c == '#' && i < src.length && src.at[i] == '!')) {
            while (i < src.length && !line_end(next_code_point(src, &i))) {}
            continue;
        }
        if (c == '\'' || c == '"' || c == '`') {
            bool interpolation = false;
            TRY(quoted(src, &i, (char)c, &value, &interpolation));
            if (interpolation || resume) {
                if (!resume) {
                    PUSH(&stack, tokens->count);
                    PUSH(tokens, {TS_PUNCT, TEXT("`"), start, start + 1, NONE});
                    start++;
                }
                if (value.length)
                    PUSH(tokens, {TS_QUASI, value, start, i - 1, NONE});
                resume = false;
                if (!interpolation) {
                    uint32_t opening = stack.at[--stack.count];
                    tokens->at[opening].mate = tokens->count;
                    PUSH(tokens, {TS_PUNCT, TEXT("`"), i - 1, i, opening});
                }
                continue;
            }
            kind = c == '`' ? TS_TEMPLATE : TS_STRING;
        } else if (word_start(c) || c == '\\') {
            i = start;
            TRY(identifier(src, &i, &value));
            kind = TS_WORD;
        } else if (is_ascii_digit(c)) {
            while (i < src.length && (is_ascii_alphanumeric((uint8_t)src.at[i]) || src.at[i] == '_'))
                i++;
            value = slice_range(src, start, i);
            kind = TS_NUMBER;
        } else if (c == '/' && begins_regexp(*tokens)) {
            TRY(regex_end(src, &i));
            value = slice_range(src, start, i);
            kind = TS_REGEX;
        } else {
            if (c < 128)
                i = punctuation(src, start);
            value = slice_range(src, start, i);
            if (c == '{' || c == '[' || c == '(') {
                PUSH(&stack, tokens->count);
            } else if (c == '}' || c == ']' || c == ')') {
                if (!stack.count)
                    return false;
                mate = stack.at[--stack.count];
                if (!ts_is(*tokens, mate, c == '}' ? "{" : c == ']' ? "[" : "("))
                    return false;
                tokens->at[mate].mate = tokens->count;
                resume = stack.count && ts_is(*tokens, stack.at[stack.count - 1], "`");
            }
        }
        PUSH(tokens, {kind, value, start, i, mate});
    }
    return !stack.count;
}
#endif
