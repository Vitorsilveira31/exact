// contract/syntax/src/lexer.rs
#include "syntax.h"

static bool lexer_lexer_tokenize_at(struct slice src, struct syntax_span origin, struct lexer_token_list *out,
                                    struct lex_error *error);
static bool lexer_lexer_tokenize_all(struct slice src, struct syntax_span origin,
                                     struct lexer_token_list *out, struct lex_error_list *error);
static bool lexer_lexer_attributes_only(struct lexer_token_list out);
static bool lexer_lexer_lex_line(struct slice src, struct raw_token_list line_raw, size_t base_idx,
                                 struct syntax_span origin, uint32_t line_i, struct lexer_token_list *out,
                                 struct size_list *indents, struct delim_list *delims, bool *continued,
                                 struct lex_error *error);

// The span of `line:col` in the source whose identity `origin` carries.
static struct syntax_span point_span(struct syntax_span origin, uint32_t line, uint32_t col) {
    struct syntax_span span = syntax_span_point(line, col);
    span.source_id = origin.source_id;
    return span;
}

// The span of a raw token; `col_offset` shifts the columns of the first line of a source.
static struct syntax_span raw_span(struct syntax_span origin, uint32_t line_no, uint32_t col_offset,
                                   struct raw_token rt) {
    uint32_t col = rt.col + col_offset;
    return (struct syntax_span){
        .line = line_no, .col = col, .end_col = col + (rt.end - rt.start), .source_id = origin.source_id};
}

static bool lex_err(struct lex_error *error, struct slice id, struct slice message, struct syntax_span span) {
    *error = (struct lex_error){id, message, span};
    return false;
}

static void push_token(struct lexer_token_list *out, struct token_kind kind, struct syntax_span span,
                       struct u32_option raw_idx) {
    PUSH(out, ((struct lexer_token){kind, span, raw_idx}));
}

static bool has_delim(struct delim_list delims, enum delim target) {
    for (uint32_t i = 0; i < delims.count; i++)
        if (delims.at[i] == target)
            return true;
    return false;
}

// Whether a line of an attribute block is `name=…`: an identifier, then `=`.
static bool attribute_line(const struct lexer_token *line, uint32_t count) {
    return count >= 2 && line[0].kind.kind == TOKEN_KIND_IDENT && line[1].kind.kind == TOKEN_KIND_PUNCT
           && slice_is(line[1].kind.punct, "=");
}

// lexer.rs:73-75
bool lexer_lexer_tokenize(struct slice src, uint32_t first_line, struct lexer_token_list *out,
                          struct lex_error *error) {
    return lexer_lexer_tokenize_at(src, syntax_span_point(first_line, 1), out, error);
}

// lexer.rs:78-80
// Tokenize source starting at `origin`, retaining its file identity.
static bool lexer_lexer_tokenize_at(struct slice src, struct syntax_span origin, struct lexer_token_list *out,
                                    struct lex_error *error) {
    struct lex_error_list errors = {};
    if (lexer_lexer_tokenize_all(src, origin, out, &errors))
        return true;
    *error = errors.at[0];
    return false;
}

// lexer.rs:83-88
// Tokenize, reporting a refusal on every line that has one.
static bool lexer_lexer_tokenize_all(struct slice src, struct syntax_span origin,
                                     struct lexer_token_list *out, struct lex_error_list *error) {
    struct lexer_token_list_lex_error_list_pair result = lexer_lexer_tokenize_recovering(src, origin);
    if (result.second.count) {
        *error = result.second;
        return false;
    }
    *out = result.first;
    return true;
}

// lexer.rs:91-98
struct lexer_token_list_raw_token_list_lex_error_list_triple lexer_lexer_tokenize_with_raw(
    struct slice src, struct syntax_span origin) {
    struct raw_token_list raw = lex_raw_scan_raw(src);
    struct lexer_token_list_lex_error_list_pair lexed = lexer_lexer_from_raw(src, raw, origin);
    return (struct lexer_token_list_raw_token_list_lex_error_list_triple){lexed.first, raw, lexed.second};
}

// lexer.rs:102-120
// Whether the innermost open block holds only `name=` lines: an element's continued attributes,
// with no nested block of its own.
static bool lexer_lexer_attributes_only(struct lexer_token_list out) {
    uint32_t block = out.count;
    while (block && out.at[block - 1].kind.kind != TOKEN_KIND_INDENT)
        block--;
    if (!block)
        return false;
    for (uint32_t i = block; i < out.count; i++)
        if (out.at[i].kind.kind == TOKEN_KIND_DEDENT)
            return false;
    uint32_t first = block;
    for (uint32_t i = block; i <= out.count; i++) {
        if (i < out.count && out.at[i].kind.kind != TOKEN_KIND_NEWLINE)
            continue;
        if (i > first && !attribute_line(&out.at[first], i - first))
            return false;
        first = i + 1;
    }
    return true;
}

// lexer.rs:123-126
struct lexer_token_list_lex_error_list_pair lexer_lexer_tokenize_recovering(struct slice src,
                                                                            struct syntax_span origin) {
    struct lexer_token_list_raw_token_list_lex_error_list_triple tokenized =
        lexer_lexer_tokenize_with_raw(src, origin);
    return (struct lexer_token_list_lex_error_list_pair){tokenized.first, tokenized.third};
}

// lexer.rs:128-202
struct lexer_token_list_lex_error_list_pair lexer_lexer_from_raw(struct slice src,
                                                                        struct raw_token_list raw,
                                                                        struct syntax_span origin) {
    struct lexer_token_list out = {};
    struct size_list indents = {};
    PUSH(&indents, 0);
    struct delim_list delims = {};
    bool continued = false;
    struct lex_error_list errors = {};

    // Partition raw tokens into physical lines.
    size_t line_start_idx = 0;
    uint32_t physical_lines = 0;
    while (line_start_idx < raw.count) {
        size_t line_end_idx = line_start_idx;
        while (line_end_idx < raw.count && raw.at[line_end_idx].kind != RAW_KIND_NEWLINE)
            line_end_idx++;
        struct raw_token_list line_raw = SUBLIST(raw, line_start_idx, line_end_idx);
        uint32_t line_i = physical_lines;
        physical_lines++;

        uint32_t before = out.count;
        struct lex_error e = {};
        if (!lexer_lexer_lex_line(src, line_raw, line_start_idx, origin, line_i, &out, &indents, &delims,
                                  &continued, &e)) {
            if (out.count > before) {
                delims.count = 0;
                continued = false;
                push_token(&out, (struct token_kind){TOKEN_KIND_NEWLINE}, e.span, (struct u32_option){});
            }
            PUSH(&errors, e);
        }

        line_start_idx = line_end_idx < raw.count ? line_end_idx + 1 : line_end_idx;
    }

    uint32_t total_lines = line_start_idx >= raw.count ? physical_lines : slice_lines(src).count;
    struct syntax_span end = point_span(origin, origin.line + total_lines, 1);
    while (indents.count > 1) {
        indents.count--;
        push_token(&out, (struct token_kind){TOKEN_KIND_DEDENT}, end, (struct u32_option){});
    }
    push_token(&out, (struct token_kind){TOKEN_KIND_EOF}, end, (struct u32_option){});
    return (struct lexer_token_list_lex_error_list_pair){out, errors};
}

// lexer.rs:205-550
static bool lexer_lexer_lex_line(struct slice src, struct raw_token_list line_raw, size_t base_idx,
                                 struct syntax_span origin, uint32_t line_i, struct lexer_token_list *out,
                                 struct size_list *indents, struct delim_list *delims, bool *continued,
                                 struct lex_error *error) {
    uint32_t line_no = origin.line + line_i;
    uint32_t col_offset = 0;
    if (line_i == 0 && origin.col)
        col_offset = origin.col - 1;
    uint32_t first_col = line_i == 0 ? origin.col : 1;

    // Strip leading BOM only at line 1, col 1; otherwise reject as unexpected char.
    uint32_t start_tok = 0;
    if (line_i == 0 && line_raw.count && line_raw.at[0].kind == RAW_KIND_BOM && origin.line == 1
        && origin.col == 1) {
        first_col += character_length(0xFEFF);
        start_tok = 1;
    }

    // Measure leading whitespace and find first code token.
    uint32_t code_start = start_tok;
    size_t indent_bytes = 0;
    bool has_tab = false;
    while (code_start < line_raw.count && line_raw.at[code_start].kind == RAW_KIND_WHITESPACE) {
        struct slice ws = raw_token_text(line_raw.at[code_start], src);
        indent_bytes += ws.length;
        has_tab |= slice_contains(ws, TEXT("\t"));
        code_start++;
    }

    // Blank or comment-only line.
    if (code_start >= line_raw.count || line_raw.at[code_start].kind == RAW_KIND_COMMENT)
        return true;

    // Find last non-whitespace, non-comment token on this line for EOL span.
    uint32_t code_end = line_raw.count;
    while (code_end > code_start
           && (line_raw.at[code_end - 1].kind == RAW_KIND_WHITESPACE
               || line_raw.at[code_end - 1].kind == RAW_KIND_COMMENT))
        code_end--;

    bool in_brace = has_delim(*delims, DELIM_BRACE);
    // Column-0 recovery for unclosed `(` / `[`: never clobber an active `{ ... }` block.
    if (delims->count && !in_brace && indent_bytes == 0) {
        struct raw_token first = line_raw.at[code_start];
        if (first.kind == RAW_KIND_IDENT && grammar_table_is_top_level_keyword(raw_token_text(first, src))) {
            delims->count = 0;
            struct syntax_span span = point_span(origin, line_no, first_col);
            struct lexer_token *last = LAST(*out);
            if (last) {
                span = last->span;
                span.col = last->span.end_col;
            }
            push_token(out, (struct token_kind){TOKEN_KIND_NEWLINE}, span, (struct u32_option){});
        }
    }

    bool was_continued = *continued;
    *continued = false;
    if (!delims->count && !was_continued) {
        struct syntax_span indent_span = point_span(origin, line_no, first_col);
        if (has_tab)
            return lex_err(error, TEXT("syntax-tab-indent"), TEXT("indent with spaces, not tabs"),
                           indent_span);
        size_t current = indents->at[indents->count - 1];
        if (indent_bytes > current) {
            PUSH(indents, indent_bytes);
            push_token(out, (struct token_kind){TOKEN_KIND_INDENT}, indent_span, (struct u32_option){});
        } else {
            uint32_t popped = 0;
            while (indent_bytes < indents->at[indents->count - 1]) {
                indents->count--;
                popped++;
                push_token(out, (struct token_kind){TOKEN_KIND_DEDENT}, indent_span, (struct u32_option){});
            }
            if (popped == 1 && indent_bytes > indents->at[indents->count - 1]) {
                struct lexer_token_list head = *out;
                head.count--;
                if (lexer_lexer_attributes_only(head)) {
                    out->count--;
                    PUSH(indents, indent_bytes);
                }
            }
            if (indent_bytes != indents->at[indents->count - 1])
                return lex_err(error, TEXT("syntax-bad-dedent"),
                               TEXT("indentation does not match any enclosing level"), indent_span);
        }
    }

    for (uint32_t i = code_start; i < code_end && line_raw.at[i].kind != RAW_KIND_COMMENT; i++) {
        struct raw_token rt = line_raw.at[i];
        uint32_t raw_idx = (uint32_t)(base_idx + i);
        struct u32_option some_raw = {true, raw_idx};
        struct syntax_span span = raw_span(origin, line_no, col_offset, rt);
        switch (rt.kind) {
        case RAW_KIND_BOM:
            return lex_err(error, TEXT("syntax-unexpected-char"), TEXT("unexpected `\uFEFF`"), span);
        case RAW_KIND_WHITESPACE:
        case RAW_KIND_NEWLINE:
            break;
        case RAW_KIND_COMMENT:
            // Excluded by the loop condition.
            break;
        case RAW_KIND_IDENT:
            push_token(out, (struct token_kind){TOKEN_KIND_IDENT, .ident = raw_token_text(rt, src)}, span,
                       some_raw);
            break;
        case RAW_KIND_NUMBER: {
            double n = 0;
            TRY(lexer_lexer_parse_number_literal(raw_token_text(rt, src), span, *out, &n, error));
            push_token(out, (struct token_kind){TOKEN_KIND_NUMBER, .number = n}, span, some_raw);
            break;
        }
        case RAW_KIND_UNIT_NUMBER: {
            struct slice_slice_pair_option split = lex_raw_split_unit_number(raw_token_text(rt, src));
            if (!split.some)
                UNREACHABLE("valid unit number");
            double n = 0;
            TRY(lexer_lexer_parse_number_literal(split.value.first, span, *out, &n, error));
            push_token(out, (struct token_kind){TOKEN_KIND_UNIT, .unit = {n, split.value.second}}, span,
                       some_raw);
            break;
        }
        case RAW_KIND_STR: {
            struct slice raw_text = raw_token_text(rt, src);
            struct slice text = raw_text;
            if (!(slice_ends(raw_text, TEXT("\"")) && raw_text.length >= 2))
                text = slice_trim_end(raw_text);
            struct slice_size_pair s = {};
            TRY(lexer_lexer_string(text, 0, '"', span, &s, error));
            push_token(out, (struct token_kind){TOKEN_KIND_STR, .str = s.first}, span, some_raw);
            break;
        }
        case RAW_KIND_TEMPLATE: {
            struct slice text = raw_token_text(rt, src);
            // The closing backtick must not be escaped or inside `${...}`.
            bool closed = false;
            if (text.length >= 2 && slice_ends(text, TEXT("`"))) {
                struct size_option close = lexer_template_literal_end(text, 0);
                closed = close.some && close.value == text.length - 1;
            }
            if (!closed)
                return lex_err(error, TEXT("syntax-unterminated-template"),
                               TEXT("template string never closes"), span);
            push_token(
                out,
                (struct token_kind){TOKEN_KIND_TEMPLATE, .template = slice_range(text, 1, text.length - 1)},
                span, some_raw);
            break;
        }
        case RAW_KIND_HEX_COLOR: {
            struct slice text = raw_token_text(rt, src);
            struct slice body = slice_from(text, 1);
            struct lexer_token *prev = LAST(*out);
            // Slate `tag#id` shorthand: `#id` directly touching a preceding identifier
            // token emits a `Punct("#")` + `Ident(id)` pair so `button#save(...)` parses
            // cleanly while standalone `#rrggbb` remains a hex color literal (`LLP 1248` D1).
            bool touching_prev_ident = prev && prev->kind.kind == TOKEN_KIND_IDENT
                                       && prev->span.line == span.line && prev->span.end_col == span.col;
            // So does `#id:` that begins a line, a child named in a state part.
            bool heads_block = false;
            if (prev && i + 1 < line_raw.count && slice_is(raw_token_text(line_raw.at[i + 1], src), ":")) {
                heads_block = prev->kind.kind == TOKEN_KIND_NEWLINE || prev->kind.kind == TOKEN_KIND_INDENT
                              || prev->kind.kind == TOKEN_KIND_DEDENT
                              || (prev->kind.kind == TOKEN_KIND_PUNCT && slice_is(prev->kind.punct, "/-"));
            }
            if ((touching_prev_ident || heads_block) && body.length
                && (is_ascii_letter((uint8_t)body.at[0]) || body.at[0] == '_')) {
                struct syntax_span hash_span = span;
                hash_span.end_col = span.col + 1;
                struct syntax_span id_span = span;
                id_span.col = span.col + 1;
                push_token(out, (struct token_kind){TOKEN_KIND_PUNCT, .punct = TEXT("#")}, hash_span,
                           some_raw);
                push_token(out, (struct token_kind){TOKEN_KIND_IDENT, .ident = body}, id_span, some_raw);
            } else {
                bool valid = body.length == 3 || body.length == 4 || body.length == 6 || body.length == 8;
                for (uint32_t k = 0; valid && k < body.length; k++)
                    valid = is_ascii_hex((uint8_t)body.at[k]);
                if (!valid) {
                    struct syntax_span hash_span = span;
                    hash_span.end_col = span.col + 1;
                    return lex_err(error, TEXT("syntax-unexpected-char"),
                                   TEXT("unexpected `#`: a hex color is `#` and 3, 4, 6 or 8 hex digits "
                                        "(`#1f9d62`), and a comment starts with `//`"),
                                   hash_span);
                }
                push_token(out, (struct token_kind){TOKEN_KIND_STR, .str = text}, span, some_raw);
            }
            break;
        }
        case RAW_KIND_PUNCT:
        case RAW_KIND_SLASHDASH: {
            struct slice_option matched = grammar_table_match_operator(raw_token_text(rt, src));
            if (!matched.some)
                UNREACHABLE("raw punct is an operator");
            struct slice op = matched.value;
            if (slice_is(op, "("))
                PUSH(delims, DELIM_PAREN);
            else if (slice_is(op, "["))
                PUSH(delims, DELIM_BRACKET);
            else if (slice_is(op, "{"))
                PUSH(delims, DELIM_BRACE);
            else if (slice_is(op, ")"))
                lexer_pop_delim(delims, DELIM_PAREN);
            else if (slice_is(op, "]"))
                lexer_pop_delim(delims, DELIM_BRACKET);
            else if (slice_is(op, "}"))
                lexer_pop_delim(delims, DELIM_BRACE);
            push_token(out, (struct token_kind){TOKEN_KIND_PUNCT, .punct = op}, span, some_raw);
            break;
        }
        case RAW_KIND_ERROR: {
            uint32_t c = slice_first(raw_token_text(rt, src));
            if (c == NONE)
                c = '?';
            return lex_err(error, TEXT("syntax-unexpected-char"), format("unexpected `{}`", CHAR(c)), span);
        }
        }
    }

    // Preserve Newline at top level AND directly inside `{ ... }`, suppressing inside `(...)` / `[...]`
    // or after a trailing binary continuation operator (`LLP 1254.000` D2).
    bool in_paren_or_bracket = has_delim(*delims, DELIM_PAREN) || has_delim(*delims, DELIM_BRACKET);
    struct lexer_token *last = LAST(*out);
    bool trailing_op = !in_paren_or_bracket && !delims->count && last && last->kind.kind == TOKEN_KIND_PUNCT
                       && slice_list_has(CONTINUATION_OPERATORS, last->kind.punct);
    if (trailing_op) {
        *continued = true;
    } else if (!in_paren_or_bracket) {
        struct raw_token eol = line_raw.at[code_end - 1];
        uint32_t eol_col = eol.col + col_offset + (eol.end - eol.start);
        push_token(out, (struct token_kind){TOKEN_KIND_NEWLINE}, point_span(origin, line_no, eol_col),
                   (struct u32_option){});
    }
    return true;
}
