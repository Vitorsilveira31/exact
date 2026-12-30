// contract/cli/src/grants/literals.rs
#include "../driver.h"

static bool literals_rust_white_space(uint32_t c);

// Whether the character at `i` is `c`; false past the end.
static bool literals_at(struct scalar_list s, size_t i, uint32_t c) {
    return i < s.count && s.at[i] == c;
}

// The index past `word` when the text at `at` is `word` and no letter, digit, `_` or `$` follows it.
static struct size_option literals_word(struct scalar_list s, size_t at, struct slice word) {
    size_t end = at + word.length;
    if (end > s.count)
        return (struct size_option){};
    for (uint32_t k = 0; k < word.length; k++)
        if (s.at[at + k] != (unsigned char)word.at[k])
            return (struct size_option){};
    if (end < s.count && (is_alphanumeric(s.at[end]) || s.at[end] == '_' || s.at[end] == '$'))
        return (struct size_option){};
    return (struct size_option){true, end};
}

// The index past `word` at `at` and the white space and comments after it, as TypeScript reads them.
static struct size_option literals_after_word(struct scalar_list s, size_t at, struct slice word) {
    struct size_option end = literals_word(s, at, word);
    if (!end.some)
        return end;
    struct size_bool_pair_option next = literals_tail(s, end.value, true);
    if (!next.some)
        return (struct size_option){};
    return (struct size_option){true, next.value.first};
}

// literals.rs:54-76
struct size_option literals_regex_end(struct scalar_list s, size_t i) {
    bool in_class = false;
    i++;
    for (;;) {
        if (i >= s.count)
            return (struct size_option){};
        uint32_t c = s.at[i];
        if (literals_line_terminator(c))
            return (struct size_option){};
        if (c == '/' && !in_class)
            break;
        if (c == '\\')
            i++;
        else if (c == '[')
            in_class = true;
        else if (c == ']')
            in_class = false;
        i++;
    }
    i++;
    while (i < s.count && is_alphanumeric(s.at[i]))
        i++;
    return (struct size_option){true, i};
}

// literals.rs:80-82
bool literals_line_terminator(uint32_t c) {
    return c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029;
}

// literals.rs:86-105
struct size_option literals_block_comment_end(struct scalar_list s, size_t i, bool typescript) {
    int depth = 0;
    for (;;) {
        if (i + 1 >= s.count)
            return (struct size_option){};
        if (s.at[i] == '/' && s.at[i + 1] == '*' && (depth == 0 || !typescript)) {
            depth++;
            i += 2;
        } else if (s.at[i] == '*' && s.at[i + 1] == '/') {
            depth--;
            i += 2;
            if (depth == 0)
                return (struct size_option){true, i};
        } else {
            i++;
        }
    }
}

// literals.rs:109-123
// Rust's white space: Unicode `Pattern_White_Space`, which holds both directional marks and lacks
// the other spaces `char::is_whitespace` accepts.
static bool literals_rust_white_space(uint32_t c) {
    return c == '\t' || c == '\n' || c == 0x0B || c == 0x0C || c == '\r' || c == ' ' || c == 0x85
           || c == 0x200E || c == 0x200F || c == 0x2028 || c == 0x2029;
}

// literals.rs:127-141
struct size_option literals_rust_token(struct scalar_list s, size_t i) {
    for (;;) {
        if (literals_at(s, i, '/') && literals_at(s, i + 1, '/')) {
            while (i < s.count && s.at[i] != '\n')
                i++;
        } else if (literals_at(s, i, '/') && literals_at(s, i + 1, '*')) {
            struct size_option end = literals_block_comment_end(s, i, false);
            if (!end.some)
                return end;
            i = end.value;
        } else if (i < s.count && literals_rust_white_space(s.at[i])) {
            i++;
        } else {
            return (struct size_option){true, i};
        }
    }
}

// literals.rs:146-179
struct slice_option literals_rust_attribute(struct scalar_list s, size_t i) {
    struct builder text = {};
    size_t depth = 0;
    for (;;) {
        if (i >= s.count)
            return (struct slice_option){};
        uint32_t c = s.at[i];
        if (c == '/' && literals_at(s, i + 1, '/')) {
            while (i < s.count && s.at[i] != '\n')
                i++;
            if (i >= s.count)
                return (struct slice_option){};
        } else if (c == '/' && literals_at(s, i + 1, '*')) {
            struct size_option end = literals_block_comment_end(s, i, false);
            if (!end.some)
                return (struct slice_option){};
            i = end.value;
        } else if (c == '"') {
            // A string's text is the attribute's, with its escapes.
            size_t close = i + 1;
            for (;;) {
                if (close >= s.count)
                    return (struct slice_option){};
                if (s.at[close] == '"')
                    break;
                close += 1 + (s.at[close] == '\\');
            }
            for (size_t k = i; k <= close; k++)
                put_code_point(&text, s.at[k]);
            i = close + 1;
        } else if (c == ']' && depth == 0) {
            return (struct slice_option){true, built(&text)};
        } else {
            if (c == '[')
                depth++;
            else if (c == ']')
                depth--;
            if (!literals_rust_white_space(c))
                put_code_point(&text, c);
            i++;
        }
    }
}

// literals.rs:185-204
bool literals_joined(struct scalar_list s, size_t j, bool typescript, struct paren_list *parens,
                     struct slice text) {
    struct paren *last = LAST(*parens);
    if (last && last->joins == JOIN_FORMAT) {
        last->joins = JOIN_NO;
        return slice_contains(text, TEXT("{"));
    }
    EACH (p, *parens)
        if (p->joins == JOIN_ALL)
            return true;
    struct size_bool_pair_option next = literals_tail(s, j, typescript);
    if (!next.some)
        return true;
    size_t at = next.value.first;
    if (literals_at(s, at, '+'))
        return true;
    if (literals_at(s, at, '"'))
        return !(typescript && next.value.second);
    if (literals_at(s, at, '\'') || literals_at(s, at, '`'))
        return typescript && !next.value.second;
    return false;
}

// literals.rs:206-229
struct size_bool_pair_option literals_tail(struct scalar_list s, size_t j, bool typescript) {
    bool broke_line = false;
    for (;;) {
        while (j < s.count && is_whitespace(s.at[j])) {
            broke_line |= literals_line_terminator(s.at[j]);
            j++;
        }
        if (literals_at(s, j, '/') && literals_at(s, j + 1, '/')) {
            while (j < s.count && !(literals_line_terminator(s.at[j]) && (typescript || s.at[j] == '\n')))
                j++;
        } else if (literals_at(s, j, '/') && literals_at(s, j + 1, '*')) {
            struct size_option end = literals_block_comment_end(s, j, typescript);
            if (!end.some)
                return (struct size_bool_pair_option){};
            for (size_t k = j; k < end.value; k++)
                broke_line |= literals_line_terminator(s.at[k]);
            j = end.value;
        } else {
            return (struct size_bool_pair_option){true, {j, broke_line}};
        }
    }
}

// literals.rs:231-255
bool literals_ends_grant(struct scalar_list s, size_t at, bool typescript) {
    struct size_bool_pair_option next = literals_tail(s, at, typescript);
    if (!next.some)
        return false;
    at = next.value.first;
    if (!typescript)
        return literals_at(s, at, '}');
    if (at >= s.count || literals_at(s, at, ';'))
        return true;
    if (!next.value.second)
        return false;
    // A following declaration ends the TypeScript initializer by automatic
    // semicolon insertion. Punctuation could extend the initializer.
    struct builder keyword = {};
    for (size_t k = at; k < s.count && (is_alphanumeric(s.at[k]) || s.at[k] == '_' || s.at[k] == '$'); k++)
        put_code_point(&keyword, s.at[k]);
    return slice_in(built(&keyword), "const", "let", "var", "function", "class", "export", "import",
                    "interface", "type");
}

// literals.rs:257-277
struct size_option literals_ts_grant_value(struct scalar_list s, size_t at) {
    struct size_option p = literals_after_word(s, at, TEXT("export"));
    if (!p.some)
        return p;
    p = literals_after_word(s, p.value, TEXT("const"));
    if (!p.some)
        return p;
    p = literals_after_word(s, p.value, TEXT("grants"));
    if (!p.some)
        return p;
    if (literals_at(s, p.value, ':')) {
        struct size_bool_pair_option type = literals_tail(s, p.value + 1, true);
        if (!type.some)
            return (struct size_option){};
        p = literals_after_word(s, type.value.first, TEXT("string"));
        if (!p.some)
            return p;
    }
    if (!literals_at(s, p.value, '='))
        return (struct size_option){};
    struct size_bool_pair_option value = literals_tail(s, p.value + 1, true);
    if (!value.some)
        return (struct size_option){};
    return (struct size_option){true, value.value.first};
}
