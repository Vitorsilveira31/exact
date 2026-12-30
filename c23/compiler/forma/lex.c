// forma/src/lex.rs
#include "forma.h"

static bool lex_opens_quote(struct slice before);
static bool lex_name_char(uint32_t c);
static struct slice lex_strip_comment(struct slice raw);

// lex.rs:24-59
struct lex_line_list_forma_diagnostic_list_pair lex_lines_with_comments(
    struct slice src, void (*on_comment)(void *context, uint32_t, struct slice), void *context) {
    struct lex_line_list out = {};
    struct forma_diagnostic_list errors = {};
    struct slice_list lines = slice_lines(src);
    for (uint32_t i = 0; i < lines.count; i++) {
        uint32_t line = i + 1;
        struct slice_slice_option_pair split = lex_split_comment(lines.at[i]);
        struct slice body = slice_trim_end(split.first);
        struct slice text = slice_trim_start_of(body, TEXT(" "));
        if (!text.length)
            continue;
        size_t indent = body.length - text.length;
        if (slice_starts(text, TEXT("\t"))) {
            PUSH(&errors,
                 forma_diagnostic_new(TEXT("forma-indent"), TEXT("indent with spaces, as Contract does"),
                                      line, (uint32_t)indent + 1));
            continue;
        }
        if (split.second.some)
            on_comment(context, line, slice_trim_end(split.second.value));
        PUSH(&out, {.indent = indent, .text = text, .line = line, .col = (uint32_t)indent + 1});
    }
    return (struct lex_line_list_forma_diagnostic_list_pair){out, errors};
}

// lex.rs:63-68
// Whether a `'` after `before` opens a string: at the start of a token (after a space, `=`, `(`,
// `,` or `:`), not inside a word (`People's`).
static bool lex_opens_quote(struct slice before) {
    uint32_t c = slice_last(before);
    return c == NONE || is_whitespace(c) || c == '=' || c == '(' || c == ',' || c == ':';
}

// lex.rs:70-72
static bool lex_name_char(uint32_t c) {
    return is_ascii_alphanumeric(c) || c == '-' || c == '_' || c == '.';
}

// lex.rs:71-106
// Rewrite whole names outside strings, hex colours and function names.
struct slice lex_rewrite_names(struct slice text, struct slice_option (*named)(void *context, struct slice),
                               void *context) {
    struct builder out = {};
    uint32_t at = 0, quote = NONE;
    while (at < text.length) {
        uint32_t start = at;
        uint32_t c = next_code_point(text, &at);
        if (quote != NONE) {
            put_code_point(&out, c);
            if (c == '\\') {
                if (at < text.length)
                    put_code_point(&out, next_code_point(text, &at));
            } else if (c == quote) {
                quote = NONE;
            }
            continue;
        }
        if (c == '"' || (c == '\'' && lex_opens_quote(built(&out))))
            quote = c;
        else if (lex_name_char(c)) {
            uint32_t end = start;
            while (end < text.length && lex_name_char((uint8_t)text.at[end]))
                end++;
            struct slice word = slice_range(text, start, end);
            struct slice tail = slice_from(text, end);
            struct slice_option replacement = {};
            if (!slice_ends(built(&out), TEXT("#")) && !slice_starts(tail, TEXT("(")))
                replacement = named(context, word);
            put(&out, replacement.some ? replacement.value : word);
            at = end;
            continue;
        }
        put_code_point(&out, c);
    }
    return built(&out);
}

// lex.rs:110-113
// A raw line's code and its comment (from `//`, as written), split where [`strip_comment`] cuts it.
struct slice_slice_option_pair lex_split_comment(struct slice raw) {
    struct slice body = lex_strip_comment(raw);
    return (struct slice_slice_option_pair){body, {body.length < raw.length, slice_from(raw, body.length)}};
}

// lex.rs:117-141
// The line up to a `//` outside a string (either quote) and outside parentheses (so a URL in
// `icon(svg "…")` or `url(…)` keeps its slashes).
static struct slice lex_strip_comment(struct slice raw) {
    size_t depth = 0;
    uint32_t quote = NONE;
    bool escaped = false;
    for (uint32_t i = 0; i < raw.length; i++) {
        if (escaped) {
            escaped = false;
            continue;
        }
        bool quoted = quote != NONE;
        char b = raw.at[i];
        if (b == '\\' && quoted) {
            escaped = true;
        } else if ((b == '"' || b == '\'')
                   && (quote == (uint32_t)b
                       || (!quoted && (b == '"' || lex_opens_quote(slice_to(raw, i)))))) {
            quote = quoted ? NONE : (uint32_t)b;
        } else if (b == '(' && !quoted) {
            depth++;
        } else if (b == ')' && !quoted) {
            depth = depth ? depth - 1 : 0;
        } else if (b == '/' && !quoted && depth == 0 && i + 1 < raw.length && raw.at[i + 1] == '/') {
            return slice_to(raw, i);
        }
    }
    return raw;
}

// lex.rs:145-163
// Split `text` at the first top-level `sep` (outside parentheses and strings).
struct slice_slice_pair_option lex_split_top(struct slice text, uint32_t sep) {
    size_t depth = 0;
    bool quoted = false, escaped = false;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (escaped) {
            escaped = false;
            continue;
        }
        if (c == '\\' && quoted) {
            escaped = true;
        } else if (c == '"') {
            quoted = !quoted;
        } else if (c == '(' && !quoted) {
            depth++;
        } else if (c == ')' && !quoted) {
            depth = depth ? depth - 1 : 0;
        } else if (c == sep && !quoted && depth == 0) {
            return (struct slice_slice_pair_option){true, {slice_to(text, at), slice_from(text, i)}};
        }
    }
    return (struct slice_slice_pair_option){};
}

// lex.rs:167-199
// The byte offsets of each top-level word of `text` (separated by spaces outside parentheses and
// strings).
struct size_slice_pair_list lex_words(struct slice text) {
    struct size_slice_pair_list out = {};
    size_t depth = 0;
    uint32_t quote = NONE, start = 0;
    bool started = false, escaped = false;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (escaped) {
            escaped = false;
            continue;
        }
        bool quoted = quote != NONE;
        // Either quote opens a string, which only its own closes.
        if (c == '\\' && quoted) {
            escaped = true;
        } else if ((c == '"' || c == '\'')
                   && (quote == c || (!quoted && (c == '"' || lex_opens_quote(slice_to(text, at)))))) {
            quote = quoted ? NONE : c;
        } else if (c == '(' && !quoted) {
            depth++;
        } else if (c == ')' && !quoted) {
            depth = depth ? depth - 1 : 0;
        } else if (c == ' ' && !quoted && depth == 0) {
            if (started)
                PUSH(&out, {start, slice_range(text, start, at)});
            started = false;
            continue;
        }
        if (!started) {
            started = true;
            start = at;
        }
    }
    if (started)
        PUSH(&out, {start, slice_from(text, start)});
    return out;
}

// lex.rs:203-211
// `a = b` as `a=b`: Contract's `=` is its own token, so spaces around it say nothing.
struct slice lex_tight_equals(struct slice text) {
    struct slice_list parts = slice_split(text, TEXT("="));
    struct slice_list out = {};
    for (uint32_t i = 0; i < parts.count; i++) {
        struct slice p = i > 0 ? slice_trim_start(parts.at[i]) : parts.at[i];
        PUSH(&out, i + 1 < parts.count ? slice_trim_end(p) : p);
    }
    return slice_join(out, TEXT("="));
}

// lex.rs:216-236
// A Contract string's contents (`contract/syntax/src/lexer.rs`): quotes off and `\n`, `\t`, `\"`,
// `\\`, `` \` `` and `\$` decoded; another escape is refused.
bool lex_unquote(struct slice s, struct slice *out, struct slice *error) {
    struct slice inner;
    if (!(slice_strip_prefix(s, TEXT("\""), &inner) && slice_strip_suffix(inner, TEXT("\""), &inner))) {
        *out = s;
        return true;
    }
    struct builder b = {};
    for (uint32_t i = 0; i < inner.length;) {
        uint32_t c = next_code_point(inner, &i);
        if (c != '\\') {
            put_code_point(&b, c);
            continue;
        }
        if (i >= inner.length) {
            *error = TEXT("a `\\` ends the string, escaping nothing");
            return false;
        }
        uint32_t e = next_code_point(inner, &i);
        if (e == 'n')
            put_byte(&b, '\n');
        else if (e == 't')
            put_byte(&b, '\t');
        else if (e == '"' || e == '\\' || e == '`' || e == '$')
            put_code_point(&b, e);
        else {
            *error = format("unknown escape `\\{}`", CHAR(e));
            return false;
        }
    }
    *out = built(&b);
    return true;
}

// lex.rs:240-246
// An identifier as Contract writes one: a letter or `_` first, then letters, digits, `_` and `-`.
bool lex_is_ident(struct slice s) {
    if (!s.length)
        return false;
    uint32_t i = 0, first = next_code_point(s, &i);
    if (!(is_ascii_letter(first) || first == '_'))
        return false;
    while (i < s.length) {
        uint32_t c = next_code_point(s, &i);
        if (!(is_ascii_alphanumeric(c) || c == '_' || c == '-'))
            return false;
    }
    return true;
}

// lex.rs:249-251
// A token name: identifiers joined by `.`.
bool lex_is_name(struct slice s) {
    if (!s.length)
        return false;
    EACH (part, slice_split(s, TEXT("."))) {
        if (!lex_is_ident(*part))
            return false;
    }
    return true;
}
