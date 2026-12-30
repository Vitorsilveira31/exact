// contract/cli/src/grants/literals.rs
#include "../driver.h"

static const struct slice BEFORE_REGEX_1[] = {
    TEXT("return"), TEXT("typeof"), TEXT("case"), TEXT("do"),    TEXT("else"),  TEXT("in"),    TEXT("of"),
    TEXT("new"),    TEXT("delete"), TEXT("void"), TEXT("throw"), TEXT("yield"), TEXT("await"),
};
static const struct slice_list BEFORE_REGEX = {(void *)BEFORE_REGEX_1, 13, 0};
static const struct slice CONTROL_1[] = {TEXT("if"), TEXT("while"), TEXT("for"), TEXT("with")};
const struct slice_list CONTROL = {(void *)CONTROL_1, 4, 0};

// The characters of `text`.
static struct scalar_list literals_chars(struct slice text) {
    struct scalar_list s = {};
    for (uint32_t at = 0; at < text.length;)
        PUSH(&s, next_code_point(text, &at));
    return s;
}

// The text of the characters from `from` up to `to`.
static struct slice literals_text(struct scalar_list s, size_t from, size_t to) {
    struct builder b = {};
    for (size_t k = from; k < to; k++)
        put_code_point(&b, s.at[k]);
    return built(&b);
}

// Whether the character at `at` is `c`; false past the end.
static bool literals_is_at(struct scalar_list s, size_t at, uint32_t c) {
    return at < s.count && s.at[at] == c;
}

// Whether the character `c` is one a Rust or TypeScript identifier may hold.
static bool literals_ident(uint32_t c) {
    return is_alphanumeric(c) || c == '_' || c == '$';
}

// Whether `c` is an identifier character; false for none (`None`, a last character not yet read).
static bool literals_ident_at(int64_t c) {
    return c >= 0 && literals_ident((uint32_t)c);
}

// Whether `c` is one of the ASCII characters of `set`; false for none.
static bool literals_in(const char *set, int64_t c) {
    for (const char *p = set; *p; p++)
        if (*p == c)
            return true;
    return false;
}

// Whether the characters are exactly the ASCII `word`.
static bool literals_chars_are(struct scalar_list chars, struct slice word) {
    if (chars.count != word.length)
        return false;
    for (uint32_t k = 0; k < word.length; k++)
        if (chars.at[k] != (unsigned char)word.at[k])
            return false;
    return true;
}

// Whether the characters are one of the ASCII `words`.
static bool literals_in_words(struct scalar_list chars, struct slice_list words) {
    EACH (word, words)
        if (literals_chars_are(chars, *word))
            return true;
    return false;
}

// Whether the text at `j` is a raw string's opening quote or hash.
static bool literals_raw_at(struct scalar_list s, size_t j) {
    return literals_is_at(s, j, '"') || literals_is_at(s, j, '#');
}

// Whether the line of the signature that ends before `at` is `fn grants` of a grant provider.
static bool literals_grants_line(struct scalar_list s, size_t at) {
    size_t end = at;
    while (end > 0 && is_whitespace(s.at[end - 1]))
        end--;
    if (end == 0)
        return false;
    end--;
    size_t start = end;
    while (start > 0 && s.at[start - 1] != '\n')
        start--;
    struct builder prefix = {};
    for (size_t k = start; k <= end; k++)
        if (!is_whitespace(s.at[k]))
            put_code_point(&prefix, s.at[k]);
    struct slice signature = built(&prefix);
    if (slice_starts(signature, TEXT("pub")))
        signature = slice_from(signature, 3);
    return slice_is(signature, "fngrants(&self)->&str{") || slice_is(signature, "fngrants()->&'staticstr{");
}

// The text of a quoted literal from `*i` (its quote) to past its close; false when it does not close.
static bool literals_quoted(struct scalar_list s, bool typescript, size_t *i, struct slice *text) {
    uint32_t q = s.at[*i];
    size_t start = *i + 1;
    (*i)++;
    while (*i < s.count && s.at[*i] != q) {
        if (s.at[*i] == '\\')
            (*i)++;
        else if (s.at[*i] == '\n' && typescript)
            return false;
        (*i)++;
    }
    if (*i >= s.count)
        return false;
    (*i)++;
    *text = literals_text(s, start, *i - 1);
    return true;
}

// A template's text from `*i` to its close or its next `${`, pushed as a literal; whether it closed.
// None when it never closes.
static struct bool_option literals_template(struct scalar_list s, bool typescript, size_t *i,
                                            struct lit_list *lits, struct paren_list *parens, bool grant) {
    size_t start = *i;
    while (*i < s.count && s.at[*i] != '`' && !(s.at[*i] == '$' && literals_is_at(s, *i + 1, '{')))
        *i += s.at[*i] == '\\' ? 2 : 1;
    if (*i >= s.count)
        return (struct bool_option){};
    struct slice text = literals_text(s, start, *i);
    if (s.at[*i] == '`') {
        (*i)++;
        bool joined = literals_joined(s, *i, typescript, parens, text);
        grant = grant && literals_ends_grant(s, *i, typescript);
        PUSH(lits, {text, joined, grant});
        return (struct bool_option){true, true};
    }
    *i += 2;
    PUSH(lits, {text, true, false});
    return (struct bool_option){true, false};
}

// Past the escape of a grant literal: the next character of `s` at `*k`, moved past; false at the end.
static bool literals_next(struct scalar_list s, size_t *k, uint32_t *c) {
    if (*k >= s.count)
        return false;
    *c = s.at[(*k)++];
    return true;
}

// Whether `c` is a Unicode scalar value, which `char::from_u32` accepts.
static bool literals_is_scalar(uint32_t c) {
    return c <= 0x10FFFF && !(c >= 0xD800 && c <= 0xDFFF);
}

// Whether a key character of a grant line, the letters, digits, `.`, `-` and `_`.
static bool literals_key_char(uint32_t c) {
    return is_alphanumeric(c) || c == '.' || c == '-' || c == '_';
}

// The byte past the key characters of `t` from `from`.
static uint32_t literals_key_end(struct slice t, uint32_t from) {
    uint32_t end = from;
    while (end < t.length) {
        uint32_t next = end;
        if (!literals_key_char(next_code_point(t, &next)))
            break;
        end = next;
    }
    return end;
}

// Whether the last character of `a` is white space.
static bool literals_ends_in_white(struct slice a) {
    uint32_t at = 0, last = 0;
    while (at < a.length)
        last = next_code_point(a, &at);
    return is_whitespace(last);
}

// The key of one `family` occurrence at `at` in a literal `t`, appended to `keys`; `uncertain` is set
// when the occurrence may be a grant line that is not read.
static void literals_key_at(struct slice t, uint32_t at, struct slice family, struct slice name, bool joined,
                            struct slice_list *keys, bool *uncertain) {
    // A grant line begins the literal, or follows white space or an escape (`\n`).
    struct slice head = slice_range(t, 0, at);
    bool begins = head.length == 0 || literals_ends_in_white(head) || slice_ends(head, TEXT("\\n"))
                  || slice_ends(head, TEXT("\\t"));
    if (!begins)
        return;
    uint32_t device_end = literals_key_end(t, at + family.length);
    struct slice device = slice_range(t, at + family.length, device_end);
    struct slice after = slice_from(t, device_end);
    if (after.length == 0 && joined) {
        *uncertain = true;
        return;
    }
    if (!slice_equal(device, name))
        return;
    if (after.length == 0 || (after.at[0] != ' ' && after.at[0] != '\t')) {
        *uncertain = true;
        return;
    }
    uint32_t skip = 1;
    while (skip < after.length && (after.at[skip] == ' ' || after.at[skip] == '\t'))
        skip++;
    struct slice spelled = slice_from(after, skip);
    uint32_t key_end = literals_key_end(spelled, 0);
    struct slice key = slice_range(spelled, 0, key_end);
    struct slice end = slice_from(spelled, key_end);
    bool certain = key.length && key.at[key.length - 1] != '.' && !(end.length == 0 && joined);
    if (certain && end.length) {
        uint32_t at_end = 0;
        uint32_t first = next_code_point(end, &at_end);
        certain = is_whitespace(first) || first == '\\';
    }
    if (!certain) {
        *uncertain = true;
        return;
    }
    PUSH(keys, key);
}

// The index of each `family` occurrence in `t`, from the first; an empty family matches at every
// character boundary, as Rust's `match_indices` does.
static void literals_key_matches(struct slice t, struct slice family, struct slice name, bool joined,
                                 struct slice_list *keys, bool *uncertain) {
    uint32_t from = 0;
    while (from <= t.length) {
        uint32_t at = family.length ? slice_find(t, family, from) : from;
        if (at == NONE)
            return;
        literals_key_at(t, at, family, name, joined, keys, uncertain);
        if (family.length) {
            from = at + family.length;
            continue;
        }
        if (from == t.length)
            return;
        from++;
        while (from < t.length && (t.at[from] & 0xC0) == 0x80)
            from++;
    }
}

// literals.rs:282-562
struct lit_list_option literals(struct slice text, bool typescript) {
    struct scalar_list s = literals_chars(text);
    size_t n = s.count;
    struct lit_list lits = {};
    // Each template `${` open: the depth of braces inside it.
    struct size_list holes = {};
    // Each `(` open, and whether the last significant character closed a control word's condition.
    struct paren_list parens = {};
    bool after_control = false;
    // The last significant character of code, the word it ends, and the word before the last
    // punctuation (`concat` at `concat!(`).
    int64_t last = -1;
    struct scalar_list word = {}, before = {};
    // `last` ends `++` or `--`: an operand's postfix, after which `/` divides.
    bool postfix = false;
    size_t i = 0;
    // The depth of braces, and the start of the grant provider's `fn grants` signature (`ts_grant`).
    size_t depth = 0;
    struct size_option grant_value = {};
    // A Rust item under a `cfg` that names `test` (not `not(test)`) is not the provider a build
    // links: the depth its body opened at while inside one (`usize::MAX` for a whole file), and
    // whether such an attribute waits for its item's body.
    struct size_option test_item = {};
    bool test_attribute = false;
    while (i < n) {
        uint32_t c = s.at[i];
        if (c == '/' && literals_is_at(s, i + 1, '/')) {
            while (i < n && !(literals_line_terminator(s.at[i]) && (typescript || s.at[i] == '\n')))
                i++;
            continue;
        }
        if (c == '/' && literals_is_at(s, i + 1, '*')) {
            struct size_option end = literals_block_comment_end(s, i, typescript);
            if (!end.some)
                return (struct lit_list_option){};
            i = end.value;
            continue;
        }
        if (typescript && c == '/') {
            bool keyword = after_control || literals_in_words(word, BEFORE_REGEX);
            bool operand_before = (last < 0 || literals_in("(,=:[!&|?{};+-*%<>~^}", last)) && !postfix;
            if (operand_before || keyword) {
                // After a `}` a block's end begins a regex and an object's or a function
                // expression's divides: which, this does not model.
                if (last == '}' && !keyword)
                    return (struct lit_list_option){};
                struct size_option end = literals_regex_end(s, i);
                if (!end.some)
                    return (struct lit_list_option){};
                i = end.value;
                last = '"';
                word.count = 0;
                continue;
            }
        }
        if (!is_whitespace(c))
            after_control = false;
        // A raw string (`r"…"`, `r#"…"#`, `br"…"`, `cr"…"`), or a raw identifier.
        bool after_ident = i > 0 && literals_ident(s.at[i - 1]);
        if (!typescript && !after_ident
            && ((c == 'r' && literals_raw_at(s, i + 1))
                || ((c == 'b' || c == 'c') && literals_is_at(s, i + 1, 'r') && literals_raw_at(s, i + 2))))
            return (struct lit_list_option){};
        if (typescript && c == 'e' && depth == 0 && parens.count == 0 && holes.count == 0
            && !(i > 0 && literals_ident(s.at[i - 1])) && last != '.') {
            struct size_option value = literals_ts_grant_value(s, i);
            if (!value.some)
                value = grant_value;
            grant_value = value;
        }
        bool ts_grant = grant_value.some && grant_value.value == i;
        // An attribute's `#`, `!` and `[` may have white space and comments between them.
        struct size_option bang = {};
        if (!typescript && c == '#')
            bang = literals_rust_token(s, i + 1);
        bool inner = bang.some && literals_is_at(s, bang.value, '!');
        struct size_option open = bang;
        if (bang.some && inner)
            open = literals_rust_token(s, bang.value + 1);
        if (open.some && literals_is_at(s, open.value, '[')) {
            struct slice_option attribute = literals_rust_attribute(s, open.value + 1);
            if (!attribute.some)
                return (struct lit_list_option){};
            // Only the whole predicate `not(test)` is a production build's; any other `cfg(...)` or
            // `cfg_attr(...)` naming `test` (except `cfg_attr(test, ...)`, which is a no-op in production
            // builds) withholds its item's grants.
            struct slice a = attribute.value;
            bool test = (slice_starts(a, TEXT("cfg("))
                         || (slice_starts(a, TEXT("cfg_attr(")) && !slice_starts(a, TEXT("cfg_attr(test,"))))
                        && slice_contains(a, TEXT("test")) && !slice_is(a, "cfg(not(test))");
            if (!inner) {
                test_attribute = test_attribute || test;
            } else if (test && !test_item.some) {
                // An inner attribute is its enclosing item's: the rest of the body it is in, or the
                // whole file at its top.
                test_item = (struct size_option){true, depth > 0 ? depth - 1 : SIZE_MAX};
            }
        }
        switch (c) {
        case '"': {
            bool grant = typescript ? ts_grant : (!test_item.some && literals_grants_line(s, i));
            struct slice text_of;
            if (!literals_quoted(s, typescript, &i, &text_of))
                return (struct lit_list_option){};
            grant = grant && literals_ends_grant(s, i, typescript);
            bool joined = literals_joined(s, i, typescript, &parens, text_of);
            PUSH(&lits, {text_of, joined, grant});
            last = '"';
            word.count = 0;
            continue;
        }
        case '\'':
            if (typescript) {
                struct slice text_of;
                if (!literals_quoted(s, typescript, &i, &text_of))
                    return (struct lit_list_option){};
                bool grant = ts_grant && literals_ends_grant(s, i, typescript);
                bool joined = literals_joined(s, i, typescript, &parens, text_of);
                PUSH(&lits, {text_of, joined, grant});
                last = '"';
                word.count = 0;
                continue;
            }
            // A Rust character (`'"'`, `'\''`), else a lifetime.
            if (literals_is_at(s, i + 1, '\\')) {
                // Past the escaped character, which may itself be `'`.
                if (i + 3 > n)
                    return (struct lit_list_option){};
                size_t close = SIZE_MAX;
                for (size_t k = 0; k < 12 && i + 3 + k < n; k++)
                    if (s.at[i + 3 + k] == '\'') {
                        close = k;
                        break;
                    }
                if (close == SIZE_MAX)
                    return (struct lit_list_option){};
                i += close + 4;
            } else if (literals_is_at(s, i + 2, '\'')) {
                i += 3;
            } else {
                i += 1;
            }
            last = '\'';
            word.count = 0;
            continue;
        case '(': {
            enum join joins = JOIN_NO;
            if (!typescript && last == '!') {
                if (literals_chars_are(before, TEXT("concat")))
                    joins = JOIN_ALL;
                else if (literals_chars_are(before, TEXT("format")))
                    joins = JOIN_FORMAT;
            }
            PUSH(&parens, {literals_in_words(word, CONTROL), joins});
            break;
        }
        case ')': {
            struct paren *closed = POP(&parens);
            after_control = closed && closed->control;
            break;
        }
        case '`':
            if (typescript) {
                i++;
                struct bool_option closed = literals_template(s, typescript, &i, &lits, &parens, ts_grant);
                if (!closed.some)
                    return (struct lit_list_option){};
                if (!closed.value)
                    PUSH(&holes, 0);
                last = '"';
                word.count = 0;
                continue;
            }
            break;
        case '{': {
            bool opens_test = test_attribute && !test_item.some;
            test_attribute = false;
            if (opens_test)
                test_item = (struct size_option){true, depth};
            depth++;
            size_t *hole = LAST(holes);
            if (hole)
                (*hole)++;
            break;
        }
        case ';':
            if (!typescript)
                test_attribute = false;
            break;
        case '}': {
            size_t *hole = LAST(holes);
            if (hole && *hole == 0) {
                holes.count--;
                i++;
                struct bool_option closed = literals_template(s, typescript, &i, &lits, &parens, false);
                if (!closed.some)
                    return (struct lit_list_option){};
                if (!closed.value)
                    PUSH(&holes, 0);
                last = '"';
                word.count = 0;
                continue;
            }
            depth = depth > 0 ? depth - 1 : 0;
            if (test_item.some && test_item.value == depth)
                test_item = (struct size_option){};
            if (hole)
                (*hole)--;
            break;
        }
        case '[':
            if (typescript)
                depth++;
            break;
        case ']':
            if (typescript)
                depth = depth > 0 ? depth - 1 : 0;
            break;
        default:
            break;
        }
        if (!is_whitespace(c)) {
            if (literals_ident(c)) {
                if (!literals_ident_at(last))
                    word.count = 0;
                PUSH(&word, c);
            } else if (word.count) {
                before = word;
                word = (struct scalar_list){};
            }
            postfix = (c == '+' || c == '-') && last == c && i > 0 && s.at[i - 1] == c;
            last = c;
        }
        i++;
    }
    if (holes.count)
        return (struct lit_list_option){};
    return (struct lit_list_option){true, lits};
}

// literals.rs:565-624
struct slice_option literals_decode_grant(struct slice text, bool typescript) {
    struct scalar_list s = literals_chars(text);
    struct builder out = {};
    size_t k = 0;
    while (k < s.count) {
        uint32_t c = s.at[k++];
        if (c != '\\') {
            put_code_point(&out, c);
            continue;
        }
        uint32_t e;
        if (!literals_next(s, &k, &e))
            return (struct slice_option){};
        if (e == 'n')
            put_code_point(&out, '\n');
        else if (e == 'r')
            put_code_point(&out, '\r');
        else if (e == 't')
            put_code_point(&out, '\t');
        else if (e == '0' && (!typescript || !(k < s.count && is_ascii_digit(s.at[k]))))
            put_code_point(&out, '\0');
        else if (e == 'b' && typescript)
            put_code_point(&out, '\b');
        else if (e == 'f' && typescript)
            put_code_point(&out, '\f');
        else if (e == 'v' && typescript)
            put_code_point(&out, '\v');
        else if (e == 'x') {
            uint32_t hi, lo;
            if (!literals_next(s, &k, &hi) || hex_digit(hi) < 0)
                return (struct slice_option){};
            if (!literals_next(s, &k, &lo) || hex_digit(lo) < 0)
                return (struct slice_option){};
            uint32_t value = 16 * (uint32_t)hex_digit(hi) + (uint32_t)hex_digit(lo);
            if (!typescript && value > 0x7f)
                return (struct slice_option){};
            put_code_point(&out, value);
        } else if (e == 'u' && literals_is_at(s, k, '{')) {
            k++;
            uint32_t value = 0, digits = 0;
            while (k < s.count && s.at[k] != '}') {
                uint32_t d = s.at[k++];
                if (d == '_' && !typescript)
                    continue;
                if (hex_digit(d) < 0 || value > (UINT32_MAX - (uint32_t)hex_digit(d)) / 16)
                    return (struct slice_option){};
                value = 16 * value + (uint32_t)hex_digit(d);
                digits++;
            }
            if (!literals_is_at(s, k, '}') || digits == 0 || (!typescript && digits > 6))
                return (struct slice_option){};
            k++;
            if (!literals_is_scalar(value))
                return (struct slice_option){};
            put_code_point(&out, value);
        } else if (e == 'u' && typescript) {
            uint32_t value = 0;
            for (int j = 0; j < 4; j++) {
                uint32_t d;
                if (!literals_next(s, &k, &d) || hex_digit(d) < 0)
                    return (struct slice_option){};
                value = 16 * value + (uint32_t)hex_digit(d);
            }
            if (!literals_is_scalar(value))
                return (struct slice_option){};
            put_code_point(&out, value);
        } else if (e == '\r' || e == '\n') {
            if (e == '\r' && literals_is_at(s, k, '\n'))
                k++;
            if (!typescript)
                while (k < s.count && is_ascii_space(s.at[k]))
                    k++;
        } else if (typescript && literals_line_terminator(e)) {
            continue;
        } else if (e == '\\' || e == '\'' || e == '"' || (typescript && !is_ascii_digit(e))) {
            put_code_point(&out, e);
        } else {
            return (struct slice_option){};
        }
    }
    return (struct slice_option){true, built(&out)};
}

// literals.rs:631-683
struct slice_list_option literals_keys(struct lit_list lits, struct slice line) {
    uint32_t cut = 0;
    for (uint32_t k = 0; k < line.length; k++)
        if (line.at[k] == '.') {
            cut = k + 1;
            break;
        }
    struct slice family = slice_range(line, 0, cut);
    struct slice name = slice_from(line, cut);
    struct slice_list keys = {};
    bool uncertain = false;
    EACH (lit, lits)
        literals_key_matches(lit->text, family, name, lit->joined, &keys, &uncertain);
    if (keys.count == 0 && uncertain)
        return (struct slice_list_option){};
    return (struct slice_list_option){true, keys};
}
