// contract/syntax/src/parser/migration.rs
#include "../syntax.h"

// migration.rs:22-56
struct parser parser_new(struct lexer_token_list tokens) {
    return (struct parser){.tokens = tokens};
}

// migration.rs:58-63
struct parser parser_for_file(struct lexer_token_list tokens, struct slice source) {
    struct parser p = parser_new(tokens);
    p.source = source;
    return p;
}

// migration.rs:66-69
struct slice parser_number_spelling(struct parser *self, struct syntax_span span) {
    struct slice_option line = parser_authored_line(self, span);
    if (!line.some)
        UNREACHABLE("a token has a line");
    return slice_range(line.value, span.col - 1, span.end_col - 1);
}

// migration.rs:72-81
struct slice_option parser_authored_line(struct parser *self, struct syntax_span span) {
    if (!self->lines.count)
        self->lines = slice_lines(self->source);
    uint32_t index = span.line - 1;
    if (index >= self->lines.count)
        return (struct slice_option){};
    return (struct slice_option){true, self->lines.at[index]};
}

// migration.rs:83-95
void parser_retired_view(struct parser *self, struct syntax_span span, struct slice replacement) {
    struct syntax_error refusal = {
        TEXT("syntax-view-keyword"),
        slice_is(replacement, "if")
            ? TEXT("a view chooses with `if`: write `if <condition>:`, and `elif` for `else when`")
            : TEXT("a view repeats with `for`: write `for x in xs key=x.id`"),
        span,
    };
    PUSH(&self->retired, refusal);
    PUSH(&self->edits, migrate_edit_new(span, span, replacement));
}

// migration.rs:97-134
struct migrate_edit_list parser_method_edits(const struct parser *self, size_t start, struct slice name,
                                             size_t count) {
    if (slice_is(name, "length") && count != 1)
        return (struct migrate_edit_list){};
    struct syntax_span close = self->tokens.at[self->pos - 1].span;
    int depth = 0;
    struct syntax_span_option comma = {};
    for (size_t i = start + 2; i < self->pos - 1; i++) {
        const struct token_kind *kind = &self->tokens.at[i].kind;
        if (kind->kind == TOKEN_KIND_PUNCT && slice_in(kind->punct, "(", "[", "{")) {
            depth++;
        } else if (kind->kind == TOKEN_KIND_PUNCT && slice_in(kind->punct, ")", "]", "}")) {
            depth--;
        } else if (kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, ",") && depth == 0) {
            comma = (struct syntax_span_option){true, self->tokens.at[i].span};
            break;
        }
    }
    struct syntax_span name_span = self->tokens.at[start].span;
    struct migrate_edit_list edits = {};
    PUSH(&edits, migrate_edit_new(name_span, name_span, TEXT("")));
    if (comma.some && count > 1) {
        PUSH(&edits, migrate_edit_new(comma.value, comma.value, format(").{}(", name)));
    } else {
        if (comma.some)
            PUSH(&edits, migrate_edit_new(comma.value, comma.value, TEXT("")));
        PUSH(&edits, migrate_edit_new(close, close,
                                      slice_is(name, "length") ? TEXT(").length") : format(").{}()", name)));
    }
    return edits;
}

// `str::get(start..end)`: false when the range is out of bounds or splits a character.
static bool get_range(struct slice a, uint32_t start, uint32_t end, struct slice *out) {
    if (start > end || end > a.length || !slice_is_boundary(a, start) || !slice_is_boundary(a, end))
        return false;
    *out = slice_range(a, start, end);
    return true;
}

static int by_position(const void *a, const void *b) {
    const struct syntax_span *x = &((const struct syntax_error *)a)->span;
    const struct syntax_span *y = &((const struct syntax_error *)b)->span;
    int line = u32_order(&x->line, &y->line);
    return line ? line : u32_order(&x->col, &y->col);
}

static bool refused_line(struct u32_list lines, uint32_t line) {
    EACH (l, lines)
        if (*l == line)
            return true;
    return false;
}

// migration.rs:137-142
struct ast_file_partial_result_migrate_edit_list_pair migration_parsed_with_edits(struct slice src,
                                                                                  uint32_t source_id) {
    return migration_parsed_with_edits_mode(src, source_id, true);
}

// migration.rs:144-230
struct ast_file_partial_result_migrate_edit_list_pair migration_parsed_with_edits_mode(struct slice src,
                                                                                       uint32_t source_id,
                                                                                       bool normalize) {
    struct syntax_span origin = syntax_span_point(1, 1);
    origin.source_id = source_id;
    struct lexer_token_list_lex_error_list_pair lexed_tokens = lexer_lexer_tokenize_recovering(src, origin);
    struct parser p = parser_for_file(lexed_tokens.first, src);
    struct ast_file value = {};
    struct partial refusal = {};
    bool ok = normalize ? parser_file_all(&p, &value, &refusal) : parser_file_all_raw(&p, &value, &refusal);
    struct ast_file *file = ok ? &value : refusal.file;
    if (file && p.margin_ranges.count) {
        struct slice_list lines = slice_lines(src);
        EACH (range, p.margin_ranges) {
            struct syntax_span start = range->second;
            struct syntax_span end = range->third;
            if (!start.line || !end.line)
                continue;
            uint32_t from = start.line - 1, to = end.line - 1;
            if (from > to || to >= lines.count)
                continue;
            struct slice_list parts = SUBLIST(lines, from, to + 1);
            if (!start.col || !end.end_col)
                continue;
            uint32_t sc = start.col - 1, ec = end.end_col - 1;
            struct slice text = {};
            if (parts.count == 1) {
                if (!get_range(parts.at[0], sc, ec, &text))
                    continue;
            } else {
                struct slice first, last;
                if (!get_range(parts.at[0], sc, parts.at[0].length, &first))
                    continue;
                if (!get_range(parts.at[parts.count - 1], 0, ec, &last))
                    continue;
                struct slice_list kept = COPY(parts);
                kept.at[0] = first;
                kept.at[kept.count - 1] = last;
                text = slice_join(kept, TEXT("\n"));
            }
            struct syntax_span span = start;
            span.end_col = from == to ? end.end_col : lines.at[from].length + 1;
            syntax_span_syntax_span_slice_pair_map_put(&file->names.margin_values, range->first,
                                                       (struct syntax_span_slice_pair){span, text});
        }
    }
    struct ast_file_partial_result parsed = ok ? (struct ast_file_partial_result){.ok = true, .value = value}
                                               : (struct ast_file_partial_result){.error = refusal};
    if (!lexed_tokens.second.count)
        return (struct ast_file_partial_result_migrate_edit_list_pair){parsed, p.edits};
    // A line the lexer refused parses as whatever it managed: not news.
    struct u32_list bad = {};
    EACH (e, lexed_tokens.second)
        PUSH(&bad, e->span.line);
    struct syntax_error_list all = {};
    EACH (e, lexed_tokens.second)
        PUSH(&all, syntax_error_from_lex_error(*e));
    struct syntax_error_list parsed_errors = {};
    struct hidden_list hidden = {};
    if (!ok) {
        parsed_errors = refusal.errors;
        hidden = refusal.hidden;
    }
    EACH (e, parsed_errors)
        if (!refused_line(bad, e->span.line))
            PUSH(&all, *e);
    SORT(&all, by_position);
    struct ast_file_partial_result failed = {.ok = false, .error = {nullptr, all, hidden}};
    return (struct ast_file_partial_result_migrate_edit_list_pair){failed, p.edits};
}
